//! Map render geometry (GfxWorld) as neutral data: a port of tools/assets/world.py, value for value
//! (tests/assets/test_world.py compares them). docs/assets/maps.md has every rule and the code it comes from.

use crate::layouts_gen::Ty;
use crate::view::{Value, View, field, struct_id, ty};
use crate::xmodel::half;

/// Stream 0's stride for every world vertex format (VERTDECL_PACKED_WORLD).
pub const STRIDE0: u64 = 36;

#[derive(Clone, Copy)]
enum Kind {
    Half2,
    Half4,
    Rgba8,
}

/// Stream 1 per techniqueSet.worldVertFormat: (stride, [(field, offset, kind)]) (world.py STREAM1).
fn stream1(fmt: u32) -> (u64, &'static [(&'static str, u64, Kind)]) {
    use Kind::*;
    match fmt {
        1 => (4, &[("uv1", 0, Half2)]),
        2 => (8, &[("uv1", 0, Half2), ("normal_transform1", 4, Rgba8)]),
        3 => (8, &[("uv12", 0, Half4)]),
        4 => (12, &[("uv12", 0, Half4), ("normal_transform1", 8, Rgba8)]),
        5 => (16, &[("uv12", 0, Half4), ("normal_transform1", 8, Rgba8), ("normal_transform2", 12, Rgba8)]),
        6 => (12, &[("uv12", 0, Half4), ("uv3", 8, Half2)]),
        7 => (16, &[("uv12", 0, Half4), ("uv3", 8, Half2), ("normal_transform1", 12, Rgba8)]),
        8 => (20, &[("uv12", 0, Half4), ("uv3", 8, Half2), ("normal_transform1", 12, Rgba8), ("normal_transform2", 16, Rgba8)]),
        9 => (16, &[("uv12", 0, Half4), ("uv34", 8, Half4)]),
        10 => (20, &[("uv12", 0, Half4), ("uv34", 8, Half4), ("normal_transform1", 16, Rgba8)]),
        11 => (24, &[("uv12", 0, Half4), ("uv34", 8, Half4), ("normal_transform1", 16, Rgba8), ("normal_transform2", 20, Rgba8)]),
        _ => (0, &[]),
    }
}

/// A world NORMAL or TANGENT (R10G10B10A2_UNORM) as the vertex shaders read it: v < 0.5 ? 2v : 2v - 2.
pub fn unpack_normal(word: u32) -> [f64; 3] {
    std::array::from_fn(|i| {
        let u = ((word >> (10 * i)) & 0x3FF) as f64 / 1023.0;
        if u < 0.5 { 2.0 * u } else { 2.0 * u - 2.0 }
    })
}

fn rgba8(word: u32) -> Value {
    Value::List((0..4).map(|i| Value::Int(((word >> (8 * i)) & 0xFF) as i128)).collect())
}

fn floats(v: impl IntoIterator<Item = f64>) -> Value {
    Value::List(v.into_iter().map(Value::Float).collect())
}

fn map(pairs: Vec<(&str, Value)>) -> Value {
    Value::Map(pairs.into_iter().map(|(k, v)| (k.to_string(), v)).collect())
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

fn opt_str(v: Option<String>) -> Value {
    v.map(Value::Str).unwrap_or(Value::Null)
}

fn u16le(b: &[u8], o: usize) -> u16 {
    u16::from_le_bytes([b[o], b[o + 1]])
}

fn u32le(b: &[u8], o: usize) -> u32 {
    u32::from_le_bytes(b[o..o + 4].try_into().unwrap())
}

fn f32le(b: &[u8], o: usize) -> f64 {
    f32::from_le_bytes(b[o..o + 4].try_into().unwrap()) as f64
}

pub struct World<'v, 'z> {
    pub v: &'v mut View<'z>,
    pub h: u64,
    draw: u64,
    dpvs: u64,
}

impl<'v, 'z> World<'v, 'z> {
    pub fn new(v: &'v mut View<'z>, h: u64) -> Self {
        World { v, h, draw: at("GfxWorld", "draw", h), dpvs: at("GfxWorld", "dpvs", h) }
    }

    /// An integer or pointer field by name (a pointer's value, not followed).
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
        (0..n).map(|i| f32le(&b, 4 * i)).collect()
    }

    fn cstr(&mut self, p: u64) -> Option<String> {
        (p != 0).then(|| crate::zone::cstr(self.v.mem, p).iter().map(|&c| c as char).collect())
    }

    fn asset(&mut self, kind: &str, p: u64) -> Option<String> {
        if p == 0 { None } else { self.v.asset_ref_name(kind, p) }
    }

    pub fn name(&mut self) -> Option<String> {
        let p = self.p("GfxWorld", "name", self.h);
        self.cstr(p)
    }

    fn vd(&mut self, n: u32) -> u64 {
        let (st, f) = if n == 0 { ("GfxWorldVertexData0", "vd0") } else { ("GfxWorldVertexData1", "vd1") };
        let a = at("GfxWorldDraw", f, self.draw);
        self.p(st, "data", a)
    }

    fn vertex(&mut self, base0: u64, offset0: u64, i: u64) -> Vec<(String, Value)> {
        let b = self.rd(base0 + offset0 + STRIDE0 * i, STRIDE0 as usize);
        let n = unpack_normal(u32le(&b, 24));
        let t = unpack_normal(u32le(&b, 28));
        vec![
            ("position".into(), floats([f32le(&b, 0), f32le(&b, 4), f32le(&b, 8)])),
            ("binormal_sign".into(), Value::Float(f32le(&b, 12))),
            ("color".into(), rgba8(u32le(&b, 16))),
            ("uv".into(), floats([half(u16le(&b, 20)), half(u16le(&b, 22))])),
            ("normal".into(), floats(n)),
            ("tangent".into(), floats(t)),
            ("lightmap_uv".into(), floats([u16le(&b, 32) as f64 / 65535.0, u16le(&b, 34) as f64 / 65535.0])),
        ]
    }

    fn layer_vertex(&mut self, base1: u64, fmt: u32, offset1: u64, i: u64) -> Vec<(String, Value)> {
        let (stride, fields) = stream1(fmt);
        if stride == 0 {
            return vec![];
        }
        let b = self.rd(base1 + offset1 + stride * i, stride as usize);
        fields
            .iter()
            .map(|&(name, off, kind)| {
                let o = off as usize;
                let v = match kind {
                    Kind::Half2 => floats([half(u16le(&b, o)), half(u16le(&b, o + 2))]),
                    Kind::Half4 => floats((0..4).map(|k| half(u16le(&b, o + 2 * k)))),
                    Kind::Rgba8 => rgba8(u32le(&b, o)),
                };
                (name.to_string(), v)
            })
            .collect()
    }

    pub fn surface_count(&mut self) -> u64 {
        self.u("GfxWorld", "surfaceCount", self.h) as u64
    }

    pub fn surface(&mut self, i: u64, vertices: bool) -> Value {
        let table = self.p("GfxWorldDpvsStatic", "surfaces", self.dpvs);
        let sa = table + i * size("GfxSurface");
        let tris = at("GfxSurface", "tris", sa);
        let tri_count = self.u("srfTriangles_t", "triCount", tris) as u64;
        let base = self.u("srfTriangles_t", "baseIndex", tris) as u64;
        let ib = self.p("GfxWorldDraw", "indices", self.draw);
        let raw = self.rd(ib + 2 * base, 6 * tri_count as usize);
        let indices: Vec<u64> = (0..3 * tri_count as usize).map(|k| u16le(&raw, 2 * k) as u64).collect();
        let mat = self.p("GfxSurface", "material", sa);
        let ts = if mat != 0 && self.v.is_header(mat) { self.p("Material", "techniqueSet", mat) } else { 0 };
        let fmt = if ts != 0 { self.u("MaterialTechniqueSet", "worldVertFormat", ts) as u32 } else { 0 };
        let o0 = self.u("srfTriangles_t", "vertexDataOffset0", tris) as u64;
        let o1 = self.u("srfTriangles_t", "vertexDataOffset1", tris) as u64;
        let count = indices.iter().max().map_or(0, |m| m + 1);
        let bounds = self.fs(at("GfxSurface", "bounds", sa), 6);
        let material = self.asset("material", mat);
        let mut out = vec![
            ("material", opt_str(material)),
            ("lightmap", Value::Int(self.u("GfxSurface", "lightmapIndex", sa))),
            ("reflection_probe", Value::Int(self.u("GfxSurface", "reflectionProbeIndex", sa))),
            ("primary_light", Value::Int(self.u("GfxSurface", "primaryLightIndex", sa))),
            ("flags", Value::Int(self.u("GfxSurface", "flags", sa))),
            ("bounds", Value::List(vec![floats(bounds[..3].to_vec()), floats(bounds[3..].to_vec())])),
            ("world_vert_format", Value::Int(fmt as i128)),
            ("vertex_offsets", Value::List(vec![Value::Int(o0 as i128), Value::Int(o1 as i128)])),
            ("vertex_count", Value::Int(count as i128)),
            (
                "triangles",
                Value::List(
                    indices.chunks(3).map(|t| Value::List(t.iter().map(|&x| Value::Int(x as i128)).collect())).collect(),
                ),
            ),
        ];
        if vertices {
            let (b0, b1) = (self.vd(0), self.vd(1));
            let vs = (0..count)
                .map(|j| {
                    let mut vx = self.vertex(b0, o0, j);
                    vx.extend(self.layer_vertex(b1, fmt, o1, j));
                    Value::Map(vx)
                })
                .collect();
            out.push(("vertices", Value::List(vs)));
        }
        map(out)
    }

    pub fn static_models(&mut self) -> Value {
        let n = self.u("GfxWorldDpvsStatic", "smodelCount", self.dpvs) as u64;
        let table = self.p("GfxWorldDpvsStatic", "smodelDrawInsts", self.dpvs);
        let mut out = Vec::new();
        for i in 0..n {
            let a = table + i * size("GfxStaticModelDrawInst");
            let p = at("GfxStaticModelDrawInst", "placement", a);
            let axis = self.fs(at("GfxPackedPlacement", "axis", p), 9);
            let model = self.p("GfxStaticModelDrawInst", "model", a);
            let model = self.asset("xmodel", model);
            out.push(map(vec![
                ("model", opt_str(model)),
                ("origin", floats(self.fs(at("GfxPackedPlacement", "origin", p), 3))),
                ("axis", Value::List(axis.chunks(3).map(|c| floats(c.to_vec())).collect())),
                ("scale", Value::Float(self.fs(at("GfxPackedPlacement", "scale", p), 1)[0])),
                ("cull_dist", Value::Float(self.fs(at("GfxStaticModelDrawInst", "cullDist", a), 1)[0])),
                ("flags", Value::Int(self.u("GfxStaticModelDrawInst", "flags", a))),
                ("reflection_probe", Value::Int(self.u("GfxStaticModelDrawInst", "reflectionProbeIndex", a))),
                ("primary_light", Value::Int(self.u("GfxStaticModelDrawInst", "primaryLightIndex", a))),
            ]));
        }
        Value::List(out)
    }

    pub fn lightmaps(&mut self) -> Value {
        let n = self.u("GfxWorldDraw", "lightmapCount", self.draw) as u64;
        let table = self.p("GfxWorldDraw", "lightmaps", self.draw);
        let es = size("GfxLightmapArray");
        let mut out = Vec::new();
        for i in 0..if table != 0 { n } else { 0 } {
            let pr = self.p("GfxLightmapArray", "primary", table + i * es);
            let se = self.p("GfxLightmapArray", "secondary", table + i * es);
            let (pr, se) = (self.asset("image", pr), self.asset("image", se));
            out.push(map(vec![("primary", opt_str(pr)), ("secondary", opt_str(se))]));
        }
        Value::List(out)
    }

    pub fn reflection_probes(&mut self) -> Value {
        let n = self.u("GfxWorldDraw", "reflectionProbeCount", self.draw) as u64;
        let table = self.p("GfxWorldDraw", "reflectionProbes", self.draw);
        let es = size("GfxReflectionProbe");
        let mut out = Vec::new();
        for i in 0..if table != 0 { n } else { 0 } {
            let a = table + i * es;
            let origin = floats(self.fs(at("GfxReflectionProbe", "origin", a), 3));
            let img = self.p("GfxReflectionProbe", "reflectionImage", a);
            let img = self.asset("image", img);
            out.push(map(vec![("origin", origin), ("image", opt_str(img))]));
        }
        Value::List(out)
    }

    pub fn brush_models(&mut self) -> Value {
        let n = self.u("GfxWorld", "modelCount", self.h) as u64;
        let table = self.p("GfxWorld", "models", self.h);
        let es = size("GfxBrushModel");
        let mut out = Vec::new();
        for i in 0..if table != 0 { n } else { 0 } {
            let a = table + i * es;
            let b = self.fs(at("GfxBrushModel", "bounds", a), 6);
            out.push(map(vec![
                ("bounds", Value::List(vec![floats(b[..3].to_vec()), floats(b[3..].to_vec())])),
                ("surface_count", Value::Int(self.u("GfxBrushModel", "surfaceCount", a))),
                ("first_surface", Value::Int(self.u("GfxBrushModel", "startSurfIndex", a))),
            ]));
        }
        Value::List(out)
    }

    pub fn sun(&mut self) -> Value {
        let light = self.p("GfxWorld", "sunLight", self.h);
        let parse = at("GfxWorld", "sunParse", self.h);
        let raw = self.rd(parse, 64);
        let name: String = raw.iter().take_while(|&&c| c != 0).map(|&c| c as char).collect();
        let (dir, color) = if light != 0 {
            (floats(self.fs(at("GfxLight", "dir", light), 3)), floats(self.fs(at("GfxLight", "color", light), 3)))
        } else {
            (Value::Null, Value::Null)
        };
        map(vec![("name", Value::Str(name)), ("dir", dir), ("color", color)])
    }

    /// The map's primary lights (world.py primary_lights): ComWorld.primaryLights of the zone's com_map assets.
    pub fn primary_lights(&mut self) -> Value {
        const TYPES: [&str; 11] = [
            "none", "dir", "spot", "spot_square", "spot_round", "omni", "dir_shadowmap", "spot_shadowmap",
            "spot_square_shadowmap", "spot_round_shadowmap", "omni_shadowmap",
        ];
        let worlds: Vec<u64> = self.v.assets(Some("com_map"), None).into_iter().map(|a| a.2).collect();
        let mut out = Vec::new();
        for cw in worlds {
            let n = self.u("ComWorld", "primaryLightCount", cw) as u64;
            let table = self.p("ComWorld", "primaryLights", cw);
            let es = size("ComPrimaryLight");
            for i in 0..if table != 0 { n } else { 0 } {
                let a = table + i * es;
                let t = self.u("ComPrimaryLight", "type", a) as usize;
                let d = self.p("ComPrimaryLight", "defName", a);
                let mut m: Vec<(&str, Value)> = vec![(
                    "type",
                    Value::Str(TYPES.get(t).map(|s| s.to_string()).unwrap_or_else(|| format!("unknown_{t}"))),
                )];
                for (k, f) in [
                    ("can_use_shadow_map", "canUseShadowMap"),
                    ("exponent", "exponent"),
                    ("priority", "priority"),
                    ("cull_dist", "cullDist"),
                    ("use_cookie", "useCookie"),
                    ("shadowmap_volume", "shadowmapVolume"),
                ] {
                    m.push((k, Value::Int(self.u("ComPrimaryLight", f, a))));
                }
                for (k, f) in [("color", "color"), ("dir", "dir"), ("origin", "origin")] {
                    m.push((k, floats(self.fs(at("ComPrimaryLight", f, a), 3))));
                }
                for (k, f) in [
                    ("radius", "radius"),
                    ("cos_half_fov_outer", "cosHalfFovOuter"),
                    ("cos_half_fov_inner", "cosHalfFovInner"),
                    ("cos_half_fov_expanded", "cosHalfFovExpanded"),
                    ("rotation_limit", "rotationLimit"),
                    ("translation_limit", "translationLimit"),
                    ("mip_distance", "mipDistance"),
                    ("d_attenuation", "dAttenuation"),
                    ("roundness", "roundness"),
                ] {
                    m.push((k, Value::Float(self.fs(at("ComPrimaryLight", f, a), 1)[0])));
                }
                for (k, f) in [
                    ("diffuse_color", "diffuseColor"),
                    ("falloff", "falloff"),
                    ("angle", "angle"),
                    ("a_ab_b", "aAbB"),
                    ("cookie_control0", "cookieControl0"),
                    ("cookie_control1", "cookieControl1"),
                    ("cookie_control2", "cookieControl2"),
                ] {
                    m.push((k, floats(self.fs(at("ComPrimaryLight", f, a), 4))));
                }
                m.push(("def", opt_str(self.cstr(d))));
                out.push(map(m));
            }
        }
        Value::List(out)
    }

    /// The light grid (world.py light_grid; R_GetLightGridSampleEntryQuad 00A70B20, R_LightGridLookup 00A710B0,
    /// R_DecodeLightGridCoeffsWeighted 00A6EF30).
    pub fn light_grid(&mut self) -> Value {
        let lg = at("GfxWorld", "lightGrid", self.h);
        let u16s = |b: &[u8]| -> Vec<u16> { b.chunks(2).map(|c| u16::from_le_bytes([c[0], c[1]])).collect() };
        let mins = u16s(&self.rd(at("GfxLightGrid", "mins", lg), 6));
        let maxs = u16s(&self.rd(at("GfxLightGrid", "maxs", lg), 6));
        let offset = self.fs(at("GfxLightGrid", "offset", lg), 1)[0];
        let row_axis = self.u("GfxLightGrid", "rowAxis", lg) as usize;
        let col_axis = self.u("GfxLightGrid", "colAxis", lg) as usize;
        let n_entries = self.u("GfxLightGrid", "entryCount", lg) as usize;
        let entries_p = self.p("GfxLightGrid", "entries", lg);
        let raw_p = self.p("GfxLightGrid", "rawRowData", lg);
        let raw_n = self.u("GfxLightGrid", "rawRowDataSize", lg) as usize;
        let raw = if raw_p != 0 { self.rd(raw_p, raw_n) } else { vec![] };
        let rows = (maxs[row_axis] - mins[row_axis]) as usize + 1;
        let starts_p = self.p("GfxLightGrid", "rowDataStart", lg);
        let starts = u16s(&self.rd(starts_p, 2 * rows));
        let ent = if n_entries != 0 { self.rd(entries_p, 4 * n_entries) } else { vec![] };
        let mut points = Vec::new();
        for (r, &start) in starts.iter().enumerate() {
            if start == 0xFFFF {
                continue;
            }
            let mut o = 4 * start as usize;
            let h = u16s(&raw[o..o + 8]);
            let (col0, ncols, z0, nz) = (h[0] as u32, h[1] as u32, h[2] as u32, h[3]);
            let mut e = u32::from_le_bytes(raw[o + 8..o + 12].try_into().unwrap()) as usize;
            let wide = nz > 0xFF;
            o += 12;
            let mut col = col0;
            while col < col0 + ncols {
                let (run, count) = (raw[o] as u32, raw[o + 1] as u32);
                if count != 0 {
                    let zs = if wide { u16::from_le_bytes([raw[o + 2], raw[o + 3]]) as u32 } else { raw[o + 2] as u32 };
                    o += if wide { 4 } else { 3 };
                    for c in 0..run {
                        for k in 0..count {
                            let mut pos = [0u32; 3];
                            pos[row_axis] = mins[row_axis] as u32 + r as u32;
                            pos[col_axis] = col + c;
                            pos[2] = z0 + zs + k;
                            let ci = u16::from_le_bytes([ent[4 * e], ent[4 * e + 1]]);
                            let origin = [
                                32.0 * pos[0] as f64 - 131072.0,
                                32.0 * pos[1] as f64 - 131072.0,
                                64.0 * pos[2] as f64 - 131072.0 + offset,
                            ];
                            points.push(map(vec![
                                ("pos", Value::List(pos.iter().map(|&x| Value::Int(x as i128)).collect())),
                                ("origin", floats(origin)),
                                ("entry", Value::Int(e as i128)),
                                ("coeffs", Value::Int(ci as i128)),
                                ("primary_light", Value::Int(ent[4 * e + 2] as i128)),
                                ("visibility", Value::Int(ent[4 * e + 3] as i128)),
                            ]));
                            e += 1;
                        }
                    }
                } else {
                    o += 2;
                }
                col += run;
            }
        }
        let cp = self.p("GfxLightGrid", "coeffs", lg);
        let cn = self.u("GfxLightGrid", "coeffCount", lg) as usize;
        let mut coeffs = Vec::new();
        if cp != 0 {
            let raw_c = u16s(&self.rd(cp, size("GfxCompressedLightGridCoeffs") as usize * cn));
            for i in 0..cn {
                coeffs.push(Value::List(
                    (0..9)
                        .map(|k| floats((0..3).map(|c| raw_c[27 * i + 3 * k + c] as f64 / 65535.0 * 32.0 - 16.0)))
                        .collect(),
                ));
            }
        }
        let ints = |v: &[u16]| Value::List(v.iter().map(|&x| Value::Int(x as i128)).collect());
        map(vec![
            ("sun_primary_light", Value::Int(self.u("GfxLightGrid", "sunPrimaryLightIndex", lg))),
            ("offset", Value::Float(offset)),
            ("row_axis", Value::Int(row_axis as i128)),
            ("col_axis", Value::Int(col_axis as i128)),
            ("mins", ints(&mins)),
            ("maxs", ints(&maxs)),
            ("entry_count", Value::Int(n_entries as i128)),
            ("color_count", Value::Int(self.u("GfxLightGrid", "colorCount", lg))),
            ("points", Value::List(points)),
            ("coeffs", Value::List(coeffs)),
        ])
    }

    /// Everything but the surfaces (world.py read() without them).
    pub fn header(&mut self) -> Value {
        let mins = self.fs(at("GfxWorld", "mins", self.h), 3);
        let maxs = self.fs(at("GfxWorld", "maxs", self.h), 3);
        let base = self.p("GfxWorld", "baseName", self.h);
        let sky = self.p("GfxWorld", "skyBoxModel", self.h);
        map(vec![
            ("name", opt_str(self.name())),
            ("base_name", opt_str(self.cstr(base))),
            ("sky", opt_str(self.cstr(sky))),
            ("bounds", Value::List(vec![floats(mins), floats(maxs)])),
            ("sun", self.sun()),
            ("lightmaps", self.lightmaps()),
            ("reflection_probes", self.reflection_probes()),
            ("brush_models", self.brush_models()),
            ("static_models", self.static_models()),
            ("primary_lights", self.primary_lights()),
            ("light_grid", self.light_grid()),
        ])
    }
}
