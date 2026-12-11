"""qcommon/cmd.cpp's command registration on the server (the Store build inlines it)."""
import struct

from harness import OBJECTS

SERVER = ["CoDMPServer_PC"]
CMD_FUNCTIONS = 0x01D4F494  # analysis/CoDMPServer_PC/pdb/statics.tsv
NAMES = OBJECTS + 0x800
RECORDS = OBJECTS + 0x1000  # 0x14 bytes each
NEW = OBJECTS + 0x1800


def chain(names):
    """cmd_functions: one record per name, in order."""
    def run(w):
        text = b""
        offsets = []
        for n in names:
            offsets.append(len(text))
            text += n + b"\0"
        w.write(NAMES, text)
        for i, off in enumerate(offsets):
            nxt = RECORDS + 0x14 * (i + 1) if i + 1 < len(names) else 0
            w.write(RECORDS + 0x14 * i, struct.pack("<5I", nxt, NAMES + off, 0, 0, 0x00401000 + i))
        w.write(NEW, bytes(0x14))
        w.write(CMD_FUNCTIONS, struct.pack("<I", RECORDS if names else 0))
    return run


LISTS = [[], [b"exec"], [b"exec", b"set", b"motdGetImageDescriptors"], [b"Exec", b"exe", b"execx"]]
QUERIES = [b"exec", b"EXEC", b"set", b"motdGetImageDescriptors", b"", b"zz"]
FAKES = {"Com_Printf": lambda mu: 0, "Assert_MyHandler": lambda mu: 1}
OBSERVE = {"Com_Printf": "is", "Assert_MyHandler": "sii"}

CASES = [
    {"name": "Cmd_FindCommand", "ret": "uint", "builds": SERVER,
     "inputs": [{"args": [q + b"\0"], "setup": chain(l)} for l in LISTS for q in QUERIES]},
    {"name": "Cmd_AddCommandInternal", "ret": "void", "builds": SERVER, "fakes": FAKES, "observe": OBSERVE,
     "inputs": [{"args": [q + b"\0", f, rec], "setup": chain(l)} for l in LISTS for q in QUERIES
                for f in (0, 0x00402000) for rec in (NEW, RECORDS)]},
]


# -- the console's argument helpers: the current command's count and arguments (past the end "", nesting out of
# range and negative indexes fire the asserts), tokenizing without evaluation (the kernel faked, its register
# arguments recorded) and ending it (every count unwound, at nesting -1 nothing), and every command's name to a
# callback.
import sys
from unicorn import x86_const as x86

ARGS = OBJECTS + 0x4000  # a CmdArgs, 0x28EC bytes
LOG = OBJECTS + 0x7000
CALLBACK = 0x006B2990  # Cmd_FindCommand, faked: the callback's calls are observed through it


def reg(mu, r):
    return mu.reg_read(r)


def log_kernel(mu):
    m = sys.modules["__main__"].MACHINE
    m.program_write(LOG, struct.pack("<II", reg(mu, x86.UC_X86_REG_EDI), reg(mu, x86.UC_X86_REG_ESI) - ARGS))


def args_state(nesting, argcs, used=(3, 5), total_argv=40, total_text=300):
    def run(w):
        blob = bytearray(0x28EC)
        struct.pack_into("<i", blob, 0, nesting)
        for i in range(8):
            argc = argcs[i] if i < len(argcs) else 0
            struct.pack_into("<i", blob, 0x64 + 4 * i, i)            # argshift
            struct.pack_into("<i", blob, 0x84 + 4 * i, argc)          # argc
            struct.pack_into("<I", blob, 0xA4 + 4 * i, ARGS + 0x20C4 + 0x40 * i)  # argv
            struct.pack_into("<i", blob, 0x28C4 + 4 * i, used[i % 2] * (i + 1))
            for j in range(argc):
                struct.pack_into("<I", blob, 0x20C4 + 0x40 * i + 4 * j, ARGS + 0xC4 + 0x100 * i + 0x10 * j)
                name = f"arg{i}_{j}".encode() + b"\0"
                blob[0xC4 + 0x100 * i + 0x10 * j:0xC4 + 0x100 * i + 0x10 * j + len(name)] = name
        struct.pack_into("<ii", blob, 0x28E4, total_argv, total_text)
        w.write(ARGS, bytes(blob))
        w.write(LOG, bytes(8))
    return run


ARG_FAKES = {"Sys_GetValue": lambda mu: ARGS if struct.unpack("<I", bytes(mu.mem_read(
    mu.reg_read(x86.UC_X86_REG_ESP) + 4, 4)))[0] == 4 else 0, "Assert_MyHandler": lambda mu: 1,
    "Cmd_TokenizeStringKernel": log_kernel, "AssertCmdArgsConsistency": lambda mu: None}
ARG_SEEN = {"Sys_GetValue": "i", "Assert_MyHandler": "siiss", "Cmd_TokenizeStringKernel": "iiisb",
            "AssertCmdArgsConsistency": "x"}
STATES = [(0, [1]), (0, [3]), (2, [2, 4, 1]), (7, [1] * 8), (0, [0]), (8, [1] * 8)]
EACH_FAKES = {"Cmd_FindCommand": lambda mu: 0}

CASES += [
    {"name": "Cmd_Argc", "ret": "int", "builds": SERVER, "fakes": ARG_FAKES, "observe": ARG_SEEN,
     "inputs": [{"args": [], "setup": args_state(n, a)} for n, a in STATES]},
    {"name": "Cmd_Argv", "ret": "cstr", "builds": SERVER, "fakes": ARG_FAKES, "observe": ARG_SEEN,
     "inputs": [{"args": [i], "setup": args_state(n, a)} for n, a in STATES for i in (0, 1, 2, 3, 7, -1)]},
    {"name": "Cmd_TokenizeStringNoEval", "ret": "void", "builds": SERVER, "fakes": ARG_FAKES, "observe": ARG_SEEN,
     "inputs": [{"args": [b"map mp_raid\0"], "setup": args_state(0, [1], total_argv=t)} for t in (0, 40, 511)]},
    {"name": "Cmd_EndTokenizedString", "ret": "void", "builds": SERVER, "fakes": ARG_FAKES, "observe": ARG_SEEN,
     "inputs": [{"args": [], "setup": args_state(n, a)} for n, a in STATES + [(-1, [])]]},
    {"name": "Cmd_EndTokenizedStringKernel", "ret": "void", "builds": SERVER, "fakes": ARG_FAKES,
     "observe": ARG_SEEN, "inputs": [{"args": [ARGS], "setup": args_state(n, a)} for n, a in STATES + [(-1, [])]]},
    {"name": "?Cmd_ForEach@@YAXP6AXPBD@Z@Z", "ret": "void", "builds": SERVER, "fakes": EACH_FAKES,
     "observe": {"Cmd_FindCommand": "s"}, "inputs": [{"args": [CALLBACK], "setup": chain(l)} for l in LISTS]},
    {"name": "?Cmd_ForEach@@YAXW4LocalClientNum_t@@P6AX0PBD@Z@Z", "ret": "void", "builds": SERVER,
     "fakes": EACH_FAKES, "observe": {"Cmd_FindCommand": "is"},
     "inputs": [{"args": [0, CALLBACK], "setup": chain(l)} for l in LISTS]},
]


# --- Cmd_GetAutoCompleteFileList (server 006B2C70): the command found (faked) with or without an autocomplete
# directory and extension; FS_ListFiles faked (it sets the count) and observed.
CMD = OBJECTS + 0x9000
COUNT = OBJECTS + 0x9100


def cmd_record(found, directory, extension):
    def run(w):
        S_CMD["found"] = CMD if found else 0
        d = w.cstr(directory) if directory else 0
        e = w.cstr(extension) if extension else 0
        w.write(CMD, struct.pack("<IIIII", 0, 0, d, e, 0))
        w.u32(COUNT, 0x55)
    return run


def list_files(mu):
    sp = mu.reg_read(UC_ESP)
    count = struct.unpack("<I", bytes(mu.mem_read(sp + 16, 4)))[0]
    mu.mem_write(count, struct.pack("<i", 3))
    return OBJECTS + 0x9200


S_CMD = {}
from unicorn.x86_const import UC_X86_REG_ESP as UC_ESP
CASES.append({"name": "Cmd_GetAutoCompleteFileList", "ret": "uint", "builds": SERVER,
              "fakes": {"Cmd_FindCommand": lambda mu: S_CMD["found"], "FS_ListFiles": list_files,
                        "Assert_MyHandler": lambda mu: 1},
              "observe": {"Cmd_FindCommand": "s", "FS_ListFiles": "ssiqi", "Assert_MyHandler": "siiss"},
              "inputs": [{"args": [b"map", COUNT, track], "setup": cmd_record(found, d, e)}
                         for found, d, e in ((0, None, None), (1, None, None), (1, "maps/mp", None),
                                             (1, None, "ff"), (1, "maps/mp", "ff"), (1, "", ""))
                         for track in (12, 0)]})
