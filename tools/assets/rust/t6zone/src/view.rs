//! Named views of loaded assets: a port of tools/assets/view.py. The memory the loaders filled, read through the
//! server PDB's types at the Store's x64 offsets (layouts_gen.rs, generated from layout.py), pointers followed as the
//! loaders laid the data out:
//!
//! - how many elements a pointer points at comes from what the loaders loaded for that field (State::field_sizes),
//!   over the element size; for a pointer the loaders did not load (an alias), from the allocation holding it. A
//!   size that is not a whole number of elements is a layout mismatch (View::mismatches).
//! - a pointer to another asset's header becomes {"asset", "name"} ("missing": true for one the zone only names).
//! - data reached a second time becomes {"ref": address}; `void *` data {"blob": address, "size": n}; arrays over
//!   64 KiB are described ({"at", "count", "type"}) and read with View::elements.
//! - unions another field chooses, and the variable-length animation parts, are read the way the Store loaders
//!   read them (fx_elem_def, pathnode_tree, the anim_* readers; their docs cite the loaders).
//!
//! Value for value the same as view.py: tests/assets/views_check.py compares every asset's JSON.

use std::collections::{BTreeMap, HashMap, HashSet};
use std::fmt::Write as _;

use crate::layouts_gen::*;
use crate::loaders_gen::stand_ins::ASSET_TYPES;
use crate::rt::Mem;
use crate::zone::{State, cstr};

/// A JSON value. Objects keep their keys in insertion order (view.py's dicts).
#[derive(Clone, Debug, PartialEq)]
pub enum Value {
    Null,
    Bool(bool),
    Int(i128),
    Float(f64),
    Str(String),
    List(Vec<Value>),
    Map(Vec<(String, Value)>),
}

impl Value {
    fn map(pairs: Vec<(&str, Value)>) -> Value {
        Value::Map(pairs.into_iter().map(|(k, v)| (k.to_string(), v)).collect())
    }

    pub fn get(&self, key: &str) -> Option<&Value> {
        match self {
            Value::Map(m) => m.iter().find(|(k, _)| k == key).map(|(_, v)| v),
            _ => None,
        }
    }

    pub fn as_int(&self) -> Option<i128> {
        match self {
            Value::Int(v) => Some(*v),
            Value::Bool(b) => Some(*b as i128),
            _ => None,
        }
    }

    /// JSON text, as Python's json module would parse it (NaN and infinities as Python writes them).
    pub fn to_json(&self, out: &mut String) {
        match self {
            Value::Null => out.push_str("null"),
            Value::Bool(b) => out.push_str(if *b { "true" } else { "false" }),
            Value::Int(v) => {
                let _ = write!(out, "{v}");
            }
            Value::Float(f) => {
                if f.is_nan() {
                    out.push_str("NaN")
                } else if f.is_infinite() {
                    out.push_str(if *f > 0.0 { "Infinity" } else { "-Infinity" })
                } else {
                    let _ = write!(out, "{f:?}");
                }
            }
            Value::Str(s) => json_str(s, out),
            Value::List(l) => {
                out.push('[');
                for (i, v) in l.iter().enumerate() {
                    if i > 0 {
                        out.push_str(", ");
                    }
                    v.to_json(out);
                }
                out.push(']');
            }
            Value::Map(m) => {
                out.push('{');
                for (i, (k, v)) in m.iter().enumerate() {
                    if i > 0 {
                        out.push_str(", ");
                    }
                    json_str(k, out);
                    out.push_str(": ");
                    v.to_json(out);
                }
                out.push('}');
            }
        }
    }
}

fn json_str(s: &str, out: &mut String) {
    out.push('"');
    for c in s.chars() {
        match c {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\n' => out.push_str("\\n"),
            '\r' => out.push_str("\\r"),
            '\t' => out.push_str("\\t"),
            c if (c as u32) < 0x20 || (0x7F..0xA0).contains(&(c as u32)) => {
                let _ = write!(out, "\\u{:04x}", c as u32);
            }
            c => out.push(c),
        }
    }
    out.push('"');
}

/// Bytes as latin-1 text (view.py decodes every string so).
fn latin1(b: &[u8]) -> String {
    b.iter().map(|&c| c as char).collect()
}

fn hex(a: u64) -> Value {
    Value::Str(format!("{a:X}"))
}

pub fn ty(t: u16) -> Ty {
    TYPES[t as usize].0
}

pub fn sizeof(t: u16) -> u64 {
    TYPES[t as usize].1 as u64
}

pub fn struct_id(name: &str) -> Option<u16> {
    STRUCTS.iter().position(|s| s.name == name).map(|i| i as u16)
}

/// The field of a struct by name (the views read named fields, not offsets).
pub fn field(s: u16, name: &str) -> &'static Field {
    STRUCTS[s as usize].fields.iter().find(|f| f.name == name).unwrap_or_else(|| {
        panic!("{} has no field {name} in layouts_gen.rs", STRUCTS[s as usize].name)
    })
}

const INLINE_LIMIT: u64 = 1 << 16;

pub struct View<'z> {
    pub z: &'z State,
    pub mem: &'z mut Mem,
    starts: Vec<u64>,
    headers: HashMap<u64, &'static str>,
    placeholders: HashMap<u64, (&'static str, String)>,
    /// (struct, field) -> (bytes the loaders loaded, element size): a size that is not a whole number of elements
    pub mismatches: BTreeMap<(&'static str, &'static str), (u64, u64)>,
    seen: HashSet<(u64, u16)>,
    numframes: i128,
}

type Owner = Option<(&'static str, &'static str)>;

impl<'z> View<'z> {
    pub fn new(z: &'z State, mem: &'z mut Mem) -> View<'z> {
        let mut starts: Vec<u64> = z.allocations.keys().copied().collect();
        starts.sort_unstable();
        let mut headers = HashMap::new();
        for &(t, h) in &z.linked {
            headers.entry(h).or_insert(ASSET_TYPES[t as usize]);
        }
        let placeholders = z
            .missing
            .iter()
            .zip(&z.missing_headers)
            .map(|((t, name), &h)| (h, (ASSET_TYPES[*t as usize], latin1(name))))
            .collect();
        View { z, mem, starts, headers, placeholders, mismatches: BTreeMap::new(), seen: HashSet::new(), numframes: 0 }
    }

    // --- memory ---
    fn rd(&mut self, a: u64, n: usize) -> Vec<u8> {
        self.mem.read(a, n)
    }

    pub fn u64(&mut self, a: u64) -> u64 {
        self.mem.q(a)
    }

    fn cstr(&mut self, a: u64) -> String {
        latin1(&cstr(self.mem, a))
    }

    fn allocation(&self, p: u64) -> Option<(u64, u64)> {
        let i = self.starts.partition_point(|&s| s <= p);
        if i == 0 {
            return None;
        }
        let s = self.starts[i - 1];
        let (size, _) = self.z.allocations[&s];
        (p < s + size).then_some((s, size))
    }

    // --- assets ---
    /// (type name, asset name, header, header struct) of each asset in the zone's list, filtered.
    pub fn assets(&mut self, kind: Option<&str>, name: Option<&str>) -> Vec<(&'static str, Option<String>, u64, Option<u16>)> {
        let mut out = Vec::new();
        for &(t, h) in &self.z.assets {
            let k = ASSET_TYPES[t as usize];
            if kind.is_some_and(|x| x != k) {
                continue;
            }
            let st = HEADER_STRUCTS.iter().find(|(n, _)| *n == k).map(|&(_, s)| s);
            let n = self.asset_name(k, h);
            if name.is_some() && n.as_deref() != name {
                continue;
            }
            out.push((k, n, h, st));
        }
        out
    }

    /// The first string of the header, looking into a leading struct (Material keeps it in info.name).
    pub fn asset_name(&mut self, kind: &str, h: u64) -> Option<String> {
        let mut s = HEADER_STRUCTS.iter().find(|(n, _)| *n == kind)?.1;
        if h == 0 {
            return None;
        }
        for _ in 0..4 {
            let st = &STRUCTS[s as usize];
            if st.mode != Mode::Fields || st.fields.is_empty() {
                return None;
            }
            if let Some(f) = st.fields.iter().find(|f| f.ty == T_CHAR_PTR()) {
                let p = self.u64(h + f.offset as u64);
                return if p != 0 { Some(self.cstr(p)) } else { None };
            }
            let first = &st.fields[0];
            match ty(first.ty) {
                Ty::Struct(inner) if first.offset == 0 => s = inner,
                _ => return None,
            }
        }
        None
    }

    pub fn asset(&mut self, kind: &str, h: u64, depth: i64) -> Value {
        let s = HEADER_STRUCTS.iter().find(|(n, _)| *n == kind).unwrap().1;
        let t = struct_type(s);
        self.seen = HashSet::from([(h, t)]);
        if kind == "xanim" {
            let f = field(s, "numframes");
            self.numframes = self.value(f.ty, h + f.offset as u64, 0, None).as_int().unwrap_or(0);
        }
        self.value(t, h, depth, None)
    }

    /// (name, header) of every image the load linked, first header per name, sorted by name (view.py
    /// images_by_name: the inline ones materials load included).
    pub fn images(&mut self) -> Vec<(String, u64)> {
        let mut seen = std::collections::BTreeMap::new();
        let linked: Vec<(u32, u64)> = self.z.linked.clone();
        for (t, h) in linked {
            if ASSET_TYPES[t as usize] == "image" && h != 0 {
                if let Some(n) = self.asset_name("image", h) {
                    seen.entry(n).or_insert(h);
                }
            }
        }
        seen.into_iter().collect()
    }

    /// The GfxImageLoadDef the image at `image` was loaded with (view.py load_def; GfxImage.texture is at +0).
    pub fn load_def(&self, image: u64) -> Option<crate::image::LoadDef> {
        self.z.load_defs.get(&image).map(|b| crate::image::LoadDef::parse(b))
    }

    /// Whether the load linked a header at p (view.py `p in headers`).
    pub fn is_header(&self, p: u64) -> bool {
        self.headers.contains_key(&p)
    }

    /// Every header of this kind the load linked, nested ones included, first link first (view.py's headers dict
    /// in insertion order).
    pub fn linked_headers(&self, kind: &str) -> Vec<u64> {
        let mut seen = HashSet::new();
        self.z
            .linked
            .iter()
            .filter(|&&(_, h)| seen.insert(h))
            .filter(|&&(t, _)| ASSET_TYPES[t as usize] == kind)
            .map(|&(_, h)| h)
            .collect()
    }

    /// The name of the asset whose header is at p: a header this load linked, or a name the zone only gives
    /// (DB_FindXAssetHeader's placeholder); None for anything else.
    pub fn asset_ref_name(&mut self, kind: &str, p: u64) -> Option<String> {
        if self.headers.contains_key(&p) {
            return self.asset_name(kind, p);
        }
        self.placeholders.get(&p).map(|(_, n)| n.clone())
    }

    // --- values ---
    /// The n elements of type t at p (for an array the views describe instead of reading).
    pub fn elements(&mut self, t: u16, p: u64, n: u64, depth: i64) -> Vec<Value> {
        let es = sizeof(t);
        (0..n).map(|i| self.value(t, p + i * es, depth, None)).collect()
    }

    /// n elements of type t at p, read, or described when large (as pointer() does).
    fn array(&mut self, t: u16, p: u64, n: u64, depth: i64) -> Value {
        if depth <= 0 || n * sizeof(t) > INLINE_LIMIT {
            return Value::map(vec![("at", hex(p)), ("count", Value::Int(n as i128)), ("type", type_name(t))]);
        }
        let es = sizeof(t);
        Value::List((0..n).map(|i| self.value(t, p + i * es, depth - 1, None)).collect())
    }

    pub fn value(&mut self, t: u16, a: u64, depth: i64, owner: Owner) -> Value {
        match ty(t) {
            Ty::Int { size, signed } => Value::Int(int(&self.rd(a, size as usize), signed)),
            Ty::Enum(size) => Value::Int(int(&self.rd(a, size as usize), true)),
            Ty::Bool => Value::Bool(self.rd(a, 1)[0] != 0),
            Ty::Float(4) => Value::Float(f32::from_le_bytes(self.rd(a, 4).try_into().unwrap()) as f64),
            Ty::Float(_) => Value::Float(f64::from_le_bytes(self.rd(a, 8).try_into().unwrap())),
            Ty::Array(e, n) => {
                if e == T_CHAR {
                    // char[n]: a string
                    let raw = self.rd(a, n as usize);
                    let end = raw.iter().position(|&c| c == 0).unwrap_or(raw.len());
                    return Value::Str(latin1(&raw[..end]));
                }
                let es = sizeof(e);
                Value::List((0..n as u64).map(|i| self.value(e, a + i * es, depth, owner)).collect())
            }
            Ty::Struct(s) => self.struct_(s, a, depth),
            Ty::Ptr(target) => {
                let p = self.u64(a);
                self.pointer(target, p, depth, owner, Some(a))
            }
            Ty::Void => Value::Null,
        }
    }

    fn struct_(&mut self, s: u16, a: u64, depth: i64) -> Value {
        if s == S_FXELEMDEF {
            return self.fx_elem_def(a, depth);
        }
        if s == S_PATHNODE_TREE_T {
            return self.pathnode_tree(a, depth);
        }
        let st = &STRUCTS[s as usize];
        match st.mode {
            Mode::Opaque => Value::map(vec![("bytes", Value::Str(hexbytes(&self.rd(a, st.size as usize))))]),
            Mode::Unknown => Value::map(vec![
                ("bytes", Value::Str(hexbytes(&self.rd(a, st.size as usize)))),
                ("layout", Value::Str("unknown".into())),
            ]),
            Mode::Fields => self.plain_struct(s, a, depth, &[]),
        }
    }

    fn plain_struct(&mut self, s: u16, a: u64, depth: i64, skip: &[&str]) -> Value {
        let st = &STRUCTS[s as usize];
        if st.union {
            let f = &st.fields[st.union_member as usize];
            return self.value(f.ty, a + f.offset as u64, depth, Some((st.name, f.name)));
        }
        let mut out = Vec::new();
        let mut done = HashSet::new();
        for f in st.fields {
            if skip.contains(&f.name) {
                continue;
            }
            if let Some((pos, width)) = f.bits {
                let word = u32::from_le_bytes(self.rd(a + f.offset as u64, 4).try_into().unwrap()) as u64;
                out.push((f.name.to_string(), Value::Int(((word >> pos) & ((1u64 << width) - 1)) as i128)));
                continue;
            }
            if done.contains(&f.offset) && matches!(ty(f.ty), Ty::Ptr(_)) {
                continue; // an anonymous union's other name for the same pointer
            }
            done.insert(f.offset);
            let v = self.value(f.ty, a + f.offset as u64, depth, Some((st.name, f.name)));
            out.push((f.name.to_string(), v));
        }
        Value::Map(out)
    }

    fn pointer(&mut self, t: u16, p: u64, depth: i64, owner: Owner, at: Option<u64>) -> Value {
        if p == 0 {
            return Value::Null;
        }
        if t == T_CHAR {
            return Value::Str(self.cstr(p));
        }
        if let Some(&kind) = self.headers.get(&p) {
            let name = self.asset_name(kind, p);
            return Value::map(vec![("asset", Value::Str(kind.into())), ("name", opt_str(name))]);
        }
        if let Some((kind, name)) = self.placeholders.get(&p).cloned() {
            return Value::map(vec![
                ("asset", Value::Str(kind.into())),
                ("name", Value::Str(name)),
                ("missing", Value::Bool(true)),
            ]);
        }
        if let Ty::Struct(s) = ty(t) {
            if s == S_XANIMPARTTRANS || s == S_XANIMDELTAPARTQUAT || s == S_XANIMDELTAPARTQUAT2 {
                if !self.seen.insert((p, t)) {
                    return Value::map(vec![("ref", hex(p))]);
                }
                return if s == S_XANIMPARTTRANS {
                    self.anim_part_trans(p, depth - 1)
                } else if s == S_XANIMDELTAPARTQUAT {
                    self.anim_delta_quat(s, S_XANIMDELTAPARTQUATDATAFRAMES, T_I16X4, p, depth - 1)
                } else {
                    self.anim_delta_quat(s, S_XANIMDELTAPARTQUATDATAFRAMES2, T_I16X2, p, depth - 1)
                };
            }
        }
        // how much the loaders loaded for this field; else the allocation that starts or holds p
        let (size, exact) = match at.and_then(|a| self.z.field_sizes.get(&a).copied()) {
            Some(size) => (size, true),
            None => match self.allocation(p) {
                Some((s, n)) => (s + n - p, false), // an alias: the count is a guess, so it checks nothing
                None => return Value::map(vec![("unresolved", hex(p))]),
            },
        };
        if size == 0 {
            return Value::List(vec![]); // an empty array: its pointer is just where the stream was
        }
        let es = sizeof(t);
        // data reached a second time is a reference; keyed by type too, since a struct and its first field share
        // an address
        if !self.seen.insert((p, t)) {
            return Value::map(vec![("ref", hex(p))]);
        }
        if ty(t) == Ty::Void || (t == T_U8 && size > 4096) {
            return Value::map(vec![("blob", hex(p)), ("size", Value::Int(size as i128))]);
        }
        if es == 0 {
            return Value::map(vec![
                ("blob", hex(p)),
                ("size", Value::Int(size as i128)),
                ("type", Value::Str(TYPES[t as usize].3.into())),
            ]);
        }
        let n = size / es;
        if exact && size % es != 0 {
            if let Some(o) = owner {
                self.mismatches.entry(o).or_insert((size, es));
            }
        }
        if depth <= 0 || n * es > INLINE_LIMIT {
            // large arrays (vertices, indices, lightmaps) stay in memory: View::elements reads them
            return Value::map(vec![("at", hex(p)), ("count", Value::Int(n as i128)), ("type", type_name(t))]);
        }
        if n == 1 {
            return self.value(t, p, depth - 1, owner);
        }
        Value::List((0..n).map(|i| self.value(t, p + i * es, depth - 1, owner)).collect())
    }

    // --- unions another field chooses, read the way the Store loaders choose them ---

    /// One FxElemVisuals by the element type, as 1401FE530 loads it: 7 a model, 9 a light, 10 a sound name, 12 an
    /// effect (by name, then DB_FindXAssetHeader), 8 nothing, anything else a material.
    fn fx_visual(&mut self, elem_type: i128, a: u64, depth: i64, owner: Owner) -> Value {
        let p = self.u64(a);
        let kind = match elem_type {
            7 => T_XMODEL,
            9 => T_LIGHTDEF,
            10 => T_CHAR,
            12 => T_FXEFFECTDEF,
            _ => T_MATERIAL,
        };
        if elem_type == 8 {
            return Value::Null;
        }
        self.pointer(kind, p, depth, owner, Some(a))
    }

    /// FxElemDef: its visuals union by elemType and visualCount, as 1401FE610 loads it. Type 11 (marks) is an
    /// array of visualCount FxElemMarkVisuals; otherwise one visual in place when visualCount < 2, else an array of
    /// visualCount visuals.
    fn fx_elem_def(&mut self, a: u64, depth: i64) -> Value {
        let mut out = self.plain_struct(S_FXELEMDEF, a, depth, &["visuals"]);
        let f = field(S_FXELEMDEF, "visuals");
        let at = a + f.offset as u64;
        let n = out.get("visualCount").and_then(Value::as_int).unwrap_or(0);
        let t = out.get("elemType").and_then(Value::as_int).unwrap_or(0);
        let owner = Some(("FxElemDef", "visuals"));
        let v = if t == 11 {
            let p = self.u64(at);
            self.pointer(T_FXMARKVISUALS, p, depth, owner, Some(at))
        } else if n < 2 {
            self.fx_visual(t, at, depth, owner)
        } else {
            let p = self.u64(at);
            if p == 0 {
                Value::Null
            } else {
                Value::List((0..n as u64).map(|i| self.fx_visual(t, p + 8 * i, depth, owner)).collect())
            }
        };
        if let Value::Map(m) = &mut out {
            m.push(("visuals".into(), v));
        }
        out
    }

    /// pathnode_tree_t: a leaf (axis < 0) holds node indexes, a split holds two children, as 1401FDB00 loads it.
    fn pathnode_tree(&mut self, a: u64, depth: i64) -> Value {
        let mut out = self.plain_struct(S_PATHNODE_TREE_T, a, depth, &["u"]);
        let f = field(S_PATHNODE_TREE_T, "u");
        let axis = out.get("axis").and_then(Value::as_int).unwrap_or(0);
        let u = if axis < 0 {
            self.struct_(S_PATHNODE_TREE_NODES_T, a + f.offset as u64, depth)
        } else {
            let mut kids = Vec::new();
            for i in 0..2u64 {
                let at = a + f.offset as u64 + 8 * i;
                let p = self.u64(at);
                kids.push(self.pointer(T_PATHNODE_TREE, p, depth - 1, Some(("pathnode_tree_t", "child")), Some(at)));
            }
            Value::List(kids)
        };
        if let Value::Map(m) = &mut out {
            m.push(("u".into(), u));
        }
        out
    }

    // --- variable-length animation parts (docs/assets/animations.md) ---

    /// Key-frame indices in place: uint16 when the animation has more than 255 frames, else bytes.
    fn anim_indices(&mut self, a: u64, n: u64, depth: i64) -> Value {
        let t = if self.numframes > 0xFF { T_U16 } else { T_U8 };
        self.array(t, a, n, depth)
    }

    fn at(&mut self, s: u16, name: &str, a: u64, depth: i64) -> Value {
        let f = field(s, name);
        self.value(f.ty, a + f.offset as u64, depth, None)
    }

    /// XAnimPartTrans, as Load_XAnimPartTrans 1401F9770 loads it (server 0053A380): `size` 0 holds one frame0
    /// (vec3); otherwise XAnimPartTransFrames (1401F9670, server 0053A2D0): mins and size, the indices in place,
    /// and the frames (server 0053A200): size + 1 frames of three bytes when smallTrans, else of three uint16.
    fn anim_part_trans(&mut self, p: u64, depth: i64) -> Value {
        let s = S_XANIMPARTTRANS;
        let ut = p + field(s, "u").offset as u64;
        let size = self.at(s, "size", p, depth).as_int().unwrap_or(0);
        let small = self.at(s, "smallTrans", p, depth).as_int().unwrap_or(0);
        let mut out = vec![("size", Value::Int(size)), ("smallTrans", Value::Int(small))];
        if size == 0 {
            let f0 = self.value(T_VEC3, ut, depth, None);
            out.push(("u", Value::map(vec![("frame0", f0)])));
            return Value::map(out);
        }
        let fs = S_XANIMPARTTRANSFRAMES;
        let mins = self.at(fs, "mins", ut, depth);
        let sz = self.at(fs, "size", ut, depth);
        let fp = self.u64(ut + field(fs, "frames").offset as u64);
        let elem = if small != 0 { T_U8X3 } else { T_U16X3 };
        let n = size as u64 + 1;
        let frames = if fp != 0 { self.array(elem, fp, n, depth) } else { Value::Null };
        let indices = self.anim_indices(ut + field(fs, "indices").offset as u64, n, depth);
        let fr = Value::map(vec![("mins", mins), ("size", sz), ("frames", frames), ("indices", indices)]);
        out.push(("u", Value::map(vec![("frames", fr)])));
        Value::map(out)
    }

    /// XAnimDeltaPartQuat (1401F9440, server 0053A010) and XAnimDeltaPartQuat2 (server 00539D40): `size` 0 holds
    /// one frame0 of int16; otherwise the frames struct (server 00539F30, 00539C60): the indices in place, then
    /// size + 1 frames.
    fn anim_delta_quat(&mut self, header: u16, frames_struct: u16, frame: u16, p: u64, depth: i64) -> Value {
        let size = self.at(header, "size", p, depth).as_int().unwrap_or(0);
        let ut = p + field(header, "u").offset as u64;
        if size == 0 {
            let f0 = self.value(frame, ut, depth, None);
            return Value::map(vec![("size", Value::Int(0)), ("u", Value::map(vec![("frame0", f0)]))]);
        }
        let n = size as u64 + 1;
        let fp = self.u64(ut + field(frames_struct, "frames").offset as u64);
        let frames = if fp != 0 { self.array(frame, fp, n, depth) } else { Value::Null };
        let indices = self.anim_indices(ut + field(frames_struct, "indices").offset as u64, n, depth);
        Value::map(vec![
            ("size", Value::Int(size)),
            ("u", Value::map(vec![("frames", Value::map(vec![("frames", frames), ("indices", indices)]))])),
        ])
    }
}

/// The type id of `char *`.
#[allow(non_snake_case)]
fn T_CHAR_PTR() -> u16 {
    static ID: std::sync::OnceLock<u16> = std::sync::OnceLock::new();
    *ID.get_or_init(|| {
        TYPES.iter().position(|e| e.0 == Ty::Ptr(T_CHAR)).map(|i| i as u16).unwrap_or(u16::MAX)
    })
}

pub fn struct_type(s: u16) -> u16 {
    TYPES.iter().position(|e| e.0 == Ty::Struct(s)).expect("a header struct's type is in TYPES") as u16
}

fn type_name(t: u16) -> Value {
    Value::Str(TYPES[t as usize].2.into())
}

fn opt_str(s: Option<String>) -> Value {
    s.map(Value::Str).unwrap_or(Value::Null)
}

fn int(b: &[u8], signed: bool) -> i128 {
    let mut buf = [0u8; 16];
    buf[..b.len()].copy_from_slice(b);
    let v = u128::from_le_bytes(buf) as i128;
    let bits = 8 * b.len() as u32;
    if signed && bits < 128 && (v >> (bits - 1)) & 1 == 1 { v - (1i128 << bits) } else { v }
}

fn hexbytes(b: &[u8]) -> String {
    b.iter().map(|c| format!("{c:02x}")).collect()
}
