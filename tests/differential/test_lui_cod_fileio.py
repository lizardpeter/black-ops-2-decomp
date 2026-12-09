"""lui/lui_cod_fileio.cpp: LUI_CoD_GetRawFile on the Store builds (MP 1406B1680, ZM 1406AED70).

The asset lookup is faked (found or not) and observed with the name it gets, which must be the lowercased copy;
tolower is the C library's (ASCII here, as in the C locale the game runs in).
"""
import struct

from unicorn import x86_const as x86

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
F = {}


def tolower(m, mu):
    c = mu.reg_read(x86.UC_X86_REG_ECX) & 0xFFFFFFFF
    c = c - (1 << 32) if c & 0x80000000 else c
    mu.reg_write(x86.UC_X86_REG_RAX, (c + 32 if 65 <= c <= 90 else c) & 0xFFFFFFFF)


IMPORTS = {"api-ms-win-crt-string-l1-1-0.dll!tolower": (tolower, 1)}


def find(mu):
    return 0x7700 if F.get("found") else 0


def inputs():
    names = ["ui_mp/T6/FFOTDMP.lua", "ui/t6/main.lua", "", "A", "UI_MP/?.LUA", "x" * 1023, "MiXeD/Path_09.Lua",
             "\x80\xff\xc3\xa9"]
    out = []
    for found in (0, 1):
        for n in names:
            out.append({"args": [n.encode("latin-1") + b"\0"],
                        "setup": (lambda w, found=found: F.update(found=found))})
    return out


CASES = [
    {"name": "LUI_CoD_GetRawFile", "ret": "uint64", "builds": BUILDS, "imports": IMPORTS,
     "fakes": {"DB_FindXAssetHeader": find}, "observe": {"DB_FindXAssetHeader": "isbi"}, "inputs": inputs()},
]
