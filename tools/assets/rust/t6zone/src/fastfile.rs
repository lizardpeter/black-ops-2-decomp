//! T6 fastfile containers (tools/assets/fastfile.py; docs/assets/zones.md has the format and the code each rule
//! comes from): a 12-byte header, then blocks of raw deflate, each inflated on its own into at most 0x8000 bytes,
//! with a length never straddling a 0x80000 file offset (the game's 512 KB ring). Their output, in order, is the
//! zone: the XFile header (0x28 bytes), then the XAssetList and the assets.

use std::fmt;

pub const VERSION: u32 = 0x93;
pub const MAX_BLOCK_OUT: usize = 0x8000; // DB_DecompressIOStream's avail_out
pub const MAX_BLOCK_IN: usize = 0x7FFF; // AdvanceRead's assert: size < 32 KB
pub const RING: usize = 0x80000; // g_load.ioBuffer
pub const XFILE_SIZE: usize = 0x28;
pub const XFILE_BLOCKS: usize = 8;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    Client,
    Server,
}

#[derive(Debug)]
pub struct Error(pub String);

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        f.write_str(&self.0)
    }
}

impl std::error::Error for Error {}

fn err<T>(msg: impl Into<String>) -> Result<T, Error> {
    Err(Error(msg.into()))
}

/// The 12-byte header (ValidateFileHeader).
pub fn read_header(head: &[u8]) -> Result<Kind, Error> {
    if head.len() < 12 {
        return err("file shorter than the 12-byte header");
    }
    let kind = match &head[..8] {
        b"TAffu100" => Kind::Client,
        b"TAsvu100" => Kind::Server,
        b"TAff0100" => return err("signed fastfile (TAff0100): decrypt it first"),
        m => return err(format!("not a T6 fastfile: magic {m:?}")),
    };
    let version = u32::from_le_bytes(head[8..12].try_into().unwrap());
    if version != VERSION {
        if version.swap_bytes() == VERSION {
            return err(format!("version {VERSION} in big-endian order: a console fastfile"));
        }
        return err(format!("version {version}, expected {VERSION}"));
    }
    Ok(kind)
}

/// The blocks' inflated bytes, concatenated: the zone data (XFile header first).
pub fn inflate_blocks(file: &[u8]) -> Result<Vec<u8>, Error> {
    let mut out = Vec::new();
    let mut offset = 12usize;
    let mut index = 0usize;
    loop {
        if offset % RING > RING - 4 {
            // a length that would straddle the ring's end starts the next lap
            offset += RING - offset % RING;
            if offset > file.len() {
                return err(format!("block {index}: file ends inside the ring padding"));
            }
        }
        if offset + 4 > file.len() {
            return err(format!("block {index}: file ends without the zero-length terminator"));
        }
        let length = u32::from_le_bytes(file[offset..offset + 4].try_into().unwrap()) as usize;
        if length == 0 {
            if file[offset + 4..].iter().any(|&b| b != 0) {
                return err("non-zero bytes after the terminator");
            }
            return Ok(out);
        }
        if length > MAX_BLOCK_IN {
            return err(format!("block {index}: length {length:#x} over {MAX_BLOCK_IN:#x}"));
        }
        let data = file
            .get(offset + 4..offset + 4 + length)
            .ok_or_else(|| Error(format!("block {index}: truncated")))?;
        offset += 4 + length;
        let block = inflate_one(data).map_err(|e| Error(format!("block {index}: {e}")))?;
        out.extend_from_slice(&block);
        index += 1;
    }
}

/// One complete raw deflate stream of at most MAX_BLOCK_OUT bytes, with fewer than four input bytes left over
/// (DB_DecompressIOStream asserts avail_in < 4).
fn inflate_one(data: &[u8]) -> Result<Vec<u8>, String> {
    use miniz_oxide::inflate::core::{DecompressorOxide, decompress, inflate_flags};
    use miniz_oxide::inflate::TINFLStatus;
    let mut d = DecompressorOxide::new();
    let mut buf = vec![0u8; MAX_BLOCK_OUT];
    let (status, consumed, produced) = decompress(
        &mut d,
        data,
        &mut buf,
        0,
        inflate_flags::TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF,
    );
    if status != TINFLStatus::Done {
        return Err(format!("not one complete deflate stream of at most {MAX_BLOCK_OUT:#x} bytes ({status:?})"));
    }
    if data.len() - consumed >= 4 {
        return Err(format!("{} bytes left after the deflate stream", data.len() - consumed));
    }
    buf.truncate(produced);
    Ok(buf)
}

/// XFile: the size of what follows it, the external size and the eight block sizes.
pub struct XFile {
    pub size: u32,
    pub external_size: u32,
    pub block_size: [u32; XFILE_BLOCKS],
}

pub fn parse_xfile(data: &[u8]) -> XFile {
    let u = |i: usize| u32::from_le_bytes(data[4 * i..4 * i + 4].try_into().unwrap());
    XFile { size: u(0), external_size: u(1), block_size: std::array::from_fn(|i| u(2 + i)) }
}

/// A whole unsigned fastfile: (kind, zone data), the XFile size checked.
pub fn read_zone(file: &[u8]) -> Result<(Kind, Vec<u8>), Error> {
    let kind = read_header(file)?;
    let data = inflate_blocks(file)?;
    if data.len() < XFILE_SIZE {
        return err("zone data shorter than the XFile header");
    }
    let x = parse_xfile(&data);
    if x.size as usize != data.len() - XFILE_SIZE {
        return err(format!("XFile.size {} but {} bytes follow it", x.size, data.len() - XFILE_SIZE));
    }
    Ok((kind, data))
}
