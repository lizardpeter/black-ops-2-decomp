"""bgame/bg_weapons_util.cpp and bg_weapons_def.cpp: the weapon getters, on the server and the Store build.

Each input builds a small weapon table in the compared object region: up to three weapon variants, each with its
WeaponDef and an attachments list of up to four WeaponAttachments, plus the default attachment, laid out with the
build's offsets (the server PDB's, and on x64 the prediction tools/assets/layout.py gives, which the Store's getters
read at the same places). The weapon value then picks a variant and up to three attachment slots. The values are
chosen so every rule is exercised: scales that multiply, fields equal to and different from the default attachment,
flags set on the variant or on an attachment, stacked-fire and penetrating attachments, and non-positive scales,
which reach the server's asserts (faked to carry on, and observed).
"""
import random
import struct
import sys
from pathlib import Path

from harness import OBJECTS

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "assets"))
from layout import Layouts  # noqa: E402

BOTH = ["CoDMPServer_PC", "t6mp_msstore"]
SERVER = ["CoDMPServer_PC"]
GLOBALS = {  # bg_weaponVariantDefs, bg_weaponAttachmentDefault, bg_lastParsedWeaponIndex (none in the Store)
    False: (0x08250378, 0x08250F84, 0x08250F80),
    True: (0x14265D3B0, 0x14265DBB0, None),
}
ATTACHMENT_STACKFIRE = 0x18

_L = Layouts()


def _offsets(struct_name):
    kind, size, members = _L.raw[struct_name]
    x86 = {}
    for off, text, _ in members:
        name, _, _ = _L.decl(text)
        x86.setdefault(name, off)
    return {False: (x86, size), True: (_L.x64[struct_name], _L.sizes[struct_name])}


VARIANT, DEF, ATT = _offsets("WeaponVariantDef"), _offsets("WeaponDef"), _offsets("WeaponAttachment")
UNIQUE = _offsets("WeaponAttachmentUnique")

FLOATS = {  # attachment field: values it takes (the first is the default attachment's)
    "fAdsZoomInFrac": [0.05, 0.05, 0.3, 0.12],
    "fAdsZoomOutFrac": [0.1, 0.1, 0.25],
    "fHipIdleAmount": [0.0, 0.0, 2.5, -1.0],
    "adsMoveSpeedScale": [1.0, 1.0, 0.6, 1.4, 0.0],
    "fAdsIdleAmountScale": [1.0, 0.5, 2.0, 0.0],
    "fDamageRangeScale": [1.0, 1.25, 0.8, -0.5],
    "fFireTimeScale": [1.0, 0.85, 1.1, 0.333],
    "fReloadTimeScale": [1.0, 0.7, 1.3],
    "fReloadEmptyTimeScale": [1.0, 0.75, 1.2],
    "fReloadAddTimeScale": [1.0, 0.6, 1.15],
    "fReloadQuickTimeScale": [1.0, 0.9, 0.55],
    "fReloadQuickEmptyTimeScale": [1.0, 0.8, 1.05],
    "fAdsViewKickCenterSpeedScale": [1.0, 0.5, 1.5, 0.0],
    "stackFireAccuracyDecay": [0.0, 0.0, 0.9, -0.2],
}


def world(seed):
    """A setup that writes one weapon table; seed picks the values."""
    def run(w):
        rnd = random.Random(seed)
        x64 = w.m.x64
        ptr = "<Q" if x64 else "<I"
        variants_va, default_va, last_va = GLOBALS[x64]
        voff, vsize = VARIANT[x64]
        doff, dsize = DEF[x64]
        aoff, asize = ATT[x64]
        uoff, usize = UNIQUE[x64]
        base = OBJECTS + 0x10000

        def attachment(va, default=False):
            w.write(va, bytes(asize))
            for field, values in FLOATS.items():
                w.f32(va + aoff[field], values[0] if default else rnd.choice(values))
            w.u32(va + aoff["attachmentType"], ATTACHMENT_STACKFIRE if rnd.random() < 0.25 else rnd.randrange(24))
            w.u32(va + aoff["fireType"], rnd.randrange(10))
            w.u32(va + aoff["penetrateType"], rnd.choice([0, 0, 1, 2, 3]))
            w.u8(va + aoff["bSilenced"], 1 if rnd.random() < 0.3 else 0)
            w.u8(va + aoff["bDualMag"], 1 if rnd.random() < 0.3 else 0)

        attachment(base, default=True)
        w.ptr(default_va, base)
        if last_va is not None:
            w.u32(last_va, 3)
        table = [0] * 256
        for v in range(1, 4):
            vva = base + v * 0x4000
            dva = vva + 0x1000
            lva = vva + 0x3000
            w.write(vva, bytes(vsize))
            w.write(dva, bytes(dsize))
            w.ptr(vva + voff["weapDef"], dva)
            w.ptr(vva + voff["attachments"], lva)
            slots = [0]
            for k in range(4):
                ava = vva + 0x2000 + k * 0x200
                attachment(ava)
                slots.append(ava)
            w.write(lva, b"".join(struct.pack(ptr, s) for s in slots))
            # attachment uniques: slot 0 is the variant's base unique (sometimes none), the others sometimes missing
            uva_list = vva + 0x3800
            uniques = []
            for k in range(5):
                if (k == 0 and rnd.random() < 0.25) or (k and rnd.random() < 0.3):
                    uniques.append(0)
                    continue
                uva = vva + 0x2800 + k * 0x100
                w.write(uva, bytes(usize))
                w.u32(uva + uoff["iAltRaiseTime"], rnd.choice([400, 400, 650]))
                w.u32(uva + uoff["altWeaponIndex"], rnd.choice([0, 0, 1, 2, 3]))
                uniques.append(uva)
            w.write(uva_list, b"".join(struct.pack(ptr, u) for u in uniques))
            w.ptr(vva + voff["attachmentUniques"], uva_list)
            w.u32(vva + voff["altWeaponIndex"], rnd.choice([0, 1, 2, 3]))
            w.u32(vva + voff["iAltRaiseTime"], rnd.choice([0, 400, 900]))
            w.f32(vva + voff["fAdsViewKickCenterSpeed"], rnd.choice([0.0, 1200.0, 2500.0]))
            w.ptr(vva + voff["dpadIcon"], rnd.choice([0, OBJECTS + 0x500 + v]))
            w.u32(vva + voff["dpadIconRatio"], rnd.randrange(3))
            w.u32(dva + doff["inventoryType"], rnd.choice([0, 0, 3, 4]))
            w.f32(dva + doff["stackFireAccuracyDecay"], rnd.choice([0.0, 0.95]))
            w.u8(vva + voff["bIgnoreAttachments"], 1 if rnd.random() < 0.2 else 0)
            w.u8(vva + voff["bSilenced"], 1 if rnd.random() < 0.2 else 0)
            w.u8(vva + voff["bDualMag"], 1 if rnd.random() < 0.2 else 0)
            for f in ("iReloadTime", "iReloadEmptyTime", "iReloadQuickTime", "iReloadQuickEmptyTime"):
                w.u32(vva + voff[f], rnd.choice([0, 1, 1500, 2333, 3100]))
            w.f32(vva + voff["fAdsZoomInFrac"], rnd.choice([0.05, 0.2]))
            w.f32(vva + voff["fAdsZoomOutFrac"], rnd.choice([0.1, 0.15]))
            for f in ("iFireTime", "iReloadAddTime"):
                w.u32(dva + doff[f], rnd.choice([0, 50, 80, 133, 1000]))
            w.f32(dva + doff["adsMoveSpeedScale"], rnd.choice([0.0, -1.0, 0.7, 1.0]))
            w.f32(dva + doff["fAdsIdleAmount"], rnd.choice([0.0, 1.5, 8.0]))
            w.f32(dva + doff["fHipIdleAmount"], rnd.choice([0.0, 3.0]))
            w.u32(dva + doff["fireType"], rnd.randrange(10))
            w.u32(dva + doff["penetrateType"], rnd.randrange(4))
            table[v] = vva
        w.write(variants_va, b"".join(struct.pack(ptr, t) for t in table))
    return run


def weapon(index, a1=0, a2=0, a3=0, high=0):
    return index | a1 << 8 | a2 << 14 | a3 << 20 | high << 26


WEAPONS = [weapon(1), weapon(2, 1), weapon(3, 2, 3), weapon(1, 4, 1, 2), weapon(2, 0, 3), weapon(3, 3, 0, 1),
           weapon(1, 2, 2, 2, 5)]
INPUTS = [{"args": [wv], "setup": world(seed)} for seed in range(12) for wv in WEAPONS]
# BG_IsSilenced / BG_IsDualMag return early for weapon 0 and for a value whose index byte is 0
FLAG_INPUTS = INPUTS + [{"args": [wv], "setup": world(0)} for wv in (0, weapon(0, 1), weapon(0, 2, 3))]

FAKES = {"Assert_MyHandler": lambda mu: 1}
SEEN = {"Assert_MyHandler": "siiss"}
GETTERS = [("BG_GetADSZoomInFrac", "float"), ("BG_GetADSZoomOutFrac", "float"), ("BG_GetFireTime", "int"),
           ("BG_GetReloadTime", "int"), ("BG_GetReloadEmptyTime", "int"), ("BG_GetReloadAddTime", "int"),
           ("BG_GetReloadQuickTime", "int"), ("BG_GetReloadQuickEmptyTime", "int"), ("BG_GetFireType", "int"),
           ("BG_GetPenetrateType", "int"), ("BG_GetADSIdleAmount", "float"), ("BG_GetDamageRangeScale", "float"),
           ("BG_GetADSMoveSpeedScale", "float"), ("BG_GetHipIdleAmount", "float"),
           ("BG_GetAltWeapon", "uint"), ("BG_GetStackFireAccuracyDecay", "float"),
           ("BG_GetADSViewKickCenterSpeed", "float"), ("BG_GetAltRaiseTime", "int")]

CASES = [{"name": name, "ret": ret, "builds": BOTH, "inputs": INPUTS, "fakes": FAKES, "observe": SEEN}
         for name, ret in GETTERS]
CASES += [{"name": name, "ret": "bool", "builds": BOTH, "inputs": FLAG_INPUTS, "fakes": FAKES, "observe": SEEN}
          for name in ("BG_IsSilenced", "BG_IsDualMag")]
# the icon: the ratio comes back through the reference
CASES += [{"name": "BG_GetDpadIcon", "ret": "ptr", "builds": BOTH, "fakes": FAKES, "observe": SEEN,
           "inputs": [{"args": [i["args"][0], bytes(4)], "setup": i["setup"]} for i in INPUTS]}]
# the table lookups are inlined everywhere in the Store build: server only
CASES += [{"name": "BG_GetWeaponAttachments", "ret": "void", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
           "inputs": [{"args": [i["args"][0], bytes(12)], "setup": i["setup"]} for i in INPUTS]},
          {"name": "BG_GetWeaponAttachmentUniques", "ret": "void", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
           "inputs": [{"args": [i["args"][0], bytes(12)], "setup": i["setup"]} for i in INPUTS]},
          {"name": "BG_GetAttachmentUnique", "ret": "uint", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
           "inputs": [{"args": [i["args"][0], k], "setup": i["setup"]} for i in INPUTS[:20] for k in range(5)]}]
CASES += [{"name": "BG_GetWeaponVariantDef", "ret": "uint", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
           "inputs": INPUTS + [{"args": [weapon(7)], "setup": world(1)}]},
          {"name": "BG_GetWeaponDef", "ret": "uint", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
           "inputs": INPUTS + [{"args": [weapon(9)], "setup": world(2)}]}]
