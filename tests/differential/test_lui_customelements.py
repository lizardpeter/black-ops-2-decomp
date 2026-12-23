"""lui/lui_customelements.cpp: LUIElement_ImageViewerLayout on the Store builds (MP 1406F0A00, ZM 1406EDF90).

Every function it calls is faked and observed: whether the thumbnail is ready, its picture and scratch image number,
the material found by name (or not) and the default layout that always ends it.
"""
import struct

from harness import OBJECTS
from unicorn import x86_const as x86

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
ELEMENT, ROOT, IMAGE, OTHER_IMAGE = (OBJECTS + 0x1000 * i for i in range(1, 5))
MATERIAL, CURSOR, TEXTURE, CURSOR_TEXTURE = (OBJECTS + 0x1000 * i for i in range(5, 9))
NAME_BUFFER = OBJECTS + 0x9000
ID = 0x8877665544332211
state = {}


def ready(mu):
    return int(state["ready"])


def picture(mu):
    slot, = struct.unpack("<Q", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 0x40, 8)))
    mu.mem_write(slot, struct.pack("<i", state["slot"]))
    return IMAGE if state["picture"] else 0


def material(mu):
    name = bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RCX), 40)).split(b"\0")[0]
    return state["cursor"] if name == b"ui_cursor" else state["material"]


def va(mu):
    """va("%s%d", text, number), into a buffer here"""
    text = lambda at: bytes(mu.mem_read(at, 40)).split(b"\0")[0]
    assert text(mu.reg_read(x86.UC_X86_REG_RCX)) == b"%s%d"
    number, = struct.unpack("<i", struct.pack("<I", mu.reg_read(x86.UC_X86_REG_R8) & 0xFFFFFFFF))
    mu.mem_write(NAME_BUFFER, text(mu.reg_read(x86.UC_X86_REG_RDX)) + b"%d\0" % number)
    return NAME_BUFFER


FAKES = {"va": va, "UI_Screenshot_IsReady": ready, "UI_Screenshot_GetImageAndParameters": picture,
         "Material_RegisterHandle": material, "LUIElement_DefaultLayout@LUI": lambda mu: None}
OBSERVE = {"UI_Screenshot_IsReady": "iq", "UI_Screenshot_GetImageAndParameters": "iiq", "Material_RegisterHandle": "sibi",
           "LUIElement_DefaultLayout@LUI": "iqqiiq"}
ARGS = [1, ELEMENT, ROOT, 640, 480, 0x5150]


def setup(kind=2, is_ready=True, has_picture=True, slot=0, found=MATERIAL, cursor=CURSOR, shows=IMAGE, flags=0xFFFFFFFF):
    def go(w):
        state.update(ready=is_ready, picture=has_picture, slot=slot, material=found, cursor=cursor)
        w.write(ELEMENT, bytes([0xCC]) * 0x100)
        w.write(ELEMENT, struct.pack("<Q", 0x1234))
        w.write(ELEMENT + 0x14, struct.pack("<I", flags))
        w.write(ELEMENT + 0xB0, struct.pack("<Q", ID))
        w.write(ELEMENT + 0xC0, struct.pack("<i", kind))
        for at, table, image in ((MATERIAL, TEXTURE, shows), (CURSOR, CURSOR_TEXTURE, OTHER_IMAGE)):
            w.write(at, bytes((i * 7 + (at >> 12)) & 0xFF for i in range(0x88)))
            w.write(at + 0x54, b"\1\0")
            w.write(at + 0x60, struct.pack("<QQ", at + 0x900, table))
            w.write(table, struct.pack("<IccBBB7xQ", 0xA0AB1041, b"c", b"p", 0x6A, 0, 0, image))
    return go


INPUTS = [{"args": ARGS, "setup": setup(**kw)} for kw in (
    {}, {"kind": 1}, {"kind": 3}, {"kind": 0}, {"is_ready": False}, {"has_picture": False}, {"slot": 31}, {"slot": 7, "flags": 0},
    {"found": 0}, {"found": 0, "flags": 2}, {"shows": OTHER_IMAGE}, {"slot": -1})]
CASES = [{"name": "LUIElement_ImageViewerLayout@LUI", "ret": "void", "builds": BUILDS, "fakes": FAKES, "observe": OBSERVE,
          "inputs": INPUTS}]
