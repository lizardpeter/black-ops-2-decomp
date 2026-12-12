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


# LUI_CoD_FFReader (Store MP 1406B15F0, ZM 1406AECE0): the raw file and its buffer live in the harness's object area;
# lui_checksum_enabled points at a dvar there (bool, or a string read with atoi) or is null; the CRC is faked.
OBJECTS = 0x31000000
RAWFILE, BUFFER, DVAR, DVAR_STRING = OBJECTS, OBJECTS + 0x100, OBJECTS + 0x400, OBJECTS + 0x600
READER = {"t6mp_msstore": {"dvar": 0x141F037A8, "checksum": 0x1443C5628},
          "t6zm_msstore": {"dvar": 0x141F01828, "checksum": 0x1443C36A8}}


def crc(mu):
    a = [mu.reg_read(r) for r in (x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8)]
    return ((a[0] * 31 + (a[1] & 0xFFFFFFFF)) ^ (a[2] & 0xFFFFFFFF) ^ 0x5A5A1234) & 0xFFFFFFFF


def reader_inputs(build):
    g = READER[build]
    out = []
    for ud in (0, RAWFILE):
        for length in (0, 1, 7, 0x7FFFFFFF, -1):
            for dvar in ("null", "off", "on", "str0", "str1", "strx"):
                def setup(w, length=length, dvar=dvar):
                    w.ptr(RAWFILE, 0x7700)
                    w.u32(RAWFILE + 8, length & 0xFFFFFFFF)
                    w.ptr(RAWFILE + 0x10, BUFFER)
                    w.write(BUFFER, b"return 1\n")
                    w.u32(g["checksum"], 0x13572468)
                    if dvar == "null":
                        w.ptr(g["dvar"], 0)
                        return
                    w.ptr(g["dvar"], DVAR)
                    w.u32(DVAR + 0x18, 1 if dvar in ("off", "on") else 7)
                    if dvar in ("off", "on"):
                        w.u32(DVAR + 0x20, 1 if dvar == "on" else 0)
                    else:
                        w.ptr(DVAR + 0x20, DVAR_STRING)
                        w.write(DVAR_STRING, {"str0": b"0\0", "str1": b"1\0", "strx": b" 12x\0"}[dvar])
                out.append({"args": [0x1234, ud, b"\xEE" * 8], "setup": setup})
    return out


CASES.append({"name": "LUI_CoD_FFReader", "ret": "uint64", "builds": BUILDS, "imports": IMPORTS,
              "fakes": {"LUI_ChecksumContinue": crc}, "observe": {"LUI_ChecksumContinue": "qii"},
              "by_build": {b: {"inputs": reader_inputs(b)} for b in BUILDS}})
