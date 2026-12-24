"""botlib/l_script.cpp and l_precomp.cpp, Store MP: the menu files' tokenizer and preprocessor.

The script reader's functions run on made-up text. The preprocessor's get their tokens from a faked PC_ReadSourceToken (or
PS_ReadToken) out of a short made-up list; malloc gives them made-up memory and free is observed. The errors' texts are
formatted and thrown away, so what they are given is what is compared.
"""
import functools
import random
import struct

import symbols
from auto import POOL
from harness import OBJECTS
from unicorn import x86_const as X

BUILD = "t6mp_msstore"
SOURCE, SCRIPT, TEXT, TOKEN, HASH, HEAP = (OBJECTS + k for k in (0x40000, 0x41000, 0x43000, 0x45000, 0x46000, 0x50000))
S = {}
MEM_ID = 0x12345678


@functools.lru_cache(None)
def va(name):
    return symbols.resolve(BUILD, name)[0]


def reg(mu, r):
    return mu.reg_read(getattr(X, "UC_X86_REG_" + r))


def call(name, inputs, ret="int", **more):
    return {"name": name, "ret": ret, "builds": [BUILD], "inputs": inputs, "imports": IMPORTS, **more}


def malloc(m, mu):
    size = reg(mu, "RCX")
    m.observed.append(("malloc", size))
    S["heap"] += 1
    if S.get("empty") == S["heap"]:
        mu.reg_write(X.UC_X86_REG_RAX, 0)
        return
    at = HEAP + 0x1000 * S["heap"]
    m.mu.mem_write(at, b"\xAA" * 0x500)
    mu.reg_write(X.UC_X86_REG_RAX, at)


def free(m, mu):
    m.observed.append(("free", reg(mu, "RCX")))


IMPORTS = {"api-ms-win-crt-heap-l1-1-0.dll!malloc": (malloc, 1), "api-ms-win-crt-heap-l1-1-0.dll!free": (free, 1)}
ERRORS = {"ScriptError": lambda mu: None, "ScriptWarning": lambda mu: None}


# -- l_script.cpp

def script(pieces, flags=(0,), least=0, most=12):
    """A script_s at SCRIPT whose text is made of `pieces`."""
    def setup(w, seed):
        rnd = random.Random(seed)
        text = b"".join(rnd.choice(pieces) for _ in range(rnd.randrange(least, most)))
        w.write(TEXT, text + b"\0" + b"Z" * 40 + b"\0")
        w.write(SCRIPT, bytes(0x4D8))
        w.write(SCRIPT + 0x48, struct.pack("<QQ", TEXT, TEXT + len(text)))
        w.write(SCRIPT + 0x74, struct.pack("<I", 7))
        w.write(SCRIPT + 0x80, struct.pack("<I", rnd.choice(flags)))
        w.write(TOKEN, b"\x11" * 0x430)
        w.write(TOKEN + 0x400, struct.pack("<II", 0, 0))
    return setup


def read(name, pieces, args=lambda rnd: [], seeds=300, **more):
    make = script(pieces, **{k: more.pop(k) for k in ("flags", "least", "most") if k in more})
    return call(name, [{"args": [("q", SCRIPT)] + args(random.Random(f"{name}{i}")),
                        "setup": lambda w, i=i: make(w, f"{name} {i}")} for i in range(seeds)], **more)


SPACES = (b" ", b"\n", b"\t", b"//", b"/*", b"*/", b"/", b"*", b"a", b"\x80", b"\r\n", b"\n")
ESCAPES = [c.encode() for c in "\\nrtvbfa'\"?xq"] + [b"x", b"x4", b"xFf", b"zZ", b"0", b"65", b"300", b"9", b"x1fF"]
STRINGS = (b"a", b"B ", b"\\n", b"\\", b"\\x41", b'"', b'"', b'" "', b"' '", b"'", b"\n", b'" /* x */ "', b"\xe9", b" \n ", b"x" * 300, b"y" * 1022, b"z" * 1019)
NUMBERS = [c.encode() for c in "0123456789..aAfFxXbBlLuU -"] + [b"0x", b"0b", b"01", b"12", b"1" * 1022, b"lu", b"0x" + b"a" * 1022, b"0b" + b"1" * 1022]


def number(name="NumberValue"):
    """The texts PS_ReadNumber makes, and ones it doesn't."""
    texts = {0x8: ("0", "17", "4294967295", "99999999999", ""), 0x200: ("0", "017", "0777", "01", "0"),
             0x100: ("0x", "0x1f", "0xA0", "0xfFbC", "0x123456789", "0xg"), 0x400: ("0b", "0b101", "0b1111111"),
             0x808: ("1.5", "0.25", ".5", "1.", "12.0625", "1.2.3", "3", "100000.000001", "9999999999.5", "", ".", "0.00000000001"),
             0xA00: ("0.75",), 0: ("5",), 0x2000: ("12",)}
    inputs = []
    for subtype, some in texts.items():
        for text in some:
            for behind in (b"", b"7\0", b"4.4\0"):  # what is read behind the end of "1."
                def setup(w, data=text.encode() + b"\0" + behind):
                    w.write(TOKEN, bytes(0x40))
                    w.write(TOKEN, data)
                inputs.append({"args": [("q", TOKEN), subtype, ("q", TOKEN + 0x408), ("q", TOKEN + 0x410)], "setup": setup})
    return call(name, inputs, ret="void")


def error(name, bits):
    """The text and what it is formatted from; the first argument is a script or a source."""
    def setup(w, seed):
        rnd = random.Random(seed)
        w.write(SCRIPT + 0x80, struct.pack("<I", rnd.choice((0, bits, 3, 3 - bits))))
    formatted = {"api-ms-win-crt-stdio-l1-1-0.dll!__stdio_common_vsprintf": (vsprintf, 0)}
    texts = (b"no number\0", b"%d apples\0", b"%s is %d\0")
    return call(name, [{"args": [("q", SCRIPT), texts[i % 3], b"it\0" if i % 3 == 2 else 5 + i, 9],
                        "setup": lambda w, i=i: setup(w, i)} for i in range(24)], ret="void") | {"imports": formatted}


def vsprintf(m, mu):
    """__stdio_common_vsprintf(options, buffer, count, format, locale, arguments)"""
    locale, args = struct.unpack("<QQ", bytes(mu.mem_read(reg(mu, "RSP") + 0x28, 16)))
    text = m.read_cstr(reg(mu, "R9"))
    n = str(text).count("%")
    m.observed.append(("format", reg(mu, "RCX"), reg(mu, "R8"), text, locale, bytes(mu.mem_read(args, 8 * n))[:12 if n == 2 else 4]
                       if n else b""))
    mu.reg_write(X.UC_X86_REG_RAX, 1)


# -- l_precomp.cpp

def token_bytes(text, kind, crossed):
    return struct.pack("<1024siiIxxxxdQQiiQ", text, kind, 0x55, 77, 1.5, 0x1111, 0x2222, 3, crossed, 0x7777)


def tokens(rnd):
    """What is still to be read: a few names, numbers and line ends, each maybe on a new line."""
    return [token_bytes(rnd.choice((b"AB", b"BA", b"name", b"name", b"\\", b"\\", b"other", b"", b"\\x")), rnd.choice((4, 4, 4, 3)),
                        rnd.choice((0, 0, 0, 1, 2))) for _ in range(rnd.randrange(5))]


def next_token(register):
    def run(mu):
        if not S["tokens"]:
            return 0
        S["m"].mu.mem_write(reg(mu, register), S["tokens"].pop(0))
        return 1
    return run


def source(w, seed, empty=0):
    rnd = random.Random(seed)
    S.clear()
    S.update(m=w.m, rnd=rnd, heap=0, tokens=tokens(rnd), value=rnd.choice((0, 0, 1, -5, 7, 0x7FFFFFFF, -0x80000000)),
             fvalue=rnd.choice((0.0, 1.0, -2.346, 1234.5678, -0.001, 3e9, -0.0)), read=rnd.random() < 0.85)
    if empty and rnd.random() < 0.1:
        S["empty"] = 1
    w.write(SOURCE, bytes(0x4F0))
    w.write(SCRIPT - 0x10, struct.pack("<QII", 0, 0, rnd.choice((MEM_ID, MEM_ID, 0))) + bytes(0x4D8))
    w.write(SCRIPT + 0x48, struct.pack("<QQ", TEXT, rnd.choice((TEXT, TEXT + 1))))
    w.write(SCRIPT + 0x74, struct.pack("<I", 7))
    second = SCRIPT + 0x800
    w.write(second - 4, struct.pack("<I", MEM_ID) + bytes(0x4D8))
    w.write(second + 0x48, struct.pack("<QQ", TEXT, TEXT))
    table = SCRIPT + 0x1000
    w.write(table - 4, struct.pack("<I", rnd.choice((MEM_ID, 0))))
    w.write(SCRIPT + 0x90, struct.pack("<Q", rnd.choice((0, table))))
    w.write(SCRIPT + 0x4D0, struct.pack("<Q", rnd.choice((0, second))))
    w.write(SOURCE + 0x88, struct.pack("<Q", SCRIPT))
    w.write(SOURCE + 0xA0, struct.pack("<Q", HASH))
    # the indents, each GetMemory's, of this file or another
    indents = OBJECTS + 0x48000
    count = rnd.randrange(4)
    w.write(SOURCE + 0xA8, struct.pack("<Q", indents + 0x40 if count else 0))
    w.write(SOURCE + 0xB0, struct.pack("<i", rnd.choice((0, 0, 0, 1, 2))))
    for i in range(1, count + 1):
        w.write(indents + 0x40 * i - 4, struct.pack("<IiiQQ", rnd.choice((MEM_ID, MEM_ID, 0)), rnd.choice((0, 1, 1, 2, 4, 8)),
                                                    rnd.choice((0, 1, 1, 2)), rnd.choice((SCRIPT, SCRIPT, second)),
                                                    indents + 0x40 * (i + 1) if i < count else 0))
    # one token put back
    back = OBJECTS + 0x49000
    w.write(back - 4, struct.pack("<I", rnd.choice((MEM_ID, 0))) + token_bytes(b"back", 4, 0))
    S["back"] = back
    # defines: "AB" and "BA" and "name" and another, by the hash PC_NameHash gives them
    w.write(HASH, bytes(0x2000))
    defines = OBJECTS + 0x4A000
    chains = {}
    for i, text in enumerate(rnd.sample((b"AB", b"BA", b"name", b"name2", b""), rnd.randrange(5))):
        chains.setdefault(name_hash(b"name" if text == b"name2" else text), []).append((i, text))
    for h, chain in chains.items():
        rnd.shuffle(chain)
        for k, (i, text) in enumerate(chain):
            at = defines + 0x100 * i
            following = defines + 0x100 * chain[k + 1][0] if k + 1 < len(chain) else 0
            w.write(at + 0x80, text + b"\0")
            w.write(at, struct.pack("<Qi", at + 0x80, rnd.choice((0, 0, 1, 2))))
            w.write(at + 0x30, struct.pack("<Q", following))
        w.write(HASH + 8 * h, struct.pack("<Q", defines + 0x100 * chain[0][0]))
    w.write(va("numtokens"), struct.pack("<i", 3))


def name_hash(text):
    h = sum(c * (119 + i) for i, c in enumerate(text)) & 0xFFFFFFFF
    return (h ^ h >> 10 ^ h >> 20) & 1023


def evaluated(mu):
    if reg(mu, "RDX"):
        S["m"].mu.mem_write(reg(mu, "RDX"), struct.pack("<i", S["value"]))
    if reg(mu, "R8"):
        S["m"].mu.mem_write(reg(mu, "R8"), struct.pack("<d", S["fvalue"]))
    S["m"].observed.append(("evaluate", reg(mu, "RDX") != 0, reg(mu, "R8") != 0, reg(mu, "R9") & 0xFFFFFFFF))
    return S["read"]


def errors(mu):
    """SourceError's text, and its one value where the text has one."""
    text = S["m"].read_cstr(reg(mu, "RDX"))
    S["m"].observed.append(("error", text, S["m"].read_cstr(reg(mu, "R8")) if "%" in str(text) else None))


def out_of_memory(mu):
    S["m"].observed.append(("out of memory",))
    mu.reg_write(X.UC_X86_REG_RAX, 0)
    S["m"].end_call()


FAKES = {"SourceError": errors, "PC_ReadSourceToken": next_token("RDX"), "PC_Evaluate": evaluated,
         "PC_DollarEvaluate": evaluated, "PC_FreeDefine": lambda mu: None, "UnreadSignToken": lambda mu: None,
         "Store_ImageAllocFatal": out_of_memory}
OBSERVED = {"SourceError": "q", "PC_ReadSourceToken": "q", "PC_Evaluate": "q", "PC_DollarEvaluate": "q", "PC_FreeDefine": "q",
            "UnreadSignToken": "q"}


def directive(name, uses=(), args=lambda rnd: [], seeds=300, ret="int", first=SOURCE, empty=1, prepare=None, **more):
    used = {"SourceError", "Store_ImageAllocFatal", *uses}

    def run(w, i):
        source(w, f"{name} {i}", empty)
        if prepare:
            prepare(w, S["rnd"])
    return call(name, [{"args": ([("q", first)] if first else []) + args(random.Random(f"{name}{i}")),
                        "setup": lambda w, i=i: run(w, i)} for i in range(seeds)], ret=ret,
                fakes={k: v for k, v in FAKES.items() if k in used} | more.pop("fakes", {}),
                observe={k: v for k, v in OBSERVED.items() if k in used} | more.pop("observe", {}), **more)


READ = ("PC_ReadSourceToken",)


def put_back(w, rnd):
    w.write(SOURCE + 0x90, struct.pack("<Q", rnd.choice((0, 0, S["back"]))))
    w.write(TOKEN, b"\x22" * 0x438)


def a_token(w, rnd):
    w.write(TOKEN, token_bytes(b"copied", 3, 1))


def handles(w, rnd):
    w.write(va("sourceFiles"), struct.pack("<64Q", *(rnd.choice((0, SOURCE, SOURCE)) for _ in range(64))))
    w.write(TOKEN, b"\x22" * 0x410)
    S["tokens"] = [token_bytes(rnd.choice((b'"quoted"', b'"', b'""', b"", b'open"', b'"left', b"plain", b"x" * 1000)),
                               rnd.choice((1, 1, 1, 3, 4)), 0)]
    w.write(TOKEN + 0xF, rnd.choice((b'"', b"\0")))
    S["tokens"][0] = S["tokens"][0][:0x410] + struct.pack("<d", rnd.choice((1.5, 1e300, -0.1))) + S["tokens"][0][0x418:]


# PS_ReadEscapeCharacter never gives 0, so what PS_ReadString does then (1400B8EF8) can't be reached.
# Nor can PC_CopyToken's own out of memory error (1400B4934): GetMemory, inlined, has given up by then.
CASES = [
    error("ScriptError", 1),
    error("ScriptWarning", 2),
    error("SourceError", 0),
    read("PS_ReadWhiteSpace", SPACES, seeds=600),
    read("PS_ReadEscapeCharacter", ESCAPES, args=lambda rnd: [("q", TOKEN)], least=1, most=5, seeds=400, fakes=ERRORS,
         observe={"ScriptError": "qs", "ScriptWarning": "qs"}),
    read("PS_ReadString", STRINGS, args=lambda rnd: [("q", TOKEN), rnd.choice((0x22, 0x22, 0x27, 0x23))], least=1, seeds=900,
         flags=(0, 0, 0, 4, 8, 12), fakes=ERRORS, observe={"ScriptError": "qs", "ScriptWarning": "qs"}),
    number(),
    read("PS_ReadNumber", NUMBERS, args=lambda rnd: [("q", TOKEN)], least=1, seeds=900, fakes=ERRORS,
         observe={"ScriptError": "qsi"}),
    directive("PC_PushIndent", args=lambda rnd: [rnd.choice((1, 2, 4, 8, 16)), rnd.randrange(3)], ret="void", seeds=60),
    directive("PC_CopyToken", first=TOKEN, prepare=a_token, ret="uint64", seeds=40),
    directive("PC_ReadSourceToken", args=lambda rnd: [("q", TOKEN)], prepare=put_back, fakes={"PS_ReadToken": next_token("RDX")},
              observe={"PS_ReadToken": "qq"}, seeds=400),
    directive("PC_Directive_undef", READ + ("PC_FreeDefine",), seeds=500),
    directive("PC_Directive_if_def", READ, args=lambda rnd: [rnd.choice((8, 16))], seeds=500),
    directive("PC_Directive_else"),
    directive("PC_Directive_endif"),
    directive("PC_Directive_elif", ("PC_Evaluate",)),
    directive("PC_Directive_if", ("PC_Evaluate",)),
    directive("PC_Directive_line", seeds=8),
    directive("PC_Directive_error", READ),
    directive("PC_Directive_pragma", READ),
    directive("PC_DollarDirective_evalint", ("PC_DollarEvaluate", "UnreadSignToken")),
    directive("PC_DollarDirective_evalfloat", ("PC_DollarEvaluate", "UnreadSignToken")),
    directive("PC_ReadTokenHandle", first=None, args=lambda rnd: [rnd.choice((0, 1, 2, 63, 64, -1, 5)) & 0xFFFFFFFF, ("q", TOKEN)],
              prepare=handles, fakes={"PC_ReadToken": next_token("RDX")}, observe={"PC_ReadToken": "q"}),
]
