//! Map collision (clipMap_t) and entities (MapEnts) as neutral data: a port of tools/assets/collision.py, value for
//! value (tests/assets/test_collision.py compares them). docs/assets/collision.md has every rule and its source.

use std::collections::{BTreeSet, HashSet};

use crate::layouts_gen::Ty;
use crate::view::{Value, View, field, struct_id, ty};

fn map(pairs: Vec<(&str, Value)>) -> Value {
    Value::Map(pairs.into_iter().map(|(k, v)| (k.to_string(), v)).collect())
}

fn floats(v: impl IntoIterator<Item = f64>) -> Value {
    Value::List(v.into_iter().map(Value::Float).collect())
}

fn ints(v: impl IntoIterator<Item = i128>) -> Value {
    Value::List(v.into_iter().map(Value::Int).collect())
}

fn opt_str(v: Option<String>) -> Value {
    v.map(Value::Str).unwrap_or(Value::Null)
}

fn s(name: &str) -> u16 {
    struct_id(name).unwrap_or_else(|| panic!("{name} is not in layouts_gen.rs"))
}

fn size(name: &str) -> u64 {
    crate::layouts_gen::STRUCTS[s(name) as usize].size as u64
}

fn at(st: &str, name: &str, a: u64) -> u64 {
    a + field(s(st), name).offset as u64
}

/// The entity string: { "key" "value" ... } blocks; each entity a list of [key, value] pairs in order.
pub fn parse_entities(text: &str) -> Value {
    let b: Vec<char> = text.chars().collect();
    let (mut out, mut cur, mut i) = (Vec::new(), Vec::new(), 0usize);
    let find = |from: usize| (from..b.len()).find(|&k| b[k] == '"');
    while i < b.len() {
        match b[i] {
            '{' => {
                cur = Vec::new();
                i += 1;
            }
            '}' => {
                out.push(Value::List(std::mem::take(&mut cur)));
                i += 1;
            }
            '"' => {
                let j = find(i + 1).unwrap();
                let k = find(j + 1).unwrap();
                let m = find(k + 1).unwrap();
                let key: String = b[i + 1..j].iter().collect();
                let val: String = b[k + 1..m].iter().collect();
                cur.push(Value::List(vec![Value::Str(key), Value::Str(val)]));
                i = m + 1;
            }
            _ => i += 1,
        }
    }
    Value::List(out)
}

pub struct Collision<'v, 'z> {
    pub v: &'v mut View<'z>,
    pub h: u64,
    info: u64,
}

impl<'v, 'z> Collision<'v, 'z> {
    pub fn new(v: &'v mut View<'z>, h: u64) -> Self {
        Collision { v, h, info: at("clipMap_t", "info", h) }
    }

    fn u(&mut self, st: &str, name: &str, a: u64) -> i128 {
        let f = field(s(st), name);
        match ty(f.ty) {
            Ty::Ptr(_) => self.v.mem.q(a + f.offset as u64) as i128,
            _ => self.v.value(f.ty, a + f.offset as u64, 0, None).as_int().unwrap_or(0),
        }
    }

    fn p(&mut self, st: &str, name: &str, a: u64) -> u64 {
        self.u(st, name, a) as u64
    }

    fn rd(&mut self, a: u64, n: usize) -> Vec<u8> {
        self.v.mem.read(a, n)
    }

    fn fs(&mut self, a: u64, n: usize) -> Vec<f64> {
        let b = self.rd(a, 4 * n);
        (0..n).map(|i| f32::from_le_bytes(b[4 * i..4 * i + 4].try_into().unwrap()) as f64).collect()
    }

    fn u32s(&mut self, a: u64, n: usize) -> Vec<u32> {
        let b = self.rd(a, 4 * n);
        (0..n).map(|i| u32::from_le_bytes(b[4 * i..4 * i + 4].try_into().unwrap())).collect()
    }

    fn u16s(&mut self, a: u64, n: usize) -> Vec<u16> {
        let b = self.rd(a, 2 * n);
        (0..n).map(|i| u16::from_le_bytes([b[2 * i], b[2 * i + 1]])).collect()
    }

    fn cstr(&mut self, p: u64) -> Option<String> {
        (p != 0).then(|| crate::zone::cstr(self.v.mem, p).iter().map(|&c| c as char).collect())
    }

    pub fn name(&mut self) -> Option<String> {
        let p = self.p("clipMap_t", "name", self.h);
        self.cstr(p)
    }

    pub fn materials(&mut self) -> Value {
        let n = self.u("ClipInfo", "numMaterials", self.info) as u64;
        let table = self.p("ClipInfo", "materials", self.info);
        let es = size("ClipMaterial");
        let mut out = Vec::new();
        for i in 0..if table != 0 { n } else { 0 } {
            let a = table + i * es;
            let name = self.p("ClipMaterial", "name", a);
            let name = opt_str(self.cstr(name));
            out.push(map(vec![
                ("name", name),
                ("surface_flags", Value::Int(self.u("ClipMaterial", "surfaceFlags", a) & 0xFFFF_FFFF)),
                ("contents", Value::Int(self.u("ClipMaterial", "contentFlags", a) & 0xFFFF_FFFF)),
            ]));
        }
        Value::List(out)
    }

    pub fn brush_count(&mut self) -> u64 {
        self.u("ClipInfo", "numBrushes", self.info) as u64
    }

    pub fn brush(&mut self, i: u64) -> Value {
        let a = self.p("ClipInfo", "brushes", self.info) + i * size("cbrush_t");
        let mins = self.fs(at("cbrush_t", "mins", a), 3);
        let maxs = self.fs(at("cbrush_t", "maxs", a), 3);
        let cf = self.u32s(at("cbrush_t", "axial_cflags", a), 6);
        let sf = self.u32s(at("cbrush_t", "axial_sflags", a), 6);
        let st = self.p("cbrush_t", "sides", a);
        let ns = if st != 0 { self.u("cbrush_t", "numsides", a) as u64 } else { 0 };
        let mut sides = Vec::new();
        for k in 0..ns {
            let sa = st + k * size("cbrushside_t");
            let pl = self.p("cbrushside_t", "plane", sa);
            let normal = floats(self.fs(at("cplane_s", "normal", pl), 3));
            let dist = Value::Float(self.fs(at("cplane_s", "dist", pl), 1)[0]);
            sides.push(map(vec![
                ("normal", normal),
                ("dist", dist),
                ("contents", Value::Int(self.u("cbrushside_t", "cflags", sa) & 0xFFFF_FFFF)),
                ("surface_flags", Value::Int(self.u("cbrushside_t", "sflags", sa) & 0xFFFF_FFFF)),
            ]));
        }
        let vt = self.p("cbrush_t", "verts", a);
        let nv = if vt != 0 { self.u("cbrush_t", "numverts", a) as usize } else { 0 };
        let verts = if nv != 0 { self.fs(vt, 3 * nv) } else { vec![] };
        map(vec![
            ("bounds", Value::List(vec![floats(mins), floats(maxs)])),
            ("contents", Value::Int(self.u("cbrush_t", "contents", a) & 0xFFFF_FFFF)),
            (
                "axial",
                Value::List(
                    (0..6)
                        .map(|k| {
                            map(vec![("contents", Value::Int(cf[k] as i128)), ("surface_flags", Value::Int(sf[k] as i128))])
                        })
                        .collect(),
                ),
            ),
            ("sides", Value::List(sides)),
            ("verts", Value::List(verts.chunks(3).map(|c| floats(c.to_vec())).collect())),
        ])
    }

    /// The brushes under a leaf-brush node (collision.py leaf_brush_node_brushes, CM_TestInLeafBrushNode_r).
    pub fn leaf_brush_node_brushes(&mut self, node: i64) -> Vec<u16> {
        let table = self.p("ClipInfo", "leafbrushNodes", self.info);
        let count = self.u("ClipInfo", "leafbrushNodesCount", self.info) as i64;
        let es = size("cLeafBrushNode_s");
        let (mut out, mut stack, mut seen) = (Vec::new(), vec![node], HashSet::new());
        while let Some(n) = stack.pop() {
            if !(0..count).contains(&n) || !seen.insert(n) {
                continue;
            }
            let a = table + n as u64 * es;
            let lbc = self.u("cLeafBrushNode_s", "leafBrushCount", a) as i64;
            let data = at("cLeafBrushNode_s", "data", a);
            if lbc > 0 {
                let p = self.v.mem.q(data);
                out.extend(self.u16s(p, lbc as usize));
                continue;
            }
            if lbc < 0 {
                stack.push(n + 1);
            }
            let c = self.u16s(data + 8, 2);
            stack.push(n + c[0] as i64);
            stack.push(n + c[1] as i64);
        }
        out
    }

    /// partition index -> clip material index (collision.py partition_materials).
    fn partition_materials(&mut self) -> Vec<(i64, i128)> {
        let n = self.u("clipMap_t", "aabbTreeCount", self.h) as u64;
        let table = self.p("clipMap_t", "aabbTrees", self.h);
        let es = size("CollisionAabbTree");
        let (mut out, mut seen) = (Vec::new(), HashSet::new());
        for i in 0..if table != 0 { n } else { 0 } {
            let a = table + i * es;
            if self.u("CollisionAabbTree", "childCount", a) == 0 {
                let part = self.u32s(at("CollisionAabbTree", "u", a), 1)[0] as i32 as i64;
                if seen.insert(part) {
                    out.push((part, self.u("CollisionAabbTree", "materialIndex", a)));
                }
            }
        }
        out
    }

    pub fn triangles(&mut self) -> Value {
        let vc = self.u("clipMap_t", "vertCount", self.h) as usize;
        let vt = self.p("clipMap_t", "verts", self.h);
        let tc = self.u("clipMap_t", "triCount", self.h) as usize;
        let ti = self.p("clipMap_t", "triIndices", self.h);
        let verts = if vc != 0 { self.fs(vt, 3 * vc) } else { vec![] };
        let idx = if tc != 0 { self.u16s(ti, 3 * tc) } else { vec![] };
        let walk_p = self.p("clipMap_t", "triEdgeIsWalkable", self.h);
        let walk = if tc != 0 { self.rd(walk_p, (3 * tc).div_ceil(8)) } else { vec![] };
        let mut material: Vec<Option<i128>> = vec![None; tc];
        let parts = self.partition_materials();
        let pa = self.p("clipMap_t", "partitions", self.h);
        for (part, mat) in parts {
            let a = (pa as i64 + part * size("CollisionPartition") as i64) as u64;
            let first = self.u("CollisionPartition", "firstTri", a) as usize;
            let count = self.u("CollisionPartition", "triCount", a) as usize;
            for m in material.iter_mut().skip(first).take(count) {
                *m = Some(mat);
            }
        }
        let tris = (0..tc)
            .map(|t| {
                let w = (0..3)
                    .map(|e| {
                        let bit = 3 * t + e;
                        Value::Bool(walk[bit >> 3] >> (bit & 7) & 1 != 0)
                    })
                    .collect();
                map(vec![
                    ("indices", ints(idx[3 * t..3 * t + 3].iter().map(|&x| x as i128))),
                    ("material", material[t].map(Value::Int).unwrap_or(Value::Null)),
                    ("walkable", Value::List(w)),
                ])
            })
            .collect();
        map(vec![
            ("verts", Value::List(verts.chunks(3).map(|c| floats(c.to_vec())).collect())),
            ("triangles", Value::List(tris)),
        ])
    }

    pub fn submodels(&mut self) -> Value {
        let n = self.u("clipMap_t", "numSubModels", self.h) as u64;
        let table = self.p("clipMap_t", "cmodels", self.h);
        let es = size("cmodel_t");
        let mut out = Vec::new();
        for i in 0..if table != 0 { n } else { 0 } {
            let a = table + i * es;
            let leaf = at("cmodel_t", "leaf", a);
            let mins = floats(self.fs(at("cmodel_t", "mins", a), 3));
            let maxs = floats(self.fs(at("cmodel_t", "maxs", a), 3));
            let radius = Value::Float(self.fs(at("cmodel_t", "radius", a), 1)[0]);
            let brushes = if i != 0 {
                let node = self.u("cLeaf_s", "leafBrushNode", leaf) as i64;
                let set: BTreeSet<u16> = self.leaf_brush_node_brushes(node).into_iter().collect();
                ints(set.into_iter().map(|x| x as i128))
            } else {
                Value::Null
            };
            out.push(map(vec![("bounds", Value::List(vec![mins, maxs])), ("radius", radius), ("brushes", brushes)]));
        }
        Value::List(out)
    }

    pub fn world_brushes(&mut self) -> Value {
        let n = self.u("clipMap_t", "numLeafs", self.h) as u64;
        let table = self.p("clipMap_t", "leafs", self.h);
        let es = size("cLeaf_s");
        let mut set = BTreeSet::new();
        for i in 0..if table != 0 { n } else { 0 } {
            let node = self.u("cLeaf_s", "leafBrushNode", table + i * es) as i64;
            set.extend(self.leaf_brush_node_brushes(node));
        }
        ints(set.into_iter().map(|x| x as i128))
    }

    pub fn static_models(&mut self) -> Value {
        let n = self.u("clipMap_t", "numStaticModels", self.h) as u64;
        let table = self.p("clipMap_t", "staticModelList", self.h);
        let es = size("cStaticModel_s");
        let mut out = Vec::new();
        for i in 0..if table != 0 { n } else { 0 } {
            let a = table + i * es;
            let inv = self.fs(at("cStaticModel_s", "invScaledAxis", a), 9);
            let len0 = (inv[0] * inv[0] + inv[1] * inv[1] + inv[2] * inv[2]).sqrt();
            let scale = if inv[..3].iter().any(|&c| c != 0.0) { 1.0 / len0 } else { 0.0 };
            let model = self.p("cStaticModel_s", "xmodel", a);
            let model = if model != 0 { self.v.asset_ref_name("xmodel", model) } else { None };
            out.push(map(vec![
                ("model", opt_str(model)),
                ("contents", Value::Int(self.u("cStaticModel_s", "contents", a) & 0xFFFF_FFFF)),
                ("origin", floats(self.fs(at("cStaticModel_s", "origin", a), 3))),
                ("axis", Value::List((0..3).map(|r| floats((0..3).map(|c| inv[3 * c + r] * scale))).collect())),
                ("scale", Value::Float(scale)),
                (
                    "bounds",
                    Value::List(vec![
                        floats(self.fs(at("cStaticModel_s", "absmin", a), 3)),
                        floats(self.fs(at("cStaticModel_s", "absmax", a), 3)),
                    ]),
                ),
            ]));
        }
        Value::List(out)
    }

    pub fn entities(&mut self) -> Value {
        let me = self.p("clipMap_t", "mapEnts", self.h);
        if me == 0 {
            return Value::List(vec![]);
        }
        let p = self.p("MapEnts", "entityString", me);
        let n = self.u("MapEnts", "numEntityChars", me) as usize;
        let raw = self.rd(p, n);
        let text: String = raw.iter().take_while(|&&c| c != 0).map(|&c| c as char).collect();
        parse_entities(&text)
    }

    pub fn read(&mut self) -> Value {
        let n = self.brush_count();
        let brushes = (0..n).map(|i| self.brush(i)).collect();
        map(vec![
            ("name", opt_str(self.name())),
            ("materials", self.materials()),
            ("brushes", Value::List(brushes)),
            ("world_brushes", self.world_brushes()),
            ("submodels", self.submodels()),
            ("triangles", self.triangles()),
            ("static_models", self.static_models()),
            ("entities", self.entities()),
        ])
    }
}
