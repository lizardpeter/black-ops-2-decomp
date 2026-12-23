"""universal/com_files.cpp, Store build: reads, writes and closes by handle (0x130 bytes each in fsh: the file 0,
iwdIsClone 8, handleSync 10, the archive 20), and the files written in the game's folder. The C library's file functions
are modelled: what each is given is compared, with the bytes at the address it is to read or fill."""
import random
import struct

import test_dvar_store as dvars
from harness import OBJECTS, TLS_BLOCK
from store_globals import at
from test_dvar_store import argument, called, one, record, some, state, text
from unicorn import x86_const as X

FILES = OBJECTS + 0x130000
UNZ, IWD, DVAR, DEBUG, BUFFER, PATHS, STRINGS = (FILES + 0x1000 * i for i in range(1, 8))
FSH = at(0x142158F40)
STDIO, FILESYSTEM = "api-ms-win-crt-stdio-l1-1-0.dll!", "api-ms-win-crt-filesystem-l1-1-0.dll!"
NAMES = (b"players\\mp\\config.cfg", b"a", b"", b"ban.txt", b"BAN.TXT", b"x/y.Cfg", b"x.cfg/y", b"dir.cfg\\", b"cfg", b".cfg",
         b"..dm_NETWORK_PROTOCOL_VERSION", b"m.dm_NETWORK_PROTOCOL_VERSION", b"a.b.cfg", b"a.cf", b"C:\\a\\\\b\\c", b"a..b\\c",
         b"m..DM_NETWORK_", b"m..[", b"m..~x", b"m.~", b"a::b", b"a\\..\\b", b"\\a\\b\\")


def files(w, rnd):
    dvars.begin(w, rnd)
    for i in (0, 1, 7, 49, 50, 60, 61, 69):
        w.write(FSH + 0x130 * i, struct.pack("<QiiiiiiQi", rnd.choice((UNZ, UNZ, 0)), rnd.randrange(2), 0, rnd.randrange(2), 5, 6, 0,
                                             rnd.choice((0, 0, IWD)), 1) + rnd.randbytes(0x100))
    w.write(UNZ, struct.pack("<Q", 0x5550) + rnd.randbytes(0x78) + struct.pack("<Q", rnd.choice((0, 0x7770))))
    w.write(IWD, rnd.randbytes(0x320))
    w.write(BUFFER, rnd.randbytes(0x40))
    w.write(at(0x1421614B0), b"main\0")
    for i, name in enumerate(NAMES):
        w.write(PATHS + 0x40 * i, name + b"\0")
    w.write(STRINGS, struct.pack("<3Q", STRINGS + 0x100, STRINGS + 0x110, STRINGS + 0x120))
    for i in range(3):
        w.write(STRINGS + 0x100 + 0x10 * i, b"home %d\0" % i)
    for address, pointer in ((DVAR, 0x142161490), (DEBUG, 0x14215E268)):
        kind = rnd.choice((7, 8, 8))
        w.write(address + 0x18, struct.pack("<iiQ", kind, 0, rnd.randrange(3) if kind == 7 else STRINGS + 0x110))
        w.write(address + 0x50, struct.pack("<QQ", rnd.choice((3, 3, 0)), STRINGS))
        w.u64(at(pointer), address if rnd.random() < 0.9 else 0)


def transfer(name):
    """fread and fwrite: part of what is asked for, nothing, or the error the engine looks for."""
    def run(m, mu):
        count = argument(mu, 2)
        near = argument(mu, 0) - BUFFER < 0x100
        record(name, argument(mu, 0) if near else b"", *(argument(mu, i) for i in (1, 2, 3)))
        done = state["rnd"].choice((count, count, count, max(count // 2, 1), 0, 0, 0xFFFFFFFF))
        mu.reg_write(X.UC_X86_REG_RAX, done)
    return run


def crt(name, result=0, path=False):
    def run(m, mu):
        record(name, text(mu, argument(mu, 0)) if path else 0 if name == b"thread" else argument(mu, 0))
        mu.reg_write(X.UC_X86_REG_RAX, (state["rnd"].choice(result) if isinstance(result, tuple) else result) & 0xFFFFFFFFFFFFFFFF)
    return run


def strstr(m, mu):
    where, what = argument(mu, 0), text(mu, argument(mu, 1))
    i = text(mu, where).find(what)
    mu.reg_write(X.UC_X86_REG_RAX, where + i if i >= 0 else 0)


IMPORTS = {STDIO + "fread": (transfer(b"fread"), 4), STDIO + "fwrite": (transfer(b"fwrite"), 4), STDIO + "fflush": (crt(b"fflush"), 1),
           STDIO + "fclose": (crt(b"fclose"), 1), FILESYSTEM + "remove": (crt(b"remove", (0, -1, 5), True), 1),
           FILESYSTEM + "_mkdir": (crt(b"mkdir", 0, True), 1), "api-ms-win-crt-heap-l1-1-0.dll!free": (crt(b"free"), 1),
           "vcruntime140.dll!strstr": (strstr, 2), "kernel32.dll!GetCurrentThreadId": (crt(b"thread", (41, 41, 41, 0)), 0)}


def build_path(mu):
    record(b"path", text(mu, argument(mu, 0)), text(mu, argument(mu, 1)), text(mu, argument(mu, 2)), argument(mu, 4) & 0xFFFFFFFF)
    state["m"].program_write(argument(mu, 3), text(mu, argument(mu, 2)) + b"\0")


def open_write(mu):
    record(b"open", text(mu, argument(mu, 0)), text(mu, argument(mu, 1)), argument(mu, 3) & 0xFFFFFFFF)  # the third isn't read
    return state["rnd"].choice((0, 1, 7, 7))


def error(mu):
    record(b"error", argument(mu, 0) & 0xFFFFFFFF, text(mu, argument(mu, 1)))
    mu.reg_write(X.UC_X86_REG_RAX, 0)  # the run ends here: no result
    state["m"].end_call()


def threads(w, rnd):
    dvars.begin(w, rnd)
    ids = [100 + i for i in range(17)]
    for i in rnd.sample((0, 1, 10, 11, 12, 5), rnd.choice((1, 1, 1, 2))):
        ids[i] = 41
    w.write(at(0x14406FBF0), struct.pack("<17I", *ids))
    w.u32(TLS_BLOCK + 0x3C, rnd.choice((0, 41, 41, 100, 101, 110, 111, 112)))


def printed(m, mu):
    """The text made, up to and past the buffer's size."""
    record(b"vsprintf", argument(mu, 0), argument(mu, 2), text(mu, argument(mu, 3)), bytes(mu.mem_read(argument(mu, 5), 16)))
    m._emulated_write(argument(mu, 1), state["rnd"].choice((b"", b"a line", b"x" * 200)) + b"\0")
    mu.reg_write(X.UC_X86_REG_RAX, 6)


def write_text(mu):
    record(b"write", text(mu, argument(mu, 0)), argument(mu, 1) & 0xFFFFFFFF, argument(mu, 2) & 0xFFFFFFFF)
    return 1


def listing(w, rnd):
    files(w, rnd)
    w.write(IWD, struct.pack("<i", 2))  # the hunk user's scheme
    w.u64(at(0x140A55FA0) + 0x28 * 2 + 0x18, at(0x1404656E0))  # any function will do: it is replaced
    w.write(UNZ, b"".join(struct.pack("<Q", PATHS + 0x40 * rnd.randrange(len(NAMES))) for _ in range(9)))


def copied(mu):
    record(b"alloc", argument(mu, 0), argument(mu, 1) & 0xFFFFFFFF, argument(mu, 2) & 0xFFFFFFFF, argument(mu, 3))
    return BUFFER + 0x100


handle = lambda rnd: rnd.choice((0, 1, 7, 49, 50, 60, 61, 69))
path = lambda rnd: ("q", PATHS + 0x40 * rnd.randrange(len(NAMES)))
length = lambda rnd: rnd.choice((0, 1, 2, 9, 40))
CLOSE = {"unzCloseCurrentFile": called(b"unzClose", "q", result=some(0, -102))}
CASES = [
    one("FS_GetCurrentThread", 120, threads, lambda rnd: [], "int", imports=IMPORTS),
    one("FS_FCloseFile", 150, files, lambda rnd: [handle(rnd)], fakes=CLOSE, imports=IMPORTS),
    one("FS_Read", 400, files, lambda rnd: [("q", BUFFER), length(rnd), ("q", handle(rnd))], "int",
        {"Com_Error": error, "unzReadCurrentFile": called(b"unzRead", *"qqi", result=some(-1, 0, 9))}, imports=IMPORTS),
    one("FS_Write", 300, files, lambda rnd: [("q", BUFFER), length(rnd), handle(rnd)], "int", imports=IMPORTS),
    one("FS_Delete", 100, files, lambda rnd: [path(rnd)], "int", {"FS_BuildOSPathForThread": build_path}, imports=IMPORTS),
    one("FS_FOpenFileWriteToDirForThread", 200, files, lambda rnd: [path(rnd), ("q", STRINGS + 0x100), ("q", 0), rnd.randrange(5)], "int",
        {"FS_BuildOSPathForThread": build_path, "FS_GetHandleAndOpenFile": called(b"handle", *"ssi", result=some(0, 1, 9))}, imports=IMPORTS),
    one("FS_WriteFile", 100, files, lambda rnd: [path(rnd), ("q", BUFFER), rnd.choice((0, 9, 40))], "int",
        {"FS_FOpenFileWriteToDirForThread": open_write, "FS_Write": called(b"write", *"qii", result=some(0, 9, 40)),
         "FS_FCloseFile": called(b"close", "i"), "FS_Delete": called(b"delete", "s", result=some(0, 1))}, imports=IMPORTS),
    # no extension begins with a dot, so the last comparison ends at its first letter: 14045CC22 and 14045CC26 are never
    # reached
    one("FS_PureIgnoreFiles", 120, files, lambda rnd: [path(rnd)], "int"),
    one("FS_Printf", 40, files, lambda rnd: [handle(rnd), path(rnd), ("q", rnd.getrandbits(64)), ("q", rnd.getrandbits(64))],
        fakes={"FS_Write": write_text}, imports={STDIO + "__stdio_common_vsprintf": (printed, 6)}),
    one("FS_AddFileToList", 100, listing, lambda rnd: [("q", IWD), path(rnd), ("q", UNZ), rnd.choice((0, 1, 3, 8, 0xFFFF))], "int",
        {"Hunk_AllocAlign": copied}, imports=IMPORTS),
]
