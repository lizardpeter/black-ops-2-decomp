"""bgame/bg_weapons_attachment.cpp, Store MP: mp/attachmenttable.csv into the attachment and weapon option tables, and
the look-ups in them.

Every input has a made-up table: full rows or too few columns, empty cells, groups in either case of letters, and
sometimes more rows than there is room for. The parser's fake hands out words, puts one back now and then as
Com_UngetToken does, and ends by a null place in the text or a null word.
"""
import functools
import random
import struct

from auto import POOL, auto
from test_bg_weapons_store import i32, place
from unicorn.x86_const import UC_X86_REG_R8, UC_X86_REG_R9, UC_X86_REG_RCX, UC_X86_REG_RDX

TABLE, PARSE, ENTRY, COUNT, CELLS = POOL + 0x100, POOL + 0x8000, POOL + 0x400, POOL + 0x500, POOL + 0x10000
NAMES, POINT_NAMES, HASHES = 0x140D31F50, 0x1409162F8, 0x1443C2240
OPTIONS, OPTION_COUNT, GROUP_COUNTS = 0x1443C00C0, 0x1443BEF44, 0x1443BEF48
GROUP_LIST, ATTACHMENTS, ATTACHMENT_COUNT = 0x1443BF760, 0x1443C19C0, 0x1443C2230
COLUMNS = 19
WORDS = ("", "none", "acog", "ACOG", "vzoom", "mk", "camo", "Tag", "lens", "reticle_color", "top", "Top", "gunperk", "dw", "laser", "\xe9t\xe9")
state = {}


def hash_of(text):
    h = 0x1505
    for c in text.encode("latin1"):
        h = h * 33 + (c + 32 if 65 <= c <= 90 else c - 256 if c >= 128 else c)
    return h & 0xFFFFFFFF


def tolower(m, mu):
    """ASCII, as in the C locale the game runs in."""
    c = m._arg(mu, 0, "i") & 0xFFFFFFFF
    mu.reg_write(state["RAX"], c + 32 if 65 <= c <= 90 else c)


from unicorn.x86_const import UC_X86_REG_RAX  # noqa: E402

# the addresses below are Store MP's; Zombies' and Campaign's are shown to be the same code (tools/match/twins.py)
auto = functools.partial(auto, builds=["t6mp_msstore"])

state["RAX"] = UC_X86_REG_RAX
IMPORTS = {"api-ms-win-crt-string-l1-1-0.dll!tolower": (tolower, 1)}


def world(w, rnd, rows=None):
    state.update(w=w, rnd=random.Random(rnd.random()), n=0)
    words = state["words"] = {t: w.cstr(t) for t in WORDS + ("attachment", "Attachment", "weaponoption", "WeaponOption", "attachmen", "text")}
    numbers = [w.cstr(t) for t in ("0", "1", "7", "63", "64", "100", "127", "128", "200", "-1", "-64", "x")]
    columns = rnd.choice((COLUMNS, COLUMNS, COLUMNS, 24, *range(0, COLUMNS)))
    rows = rnd.choice((0, 1, 3, 6, 12, 12)) if rows is None else rows
    if rows > 40:
        columns = 3
    cells = bytearray()
    for _ in range(rows):
        for c in range(columns):
            if c == 2 and rows > 40:  # more options than there is room for
                text = words[rnd.choice(("weaponoption",) * 5 + ("attachment",))]
            elif c == 2:
                text = words[rnd.choice(("attachment", "attachment", "Attachment", "weaponoption", "weaponoption", "WeaponOption", "attachmen", ""))]
            elif c in (5, 12, 13, 14, 18):
                text = rnd.choice(numbers)
            else:
                text = words[rnd.choice(WORDS)]
            cells += struct.pack("<QQ", 0 if rnd.random() < 0.08 else text, 0)
    w.write(TABLE, struct.pack("<QiiQQ", 0, columns, rows, CELLS, 0))
    assert len(cells) <= 0xF000
    w.write(CELLS, bytes(cells))
    for k, name in enumerate(("none", "acog", "dualclip", "vzoom", "mk", "dw", *(f"other{i}" for i in range(24)))):
        w.write(HASHES + 4 * k, i32(hash_of(name)))
    w.write(ENTRY, b"\x5a" * 0x80)
    w.write(COUNT, i32(rnd.choice((0, 3, 29))))


def error(mu):
    """Com_Error never returns; what the code would do if it did shows as well in half of the inputs."""
    if state["rnd"].random() < 0.5:
        state["w"].m.end_call()
    return 0


def table_row(mu):
    """BG_LoadWeaponAttachmentTableRow: the names it leaves in the entry."""
    rnd, words = state["rnd"], state["words"]
    pick = lambda: 0 if rnd.random() < 0.08 else words[rnd.choice(WORDS + ("top", "none", "gunperk", "Tag", "camo", "lens"))]
    state["w"].m.program_write(mu.reg_read(UC_X86_REG_R8), struct.pack("<QQQ", words["text"], pick(), pick()))


def parse_word(mu):
    rnd, m = state["rnd"], state["w"].m
    at = PARSE + 0x440 * state["session"]
    where = mu.reg_read(UC_X86_REG_RCX)
    # what the caller gives as the place in the text shows in memory
    m.program_write(POOL + 0x600 + 8 * state["n"], bytes(mu.mem_read(where, 8)))
    state["n"] += 1
    word = rnd.choice(WORDS)
    m.program_write(at, word.encode("latin1") + b"\0")
    if state["n"] > 6 or rnd.random() < 0.2:
        if rnd.random() < 0.3:
            return 0  # a null word with a place left
        m.program_write(where, struct.pack("<Q", 0))
        return at
    m.program_write(where, struct.pack("<Q", state["words"]["text"] + state["n"] % 4))
    if rnd.random() < 0.3:  # the word is put back
        m.program_write(at + 0x408, bytes([1, rnd.randrange(2)]))
        m.program_write(at + 0x428, i32(rnd.randrange(50)))
        m.program_write(at + 0x430, struct.pack("<Q", state["words"]["text"] + rnd.randrange(3)))
    return at


def row(w, rnd):
    world(w, rnd)
    state["session"] = rnd.choice((0, 1, 1, 2, 15))
    w.write(PARSE, bytes(0x4818))
    w.write(PARSE + 0x4400, i32(state["session"]))
    at = PARSE + 0x440 * state["session"]
    w.write(at + 0x404, i32(1) + bytes([rnd.random() < 0.3, 1]))
    w.write(at + 0x428, i32(9))
    w.u64(at + 0x430, state["words"]["text"] + 1)
    if rnd.random() < 0.05:
        w.u64(POINT_NAMES + 8 * 2, 0)


def options(w, rnd):
    world(w, rnd, rnd.choice((None, None, None, None, None, None, None, None, None, 180)))
    w.write(OPTION_COUNT, i32(0))
    w.write(OPTIONS, b"\x33" * 0x1900)
    w.write(GROUP_LIST, b"\x44" * 0x960)
    w.write(GROUP_COUNTS, b"\x55" * 0x18)


def attachment_row(mu):
    m, rnd = state["w"].m, state["rnd"]
    count = mu.reg_read(UC_X86_REG_R9)
    m.program_write(mu.reg_read(UC_X86_REG_R8), i32(rnd.choice((0, 1, 7, 29, 0x1E))))
    before = struct.unpack("<i", bytes(mu.mem_read(count, 4)))[0]
    m.program_write(count, i32(rnd.choice((before + 1, before + 1, before + 1, 29, 30))))


def attachments(w, rnd):
    world(w, rnd)
    w.write(0x140D3AEA4, bytes([rnd.randrange(2)]))
    w.write(HASHES, b"\x66" * 0x78)
    w.write(ATTACHMENT_COUNT, i32(9))
    w.write(OPTION_COUNT, i32(9))
    for k in range(30):  # auto() has filled the table with made-up values
        w.u64(NAMES + 8 * k, w.cstr(rnd.choice(("", "Name", "sf", "\xe9")) + str(k)))
    if rnd.random() < 0.2:
        w.u64(NAMES + 8 * rnd.randrange(30), 0)
    if rnd.random() < 0.2:
        w.u64(NAMES + 8 * 5, state["words"]["none" if rnd.random() < 0.5 else ""])
    if rnd.random() < 0.05:
        w.u64(0x1409162B8, 0)


def asset(mu):
    state["w"].m.program_write(mu.reg_read(UC_X86_REG_RDX), struct.pack("<Q", TABLE))


def lookup(w, rnd):
    world(w, rnd)
    w.write(0x143ED8224, i32(sum(b for b in (4, 0x20, 0x40) if rnd.random() < 0.3)))
    w.write(0x143ED9A14, i32(sum(b for b in (1, 2, 4, 4, 8, 0x10) if rnd.random() < 0.35)))
    names = [t for t in WORDS]
    for k in range(20):
        text = rnd.choice(names)
        w.write(OPTIONS + 0x40 * k, struct.pack("<hhi", rnd.choice((k, -k, 300)), 0, k % 6))
        w.u64(OPTIONS + 0x40 * k + 0x10, state["words"][text])
        w.write(OPTIONS + 0x40 * k + 0x33, bytes([rnd.randrange(256)]))
        # sometimes another name's hash
        w.write(OPTIONS + 0x40 * k + 0x34, i32(hash_of(text if rnd.random() < 0.8 else rnd.choice(names))))
        w.write(OPTIONS + 0x40 * k + 0x38, bytes([rnd.random() < 0.8]))
    w.write(OPTION_COUNT, i32(rnd.choice((0, 1, 20, 20, 20, -1))))
    w.write(GROUP_COUNTS, i32(*(rnd.choice((0, 1, 2, 5)) for _ in range(6))))


row_number = lambda i, rnd: rnd.choice((0, 0, 1, 2, 5, 11, 12, -1))
STRINGS = WORDS + (None,)
CASES = [
    auto("BG_GetAttachmentIndex", setup=world, seeds=200, strings=STRINGS, imports=IMPORTS),
    place(auto("BG_GetWeaponOptionUnlockPLevel", setup=lookup, seeds=600), {0: lambda i, rnd: rnd.randrange(-2, 22)}),
    auto("BG_GetWeaponOptionFromName", setup=lookup, seeds=400, strings=STRINGS, imports=IMPORTS, observe={"I_stricmp": "ss"}, keep=("I_stricmp",)),
    place(auto("BG_LoadWeaponAttachmentTableRow", setup=world, seeds=600, imports=IMPORTS), {0: TABLE, 1: row_number, 2: ENTRY}),
    place(auto("BG_LoadAttachmentRow", setup=row, seeds=900,
               fakes={"BG_LoadWeaponAttachmentTableRow": table_row, "Com_GetParseThreadInfo": lambda mu: PARSE, "Com_ParseExt": parse_word,
                      "BG_GetAttachmentIndex": lambda mu: state["rnd"].choice((0, 1, 7, 29, 0x1E, 0x1E)), "Com_Error": error},
               # the place in the text is a variable on the caller's stack
               observe={"Com_ParseExt": "xi", "BG_GetAttachmentIndex": "s", "Com_BeginParseSession": "s", "Com_Error": "is"}),
          {0: TABLE, 1: row_number, 2: ENTRY, 3: COUNT}),
    place(auto("BG_LoadWeaponOptions", setup=options, seeds=300, keep=("I_stricmp",), fakes={"BG_LoadWeaponAttachmentTableRow": table_row}),
          {0: lambda i, rnd: ("q", TABLE if i else 0)}),
    # the count is a variable on the caller's stack: how far it got shows in where the rows stop
    auto("BG_LoadWeaponAttachmentTable", setup=attachments, seeds=400, imports=IMPORTS,
         fakes={"G_ExitAfterConnectPaths": lambda mu: state["rnd"].random() < 0.1, "StringTable_GetAsset": asset,
                "BG_LoadAttachmentRow": attachment_row, "Com_Error": error},
         observe={"StringTable_GetAsset": "sx", "BG_LoadAttachmentRow": "qiqx", "Com_Error": "iss"}),
]
