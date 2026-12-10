//! Materials as a neutral description: a port of tools/assets/material.py, value for value
//! (tests/assets/test_materials.py compares them). docs/assets/materials.md has every rule and the code it comes from.

use crate::layouts_gen::Ty;
use crate::view::{Value, View, field, struct_id, ty};

/// R_HashString (server 00A2A710) with seed 0: hash = (c | 0x20) ^ hash * 33 over the bytes (case-insensitive).
pub fn name_hash(name: &str) -> u32 {
    name.chars().fold(0u32, |h, c| ((c as u32 & 0xFF) | 0x20) ^ h.wrapping_mul(33))
}

/// The names behind the texture name hashes: material.py TEXTURE_NAMES (where they come from is documented there).
pub const TEXTURE_NAMES: &[&str] = &[
    "AddMap", "AlphaMap", "ao_map", "Blip_Mask", "BlockNoise", "Camo_Detail_Map", "CausticsPadded", "Color_Map",
    "colorDetailMap", "colorMap", "colorMap1", "colorMap2", "colorMap2d", "CompassMap", "controlMap",
    "customReflectionMap", "Detail_Map", "detailMap", "Diffuse", "Diffuse_Map", "DiffuseMap", "DpadTexture",
    "Ember", "FontTextutre", "gloss_map", "Glow_Map", "Grain_Map", "GridTexture", "GrimeMap", "Heart_Rate_Image",
    "Heat_Map", "Hologram_Diffuse", "Image", "Layer1Map", "Layer2Map", "Layer3Map", "Layer3Map_Off", "Layer4Map",
    "Lookup", "Lookup2", "LookupMap", "Macro_AO_Mix_Map", "macro_normal_map", "Macro_NormalMap", "Mask", "maskMap",
    "Micro_1_ColorMap", "Micro_1_NormalMap", "Micro_2_ColorMap", "Micro_2_NormalMap", "micro_normal_map", "Noise",
    "Noise_Texture", "noiseMap", "Normal_Detail_Map", "Normal_Map", "NormalDetailMap", "normalMap", "normalMap00",
    "normalMap01", "normalMap1", "normalMap2", "normalMapHi", "normalMapLo", "occlusionMap", "Overlay_Map",
    "radiantDiffuseMap", "Reflection_Map", "Reflection_Mask", "Reveal_Map", "RevealMap", "RimLightingMask",
    "Scanline", "shoreMap", "SparkleMap", "Specular_Color_Map", "Specular_Gloss_Map", "Specular_Map",
    "SpecularAndGloss", "SpecularGlossMap", "specularMap", "specularMap1", "specularMap2", "SpriteMap", "Static",
    "Static_Noise_Map", "StaticMap", "Surface_Normal_Map", "Thermal_Gradient", "Thermal_Map", "ThermalMapMask",
    "TickMarkMaterial", "Tile", "WarpMap", "Weapon_Normal_Map", "Weapon_Specular_Map", "Wireframe", "ZBuffer_Map",
];

/// Full names of constants whose stored name is cut at 12 characters: material.py CONSTANT_NAMES.
pub const CONSTANT_NAMES: &[&str] = &[
    "alphaDissolveParms", "AngularVelocityScale", "AO_Diffuse_Adj", "BackgroundColor", "BackgroundNoise",
    "BakedLightingIntensity", "BloodBrightness", "BloodIntensity", "cloudsFeather", "cloudsHeights",
    "cloudsUVMad1", "cloudsUVMad2", "cloudsUVMul1", "cloudsUVMul2", "Color_Map_Noise", "Color_Map_Scale",
    "Color_Map_Size_Scale", "colorDetailScale", "colorObjMaxBaseBlend", "colorObjMinBaseBlend",
    "customLightmapShadowColor", "customReflectionProbeScale", "DarkenAmount", "Detail_Amount",
    "Detail_Normal_Tile", "Diffuse_Normal_Height", "Diffuse_Normal_Height_Facing", "DispersionAmount",
    "DistortAmount", "distortionScale", "DistortionSpeed", "Edge_Color_Multiplier", "EdgeHarshness",
    "EdgeIntensity", "Ember_Direction", "Ember_Intensity", "Emissive_Amount", "Emissive_Amount_Off",
    "EnemiesColor", "eyeOffsetParms", "Fade_Distance", "falloffBeginColor", "FalloffBoost", "falloffEndColor",
    "falloffParms", "FalloffPower", "featherParms", "Fill_Direction", "Fill_Direction2", "FlareIntensity",
    "FlattenEdges", "Flicker_Seed", "Flicker_Speed", "Gloss_Amount", "Glow_Alt_Color", "Glow_Falloff",
    "GradientColor", "Grain_Amount", "Heart_Rate_Offset", "Heart_Rate_Scale", "Heat_Direction",
    "Heat_Intensity", "Highlight_1_Brightness", "Highlight_1_Sharpness", "Highlight_2_Brightness",
    "Highlight_2_Sharpness", "Highlight_2_Size", "Hightlight_1_Size", "Layer1Offset", "Layer1Origin",
    "Layer1Rotation", "Layer1Scroll", "Layer2Offset", "Layer2Origin", "Layer2Rotation", "Layer2Scroll",
    "Layer3Offset", "Layer3Origin", "Layer3Rotation", "Layer3Scroll", "Layer4Offset", "Layer4Origin",
    "Layer4Rotation", "Layer4Scroll", "Macro_Height", "macro_normal_intensity", "MaxFlickerColor",
    "Maximum_Distance", "MaxPulseDepth", "MaxResolution", "Micro_1_Height", "Micro_1_Scale", "Micro_2_Height",
    "Micro_2_Scale", "micro_normal_intensity", "micro_tile_amt", "Midlayer_Depth", "Min_Player_Intensity",
    "MinFlickerColor", "MinResolution", "MinVelocityFraction", "MomentumColor", "NegativeColor",
    "Normal_Detail_Height", "Normal_Detail_Scale", "Normal_Map_Size_Scale", "Normal_Variance_Scale",
    "NormalHeight", "normalScaleLoHi", "normalUVcontrol0", "normalUVcontrol2", "normalUVcontrol3",
    "normalUVscroll_0123", "occlusionAmount", "occlusionAmount1", "occlusionAmount2", "Outline_Lookup_Scale",
    "OverallAmount", "OverallBrightness", "Overlay_Color", "Player_Color_Multiplier", "Player_Lookup_Scale",
    "PositiveColor", "Pulse_Color_Multiplier", "Pulse_Lookup_Scale", "PulseInterval", "Reflection_Amount",
    "Reflection_Blur", "ReflectionAmount", "Reticle_Alt_Color", "Reticle_Color", "ScanlineColor",
    "ScanlineIntensity", "ScanlineOffset", "ScanlinePower", "ScanlineSpeed", "ScatterAmount", "shoreUVcontrol",
    "skyBoxCloudWeights", "skyBoxRotationSize", "skyColorParms", "SparkleBrightness", "SparkleDensity",
    "SparklePower", "SparkleProbeAmount", "SparkleScale", "SparkleSpecAmount", "SpecGloss_Map_Size_Scale",
    "Specular_Amount", "Specular_Decay_Threshold", "SpecularAmount", "spotLightWeight", "Static_amount",
    "StaticAmount", "StaticLookupSpeed", "StaticLookupX", "TearLookupMaxX", "TearLookupMinX", "TearLookupSpeed",
    "TearMultiplier", "TickMarkColorAndHarshness", "treeCanopyLightingParms", "treeCanopyScatterColor",
    "treeCanopySwayParms", "VelocityScale", "VignetteMultiplier", "VignettePower", "WashoutMultiply",
    "waterColorDeepDelta", "waterColorDeepScatterDelta", "waterColorShallow", "waterColorShallowScatter",
    "waterControlVar0", "waterControlVar1", "waterHiNormalScroll", "waterLoNormalScroll",
    "waterNormalPositionScale", "waterNormalScale", "waterNormalScrollSpeed", "whiteWaterColor",
    "whiteWaterMaskScale01", "whiteWaterMaskScale23", "whiteWaterMaskScroll01", "whiteWaterMaskScroll23",
    "whiteWaterNoiseScale", "whiteWaterNoiseScroll",
];

pub fn constant_name(h: u32) -> Option<&'static str> {
    CONSTANT_NAMES.iter().rev().find(|n| name_hash(n) == h).copied()
}

pub fn texture_name(h: u32) -> Option<&'static str> {
    TEXTURE_NAMES.iter().rev().find(|n| name_hash(n) == h).copied()
}

/// MaterialTechniqueType (server enum TECHNIQUE_*)
pub const TECHNIQUES: [&str; 36] = [
    "depth_prepass", "build_shadowmap_depth", "unlit", "emissive", "lit", "lit_sun", "lit_sun_shadow", "lit_spot",
    "lit_spot_shadow", "lit_spot_square", "lit_spot_square_shadow", "lit_spot_round", "lit_spot_round_shadow",
    "lit_omni", "lit_omni_shadow", "lit_dlight_glight", "lit_sun_dlight_glight", "lit_sun_shadow_dlight_glight",
    "lit_spot_dlight_glight", "lit_spot_shadow_dlight_glight", "lit_spot_square_dlight_glight",
    "lit_spot_square_shadow_dlight_glight", "lit_spot_round_dlight_glight", "lit_spot_round_shadow_dlight_glight",
    "lit_omni_dlight_glight", "lit_omni_shadow_dlight_glight", "light_spot", "light_omni", "fakelight_normal",
    "fakelight_view", "sunlight_preview", "case_texture", "wireframe_solid", "wireframe_shaded", "debug_bumpmap",
    "debug_performance",
];

const BLEND: &[&str] = &["disabled", "zero", "one", "src_color", "inv_src_color", "src_alpha", "inv_src_alpha",
    "dest_alpha", "inv_dest_alpha", "dest_color", "inv_dest_color"];
const BLEND_OP: &[&str] = &["disabled", "add", "subtract", "rev_subtract", "min", "max"];
const CULL: &[&str] = &["none", "none", "back", "front"];
const DEPTH_TEST: &[&str] = &["always", "less", "equal", "less_equal"];
const STENCIL_OP: &[&str] = &["keep", "zero", "replace", "incr_sat", "decr_sat", "invert", "incr", "decr"];
const STENCIL_FUNC: &[&str] = &["never", "less", "equal", "less_equal", "greater", "not_equal", "greater_equal", "always"];
const FILTER: &[&str] = &["none", "nearest", "linear", "aniso2x", "aniso4x", "compare", "filter6", "filter7"];
const MIPMAP: &[&str] = &["disabled", "nearest", "linear", "mip3"];

fn enum_name(table: &[&str], i: u32) -> Value {
    Value::Str(table.get(i as usize).map(|s| s.to_string()).unwrap_or_else(|| format!("unknown_{i}")))
}

fn semantic(i: u32) -> Value {
    Value::Str(match i {
        0 => "2d".into(),
        1 => "function".into(),
        2 => "color_map".into(),
        5 => "normal_map".into(),
        8 => "specular_map".into(),
        10 => "occlusion_map".into(),
        28 => "throw_map".into(),
        12..=27 => format!("color{}_map", i - 12),
        _ => format!("unknown_{i}"),
    })
}

fn map(pairs: Vec<(&str, Value)>) -> Value {
    Value::Map(pairs.into_iter().map(|(k, v)| (k.to_string(), v)).collect())
}

fn bools(v: impl IntoIterator<Item = bool>) -> Value {
    Value::List(v.into_iter().map(Value::Bool).collect())
}

/// A sampler state byte: filter bits 0-2, mip filter bits 3-4, clamp U/V/W bits 5-7 (material.py sampler_state).
pub fn sampler_state(b: u32) -> Value {
    map(vec![
        ("filter", enum_name(FILTER, b & 7)),
        ("mipmap", enum_name(MIPMAP, (b >> 3) & 3)),
        ("clamp", bools([b & 0x20 != 0, b & 0x40 != 0, b & 0x80 != 0])),
    ])
}

/// GfxStateBits.loadBits decoded field by field (material.py state_bits).
pub fn state_bits(b0: u32, b1: u32) -> Value {
    let stencil = if b1 & 0xC0 != 0 {
        let face = |s: u32| {
            map(vec![
                ("pass", enum_name(STENCIL_OP, (b1 >> s) & 7)),
                ("fail", enum_name(STENCIL_OP, (b1 >> (s + 3)) & 7)),
                ("zfail", enum_name(STENCIL_OP, (b1 >> (s + 6)) & 7)),
                ("func", enum_name(STENCIL_FUNC, (b1 >> (s + 9)) & 7)),
            ])
        };
        map(vec![
            ("front", Value::Bool(b1 & 0x40 != 0)),
            ("back", Value::Bool(b1 & 0x80 != 0)),
            ("front_ops", face(8)),
            ("back_ops", face(20)),
        ])
    } else {
        Value::Null
    };
    let blend = |s: u32| {
        Value::List(vec![
            enum_name(BLEND, (b0 >> s) & 15),
            enum_name(BLEND, (b0 >> (s + 4)) & 15),
            enum_name(BLEND_OP, (b0 >> (s + 8)) & 7),
        ])
    };
    map(vec![
        ("blend_rgb", blend(0)),
        ("blend_alpha", blend(16)),
        (
            "alpha_test",
            if b0 & 0x800 != 0 {
                Value::Null
            } else {
                Value::Str(if b0 & 0x1000 != 0 { "ge_128" } else { "gt_0" }.into())
            },
        ),
        ("cull", enum_name(CULL, (b0 >> 14) & 3)),
        ("color_write", bools([b0 & 0x0800_0000 != 0, b0 & 0x1000_0000 != 0])),
        ("wireframe", Value::Bool(b0 & 0x8000_0000 != 0)),
        ("depth_write", Value::Bool(b1 & 1 != 0)),
        ("depth_test", if b1 & 2 != 0 { Value::Null } else { enum_name(DEPTH_TEST, (b1 >> 2) & 3) }),
        ("polygon_offset", Value::Int(((b1 >> 4) & 3) as i128)),
        ("stencil", stencil),
        ("load_bits", Value::List(vec![Value::Int(b0 as i128), Value::Int(b1 as i128)])),
    ])
}

/// The layers a lit technique set's name gives (material.py layers): [{index, blend, maps {kind: texture},
/// gloss_in_color_alpha}], or null for a set not named that way.
pub fn layers(technique_set: Option<&str>) -> Value {
    let Some(name) = technique_set else { return Value::Null };
    let parts: Vec<&str> = name.trim_start_matches(',').split('_').collect();
    let Some(lit) = parts.iter().position(|&p| p == "lit") else { return Value::Null };
    if parts.get(lit + 1) != Some(&"sm") {
        return Value::Null;
    }
    let blend = |c: u8| match c {
        b'r' => Some("replace"),
        b'b' => Some("blend"),
        b't' => Some("alpha_test"),
        b'a' => Some("add"),
        b'm' => Some("multiply"),
        _ => None,
    };
    let kind = |c: u8| match c {
        b'c' => Some(("color", Some("colorMap"))),
        b'd' => Some(("detail", Some("detailMap"))),
        b'n' => Some(("normal", Some("normalMap"))),
        b's' => Some(("specular", Some("specularMap"))),
        b'x' => Some(("gloss_in_color_alpha", None)),
        b'o' => Some(("occlusion", Some("occlusionMap"))),
        _ => None,
    };
    let mut out = Vec::new();
    for tok in &parts[lit + 2..] {
        let b = tok.as_bytes();
        if b.len() < 2 || blend(b[0]).is_none() || !b[1].is_ascii_digit() {
            continue;
        }
        let k = (b[1] - b'0') as usize;
        let pairs: Vec<&[u8]> = b[2..].chunks(2).collect();
        let ok = |p: &&[u8]| p.len() == 2 && kind(p[0]).is_some() && p[1].is_ascii_digit() && (p[1] - b'0') as usize == k;
        if k != out.len() || !pairs.iter().all(ok) {
            return Value::Null;
        }
        let mut maps = Vec::new();
        let mut gloss = false;
        for p in &pairs {
            match kind(p[0]).unwrap() {
                (_, None) => gloss = true,
                (kname, Some(tex)) => {
                    let t = if k > 0 { format!("{tex}{k}") } else { tex.to_string() };
                    match maps.iter_mut().find(|(n, _): &&mut (String, Value)| n == kname) {
                        Some(e) => e.1 = Value::Str(t),
                        None => maps.push((kname.to_string(), Value::Str(t))),
                    }
                }
            }
        }
        out.push(map(vec![
            ("index", Value::Int(k as i128)),
            ("blend", Value::Str(blend(b[0]).unwrap().into())),
            ("maps", Value::Map(maps)),
            ("gloss_in_color_alpha", Value::Bool(gloss)),
        ]));
    }
    if out.is_empty() { Value::Null } else { Value::List(out) }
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

pub struct Material<'v, 'z> {
    pub v: &'v mut View<'z>,
    pub h: u64,
}

impl<'v, 'z> Material<'v, 'z> {
    pub fn new(v: &'v mut View<'z>, h: u64) -> Self {
        Material { v, h }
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

    fn u32at(&mut self, a: u64) -> u32 {
        u32::from_le_bytes(self.rd(a, 4).try_into().unwrap())
    }

    fn cstr(&mut self, p: u64) -> Option<String> {
        (p != 0).then(|| crate::zone::cstr(self.v.mem, p).iter().map(|&c| c as char).collect())
    }

    pub fn name(&mut self) -> Option<String> {
        let p = self.p("MaterialInfo", "name", at("Material", "info", self.h));
        self.cstr(p)
    }

    pub fn textures(&mut self) -> Value {
        let n = self.u("Material", "textureCount", self.h) as u64;
        let table = self.p("Material", "textureTable", self.h);
        let mut out = Vec::new();
        for i in 0..if table != 0 { n } else { 0 } {
            let a = table + i * size("MaterialTextureDef");
            let h = self.u("MaterialTextureDef", "nameHash", a) as u32;
            let image = self.p("MaterialTextureDef", "image", a);
            let ch = |x: i128| Value::Str(((x & 0xFF) as u8 as char).to_string());
            let start = ch(self.u("MaterialTextureDef", "nameStart", a));
            let end = ch(self.u("MaterialTextureDef", "nameEnd", a));
            let sem = semantic(self.u("MaterialTextureDef", "semantic", a) as u32);
            let sampler = sampler_state(self.u("MaterialTextureDef", "samplerState", a) as u32);
            let mature = Value::Bool(self.u("MaterialTextureDef", "isMatureContent", a) != 0);
            let image = opt_str(self.v.asset_ref_name("image", image));
            out.push(map(vec![
                ("name", opt_str(texture_name(h).map(String::from))),
                ("hash", Value::Int(h as i128)),
                ("name_start", start),
                ("name_end", end),
                ("semantic", sem),
                ("sampler", sampler),
                ("mature", mature),
                ("image", image),
            ]));
        }
        Value::List(out)
    }

    pub fn constants(&mut self) -> Value {
        let n = self.u("Material", "constantCount", self.h) as u64;
        let table = self.p("Material", "constantTable", self.h);
        let mut out = Vec::new();
        for i in 0..if table != 0 { n } else { 0 } {
            let a = table + i * size("MaterialConstantDef");
            let raw = self.rd(at("MaterialConstantDef", "name", a), 12);
            let name: String = raw.iter().take_while(|&&c| c != 0).map(|&c| c as char).collect();
            let h = self.u("MaterialConstantDef", "nameHash", a);
            let lit = self.rd(at("MaterialConstantDef", "literal", a), 16);
            let value = lit.chunks(4).map(|c| Value::Float(f32::from_le_bytes(c.try_into().unwrap()) as f64)).collect();
            // the hash ignores case: the material's own spelling for the 12 characters it keeps, the table's after
            let full = if name.chars().count() == 12 {
                opt_str(constant_name(h as u32).map(|f| format!("{name}{}", &f[12..])))
            } else {
                Value::Str(name.clone())
            };
            out.push(map(vec![
                ("name", full),
                ("stored_name", Value::Str(name)),
                ("hash", Value::Int(h)),
                ("value", Value::List(value)),
            ]));
        }
        Value::List(out)
    }

    pub fn technique_set(&mut self) -> u64 {
        self.p("Material", "techniqueSet", self.h)
    }

    /// Per technique type the technique and its passes; null when the technique set is a stub (or absent).
    pub fn techniques(&mut self) -> Value {
        let ts = self.technique_set();
        if ts == 0 {
            return Value::Null;
        }
        let tsn = self.p("MaterialTechniqueSet", "name", ts);
        if self.cstr(tsn).is_none_or(|n| n.starts_with(',')) {
            return Value::Null;
        }
        let entries = self.rd(at("Material", "stateBitsEntry", self.h), 36);
        let sb_table = self.p("Material", "stateBitsTable", self.h);
        let sb_count = self.u("Material", "stateBitsCount", self.h) as u64;
        let techs = at("MaterialTechniqueSet", "techniques", ts);
        let mut out = Vec::new();
        for (ti, tname) in TECHNIQUES.iter().enumerate() {
            let t = self.v.mem.q(techs + 8 * ti as u64);
            if t == 0 {
                continue;
            }
            let pa = at("MaterialTechnique", "passArray", t);
            let mut passes = Vec::new();
            for pi in 0..self.u("MaterialTechnique", "passCount", t) as u64 {
                let p = pa + pi * size("MaterialPass");
                let k = entries[ti] as u64 + pi;
                let bits = if entries[ti] != 0xFF && sb_table != 0 && k < sb_count {
                    let a = at("GfxStateBits", "loadBits", sb_table + k * size("GfxStateBits"));
                    let (b0, b1) = (self.u32at(a), self.u32at(a + 4));
                    state_bits(b0, b1)
                } else {
                    Value::Null
                };
                let mut pass = vec![("state".to_string(), bits)];
                if let Value::Map(args) = self.pass_args(p) {
                    pass.extend(args);
                }
                passes.push(Value::Map(pass));
            }
            let name = self.p("MaterialTechnique", "name", t);
            let name = opt_str(self.cstr(name));
            let flags = Value::Int(self.u("MaterialTechnique", "flags", t));
            out.push((tname.to_string(), map(vec![("name", name), ("flags", flags), ("passes", Value::List(passes))])));
        }
        Value::Map(out)
    }

    /// The material textures and constants a pass's shaders read (argument types 0, 2 and 6, by name hash) and the
    /// code textures (type 4) by index (material.py pass_args).
    pub fn pass_args(&mut self, p: u64) -> Value {
        let count: i128 = ["perPrimArgCount", "perObjArgCount", "stableArgCount"]
            .iter()
            .map(|f| self.u("MaterialPass", f, p))
            .sum();
        let args = self.p("MaterialPass", "args", p);
        let es = size("MaterialShaderArgument");
        let (mut tex, mut code, mut vc, mut pc) = (vec![], vec![], vec![], vec![]);
        for i in 0..if args != 0 { count as u64 } else { 0 } {
            let a = args + i * es;
            let b = self.rd(a, 4);
            let (typ, loc) = (u16::from_le_bytes([b[0], b[1]]), u16::from_le_bytes([b[2], b[3]]));
            let u = self.u32at(a + 8);
            match typ {
                2 => tex.push(map(vec![
                    ("name", opt_str(texture_name(u).map(String::from))),
                    ("hash", Value::Int(u as i128)),
                    ("texture", Value::Int((loc & 0xFF) as i128)),
                    ("sampler", Value::Int((loc >> 8) as i128)),
                ])),
                4 => code.push(map(vec![
                    ("code", Value::Int(u as i128)),
                    ("texture", Value::Int((loc & 0xFF) as i128)),
                    ("sampler", Value::Int((loc >> 8) as i128)),
                ])),
                0 => vc.push(Value::Int(u as i128)),
                6 => pc.push(Value::Int(u as i128)),
                _ => {}
            }
        }
        map(vec![
            ("textures", Value::List(tex)),
            ("code_textures", Value::List(code)),
            ("vertex_constants", Value::List(vc)),
            ("pixel_constants", Value::List(pc)),
        ])
    }

    pub fn read(&mut self) -> Value {
        let name = self.name();
        if name.as_deref().is_none_or(|n| n.starts_with(',')) {
            return map(vec![("name", opt_str(name)), ("stub", Value::Bool(true))]);
        }
        let info = at("Material", "info", self.h);
        let ts = self.technique_set();
        let mut out = vec![("name", opt_str(name))];
        out.push(("game_flags", Value::Int(self.u("MaterialInfo", "gameFlags", info))));
        out.push(("sort_key", Value::Int(self.u("MaterialInfo", "sortKey", info))));
        let atlas = vec![
            Value::Int(self.u("MaterialInfo", "textureAtlasRowCount", info)),
            Value::Int(self.u("MaterialInfo", "textureAtlasColumnCount", info)),
        ];
        out.push(("atlas", Value::List(atlas)));
        out.push(("surface_type_bits", Value::Int(self.u("MaterialInfo", "surfaceTypeBits", info))));
        out.push(("surface_flags", Value::Int(self.u("MaterialInfo", "surfaceFlags", info) & 0xFFFF_FFFF)));
        out.push(("contents", Value::Int(self.u("MaterialInfo", "contents", info) & 0xFFFF_FFFF)));
        out.push(("state_flags", Value::Int(self.u("Material", "stateFlags", self.h))));
        out.push(("camera_region", Value::Int(self.u("Material", "cameraRegion", self.h))));
        let tsn = if ts != 0 { self.p("MaterialTechniqueSet", "name", ts) } else { 0 };
        let tsname = self.cstr(tsn);
        out.push(("technique_set", opt_str(tsname.clone())));
        out.push(("layers", layers(tsname.as_deref())));
        out.push(("textures", self.textures()));
        out.push(("constants", self.constants()));
        out.push(("techniques", self.techniques()));
        map(out)
    }
}
