//! IWI images, version 27: a port of tools/assets/iwi.py (the Store's loader 14076F1D0, 14076F070, 14076EE90,
//! 14076ECC0). docs/assets/images.md has the layout.

pub const HEADER: usize = 0x40;
pub const FLAG_NO_MIPS: u8 = 0x2;
pub const FLAG_CUBE: u8 = 0x4;
pub const FLAG_3D: u8 = 0x8;

/// IWI format -> (DXGI_FORMAT, bytes per 4x4 block, bytes per pixel): 14076F070
pub fn format(f: u8) -> Option<(u32, Option<u32>, Option<u32>)> {
    Some(match f {
        0x01 => (0x1C, None, Some(4)),
        0x05 => (0x41, None, Some(1)),
        0x0B => (0x47, Some(8), None),
        0x0C => (0x4A, Some(16), None),
        0x0D => (0x4D, Some(16), None),
        0x0E => (0x53, Some(16), None),
        0x13 => (0x0A, Some(128), None),
        _ => return None,
    })
}

#[derive(Debug, Clone, PartialEq)]
pub struct Mip {
    pub level: u32,
    pub face: u32,
    pub width: u32,
    pub height: u32,
    pub offset: usize,
    pub size: usize,
}

#[derive(Debug, Clone, PartialEq)]
pub struct Iwi {
    pub format: u8,
    pub dxgi: u32,
    pub flags: u8,
    pub width: i16,
    pub height: i16,
    pub depth: i16,
    pub faces: u32,
    pub levels: u32,
    pub sizes: [u32; 8],
    /// largest mip first; offsets into the IWI data
    pub mips: Vec<Mip>,
}

pub fn level_count(flags: u8, w: i32, h: i32, d: i32) -> u32 {
    if flags & FLAG_NO_MIPS != 0 {
        return 1;
    }
    let (mut n, mut s) = (1, 1i32);
    while s < w || s < h || s < d {
        s *= 2;
        n += 1;
    }
    n
}

pub fn mip_size(fmt: u8, w: u32, h: u32) -> usize {
    let (_, block, pixel) = format(fmt).unwrap();
    match block {
        Some(b) => (((w + 3) >> 2) * ((h + 3) >> 2) * b) as usize,
        None => (w * h * pixel.unwrap()) as usize,
    }
}

pub fn parse(data: &[u8]) -> Result<Iwi, String> {
    if data.len() < HEADER || &data[..3] != b"IWi" {
        return Err("not an IWI".into());
    }
    if data[3] != 0x1B {
        return Err(format!("IWI version {}, expected 27", data[3]));
    }
    let (fmt, flags) = (data[4], data[5]);
    let i16at = |o: usize| i16::from_le_bytes([data[o], data[o + 1]]);
    let (w, h, d) = (i16at(6), i16at(8), i16at(10));
    let sizes: [u32; 8] = std::array::from_fn(|i| u32::from_le_bytes(data[0x20 + 4 * i..0x24 + 4 * i].try_into().unwrap()));
    let (dxgi, _, _) = format(fmt).ok_or_else(|| format!("IWI format {fmt:#x} has no case in the loader (14076F070)"))?;
    let faces = if flags & FLAG_CUBE != 0 { 6 } else if flags & FLAG_3D != 0 { d as u32 } else { 1 };
    let levels = level_count(flags, w as i32, h as i32, d as i32);
    let mut mips = Vec::new();
    let mut p = HEADER;
    for level in (0..levels).rev() {
        let (mw, mh) = (((w as i32) >> level).max(1) as u32, ((h as i32) >> level).max(1) as u32);
        let size = mip_size(fmt, mw, mh);
        for face in 0..faces {
            mips.push(Mip { level, face, width: mw, height: mh, offset: p, size });
            p += size;
        }
    }
    if p != sizes[0] as usize || p != data.len() {
        return Err(format!("layout ends at {p:#x}; the header says {:#x}, the data is {:#x}", sizes[0], data.len()));
    }
    mips.sort_by_key(|m| (m.level, m.face));
    Ok(Iwi { format: fmt, dxgi, flags, width: w, height: h, depth: d, faces, levels, sizes, mips })
}
