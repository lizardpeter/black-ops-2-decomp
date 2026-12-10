//! Images (GfxImage) to pixels: a port of tools/assets/image.py's source rules (docs/assets/images.md). An image
//! is a stub (`,name`: the asset of that name from another zone), streamed (an IWI in an image pack, by key), in-zone
//! pixels (not read yet: no Store zone measured has any), built in (`$`) or map data (`*`).

use crate::ipak::IPak;
use crate::iwi::{self, Iwi};
use crate::view::{Value, View};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    Stub,
    Streamed,
    InZone,
    BuiltIn,
    MapData,
    None,
}

impl Kind {
    pub fn name(self) -> &'static str {
        match self {
            Kind::Stub => "stub",
            Kind::Streamed => "streamed",
            Kind::InZone => "in-zone",
            Kind::BuiltIn => "built in",
            Kind::MapData => "map data",
            Kind::None => "none",
        }
    }
}

fn int(v: &Value, k: &str) -> i128 {
    v.get(k).and_then(Value::as_int).unwrap_or(0)
}

/// The source of an image, from its view (View::asset("image", ...)).
pub fn kind(d: &Value) -> Kind {
    let name = match d.get("name") {
        Some(Value::Str(s)) => s.as_str(),
        _ => "",
    };
    if name.starts_with(',') {
        Kind::Stub
    } else if int(d, "streamedPartCount") != 0 {
        Kind::Streamed
    } else if d.get("texture").map(|t| int(t, "resourceSize") != 0).unwrap_or(false) {
        Kind::InZone
    } else if name.starts_with('$') {
        Kind::BuiltIn
    } else if name.starts_with('*') {
        Kind::MapData
    } else {
        Kind::None
    }
}

/// A streamed image's pack key: `(hash << 32) | streamedParts[0].hash`.
pub fn part_key(d: &Value) -> Option<u64> {
    if kind(d) != Kind::Streamed {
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

/// (name, kind, key) of every image the zone linked, the inline ones materials load included.
pub fn list(v: &mut View) -> Vec<(String, Kind, Option<u64>)> {
    let mut out = Vec::new();
    for (name, h) in v.images() {
        let d = v.asset("image", h, 2);
        let k = kind(&d);
        out.push((name, k, part_key(&d)));
    }
    out
}
