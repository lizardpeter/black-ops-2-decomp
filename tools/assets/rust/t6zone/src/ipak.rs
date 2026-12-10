//! Image packs (`.ipak`): a port of tools/assets/ipak.py, reading a local pack (the game's own base.ipak).
//! docs/assets/images.md has the format and where each rule comes from.

use std::collections::HashMap;
use std::fs::File;
use std::io::{Read, Seek, SeekFrom};
use std::path::Path;

pub const MAGIC: u32 = 0x4950_414B;
pub const VERSION: u32 = 0x50000;
const CHUNK_HEADER: usize = 0x80;

#[derive(Debug)]
pub struct IPakError(pub String);

impl std::fmt::Display for IPakError {
    fn fmt(&self, f: &mut std::fmt::Formatter) -> std::fmt::Result {
        f.write_str(&self.0)
    }
}

impl std::error::Error for IPakError {}

fn err<T>(m: impl Into<String>) -> Result<T, IPakError> {
    Err(IPakError(m.into()))
}

fn u32s<const N: usize>(b: &[u8]) -> [u32; N] {
    std::array::from_fn(|i| u32::from_le_bytes(b[4 * i..4 * i + 4].try_into().unwrap()))
}

pub struct IPak {
    file: File,
    pub size: u32,
    /// type -> (offset, size, item count)
    pub sections: HashMap<u32, (u32, u32, u32)>,
    /// key -> (offset from the data section, size word)
    pub index: HashMap<u64, (u32, u32)>,
    pub data_offset: u64,
}

impl IPak {
    pub fn open(path: &Path) -> Result<IPak, IPakError> {
        let mut file = File::open(path).map_err(|e| IPakError(format!("{}: {e}", path.display())))?;
        let mut head = [0u8; 16];
        read_at(&mut file, 0, &mut head)?;
        let [magic, version, size, count] = u32s::<4>(&head);
        if magic != MAGIC {
            return err(format!("not an ipak (magic {magic:#x})"));
        }
        if version & 0xFFFF_0000 != VERSION {
            return err(format!("version {version:#x}, expected {VERSION:#x}"));
        }
        let mut sections = HashMap::new();
        let mut table = vec![0u8; 16 * count as usize];
        read_at(&mut file, 16, &mut table)?;
        for i in 0..count as usize {
            let [t, off, sz, items] = u32s::<4>(&table[16 * i..]);
            sections.entry(t).or_insert((off, sz, items));
        }
        let (Some(&(ioff, _, items)), Some(&(doff, _, _))) = (sections.get(&1), sections.get(&2)) else {
            return err("needs an index (1) and a data (2) section");
        };
        let mut raw = vec![0u8; 16 * items as usize];
        read_at(&mut file, ioff as u64, &mut raw)?;
        let index = (0..items as usize)
            .map(|i| {
                let e = &raw[16 * i..16 * i + 16];
                let [o, s] = u32s::<2>(&e[8..]);
                (u64::from_le_bytes(e[..8].try_into().unwrap()), (o, s))
            })
            .collect();
        Ok(IPak { file, size, sections, index, data_offset: doff as u64 })
    }

    /// An image part's key: `(image.hash << 32) | part.hash` (IPak_BuildAdjacencyInfo, server 00921B30).
    pub fn key(image_hash: u32, part_hash: u32) -> u64 {
        ((image_hash as u64) << 32) | part_hash as u64
    }

    pub fn raw_part(&mut self, key: u64) -> Result<Option<Vec<u8>>, IPakError> {
        let Some(&(off, size)) = self.index.get(&key) else { return Ok(None) };
        if size >> 31 != 0 {
            return err(format!("{key:016X}: entry marked compressed as a whole; not seen in any pack yet"));
        }
        let mut buf = vec![0u8; (size & 0xFFF_FFFF) as usize];
        read_at(&mut self.file, self.data_offset + off as u64, &mut buf)?;
        Ok(Some(buf))
    }

    pub fn part(&mut self, key: u64) -> Result<Option<Vec<u8>>, IPakError> {
        match self.raw_part(key)? {
            Some(raw) => decode_part(&raw).map(Some),
            None => Ok(None),
        }
    }
}

fn read_at(f: &mut File, off: u64, buf: &mut [u8]) -> Result<(), IPakError> {
    f.seek(SeekFrom::Start(off)).and_then(|_| f.read_exact(buf)).map_err(|e| IPakError(format!("read at {off:#x}: {e}")))
}

/// A part's output: each chunk's commands, LZO1X (kind 1) or stored (0), others padding; each chunk's output
/// offset and the part's end are checked (ipak.py decode_part).
pub fn decode_part(raw: &[u8]) -> Result<Vec<u8>, IPakError> {
    let mut out = Vec::new();
    let mut p = 0usize;
    while p < raw.len() {
        if p + CHUNK_HEADER > raw.len() {
            return err(format!("chunk header at {p:#x} runs past the part ({:#x})", raw.len()));
        }
        let words = u32s::<32>(&raw[p..p + CHUNK_HEADER]);
        let (count, start) = ((words[0] >> 24) as usize, words[0] & 0xFF_FFFF);
        if count > 31 {
            return err(format!("chunk at {p:#x}: {count} commands"));
        }
        let mut q = p + CHUNK_HEADER;
        let mut first = true;
        for &w in &words[1..1 + count] {
            let (size, kind) = ((w & 0xFF_FFFF) as usize, w >> 24);
            let data = raw.get(q..q + size).ok_or_else(|| IPakError(format!("command at {q:#x} runs past the part")))?;
            q += size;
            if kind > 1 {
                continue; // padding: produces nothing
            }
            if first && start as usize != out.len() & 0xFF_FFFF {
                return err(format!("chunk at {p:#x} says its output starts at {start:#x}, output is at {:#x}", out.len()));
            }
            first = false;
            if kind == 1 {
                let d = crate::lzo::decompress(data, usize::MAX).map_err(|e| IPakError(format!("LZO at {q:#x}: {e}")))?;
                out.extend_from_slice(&d);
            } else {
                out.extend_from_slice(data);
            }
        }
        p = (q + CHUNK_HEADER - 1) & !(CHUNK_HEADER - 1);
    }
    if p != raw.len() {
        return err(format!("chunks end at {p:#x}, the part at {:#x}", raw.len()));
    }
    Ok(out)
}
