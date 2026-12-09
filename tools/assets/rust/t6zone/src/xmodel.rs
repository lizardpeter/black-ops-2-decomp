//! Models (XModel) as a neutral mesh: a port of tools/assets/xmodel.py, value for value (tests/assets/test_xmodels.py
//! compares them). docs/assets/models.md has every rule and the code it comes from.

use crate::layouts_gen::Ty;
use crate::view::{Value, View, field, struct_id, ty};

/// sizeof(DObjSkelMat): vertsBlend and XRigidVertList.boneOffset are byte offsets into them
pub const SKEL_MAT: u64 = 0x40;
/// sse_weightScale (server 00D2D5F0)
pub const WEIGHT_SCALE: f64 = 1.0 / 65536.0;
/// XModelCalcBasePose (server 007BBF80): (float)q * 3.051851e-05
pub const QUAT_SCALE: f64 = 3.051851e-05;

/// PackedUnitVec: three signed 10-bit fields over 511 (R_SkinXSurfaceWeightSse, server 00AAA170).
pub fn unpack_unit_vec(packed: u32) -> [f64; 3] {
    std::array::from_fn(|i| {
        let field = (packed >> (10 * i)) & 0x3FF;
        ((field ^ 0x200) as f64 - 512.0) / 511.0
    })
}

/// An IEEE half as a float (exact).
pub fn half(h: u16) -> f64 {
    let sign = if h & 0x8000 != 0 { -1.0 } else { 1.0 };
    let exp = ((h >> 10) & 0x1F) as i32;
    let man = (h & 0x3FF) as f64;
    sign * match exp {
        0 => man * 2f64.powi(-24),
        31 => {
            if man == 0.0 { f64::INFINITY } else { f64::NAN }
        }
        e => (1.0 + man / 1024.0) * 2f64.powi(e - 15),
    }
}

fn s(name: &str) -> u16 {
    struct_id(name).unwrap_or_else(|| panic!("{name} is not in layouts_gen.rs"))
}

fn f64s(v: impl IntoIterator<Item = f64>) -> Value {
    Value::List(v.into_iter().map(Value::Float).collect())
}

fn ints(v: impl IntoIterator<Item = i128>) -> Value {
    Value::List(v.into_iter().map(Value::Int).collect())
}

pub struct Model<'v, 'z> {
    pub v: &'v mut View<'z>,
    pub h: u64,
    pub num_bones: u64,
    pub num_root: u64,
    pub num_surfs: u64,
    pub num_lods: u64,
}

impl<'v, 'z> Model<'v, 'z> {
    pub fn new(v: &'v mut View<'z>, h: u64) -> Self {
        let mut m = Model { v, h, num_bones: 0, num_root: 0, num_surfs: 0, num_lods: 0 };
        m.num_bones = m.u("XModel", "numBones", h) as u64;
        m.num_root = m.u("XModel", "numRootBones", h) as u64;
        m.num_surfs = m.u("XModel", "numsurfs", h) as u64;
        m.num_lods = m.u("XModel", "numLods", h) as u64;
        m
    }

    /// An integer or pointer field by name (a pointer's value, not followed).
    fn u(&mut self, st: &str, name: &str, a: u64) -> i128 {
        let f = field(s(st), name);
        match ty(f.ty) {
            Ty::Ptr(_) => self.v.mem.q(a + f.offset as u64) as i128,
            _ => self.v.value(f.ty, a + f.offset as u64, 0, None).as_int().unwrap_or(0),
        }
    }

    fn fl(&mut self, st: &str, name: &str, a: u64) -> f64 {
        let f = field(s(st), name);
        match self.v.value(f.ty, a + f.offset as u64, 0, None) {
            Value::Float(x) => x,
            v => v.as_int().unwrap_or(0) as f64,
        }
    }

    fn off(st: &str, name: &str) -> u64 {
        field(s(st), name).offset as u64
    }

    fn rd(&mut self, a: u64, n: u64) -> Vec<u8> {
        self.v.mem.read(a, n as usize)
    }

    pub fn name(&mut self) -> Option<String> {
        let p = self.u("XModel", "name", self.h) as u64;
        if p == 0 { None } else { Some(crate::zone::cstr(self.v.mem, p).iter().map(|&c| c as char).collect()) }
    }

    pub fn bones(&mut self) -> Value {
        let (n, roots, h) = (self.num_bones, self.num_root, self.h);
        let rest = n.saturating_sub(roots);
        let pn = self.u("XModel", "localBoneNames", h) as u64;
        let names = if n > 0 { self.rd(pn, 2 * n) } else { vec![] };
        let pp = self.u("XModel", "localParentList", h) as u64;
        let parents = if rest > 0 { self.rd(pp, rest) } else { vec![] };
        let pq = self.u("XModel", "localQuats", h) as u64;
        let quats = if rest > 0 { self.rd(pq, 8 * rest) } else { vec![] };
        let pt = self.u("XModel", "localTrans", h) as u64;
        let trans = if rest > 0 { self.rd(pt, 12 * rest) } else { vec![] };
        let base = self.u("XModel", "baseMat", h) as u64;
        let mut out = Vec::new();
        for i in 0..n as usize {
            let sid = u16::from_le_bytes([names[2 * i], names[2 * i + 1]]) as usize;
            let name = match self.v.z.script_strings.get(sid) {
                Some(Some(b)) if !b.is_empty() => Value::Str(b.iter().map(|&c| c as char).collect()),
                _ => Value::Null,
            };
            let mut bone = vec![("name".to_string(), name)];
            if (i as u64) < roots {
                bone.push(("parent".into(), Value::Int(-1)));
                bone.push(("quat".into(), f64s([0.0, 0.0, 0.0, 1.0])));
                bone.push(("trans".into(), f64s([0.0, 0.0, 0.0])));
            } else {
                let k = i - roots as usize;
                bone.push(("parent".into(), Value::Int(i as i128 - parents[k] as i128)));
                let q = (0..4).map(|j| i16::from_le_bytes([quats[8 * k + 2 * j], quats[8 * k + 2 * j + 1]]) as f64 * QUAT_SCALE);
                bone.push(("quat".into(), f64s(q)));
                let t = (0..3).map(|j| f32::from_le_bytes(trans[12 * k + 4 * j..12 * k + 4 * j + 4].try_into().unwrap()) as f64);
                bone.push(("trans".into(), f64s(t)));
            }
            if base != 0 {
                let b = self.rd(base + 32 * i as u64, 32);
                let fl = |j: usize| f32::from_le_bytes(b[4 * j..4 * j + 4].try_into().unwrap()) as f64;
                bone.push(("base_quat".into(), f64s((0..4).map(fl))));
                bone.push(("base_trans".into(), f64s((4..7).map(fl))));
            }
            out.push(Value::Map(bone));
        }
        Value::List(out)
    }

    pub fn surface_address(&mut self, i: u64) -> u64 {
        let surfs = self.u("XModel", "surfs", self.h) as u64;
        surfs + i * crate::layouts_gen::STRUCTS[s("XSurface") as usize].size as u64
    }

    pub fn materials(&mut self) -> Vec<Option<String>> {
        let p = self.u("XModel", "materialHandles", self.h) as u64;
        (0..self.num_surfs)
            .map(|i| {
                let m = if p != 0 { self.v.mem.q(p + 8 * i) } else { 0 };
                self.v.asset_ref_name("material", m)
            })
            .collect()
    }

    pub fn lods(&mut self) -> Value {
        let base = self.h + Self::off("XModel", "lodInfo");
        let es = crate::layouts_gen::STRUCTS[s("XModelLodInfo") as usize].size as u64;
        let mut out = Vec::new();
        for i in 0..self.num_lods {
            let a = base + i * es;
            let first = self.u("XModelLodInfo", "surfIndex", a);
            let count = self.u("XModelLodInfo", "numsurfs", a);
            let dist = self.fl("XModelLodInfo", "dist", a);
            out.push(Value::Map(vec![
                ("dist".into(), Value::Float(dist)),
                ("surfaces".into(), ints(first..first + count)),
            ]));
        }
        Value::List(out)
    }

    pub fn surface(&mut self, i: u64, material: Option<String>) -> Value {
        let sa = self.surface_address(i);
        let vcount = self.u("XSurface", "vertCount", sa) as u64;
        let tcount = self.u("XSurface", "triCount", sa) as u64;
        let verts = self.u("XSurface", "verts0", sa) as u64;
        let raw = if verts != 0 { self.rd(verts, 32 * vcount) } else { vec![] };
        let o = |n: &str| Self::off("GfxPackedVertex", n) as usize;
        let (oxyz, osign, ocol, otex, onrm, otan) =
            (o("xyz"), o("binormalSign"), o("color"), o("texCoord"), o("normal"), o("tangent"));
        let f32at = |b: &[u8], at: usize| f32::from_le_bytes(b[at..at + 4].try_into().unwrap()) as f64;
        let u32at = |b: &[u8], at: usize| u32::from_le_bytes(b[at..at + 4].try_into().unwrap());
        let u16at = |b: &[u8], at: usize| u16::from_le_bytes([b[at], b[at + 1]]);
        let (mut pos, mut nrm, mut tan, mut sign, mut uvs, mut cols) = (vec![], vec![], vec![], vec![], vec![], vec![]);
        for k in 0..if verts != 0 { vcount as usize } else { 0 } {
            let b = &raw[32 * k..32 * k + 32];
            pos.push(f64s((0..3).map(|j| f32at(b, oxyz + 4 * j))));
            sign.push(Value::Float(f32at(b, osign)));
            cols.push(ints(b[ocol..ocol + 4].iter().map(|&c| c as i128)));
            uvs.push(f64s([half(u16at(b, otex)), half(u16at(b, otex + 2))]));
            nrm.push(f64s(unpack_unit_vec(u32at(b, onrm))));
            tan.push(f64s(unpack_unit_vec(u32at(b, otan))));
        }
        let tris = self.u("XSurface", "triIndices", sa) as u64;
        let idx = if tris != 0 { self.rd(tris, 6 * tcount) } else { vec![] };
        let triangles = Value::List(
            idx.chunks(6).map(|c| ints((0..3).map(|j| u16::from_le_bytes([c[2 * j], c[2 * j + 1]]) as i128))).collect(),
        );
        let weights = self.weights(sa, vcount);
        Value::Map(vec![
            ("material".into(), material.map(Value::Str).unwrap_or(Value::Null)),
            ("vertex_count".into(), Value::Int(vcount as i128)),
            ("positions".into(), Value::List(pos)),
            ("normals".into(), Value::List(nrm)),
            ("tangents".into(), Value::List(tan)),
            ("binormal_sign".into(), Value::List(sign)),
            ("uvs".into(), Value::List(uvs)),
            ("colors".into(), Value::List(cols)),
            ("triangles".into(), triangles),
            ("weights".into(), weights),
        ])
    }

    /// Per vertex [(bone, weight), ...]: rigid vertex lists bind each list's vertices to one bone; otherwise
    /// vertsBlend holds vertCount[0] vertices of one bone [b0], vertCount[1] of two [b0, b1, w1], vertCount[2] of
    /// three [b0, b1, w1, b2, w2], vertCount[3] of four (docs/assets/models.md).
    pub fn weights(&mut self, sa: u64, _vcount: u64) -> Value {
        let lists = self.u("XSurface", "vertListCount", sa) as u64;
        let pair = |b: i128, w: f64| Value::List(vec![Value::Int(b), Value::Float(w)]);
        if lists != 0 {
            let vl = self.u("XSurface", "vertList", sa) as u64;
            let es = crate::layouts_gen::STRUCTS[s("XRigidVertList") as usize].size as u64;
            let mut out = Vec::new();
            for j in 0..lists {
                let a = vl + j * es;
                let bone = self.u("XRigidVertList", "boneOffset", a) / SKEL_MAT as i128;
                let n = self.u("XRigidVertList", "vertCount", a);
                for _ in 0..n {
                    out.push(Value::List(vec![pair(bone, 1.0)]));
                }
            }
            return Value::List(out);
        }
        let vi = sa + Self::off("XSurface", "vertInfo");
        let co = vi + Self::off("XSurfaceVertexInfo", "vertCount");
        let cb = self.rd(co, 8);
        let counts: Vec<i64> = (0..4).map(|j| i16::from_le_bytes([cb[2 * j], cb[2 * j + 1]]) as i64).collect();
        let blend = self.u("XSurfaceVertexInfo", "vertsBlend", vi) as u64;
        let total = counts[0] + 3 * counts[1] + 5 * counts[2] + 7 * counts[3];
        let data: Vec<u16> = if blend != 0 && total > 0 {
            self.rd(blend, 2 * total as u64).chunks(2).map(|c| u16::from_le_bytes([c[0], c[1]])).collect()
        } else {
            vec![]
        };
        let mut out = Vec::new();
        let mut p = 0usize;
        for (extra, &n) in counts.iter().enumerate() {
            for _ in 0..n.max(0) {
                let rec = &data[p..p + 1 + 2 * extra];
                p += 1 + 2 * extra;
                let ws: Vec<(i128, f64)> = (0..extra)
                    .map(|j| ((rec[1 + 2 * j] as u64 / SKEL_MAT) as i128, rec[2 + 2 * j] as f64 * WEIGHT_SCALE))
                    .collect();
                let sum = ws.iter().fold(0.0, |s, &(_, w)| s + w);
                let mut v = vec![pair((rec[0] as u64 / SKEL_MAT) as i128, 1.0 - sum)];
                v.extend(ws.into_iter().map(|(b, w)| pair(b, w)));
                out.push(Value::List(v));
            }
        }
        Value::List(out)
    }

    pub fn read(&mut self) -> Value {
        let mats = self.materials();
        let name = self.name().map(Value::Str).unwrap_or(Value::Null);
        let bones = self.bones();
        let lods = self.lods();
        let surfaces = (0..self.num_surfs).map(|i| self.surface(i, mats[i as usize].clone())).collect();
        Value::Map(vec![
            ("name".into(), name),
            ("bones".into(), bones),
            ("lods".into(), lods),
            ("surfaces".into(), Value::List(surfaces)),
        ])
    }
}
