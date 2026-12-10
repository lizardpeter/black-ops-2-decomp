//! Animations (XAnimParts) as key frames per bone: a port of tools/assets/xanim.py, value for value
//! (tests/assets/test_xanims.py compares them). docs/assets/animations.md has every rule and the code it comes from.

use crate::layouts_gen::Ty;
use crate::layouts_gen::STRUCTS;
use crate::view::{Value, View, field, struct_id, ty};

/// (float)short * 3.051851e-05 in XAnimCalcParts (server 007B3070)
pub const QUAT_SCALE: f32 = 3.051851e-05;
pub const PART_TYPES: [&str; 9] = [
    "no_quat", "half_quat", "full_quat", "half_quat_no_size", "full_quat_no_size",
    "small_trans", "trans", "trans_no_size", "no_trans",
];
/// numframes > 255: a part with this many keys or more keeps its frame numbers in `indices`
const BIG_TABLE: u32 = 0x40;

fn s(name: &str) -> u16 {
    struct_id(name).unwrap_or_else(|| panic!("{name} is not in layouts_gen.rs"))
}

fn map(pairs: Vec<(&str, Value)>) -> Value {
    Value::Map(pairs.into_iter().map(|(k, v)| (k.to_string(), v)).collect())
}

fn floats(v: &[f32]) -> Value {
    Value::List(v.iter().map(|&x| Value::Float(x as f64)).collect())
}

/// One of XAnimParts' data arrays, consumed from the front as the game's pointers move.
struct Stream {
    name: &'static str,
    values: Vec<i64>,
    pos: usize,
}

impl Stream {
    fn take(&mut self, n: usize) -> Result<&[i64], String> {
        if self.pos + n > self.values.len() {
            return Err(format!("{}: needs {} values, has {}", self.name, self.pos + n, self.values.len()));
        }
        self.pos += n;
        Ok(&self.values[self.pos - n..self.pos])
    }
    fn one(&mut self) -> Result<i64, String> {
        Ok(self.take(1)?[0])
    }
    fn left(&self) -> usize {
        self.values.len() - self.pos
    }
}

/// int16[2] (z, w; x and y are 0) or int16[4] (x, y, z, w) to the game's floats.
fn quat(raw: &[i64]) -> Vec<f32> {
    let q: Vec<f32> = raw.iter().map(|&r| r as f32 * QUAT_SCALE).collect();
    if q.len() == 2 { vec![0.0, 0.0, q[0], q[1]] } else { q }
}

/// mins + value * size (XAnimCalcParts, XAnimCalcNonLoopEnd, XAnim_CalcPosDeltaEntire).
fn dequant(raw: &[i64], mins: &[f32], size: &[f32]) -> Vec<f32> {
    (0..3).map(|i| raw[i] as f32 * size[i] + mins[i]).collect()
}

fn part(kind: &str, frames: Vec<i64>, keys: Vec<Vec<f32>>) -> Value {
    let mut p = vec![];
    if !kind.is_empty() {
        p.push(("type", Value::Str(kind.into())));
    }
    p.push(("frames", Value::List(frames.into_iter().map(|f| Value::Int(f as i128)).collect())));
    p.push(("keys", Value::List(keys.iter().map(|k| floats(k)).collect())));
    map(p)
}

fn fl(v: &Value) -> f32 {
    match v {
        Value::Float(x) => *x as f32,
        v => v.as_int().unwrap_or(0) as f32,
    }
}

fn list(v: Option<&Value>) -> Vec<Value> {
    match v {
        Some(Value::List(l)) => l.clone(),
        _ => vec![],
    }
}

pub struct Anim<'v, 'z> {
    pub v: &'v mut View<'z>,
    pub h: u64,
}

impl<'v, 'z> Anim<'v, 'z> {
    pub fn new(v: &'v mut View<'z>, h: u64) -> Self {
        Anim { v, h }
    }

    /// A field by name: pointers (and the `indices` union of pointers) as the address they hold.
    fn u(&mut self, st: &str, name: &str, a: u64) -> i128 {
        let f = field(s(st), name);
        let at = a + f.offset as u64;
        match ty(f.ty) {
            Ty::Ptr(_) => self.v.mem.q(at) as i128,
            _ if st == "XAnimParts" && name == "indices" => self.v.mem.q(at) as i128,
            _ => self.v.value(f.ty, at, 0, None).as_int().unwrap_or(0),
        }
    }

    fn val(&mut self, st: &str, name: &str, a: u64) -> Value {
        let f = field(s(st), name);
        self.v.value(f.ty, a + f.offset as u64, 0, None)
    }

    /// An XAnimParts array by its pointer and count fields, elements `size` bytes, signed or not.
    fn array(&mut self, name: &str, count: &str, size: usize, signed: bool) -> Result<Vec<i64>, String> {
        let h = self.h;
        let n = self.u("XAnimParts", count, h) as usize;
        if n == 0 {
            return Ok(vec![]);
        }
        let p = self.u("XAnimParts", name, h) as u64;
        if p == 0 {
            return Err(format!("{name}: {n} values and no pointer"));
        }
        let b = self.v.mem.read(p, n * size);
        Ok(b.chunks(size)
            .map(|c| match (size, signed) {
                (1, _) => c[0] as i64,
                (2, true) => i16::from_le_bytes([c[0], c[1]]) as i64,
                (2, false) => u16::from_le_bytes([c[0], c[1]]) as i64,
                _ => i32::from_le_bytes([c[0], c[1], c[2], c[3]]) as i64,
            })
            .collect())
    }

    fn sstr(&self, sid: i128) -> Value {
        match usize::try_from(sid).ok().and_then(|i| self.v.z.script_strings.get(i)) {
            Some(Some(b)) => Value::Str(b.iter().map(|&c| c as char).collect()),
            _ => Value::Null,
        }
    }

    pub fn read(&mut self) -> Result<Value, String> {
        let h = self.h;
        let d = self.v.asset("xanim", h, 64);
        let n = d.get("numframes").and_then(Value::as_int).unwrap_or(0) as i64;
        let big = n > 255;
        let mut byte = Stream { name: "dataByte", values: self.array("dataByte", "dataByteCount", 1, false)?, pos: 0 };
        let mut short = Stream { name: "dataShort", values: self.array("dataShort", "dataShortCount", 2, true)?, pos: 0 };
        let mut int = Stream { name: "dataInt", values: self.array("dataInt", "dataIntCount", 4, true)?, pos: 0 };
        let mut rbyte = Stream {
            name: "randomDataByte", values: self.array("randomDataByte", "randomDataByteCount", 1, false)?, pos: 0,
        };
        let mut rshort = Stream {
            name: "randomDataShort", values: self.array("randomDataShort", "randomDataShortCount", 2, true)?, pos: 0,
        };
        let rint = Stream {
            name: "randomDataInt", values: self.array("randomDataInt", "randomDataIntCount", 4, true)?, pos: 0,
        };
        let mut indices = Stream { name: "indices", values: self.array("indices", "indexCount", 2, false)?, pos: 0 };
        let counts: Vec<usize> = list(d.get("boneCount")).iter().map(|c| c.as_int().unwrap_or(0) as usize).collect();
        let nb = counts[9];
        let pn = self.u("XAnimParts", "names", h) as u64;
        let names: Vec<i128> = if nb > 0 {
            self.v.mem.read(pn, 2 * nb).chunks(2).map(|c| u16::from_le_bytes([c[0], c[1]]) as i128).collect()
        } else {
            vec![]
        };
        if counts[..5].iter().sum::<usize>() != nb || counts[5..9].iter().sum::<usize>() != nb {
            return Err(format!("boneCount {counts:?} does not cover the {nb} bones"));
        }
        let mut coarse_bad = 0;
        let mut frames = |ts: i64, byte: &mut Stream, short: &mut Stream| -> Result<Vec<i64>, String> {
            let keys = ts as usize + 1;
            if !big {
                return Ok(byte.take(keys)?.to_vec());
            }
            if (ts as u32) < BIG_TABLE {
                return Ok(short.take(keys)?.iter().map(|x| x & 0xFFFF).collect());
            }
            let coarse: Vec<i64> =
                short.take((((ts - 1) >> 8) + 2) as usize)?.iter().map(|x| x & 0xFFFF).collect();
            let fine = indices.take(keys)?.to_vec();
            if coarse.iter().enumerate().any(|(i, &c)| c != fine[(256 * i).min(ts as usize)]) {
                coarse_bad += 1;
            }
            Ok(fine)
        };
        let mut rot: Vec<Option<Value>> = vec![None; nb];
        let mut trans: Vec<Option<Value>> = vec![None; nb];
        let mut i = 0;
        for t in 0..5 {
            for _ in 0..counts[t] {
                let p = match t {
                    0 => part(PART_TYPES[t], vec![0], vec![vec![0.0, 0.0, 0.0, 1.0]]),
                    1 | 2 => {
                        let ts = short.one()? & 0xFFFF;
                        let fr = frames(ts, &mut byte, &mut short)?;
                        let w = if t == 1 { 2 } else { 4 };
                        let raw = rshort.take((ts as usize + 1) * w)?;
                        part(PART_TYPES[t], fr, raw.chunks(w).map(quat).collect())
                    }
                    _ => part(PART_TYPES[t], vec![0], vec![quat(short.take(if t == 3 { 2 } else { 4 })?)]),
                };
                rot[i] = Some(p);
                i += 1;
            }
        }
        for t in 5..9 {
            for _ in 0..counts[t] {
                let b = byte.one()? as usize;
                if b >= nb || trans[b].is_some() {
                    return Err(format!("{} part names bone {b} of {nb}, or it has two", PART_TYPES[t]));
                }
                let p = match t {
                    5 | 6 => {
                        let ts = short.one()? & 0xFFFF;
                        let fr = frames(ts, &mut byte, &mut short)?;
                        let ints: Vec<f32> = int.take(6)?.iter().map(|&x| f32::from_bits(x as i32 as u32)).collect();
                        let src = if t == 5 { &mut rbyte } else { &mut rshort };
                        let mut raw = src.take((ts as usize + 1) * 3)?.to_vec();
                        if t == 6 {
                            raw.iter_mut().for_each(|r| *r &= 0xFFFF);
                        }
                        part(PART_TYPES[t], fr, raw.chunks(3).map(|k| dequant(k, &ints[..3], &ints[3..])).collect())
                    }
                    7 => {
                        let k: Vec<f32> = int.take(3)?.iter().map(|&x| f32::from_bits(x as i32 as u32)).collect();
                        part(PART_TYPES[t], vec![0], vec![k])
                    }
                    _ => part(PART_TYPES[t], vec![0], vec![vec![0.0, 0.0, 0.0]]),
                };
                trans[b] = Some(p);
            }
        }
        let left: Vec<String> = [&byte, &short, &int, &rbyte, &rshort, &rint, &indices]
            .iter()
            .filter(|s| s.left() > 0)
            .map(|s| format!("{}: {}", s.name, s.left()))
            .collect();
        if !left.is_empty() {
            return Err(format!("data left over: {}", left.join(", ")));
        }
        let mut bones = vec![];
        for (k, &sid) in names.iter().enumerate() {
            let mut b = vec![("name", self.sstr(sid))];
            if let Some(r) = rot[k].take() {
                b.push(("rot", r));
            }
            if let Some(t) = trans[k].take() {
                b.push(("trans", t));
            }
            bones.push(map(b));
        }
        let mut notes = vec![];
        let (pnote, es) = (self.u("XAnimParts", "notify", h) as u64, STRUCTS[s("XAnimNotifyInfo") as usize].size as u64);
        for k in 0..self.u("XAnimParts", "notifyCount", h) as u64 {
            let a = pnote + k * es;
            let nm = self.val("XAnimNotifyInfo", "name", a).as_int().unwrap_or(-1);
            let time = self.val("XAnimNotifyInfo", "time", a);
            notes.push(map(vec![("name", self.sstr(nm)), ("time", time)]));
        }
        let g = |k: &str| d.get(k).cloned().unwrap_or(Value::Null);
        let mut out = vec![
            ("name", g("name")), ("numframes", g("numframes")), ("framerate", g("framerate")),
            ("frequency", g("frequency")), ("loop", g("bLoop")), ("delta", g("bDelta")), ("delta3d", g("bDelta3D")),
            ("left_hand_grip_ik", g("bLeftHandGripIK")), ("notetracks", Value::List(notes)),
            ("bones", Value::List(bones)), ("root_motion", delta(d.get("deltaPart"))),
        ];
        if coarse_bad > 0 {
            out.push(("_coarse_bad", Value::Int(coarse_bad)));
        }
        Ok(map(out))
    }
}

/// The root motion (XAnimParts.deltaPart): {trans, quat2, quat} as the bone parts (xanim.py delta).
fn delta(dp: Option<&Value>) -> Value {
    let Some(dp @ Value::Map(_)) = dp else { return Value::Null };
    let mut out = vec![];
    if let Some(tr @ Value::Map(_)) = dp.get("trans") {
        let u = tr.get("u").unwrap();
        if tr.get("size").and_then(Value::as_int) == Some(0) {
            let k: Vec<f32> = list(u.get("frame0")).iter().map(fl).collect();
            out.push(("trans", part("", vec![0], vec![k])));
        } else {
            let fr = u.get("frames").unwrap();
            let mins: Vec<f32> = list(fr.get("mins")).iter().map(fl).collect();
            let size: Vec<f32> = list(fr.get("size")).iter().map(fl).collect();
            let idx = list(fr.get("indices")).iter().map(|x| x.as_int().unwrap() as i64).collect();
            let keys = list(fr.get("frames"))
                .iter()
                .map(|k| dequant(&list(Some(k)).iter().map(|x| x.as_int().unwrap() as i64).collect::<Vec<_>>(), &mins, &size))
                .collect();
            out.push(("trans", part("", idx, keys)));
        }
    }
    for k in ["quat2", "quat"] {
        if let Some(q @ Value::Map(_)) = dp.get(k) {
            let u = q.get("u").unwrap();
            let ints = |v: &Value| list(Some(v)).iter().map(|x| x.as_int().unwrap() as i64).collect::<Vec<_>>();
            if q.get("size").and_then(Value::as_int) == Some(0) {
                out.push((k, part("", vec![0], vec![quat(&ints(u.get("frame0").unwrap()))])));
            } else {
                let fr = u.get("frames").unwrap();
                let idx = ints(fr.get("indices").unwrap());
                let keys = list(fr.get("frames")).iter().map(|f| quat(&ints(f))).collect();
                out.push((k, part("", idx, keys)));
            }
        }
    }
    if out.is_empty() { Value::Null } else { map(out) }
}
