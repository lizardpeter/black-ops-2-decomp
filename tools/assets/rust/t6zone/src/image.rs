//! Images (GfxImage) to pixels: a port of tools/assets/image.py's source rules (docs/assets/images.md). An image
//! is a stub (`,name`: the asset of that name from another zone), streamed (an IWI in an image pack, by key), in-zone
//! (its load def carries the pixels: the maps' reflection probes and lightmaps, some built-in images), built in
//! (`$`) or none.

use crate::ipak::IPak;
use crate::iwi::{self, Iwi};
use crate::view::{Value, View};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    Stub,
    Streamed,
    InZone,
    BuiltIn,
    None,
}

impl Kind {
    pub fn name(self) -> &'static str {
        match self {
            Kind::Stub => "stub",
            Kind::Streamed => "streamed",
            Kind::InZone => "in-zone",
            Kind::BuiltIn => "built in",
            Kind::None => "none",
        }
    }
}

fn int(v: &Value, k: &str) -> i128 {
    v.get(k).and_then(Value::as_int).unwrap_or(0)
}

/// A GfxImageLoadDef as the texture creator saw it (View::load_def).
pub struct LoadDef {
    pub level_count: u8,
    pub flags: u8,
    pub format: i32,
    pub resource_size: u32,
    pub data: Vec<u8>,
}

impl LoadDef {
    pub fn parse(b: &[u8]) -> LoadDef {
        LoadDef {
            level_count: b[0],
            flags: b[1],
            format: i32::from_le_bytes(b[4..8].try_into().unwrap()),
            resource_size: u32::from_le_bytes(b[8..12].try_into().unwrap()),
            data: b[12..].to_vec(),
        }
    }
}

/// The source of an image, from its view (View::asset("image", ...)) and its load def (image.py kind).
pub fn kind(d: &Value, load_def: Option<&LoadDef>) -> Kind {
    let name = match d.get("name") {
        Some(Value::Str(s)) => s.as_str(),
        _ => "",
    };
    if name.starts_with(',') {
        Kind::Stub
    } else if int(d, "streamedPartCount") != 0 {
        Kind::Streamed
    } else if load_def.is_some_and(|l| l.resource_size != 0) {
        Kind::InZone
    } else if name.starts_with('$') {
        Kind::BuiltIn
    } else {
        Kind::None
    }
}

/// A streamed image's pack key: `(hash << 32) | streamedParts[0].hash`.
pub fn part_key(d: &Value) -> Option<u64> {
    if kind(d, None) != Kind::Streamed {
        return None;
    }
    let part = match d.get("streamedParts") {
        Some(Value::List(l)) => l.first()?.clone(),
        Some(v @ Value::Map(_)) => v.clone(),
        _ => return None,
    };
    Some(IPak::key(int(d, "hash") as u32, int(&part, "hash") as u32))
}

/// A streamed image's IWI and its bytes (mip offsets index into them), checked against the image's size.
pub fn read_streamed(pak: &mut IPak, d: &Value) -> Result<(Iwi, Vec<u8>), String> {
    let key = part_key(d).ok_or("not a streamed image")?;
    let data = pak.part(key).map_err(|e| e.to_string())?.ok_or_else(|| format!("part {key:016X} is not in the pack"))?;
    let i = iwi::parse(&data)?;
    let (w, h, dp) = (int(d, "width"), int(d, "height"), int(d, "depth"));
    if (i.width as i128, i.height as i128, i.depth as i128) != (w, h, dp) {
        return Err(format!("IWI is {}x{}x{}, the image {w}x{h}x{dp}", i.width, i.height, i.depth));
    }
    Ok((i, data))
}

/// DXGI format -> (bytes per 4x4 block, bytes per pixel): image.py DXGI_SIZES.
fn dxgi_size(f: i32) -> Option<(u64, u64)> {
    Some(match f {
        0x0A => (0, 8),
        0x1C => (0, 4),
        0x41 => (0, 1),
        0x47 => (8, 0),
        0x4A | 0x4D | 0x53 => (16, 0),
        _ => return None,
    })
}

/// One mip of an in-zone image: (level, face, width, height, offset into the load def's data, size).
pub type Mip = (u32, u32, u32, u32, usize, usize);

/// An in-zone image's mips: faces outer, mips inner, largest first (image.py in_zone, Load_Texture 00A60F10),
/// sorted by (level, face); checked to end exactly at resourceSize.
pub fn in_zone(d: &Value, ld: &LoadDef) -> Result<Vec<Mip>, String> {
    let (block, pixel) = dxgi_size(ld.format).ok_or(format!("in-zone DXGI format {:#x} has no size rule here yet", ld.format))?;
    let (w, h, dp) = (int(d, "width") as u32, int(d, "height") as u32, int(d, "depth") as u32);
    let faces = if int(d, "mapType") == 5 { 6 } else { 1 };
    let levels = iwi::level_count(ld.flags, w as i32, h as i32, dp as i32);
    let (mut mips, mut p) = (Vec::new(), 0usize);
    for face in 0..faces {
        for level in 0..levels {
            let (mw, mh, md) = ((w >> level).max(1), (h >> level).max(1), (dp >> level).max(1));
            let size = if block != 0 {
                ((mw as u64 + 3) >> 2) * ((mh as u64 + 3) >> 2) * block
            } else {
                mw as u64 * mh as u64 * pixel
            } * md as u64;
            mips.push((level, face, mw, mh, p, size as usize));
            p += size as usize;
        }
    }
    if p != ld.resource_size as usize {
        return Err(format!("in-zone layout ends at {p:#x}, resourceSize is {:#x}", ld.resource_size));
    }
    mips.sort_by_key(|m| (m.0, m.1));
    Ok(mips)
}

/// (name, kind, what identifies its pixels) of every image the zone linked, the inline ones materials load
/// included: a streamed image's pack key, an in-zone one's DXGI format, size and CRC-32 of its data.
pub fn list(v: &mut View) -> Vec<(String, Kind, String)> {
    let mut out = Vec::new();
    for (name, h) in v.images() {
        let d = v.asset("image", h, 2);
        let ld = v.load_def(h);
        let k = kind(&d, ld.as_ref());
        let id = match k {
            Kind::Streamed => part_key(&d).map(|k| format!("{k:016X}")).unwrap_or_default(),
            Kind::InZone => {
                let ld = ld.unwrap();
                match in_zone(&d, &ld) {
                    Ok(_) => format!("{:02X} {} {:08X}", ld.format, ld.resource_size, crate::crc32(&ld.data)),
                    Err(e) => format!("error: {e}"),
                }
            }
            _ => String::new(),
        };
        out.push((name, k, id));
    }
    out
}
