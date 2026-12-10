#!/usr/bin/env python3
"""Materials as a neutral description: the reference reader the Forge importer ports (docs/assets/materials.md has
every rule and the code it comes from).

    python3 tools/assets/material.py <t6mp_msstore exe> <zone.ff> [--name mc/mtl_weightstand] [--check]

Reads a Material loaded by the translated loaders (tools/assets/loaders/load.py) through the Store's layouts and gives
its name, flags, technique set, textures (named, with their semantic, image and sampler state), constants, and per
technique type the technique's name and passes: the decoded state bits and which textures and constants each pass's
shaders read. A material whose name starts with ',' is a stub the game resolves by name from another zone
(DB_LinkXAssetEntry); so is a technique set whose name starts with ','. Their contents are not in this zone.

--check runs check() on every material in the zone and prints what it measured.
"""
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent / 'loaders'))


def name_hash(name):
    """R_HashString (server 00A2A710) with seed 0: hash = (c | 0x20) ^ hash * 33 over the bytes. The OR makes it
    case-insensitive (and folds a few punctuation characters together)."""
    h = 0
    for c in name.encode('latin-1'):
        h = ((c | 0x20) ^ (h * 33)) & 0xFFFFFFFF
    return h


# The names behind MaterialTextureDef.nameHash and MaterialShaderArgument.u.nameHash. The zones keep only the hash
# and the name's first and last characters; these are the resource names in the techniques' compiled shaders (DXBC
# RDEF chunk) with "Sampler" removed (colorMapSampler1 -> colorMap1), which is what the material compiler hashed.
# Two are not spelled that way in any shader of the zones checked (occMap, baseLut2D bind them) and were found by
# hashing candidates: occlusionMap, colorMap2d. Materials spell some names with different case (ColorMap, colorMap);
# the hash can't tell them apart, so the name given is one spelling and nameStart/nameEnd keep the material's own
# first and last characters. These 98 names cover every texture of every material in common_mp, patch_mp,
# common_patch_mp, code_post_gfx_mp and mp_hijacked; tests/assets/test_materials.py checks each against its hash and
# both stored characters.
TEXTURE_NAMES = [
    'AddMap', 'AlphaMap', 'ao_map', 'Blip_Mask', 'BlockNoise', 'Camo_Detail_Map', 'CausticsPadded', 'Color_Map',
    'colorDetailMap', 'colorMap', 'colorMap1', 'colorMap2', 'colorMap2d', 'CompassMap', 'controlMap',
    'customReflectionMap', 'Detail_Map', 'detailMap', 'Diffuse', 'Diffuse_Map', 'DiffuseMap', 'DpadTexture',
    'Ember', 'FontTextutre', 'gloss_map', 'Glow_Map', 'Grain_Map', 'GridTexture', 'GrimeMap', 'Heart_Rate_Image',
    'Heat_Map', 'Hologram_Diffuse', 'Image', 'Layer1Map', 'Layer2Map', 'Layer3Map', 'Layer3Map_Off', 'Layer4Map',
    'Lookup', 'Lookup2', 'LookupMap', 'Macro_AO_Mix_Map', 'macro_normal_map', 'Macro_NormalMap', 'Mask', 'maskMap',
    'Micro_1_ColorMap', 'Micro_1_NormalMap', 'Micro_2_ColorMap', 'Micro_2_NormalMap', 'micro_normal_map', 'Noise',
    'Noise_Texture', 'noiseMap', 'Normal_Detail_Map', 'Normal_Map', 'NormalDetailMap', 'normalMap', 'normalMap00',
    'normalMap01', 'normalMap1', 'normalMap2', 'normalMapHi', 'normalMapLo', 'occlusionMap', 'Overlay_Map',
    'radiantDiffuseMap', 'Reflection_Map', 'Reflection_Mask', 'Reveal_Map', 'RevealMap', 'RimLightingMask',
    'Scanline', 'shoreMap', 'SparkleMap', 'Specular_Color_Map', 'Specular_Gloss_Map', 'Specular_Map',
    'SpecularAndGloss', 'SpecularGlossMap', 'specularMap', 'specularMap1', 'specularMap2', 'SpriteMap', 'Static',
    'Static_Noise_Map', 'StaticMap', 'Surface_Normal_Map', 'Thermal_Gradient', 'Thermal_Map', 'ThermalMapMask',
    'TickMarkMaterial', 'Tile', 'WarpMap', 'Weapon_Normal_Map', 'Weapon_Specular_Map', 'Wireframe', 'ZBuffer_Map',
]
TEXTURE_NAME = {name_hash(n): n for n in TEXTURE_NAMES}

# The full names of material constants whose stored name is cut at 12 characters (MaterialConstantDef.name has no
# room for more): the techniques' shader constant-buffer variable names (RDEF), matched by hash. Two no shader in the
# zones declares were found by hashing candidates (occlusionAmount1, occlusionAmount2). They cover every such
# constant in the five zones the texture names come from.
CONSTANT_NAMES = [
    'alphaDissolveParms', 'AngularVelocityScale', 'AO_Diffuse_Adj', 'BackgroundColor', 'BackgroundNoise',
    'BakedLightingIntensity', 'BloodBrightness', 'BloodIntensity', 'cloudsFeather', 'cloudsHeights', 'cloudsUVMad1',
    'cloudsUVMad2', 'cloudsUVMul1', 'cloudsUVMul2', 'Color_Map_Noise', 'Color_Map_Scale', 'Color_Map_Size_Scale',
    'colorDetailScale', 'colorObjMaxBaseBlend', 'colorObjMinBaseBlend', 'customLightmapShadowColor',
    'customReflectionProbeScale', 'DarkenAmount', 'Detail_Amount', 'Detail_Normal_Tile', 'Diffuse_Normal_Height',
    'Diffuse_Normal_Height_Facing', 'DispersionAmount', 'DistortAmount', 'distortionScale', 'DistortionSpeed',
    'Edge_Color_Multiplier', 'EdgeHarshness', 'EdgeIntensity', 'Ember_Direction', 'Ember_Intensity',
    'Emissive_Amount', 'Emissive_Amount_Off', 'EnemiesColor', 'eyeOffsetParms', 'Fade_Distance',
    'falloffBeginColor', 'FalloffBoost', 'falloffEndColor', 'falloffParms', 'FalloffPower', 'featherParms',
    'Fill_Direction', 'Fill_Direction2', 'FlareIntensity', 'FlattenEdges', 'Flicker_Seed', 'Flicker_Speed',
    'Gloss_Amount', 'Glow_Alt_Color', 'Glow_Falloff', 'GradientColor', 'Grain_Amount', 'Heart_Rate_Offset',
    'Heart_Rate_Scale', 'Heat_Direction', 'Heat_Intensity', 'Highlight_1_Brightness', 'Highlight_1_Sharpness',
    'Highlight_2_Brightness', 'Highlight_2_Sharpness', 'Highlight_2_Size', 'Hightlight_1_Size', 'Layer1Offset',
    'Layer1Origin', 'Layer1Rotation', 'Layer1Scroll', 'Layer2Offset', 'Layer2Origin', 'Layer2Rotation',
    'Layer2Scroll', 'Layer3Offset', 'Layer3Origin', 'Layer3Rotation', 'Layer3Scroll', 'Layer4Offset',
    'Layer4Origin', 'Layer4Rotation', 'Layer4Scroll', 'Macro_Height', 'macro_normal_intensity', 'MaxFlickerColor',
    'Maximum_Distance', 'MaxPulseDepth', 'MaxResolution', 'Micro_1_Height', 'Micro_1_Scale', 'Micro_2_Height',
    'Micro_2_Scale', 'micro_normal_intensity', 'micro_tile_amt', 'Midlayer_Depth', 'Min_Player_Intensity',
    'MinFlickerColor', 'MinResolution', 'MinVelocityFraction', 'MomentumColor', 'NegativeColor',
    'Normal_Detail_Height', 'Normal_Detail_Scale', 'Normal_Map_Size_Scale', 'Normal_Variance_Scale', 'NormalHeight',
    'normalScaleLoHi', 'normalUVcontrol0', 'normalUVcontrol2', 'normalUVcontrol3', 'normalUVscroll_0123',
    'occlusionAmount', 'occlusionAmount1', 'occlusionAmount2', 'Outline_Lookup_Scale', 'OverallAmount',
    'OverallBrightness', 'Overlay_Color', 'Player_Color_Multiplier', 'Player_Lookup_Scale', 'PositiveColor',
    'Pulse_Color_Multiplier', 'Pulse_Lookup_Scale', 'PulseInterval', 'Reflection_Amount', 'Reflection_Blur',
    'ReflectionAmount', 'Reticle_Alt_Color', 'Reticle_Color', 'ScanlineColor', 'ScanlineIntensity',
    'ScanlineOffset', 'ScanlinePower', 'ScanlineSpeed', 'ScatterAmount', 'shoreUVcontrol', 'skyBoxCloudWeights',
    'skyBoxRotationSize', 'skyColorParms', 'SparkleBrightness', 'SparkleDensity', 'SparklePower',
    'SparkleProbeAmount', 'SparkleScale', 'SparkleSpecAmount', 'SpecGloss_Map_Size_Scale', 'Specular_Amount',
    'Specular_Decay_Threshold', 'SpecularAmount', 'spotLightWeight', 'Static_amount', 'StaticAmount',
    'StaticLookupSpeed', 'StaticLookupX', 'TearLookupMaxX', 'TearLookupMinX', 'TearLookupSpeed', 'TearMultiplier',
    'TickMarkColorAndHarshness', 'treeCanopyLightingParms', 'treeCanopyScatterColor', 'treeCanopySwayParms',
    'VelocityScale', 'VignetteMultiplier', 'VignettePower', 'WashoutMultiply', 'waterColorDeepDelta',
    'waterColorDeepScatterDelta', 'waterColorShallow', 'waterColorShallowScatter', 'waterControlVar0',
    'waterControlVar1', 'waterHiNormalScroll', 'waterLoNormalScroll', 'waterNormalPositionScale',
    'waterNormalScale', 'waterNormalScrollSpeed', 'whiteWaterColor', 'whiteWaterMaskScale01',
    'whiteWaterMaskScale23', 'whiteWaterMaskScroll01', 'whiteWaterMaskScroll23', 'whiteWaterNoiseScale',
    'whiteWaterNoiseScroll',
]
CONSTANT_NAME = {name_hash(n): n for n in CONSTANT_NAMES}

# MaterialTextureSemantic (server enum TS_*)
SEMANTICS = {0: '2d', 1: 'function', 2: 'color_map', 5: 'normal_map', 8: 'specular_map', 10: 'occlusion_map',
             28: 'throw_map', **{12 + i: f'color{i}_map' for i in range(16)}}

# MaterialTechniqueType (server enum TECHNIQUE_*): the index into MaterialTechniqueSet.techniques and
# Material.stateBitsEntry
TECHNIQUES = [
    'depth_prepass', 'build_shadowmap_depth', 'unlit', 'emissive', 'lit', 'lit_sun', 'lit_sun_shadow', 'lit_spot',
    'lit_spot_shadow', 'lit_spot_square', 'lit_spot_square_shadow', 'lit_spot_round', 'lit_spot_round_shadow',
    'lit_omni', 'lit_omni_shadow', 'lit_dlight_glight', 'lit_sun_dlight_glight', 'lit_sun_shadow_dlight_glight',
    'lit_spot_dlight_glight', 'lit_spot_shadow_dlight_glight', 'lit_spot_square_dlight_glight',
    'lit_spot_square_shadow_dlight_glight', 'lit_spot_round_dlight_glight', 'lit_spot_round_shadow_dlight_glight',
    'lit_omni_dlight_glight', 'lit_omni_shadow_dlight_glight', 'light_spot', 'light_omni', 'fakelight_normal',
    'fakelight_view', 'sunlight_preview', 'case_texture', 'wireframe_solid', 'wireframe_shaded', 'debug_bumpmap',
    'debug_performance',
]

# MaterialShaderArgumentType (server enum MTL_ARG_*)
ARG_TYPES = ['material_vertex_const', 'literal_vertex_const', 'material_pixel_sampler', 'code_vertex_const',
             'code_pixel_sampler', 'code_pixel_const', 'material_pixel_const', 'literal_pixel_const']

# GfxStateBits fields (server enums GFXS_BLEND_*, GFXS_BLENDOP_*, GFXS0_*, GFXS1_*)
BLEND = ['disabled', 'zero', 'one', 'src_color', 'inv_src_color', 'src_alpha', 'inv_src_alpha', 'dest_alpha',
         'inv_dest_alpha', 'dest_color', 'inv_dest_color']
BLEND_OP = ['disabled', 'add', 'subtract', 'rev_subtract', 'min', 'max']
CULL = ['none', 'none', 'back', 'front']           # GFXS0_CULL_*: bits 14-15; 0 and 1 both draw both faces (s_cullTable)
DEPTH_TEST = ['always', 'less', 'equal', 'less_equal']
STENCIL_OP = ['keep', 'zero', 'replace', 'incr_sat', 'decr_sat', 'invert', 'incr', 'decr']
STENCIL_FUNC = ['never', 'less', 'equal', 'less_equal', 'greater', 'not_equal', 'greater_equal', 'always']
FILTER = ['none', 'nearest', 'linear', 'aniso2x', 'aniso4x', 'compare', 'filter6', 'filter7']
MIPMAP = ['disabled', 'nearest', 'linear', 'mip3']


def enum(table, i):
    return table[i] if i < len(table) else f'unknown_{i}'


def sampler_state(b):
    """A sampler state byte (server SAMPLER_* bits; R_HW_ForceSamplerState, Store 14072AF10): filter in bits 0-2,
    mip filter in bits 3-4, clamp (else wrap) for U, V, W in bits 5, 6, 7."""
    return {'filter': enum(FILTER, b & 7), 'mipmap': enum(MIPMAP, (b >> 3) & 3),
            'clamp': [bool(b & 0x20), bool(b & 0x40), bool(b & 0x80)]}


def state_bits(b0, b1):
    """GfxStateBits.loadBits decoded field by field (server GFXS0_*/GFXS1_*; R_HW_CreateBlendState 1407665C0,
    R_HW_CreateDepthStencilState 1407666D0, Store_CreateRasterizerState via Load_CreateStateBits 140719AB0)."""
    stencil = None
    if b1 & 0xC0:
        def face(s):
            return {'pass': STENCIL_OP[(b1 >> s) & 7], 'fail': STENCIL_OP[(b1 >> (s + 3)) & 7],
                    'zfail': STENCIL_OP[(b1 >> (s + 6)) & 7], 'func': STENCIL_FUNC[(b1 >> (s + 9)) & 7]}
        stencil = {'front': bool(b1 & 0x40), 'back': bool(b1 & 0x80), 'front_ops': face(8), 'back_ops': face(20)}
    return {
        'blend_rgb': [enum(BLEND, b0 & 15), enum(BLEND, (b0 >> 4) & 15), enum(BLEND_OP, (b0 >> 8) & 7)],
        'blend_alpha': [enum(BLEND, (b0 >> 16) & 15), enum(BLEND, (b0 >> 20) & 15), enum(BLEND_OP, (b0 >> 24) & 7)],
        'alpha_test': None if b0 & 0x800 else ('ge_128' if b0 & 0x1000 else 'gt_0'),
        'cull': CULL[(b0 >> 14) & 3],
        'color_write': [bool(b0 & 0x08000000), bool(b0 & 0x10000000)],
        'wireframe': bool(b0 & 0x80000000),
        'depth_write': bool(b1 & 1),
        'depth_test': None if b1 & 2 else DEPTH_TEST[(b1 >> 2) & 3],
        'polygon_offset': (b1 >> 4) & 3,
        'stencil': stencil,
        'load_bits': [b0, b1],
    }


def rdef_names(program):
    """The resources a compiled shader (DXBC) binds, from its RDEF chunk: [(type, bind point, name)] where type 2
    is a texture and 3 a sampler (D3D_SHADER_INPUT_TYPE)."""
    if program[:4] != b'DXBC':
        return []
    for i in range(struct.unpack_from('<I', program, 28)[0]):
        o = struct.unpack_from('<I', program, 32 + 4 * i)[0]
        if program[o:o + 4] == b'RDEF':
            c = program[o + 8:]
            count, at = struct.unpack_from('<2I', c, 8)
            out = []
            for j in range(count):
                no, typ, _, _, _, bind = struct.unpack_from('<6I', c, at + 32 * j)
                out.append((typ, bind, c[no:c.index(b'\0', no)].decode('latin-1')))
            return out
    return []


# The lit technique sets name their layers: [prefix_]lit_sm_[flag_]<layer>[_<layer>...]_<hash>, a layer being a blend
# letter and the layer index, then a letter and the index per map it has (mc_lit_sm_r0c0n0s0_zqq1fze7,
# lit_sm_r0c0n0x0_b1c1n1s1). What each letter does is read from the shaders (docs/assets/materials.md, "Layers"), and
# tests/assets/test_material_channels.py checks it on every lit material in the CI zones.
LAYER_BLEND = {'r': 'replace', 'b': 'blend', 't': 'alpha_test', 'a': 'add', 'm': 'multiply'}
LAYER_MAPS = {'c': 'color', 'd': 'detail', 'n': 'normal', 's': 'specular', 'x': 'gloss_in_color_alpha',
              'o': 'occlusion'}
LAYER_TEXTURE = {'color': 'colorMap', 'detail': 'detailMap', 'normal': 'normalMap', 'specular': 'specularMap',
                 'occlusion': 'occlusionMap'}


def layers(technique_set):
    """The layers a lit technique set's name gives: [{index, blend, maps: {kind: texture name}, gloss_in_color_alpha}],
    or None for a set that is not named that way. Layer 0's textures are colorMap, normalMap...; layer k's colorMap<k>,
    normalMap<k>... (the names the passes bind)."""
    if not technique_set:
        return None
    parts = technique_set.lstrip(',').split('_')
    if 'lit' not in parts or parts[parts.index('lit') + 1:parts.index('lit') + 2] != ['sm']:
        return None
    out = []
    for tok in parts[parts.index('lit') + 2:]:
        if len(tok) < 2 or tok[0] not in LAYER_BLEND or not tok[1].isdigit():
            continue
        k = int(tok[1])
        pairs = [tok[i:i + 2] for i in range(2, len(tok), 2)]
        if k != len(out) or any(len(p) != 2 or p[0] not in LAYER_MAPS or int(p[1]) != k for p in pairs):
            return None
        maps = {}
        for p in pairs:
            kind = LAYER_MAPS[p[0]]
            if kind in LAYER_TEXTURE:
                maps[kind] = LAYER_TEXTURE[kind] + (str(k) if k else '')
        out.append({'index': k, 'blend': LAYER_BLEND[tok[0]], 'maps': maps,
                    'gloss_in_color_alpha': any(p[0] == 'x' for p in pairs)})
    return out or None


class Material:
    def __init__(self, view, header):
        self.v, self.h = view, header
        self.L = view.L

    def _u(self, struct_name, name, a):
        t, at = self.v.field(struct_name, name, a)
        return self.v.value(t, at, 0) if t[0] != 'ptr' else self.v.u64(at)

    def _at(self, struct_name, name, a):
        return self.v.field(struct_name, name, a)[1]

    def _size(self, struct_name):
        return self.L.sizeof(('struct', struct_name))

    def _cstr(self, p):
        return self.v.cstr(p) if p else None

    def name(self):
        return self._cstr(self._u('MaterialInfo', 'name', self._at('Material', 'info', self.h)))

    def textures(self):
        n, table = self._u('Material', 'textureCount', self.h), self._u('Material', 'textureTable', self.h)
        out = []
        for i in range(n if table else 0):
            a = table + i * self._size('MaterialTextureDef')
            h = self._u('MaterialTextureDef', 'nameHash', a)
            image = self._u('MaterialTextureDef', 'image', a)
            out.append({
                'name': TEXTURE_NAME.get(h), 'hash': h,
                'name_start': chr(self._u('MaterialTextureDef', 'nameStart', a) & 0xFF),
                'name_end': chr(self._u('MaterialTextureDef', 'nameEnd', a) & 0xFF),
                'semantic': enum_semantic(self._u('MaterialTextureDef', 'semantic', a)),
                'sampler': sampler_state(self._u('MaterialTextureDef', 'samplerState', a)),
                'mature': bool(self._u('MaterialTextureDef', 'isMatureContent', a)),
                'image': self.v.asset_name('image', image) if image in self.v.headers else
                self.v.placeholders.get(image, (None, None))[1],
            })
        return out

    def constants(self):
        n, table = self._u('Material', 'constantCount', self.h), self._u('Material', 'constantTable', self.h)
        out = []
        for i in range(n if table else 0):
            a = table + i * self._size('MaterialConstantDef')
            raw = self.v.rd(self._at('MaterialConstantDef', 'name', a), 12)
            stored = raw.split(b'\0')[0].decode('latin-1')
            h = self._u('MaterialConstantDef', 'nameHash', a)
            full = CONSTANT_NAME.get(h) if len(stored) == 12 else None
            # the hash ignores case: the material's own spelling for the 12 characters it keeps, the table's after
            out.append({'name': stored + full[12:] if full else (None if len(stored) == 12 else stored),
                        'stored_name': stored, 'hash': h,
                        'value': list(struct.unpack('<4f', self.v.rd(self._at('MaterialConstantDef', 'literal', a), 16)))})
        return out

    def technique_set(self):
        return self._u('Material', 'techniqueSet', self.h)

    def techniques(self):
        """Per technique type the technique and its passes; None when the technique set is a stub (or absent)."""
        ts = self.technique_set()
        if not ts or self._cstr(self._u('MaterialTechniqueSet', 'name', ts)).startswith(','):
            return None
        entries = self.v.value(*self.v.field('Material', 'stateBitsEntry', self.h), 0)
        sb_table = self._u('Material', 'stateBitsTable', self.h)
        sb_count = self._u('Material', 'stateBitsCount', self.h)
        techs = self._at('MaterialTechniqueSet', 'techniques', ts)
        out = {}
        for ti, tname in enumerate(TECHNIQUES):
            t = self.v.u64(techs + 8 * ti)
            if not t:
                continue
            passes = []
            pa = self._at('MaterialTechnique', 'passArray', t)
            for pi in range(self._u('MaterialTechnique', 'passCount', t)):
                p = pa + pi * self._size('MaterialPass')
                k = entries[ti] + pi
                bits = None
                if entries[ti] != 0xFF and sb_table and k < sb_count:
                    a = sb_table + k * self._size('GfxStateBits')
                    b0, b1 = struct.unpack('<2I', self.v.rd(self._at('GfxStateBits', 'loadBits', a), 8))
                    bits = state_bits(b0, b1)
                passes.append({'state': bits, **self.pass_args(p)})
            out[tname] = {'name': self._cstr(self._u('MaterialTechnique', 'name', t)),
                          'flags': self._u('MaterialTechnique', 'flags', t), 'passes': passes}
        return out

    def pass_args(self, p):
        """The material textures and constants a pass's shaders read (MaterialShaderArgument types 0, 2 and 6, by
        name hash), and the code textures (type 4) by index."""
        count = sum(self._u('MaterialPass', f, p) for f in ('perPrimArgCount', 'perObjArgCount', 'stableArgCount'))
        args = self._u('MaterialPass', 'args', p)
        es = self._size('MaterialShaderArgument')
        out = {'textures': [], 'code_textures': [], 'vertex_constants': [], 'pixel_constants': []}
        for i in range(count if args else 0):
            a = args + i * es
            typ, loc = struct.unpack('<2H', self.v.rd(a, 4))
            u = struct.unpack('<I', self.v.rd(a + 8, 4))[0]
            if typ == 2:
                out['textures'].append({'name': TEXTURE_NAME.get(u), 'hash': u, 'texture': loc & 0xFF,
                                        'sampler': loc >> 8})
            elif typ == 4:
                out['code_textures'].append({'code': u, 'texture': loc & 0xFF, 'sampler': loc >> 8})
            elif typ in (0, 6):
                out['vertex_constants' if typ == 0 else 'pixel_constants'].append(u)
        return out

    def program(self, technique, index=0, kind='pixel'):
        """The compiled shader (DXBC bytes) of a technique's pass, or None."""
        ts = self.technique_set()
        t = self.v.u64(self._at('MaterialTechniqueSet', 'techniques', ts) + 8 * TECHNIQUES.index(technique)) if ts else 0
        if not t or index >= self._u('MaterialTechnique', 'passCount', t):
            return None
        p = self._at('MaterialTechnique', 'passArray', t) + index * self._size('MaterialPass')
        field, s, prog, ld_struct = {
            'pixel': ('pixelShader', 'MaterialPixelShader', 'MaterialPixelShaderProgram', 'GfxPixelShaderLoadDef'),
            'vertex': ('vertexShader', 'MaterialVertexShader', 'MaterialVertexShaderProgram', 'GfxVertexShaderLoadDef'),
        }[kind]
        sh = self._u('MaterialPass', field, p)
        if not sh:
            return None
        ld = self._at(prog, 'loadDef', self._at(s, 'prog', sh))
        code, size = self._u(ld_struct, 'program', ld), self._u(ld_struct, 'programSize', ld)
        return self.v.rd(code, size) if code and size else None

    def read(self):
        name = self.name()
        out = {'name': name}
        if name is None or name.startswith(','):
            out['stub'] = True
            return out
        info = self._at('Material', 'info', self.h)
        ts = self.technique_set()
        out.update({
            'game_flags': self._u('MaterialInfo', 'gameFlags', info),
            'sort_key': self._u('MaterialInfo', 'sortKey', info),
            'atlas': [self._u('MaterialInfo', 'textureAtlasRowCount', info),
                      self._u('MaterialInfo', 'textureAtlasColumnCount', info)],
            'surface_type_bits': self._u('MaterialInfo', 'surfaceTypeBits', info),
            'surface_flags': self._u('MaterialInfo', 'surfaceFlags', info) & 0xFFFFFFFF,
            'contents': self._u('MaterialInfo', 'contents', info) & 0xFFFFFFFF,
            'state_flags': self._u('Material', 'stateFlags', self.h),
            'camera_region': self._u('Material', 'cameraRegion', self.h),
            'technique_set': self._cstr(self._u('MaterialTechniqueSet', 'name', ts)) if ts else None,
            'layers': None,
            'textures': self.textures(),
            'constants': self.constants(),
            'techniques': self.techniques(),
        })
        out['layers'] = layers(out['technique_set'])
        return out


def enum_semantic(i):
    return SEMANTICS.get(i, f'unknown_{i}')


def materials(v):
    """Every material header the zone's loaders linked (assets and the ones inside other assets), in pool order."""
    return [h for h, k in v.headers.items() if k == 'material']


def check(m):
    """What a material must satisfy if the rules above are right: [(problem, detail)]."""
    problems = []
    r = m.read()
    if r.get('stub'):
        return problems
    for t in r['textures']:
        if t['name'] is None:
            problems.append(('unknown texture name hash', f'{t["hash"]:08X} {t["name_start"]}..{t["name_end"]}'))
        elif (t['name'][0] + t['name'][-1]).lower() != (t['name_start'] + t['name_end']).lower():
            problems.append(('texture name differs from its stored first/last characters', t['name']))
    for c in r['constants']:
        if c['name'] is None:
            problems.append(('unknown constant name hash', f'{c["hash"]:08X} {c["stored_name"]}'))
        elif name_hash(c['name']) != c['hash'] or not c['name'].startswith(c['stored_name']):
            problems.append(('constant name differs from its hash or stored name', c['name']))
    hashes = {t['hash'] for t in r['textures']}
    consts = {c['hash'] for c in r['constants']}
    for tname, t in (r['techniques'] or {}).items():
        for p in t['passes']:
            if p['state'] is None:
                problems.append(('pass without state bits', tname))
            # R_SetPassShaderStableArguments (140774090) searches the tables with no end check (bugs.tsv B0032)
            for a in p['textures']:
                if a['hash'] not in hashes:
                    problems.append(('pass reads a texture the material lacks', (tname, a['hash'])))
            for h in p['vertex_constants'] + p['pixel_constants']:
                if h not in consts:
                    problems.append(('pass reads a constant the material lacks', (tname, h)))
    return problems


def main():
    import json
    import fastfile
    import load
    from view import View
    args = sys.argv[1:]
    name = args[args.index('--name') + 1] if '--name' in args else None
    backing = load.image(args[0])
    with open(args[1], 'rb') as f:
        _, data = fastfile.read_zone(f)
    v = View(load.ZoneLoad(data, backing).run())
    for h in materials(v):
        m = Material(v, h)
        if name and m.name() != name:
            continue
        if '--check' in args:
            p = check(m)
            if p:
                print(m.name(), p[:3])
        else:
            print(json.dumps(m.read()))


if __name__ == '__main__':
    main()
