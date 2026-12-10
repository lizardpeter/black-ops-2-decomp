//! Sound: the zones' alias banks (SndBank) and the sound asset bank files (.sabl, .sabs): a port of
//! tools/assets/sound.py, value for value (tests/assets/test_sound.py compares them). docs/assets/sound.md has every
//! rule and the code it comes from.

use crate::view::{Value, View, struct_id, struct_type};

/// '2UX#': SND_AssetBankValidateHeader (server 008B3CF0)
pub const BANK_MAGIC: u32 = 0x23585532;
pub const BANK_VERSION: u32 = 0xE;
/// SND_AssetBankGetFrameRate (008B4100)
pub const FRAME_RATES: [u32; 9] = [8000, 12000, 16000, 24000, 32000, 44100, 48000, 96000, 192000];
/// SndAssetFormat
pub const FORMATS: [&str; 11] =
    ["pcms16", "pcms24", "pcms32", "ieee", "xma4", "mp3", "msadpcm", "wma", "flac", "wiiuadpcm", "mpc"];
/// The alias columns (tools/assets/snd_fields.py, from the server's SND_ALIAS_FIELDS)
pub const FIELDS_TSV: &str = include_str!("../../../../../analysis/CoDMPServer_PC/sound/alias_fields.tsv");

fn map(pairs: Vec<(&str, Value)>) -> Value {
    Value::Map(pairs.into_iter().map(|(k, v)| (k.to_string(), v)).collect())
}

fn int(v: impl Into<i128>) -> Value {
    Value::Int(v.into())
}

/// SND_HashName (008C5E00): h = 5381, h = h * 65599 + tolower(c); 0 becomes 1; an empty name is 0.
pub fn hash_name(s: &[u8]) -> u32 {
    if s.is_empty() {
        return 0;
    }
    let h = s.iter().fold(5381u32, |h, &c| h.wrapping_mul(65599).wrapping_add(c.to_ascii_lowercase() as u32));
    if h == 0 { 1 } else { h }
}

/// A RIFF WAVE file around little-endian 16-bit PCM.
pub fn wav(pcm: &[u8], rate: u32, channels: u16) -> Vec<u8> {
    let block = channels as u32 * 2;
    let mut fmt = Vec::new();
    for v in [1u16, channels] {
        fmt.extend_from_slice(&v.to_le_bytes());
    }
    fmt.extend_from_slice(&rate.to_le_bytes());
    fmt.extend_from_slice(&(rate * block).to_le_bytes());
    fmt.extend_from_slice(&(block as u16).to_le_bytes());
    fmt.extend_from_slice(&16u16.to_le_bytes());
    let mut out = b"RIFF".to_vec();
    out.extend_from_slice(&((4 + 8 + fmt.len() + 8 + pcm.len()) as u32).to_le_bytes());
    out.extend_from_slice(b"WAVEfmt ");
    out.extend_from_slice(&(fmt.len() as u32).to_le_bytes());
    out.extend_from_slice(&fmt);
    out.extend_from_slice(b"data");
    out.extend_from_slice(&(pcm.len() as u32).to_le_bytes());
    out.extend_from_slice(pcm);
    out
}

/// A FLAC stream's STREAMINFO: (sample rate, channels, bits per sample, total samples).
pub fn flac_info(d: &[u8]) -> Option<(u32, u32, u32, u64)> {
    if d.len() < 26 || &d[..4] != b"fLaC" || d[4] & 0x7F != 0 {
        return None;
    }
    let x = u64::from_be_bytes(d[18..26].try_into().unwrap());
    Some(((x >> 44) as u32, ((x >> 41) & 7) as u32 + 1, ((x >> 36) & 31) as u32 + 1, x & ((1 << 36) - 1)))
}

#[derive(Clone, Debug)]
pub struct Entry {
    pub id: u32,
    pub size: u32,
    pub offset: u32,
    pub frames: u32,
    pub rate_index: u8,
    pub channels: u8,
    pub looping: bool,
    pub format: u8,
    pub md5: [u8; 16],
}

impl Entry {
    pub fn rate(&self) -> Option<u32> {
        FRAME_RATES.get(self.rate_index as usize).copied()
    }
    pub fn format_name(&self) -> Value {
        match FORMATS.get(self.format as usize) {
            Some(n) => Value::Str((*n).into()),
            None => int(self.format),
        }
    }
}

/// A .sabl / .sabs file: SndAssetBankHeader, its entries (SndAssetBankEntry) and dependencies.
pub struct AssetBank {
    pub file_size: i64,
    pub entry_offset: i64,
    pub checksum: [u8; 16],
    pub dependencies: Vec<String>,
    pub entries: Vec<Entry>,
}

fn u32le(b: &[u8], o: usize) -> u32 {
    u32::from_le_bytes(b[o..o + 4].try_into().unwrap())
}
fn i64le(b: &[u8], o: usize) -> i64 {
    i64::from_le_bytes(b[o..o + 8].try_into().unwrap())
}

impl AssetBank {
    /// `read(offset, size)` reads bytes of the file.
    pub fn parse(read: &mut dyn FnMut(u64, usize) -> Vec<u8>) -> Result<AssetBank, String> {
        let h = read(0, 0x800);
        if h.len() < 0x800 {
            return Err("short header".into());
        }
        let (magic, version, entry_size, checksum_size, dep_size, count, dep_count) =
            (u32le(&h, 0), u32le(&h, 4), u32le(&h, 8), u32le(&h, 12), u32le(&h, 16), u32le(&h, 20), u32le(&h, 24));
        if magic != BANK_MAGIC || version != BANK_VERSION || entry_size != 20 {
            return Err(format!("magic {magic:#x}, version {version}, entry size {entry_size}"));
        }
        let (file_size, entry_offset, checksum_offset) = (i64le(&h, 0x20), i64le(&h, 0x28), i64le(&h, 0x30));
        let checksum: [u8; 16] = h[0x38..0x48].try_into().unwrap();
        let mut dependencies = vec![];
        for i in 0..dep_count as usize {
            let s = &h[0x48 + i * dep_size as usize..0x48 + (i + 1) * dep_size as usize];
            let s = &s[..s.iter().position(|&c| c == 0).unwrap_or(s.len())];
            if !s.is_empty() {
                dependencies.push(s.iter().map(|&c| c as char).collect());
            }
        }
        let n = count as usize;
        let (raw, sums) = if n > 0 {
            (read(entry_offset as u64, 20 * n), read(checksum_offset as u64, checksum_size as usize * n))
        } else {
            (vec![], vec![])
        };
        let cs = checksum_size as usize;
        let entries = (0..n)
            .map(|i| {
                let e = &raw[20 * i..20 * i + 20];
                Entry {
                    id: u32le(e, 0), size: u32le(e, 4), offset: u32le(e, 8), frames: u32le(e, 12),
                    rate_index: e[16], channels: e[17], looping: e[18] != 0, format: e[19],
                    md5: sums[cs * i..cs * i + 16].try_into().unwrap(),
                }
            })
            .collect();
        Ok(AssetBank { file_size, entry_offset, checksum, dependencies, entries })
    }

    /// The file's summary, as sound.py's AssetBank.summary().
    pub fn summary(&self) -> Value {
        let hex = |b: &[u8]| Value::Str(b.iter().map(|x| format!("{x:02x}")).collect());
        let entries = self
            .entries
            .iter()
            .map(|e| {
                map(vec![
                    ("id", int(e.id)), ("size", int(e.size)), ("offset", int(e.offset)), ("frames", int(e.frames)),
                    ("rate", e.rate().map(int).unwrap_or(Value::Null)), ("channels", int(e.channels)),
                    ("looping", Value::Bool(e.looping)), ("format", e.format_name()), ("md5", hex(&e.md5)),
                ])
            })
            .collect();
        map(vec![
            ("file_size", int(self.file_size)), ("checksum", hex(&self.checksum)),
            ("dependencies", Value::List(self.dependencies.iter().map(|d| Value::Str(d.clone())).collect())),
            ("entries", Value::List(entries)),
        ])
    }

    /// An entry's audio as a file: (extension, bytes): 16-bit PCM as WAV, FLAC as stored, anything else raw.
    pub fn audio(e: &Entry, data: Vec<u8>) -> (&'static str, Vec<u8>) {
        match FORMATS.get(e.format as usize) {
            Some(&"pcms16") => ("wav", wav(&data, e.rate().unwrap_or(0), e.channels as u16)),
            Some(&"flac") => ("flac", data),
            _ => ("bin", data),
        }
    }
}

/// One alias column (alias_fields.tsv).
pub struct Field {
    pub column: String,
    pub field: String,
    pub kind: String,
    pub bits: u32,
    pub shift: u32,
    pub values: Option<Vec<String>>,
}

pub fn fields() -> Vec<Field> {
    FIELDS_TSV
        .lines()
        .skip(2)
        .map(|l| {
            let c: Vec<&str> = l.split('\t').collect();
            Field {
                column: c[0].into(),
                field: c[1].into(),
                kind: c[2].into(),
                bits: c[3].parse().unwrap_or(0),
                shift: c[4].parse().unwrap_or(0),
                values: if !c[7].is_empty() && !c[7].starts_with('(') {
                    Some(c[7].split(',').map(String::from).collect())
                } else {
                    None
                },
            }
        })
        .collect()
}

/// The names the alias table fills at run time, from the SndDriverGlobals asset (sound.py Names).
#[derive(Default)]
pub struct Names {
    pub curves: Vec<Value>,
    pub pans: Vec<Value>,
    pub groups: Vec<Value>,
    pub duck_groups: Vec<Value>,
    pub futz: Vec<(i128, Value)>,
}

fn list(v: Option<&Value>) -> Vec<Value> {
    match v {
        Some(Value::List(l)) => l.clone(),
        Some(Value::Null) | None => vec![],
        Some(x) => vec![x.clone()],
    }
}

fn names_of(v: Option<&Value>) -> Vec<Value> {
    list(v).iter().map(|x| x.get("name").cloned().unwrap_or(Value::Null)).collect()
}

impl Names {
    pub fn new(v: &mut View) -> Names {
        let mut n = Names::default();
        for (_, _, h, _) in v.assets(Some("snddriverglobals"), None) {
            let g = v.asset("snddriverglobals", h, 64);
            n.curves = names_of(g.get("curves"));
            n.pans = names_of(g.get("pans"));
            n.groups = names_of(g.get("groups"));
            n.duck_groups = names_of(g.get("duckGroups"));
            n.futz = list(g.get("futzes"))
                .iter()
                .map(|x| (x.get("id").and_then(Value::as_int).unwrap_or(0), x.get("name").cloned().unwrap_or(Value::Null)))
                .collect();
        }
        n
    }

    fn runtime(&self, column: &str) -> &[Value] {
        if column == "VolumeGroup" {
            &self.groups
        } else if column.ends_with("Curve") {
            &self.curves
        } else if column == "Pan" {
            &self.pans
        } else if column == "SnapshotGroup" {
            &self.duck_groups
        } else {
            &[]
        }
    }
}

fn f32v(x: f32) -> Value {
    Value::Float(x as f64)
}

fn lookup(pairs: &[(i128, Value)], id: i128) -> Value {
    pairs.iter().find(|(k, _)| *k == id).map(|(_, v)| v.clone()).unwrap_or(Value::Int(id))
}

/// A SndBank (the `sound` asset) read from a zone's view, as sound.py's Bank.read().
pub fn read_bank(v: &mut View, h: u64, names: &Names) -> Value {
    let d = v.asset("sound", h, 4);
    let n = d.get("aliasCount").and_then(Value::as_int).unwrap_or(0) as u64;
    let lists: Vec<Value> = match d.get("alias") {
        _ if n == 0 => vec![],
        Some(a @ Value::Map(_)) if a.get("at").is_some() => {
            let at = match a.get("at") {
                Some(Value::Str(s)) => u64::from_str_radix(s, 16).unwrap(),
                _ => 0,
            };
            let t = struct_type(struct_id("SndAliasList").unwrap());
            v.elements(t, at, n, 3)
        }
        other => list(other),
    };
    let ducks: Vec<(i128, Value)> = list(d.get("ducks"))
        .iter()
        .map(|x| (x.get("id").and_then(Value::as_int).unwrap_or(0), x.get("name").cloned().unwrap_or(Value::Null)))
        .collect();
    let alias_names: Vec<(i128, Value)> = lists
        .iter()
        .map(|l| (l.get("id").and_then(Value::as_int).unwrap_or(0), l.get("name").cloned().unwrap_or(Value::Null)))
        .collect();
    let fields = fields();
    let mut aliases = vec![];
    for l in &lists {
        let heads = match l.get("head") {
            Some(Value::List(x)) => x.clone(),
            Some(x) => vec![x.clone()],
            None => vec![],
        };
        let variants = heads.iter().map(|a| decode(a, &fields, names, &ducks, &alias_names)).collect();
        aliases.push(map(vec![
            ("name", l.get("name").cloned().unwrap_or(Value::Null)),
            ("id", l.get("id").cloned().unwrap_or(Value::Null)),
            ("sequence", l.get("sequence").cloned().unwrap_or(Value::Null)),
            ("variants", Value::List(variants)),
        ]));
    }
    let mut files = vec![];
    for (k, ext) in [("streamAssetBank", "sabs"), ("loadAssetBank", "sabl")] {
        let b = d.get(k).cloned().unwrap_or(Value::Null);
        let s = |key: &str| match b.get(key) {
            Some(Value::Str(s)) => s.clone(),
            _ => "None".into(),
        };
        let sum: String = list(b.get("linkTimeChecksum"))
            .iter()
            .map(|x| format!("{:02x}", x.as_int().unwrap_or(0)))
            .collect();
        files.push((ext, map(vec![
            ("file", Value::Str(format!("{}.{}.{}", s("zone"), s("language"), ext))),
            ("checksum", Value::Str(sum)),
        ])));
    }
    map(vec![
        ("name", d.get("name").cloned().unwrap_or(Value::Null)),
        ("files", map(files)),
        ("aliases", Value::List(aliases)),
    ])
}

fn decode(a: &Value, fields: &[Field], names: &Names, ducks: &[(i128, Value)], alias_names: &[(i128, Value)]) -> Value {
    let g = |k: &str| a.get(k).cloned().unwrap_or(Value::Null);
    let gi = |k: &str| a.get(k).and_then(Value::as_int).unwrap_or(0);
    let asset = gi("assetId");
    let mut out: Vec<(String, Value)> = vec![
        ("name".into(), g("name")), ("id".into(), g("id")), ("secondary".into(), g("secondaryname")),
        ("subtitle".into(), g("subtitle")),
        ("asset_id".into(), if asset != 0 { Value::Int(asset) } else { Value::Null }),
        ("file".into(), g("assetFileName")),
    ];
    let (mut used0, mut used1) = (0u64, 0u64);
    for f in fields {
        let raw = gi(&f.field);
        let rt = names.runtime(&f.column);
        let pick = |x: i128| -> Value {
            if let Some(vals) = &f.values {
                return vals.get(x as usize).map(|s| Value::Str(s.clone())).unwrap_or(Value::Int(x));
            }
            rt.get(x as usize).cloned().unwrap_or(Value::Int(x))
        };
        let val = match f.kind.as_str() {
            "enum_bits" | "flag_bits" => {
                let mask = (1u64 << f.bits) - 1;
                if f.field == "flags0" { used0 |= mask << f.shift } else { used1 |= mask << f.shift }
                let x = ((raw as u64) >> f.shift) & mask;
                if f.kind == "flag_bits" {
                    let vals = f.values.clone().unwrap_or_default();
                    Value::List((0..f.bits).filter(|i| x >> i & 1 != 0).map(|i| Value::Str(vals[i as usize].clone())).collect())
                } else if f.values.as_ref().is_some_and(|v| v.len() >= 2 && v[0] == "False" && v[1] == "True") {
                    Value::Bool(x != 0)
                } else {
                    pick(x as i128)
                }
            }
            "enum_byte" => pick(raw),
            "ushort_dbspl" => f32v(raw as f32 * 1.5259022e-05f32),
            "cents" => f32v(raw as f32 * 3.051851e-05f32),
            "distance" => f32v(raw as f32 * 2.0f32),
            "norm_byte" => f32v(raw as f32 * 0.003921569f32),
            "hash" => {
                if raw == 0 {
                    Value::Null
                } else if f.field == "duck" {
                    lookup(ducks, raw)
                } else if f.field == "futzPatch" {
                    lookup(&names.futz, raw)
                } else if f.field == "stopOnPlay" {
                    lookup(alias_names, raw)
                } else {
                    Value::Int(raw)
                }
            }
            _ => Value::Int(raw),
        };
        out.push((f.column.clone(), val));
    }
    for (k, used) in [("flags0", used0), ("flags1", used1)] {
        let rest = (gi(k) as u64) & !used & 0xFFFF_FFFF;
        if rest != 0 {
            out.push((format!("{k}_other"), Value::Int(rest as i128)));
        }
    }
    Value::Map(out)
}
