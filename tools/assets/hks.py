#!/usr/bin/env python3
"""List a Black Ops II (T6) Havok Script bytecode file: each function's instructions with constants resolved.

    python3 tools/assets/hks.py <file.lua>     (a LUI script, as a raw file from a zone: tools/assets/view.py)

LUI's scripts are raw files (ui/t6/*.lua, ui_mp/t6/*.lua) holding Havok Script 5.1 bytecode ("\x1bLuaQ"). The format,
as the Store build writes it: the header (magic, version 0x51, then 8 bytes of sizes and flags), a list of the
constant type names, then the main function. A function is its header (upvalues, parameters, vararg flag, registers,
instruction count, one more 32-bit field) padded to 4 bytes, its instructions (4 bytes: A 8 bits, C 9 bits, B 8 bits,
opcode 7 bits), its constants (a type byte; strings with a 64-bit length that counts the terminating zero, numbers as
32-bit floats), a footer (two 32-bit fields and the count of child functions), then the child functions. The opcode
numbering is CoDLuaDecompiler's HavokDefaultHavokLuaOpCodeTable, which the T6 reader there uses; this lister only
names and resolves operands, it doesn't decompile. docs/assets/lui.md says how the menus were read with it.
"""
import struct
import sys

OPS = ["GETFIELD", "TEST", "CALL_I", "CALL_C", "EQ", "EQ_BK", "GETGLOBAL", "MOVE", "SELF", "RETURN", "GETTABLE_S",
       "GETTABLE_N", "GETTABLE", "LOADBOOL", "TFORLOOP", "SETFIELD", "SETTABLE_S", "SETTABLE_S_BK", "SETTABLE_N",
       "SETTABLE_N_BK", "SETTABLE", "SETTABLE_BK", "TAILCALL_I", "TAILCALL_C", "TAILCALL_M", "LOADK", "LOADNIL",
       "SETGLOBAL", "JMP", "CALL_M", "CALL", "INTRINSIC_INDEX", "INTRINSIC_NEWINDEX", "INTRINSIC_SELF",
       "INTRINSIC_INDEX_LITERAL", "INTRINSIC_NEWINDEX_LITERAL", "INTRINSIC_SELF_LITERAL", "TAILCALL", "GETUPVAL",
       "SETUPVAL", "ADD", "ADD_BK", "SUB", "SUB_BK", "MUL", "MUL_BK", "DIV", "DIV_BK", "MOD", "MOD_BK", "POW",
       "POW_BK", "NEWTABLE", "UNM", "NOT", "LEN", "LT", "LT_BK", "LE", "LE_BK", "CONCAT", "TESTSET", "FORPREP",
       "FORLOOP", "SETLIST", "CLOSE", "CLOSURE", "VARARG", "TAILCALL_I_R1", "CALL_I_R1", "SETUPVAL_R1", "TEST_R1",
       "NOT_R1", "GETFIELD_R1", "SETFIELD_R1", "NEWSTRUCT", "DATA", "SETSLOTN", "SETSLOTI", "SETSLOT", "SETSLOTS",
       "SETSLOTMT", "CHECKTYPE", "CHECKTYPES", "GETSLOT", "GETSLOTMT", "SELFSLOT", "SELFSLOTMT", "GETFIELD_MM",
       "CHECKTYPE_D", "GETSLOT_D", "GETGLOBAL_MEM"]


class R:
    def __init__(self, b):
        self.b, self.p = b, 0

    def take(self, n):
        v = self.b[self.p:self.p + n]
        self.p += n
        return v

    def u8(self):
        return self.take(1)[0]

    def i32(self):
        return struct.unpack("<i", self.take(4))[0]

    def f32(self):
        return struct.unpack("<f", self.take(4))[0]


def read_function(r, depth=0):
    fn = {"upvals": r.i32(), "params": r.i32(), "vararg": r.u8() == 1, "regs": r.i32()}
    n = r.i32()
    r.i32()  # the Store build's T6 header has the extra field the T7 reader skips too
    extra = 4 - r.p % 4
    if 0 < extra < 4:
        r.take(extra)
    ins = []
    for _ in range(n):
        a, c, bb, fb = r.take(4)
        extra_c = bb & 1
        b = (bb >> 1) + (128 if fb & 1 else 0)
        op = fb >> 1
        bx = b * 512 + c + (256 if extra_c else 0)
        ins.append((OPS[op] if op < len(OPS) else f"OP{op}", a, b, c + (256 if extra_c else 0), bx, bx - 65536 + 1))
    consts = []
    for _ in range(r.i32()):
        t = r.u8()
        if t == 4:
            ln = struct.unpack("<Q", r.take(8))[0]  # size_t (8 in the PC builds' header)
            consts.append(r.take(ln - 1).decode("latin-1"))
            r.take(1)
        elif t == 3:
            consts.append(round(r.f32(), 4))
        elif t == 1:
            consts.append(r.u8() == 1)
        elif t == 0:
            consts.append(None)
        elif t in (11, 13):
            consts.append(("hash", r.take(8).hex()))
        else:
            raise ValueError(f"constant type {t} at {r.p}")
    r.i32(); r.f32()
    subs = r.i32()
    fn.update(ins=ins, consts=consts, children=[read_function(r, depth + 1) for _ in range(subs)])
    return fn


def k(fn, i):
    v = fn["consts"][i] if 0 <= i < len(fn["consts"]) else f"?k{i}"
    return repr(v)


def rk(fn, v):
    """An operand that is a register below 256, a constant from 256."""
    return k(fn, v - 256) if v >= 256 else f"r{v}"


def show(fn, path="main", out=None):
    out = out if out is not None else []
    out.append(f"function {path}  params={fn['params']} vararg={fn['vararg']} regs={fn['regs']} upvals={fn['upvals']}")
    for pc, (op, a, b, c, bx, sbx) in enumerate(fn["ins"]):
        if op in ("LOADK",):
            text = f"r{a} = {k(fn, bx)}"
        elif op in ("GETGLOBAL", "GETGLOBAL_MEM"):
            text = f"r{a} = _G[{k(fn, bx)}]"
        elif op == "SETGLOBAL":
            text = f"_G[{k(fn, bx)}] = r{a}"
        elif op in ("GETFIELD", "GETFIELD_R1", "GETFIELD_MM"):
            text = f"r{a} = r{b}.{fn['consts'][c] if c < len(fn['consts']) else c}"
        elif op in ("SETFIELD", "SETFIELD_R1"):
            text = f"r{a}.{fn['consts'][b] if b < len(fn['consts']) else b} = {rk(fn, c)}"
        elif op == "SELF":
            text = f"r{a+1} = r{b}; r{a} = r{b}:{rk(fn, c)}"
        elif op.startswith(("CALL", "TAILCALL")):
            text = f"r{a}(... {b - 1 if b else 'top'} args) -> {c - 1 if c else 'multi'}"
        elif op == "CLOSURE":
            text = f"r{a} = closure #{bx}"
        elif op in ("MOVE",):
            text = f"r{a} = r{b}"
        elif op in ("JMP",):
            text = f"jmp {pc + 1 + sbx}"
        elif op == "GETUPVAL":
            text = f"r{a} = upval{b}"
        elif op in ("EQ", "EQ_BK", "LT", "LT_BK", "LE", "LE_BK"):
            text = f"if ({rk(fn, b)} {op} {rk(fn, c)}) ~= {a} then skip"
        elif op in ("SETTABLE_S", "SETTABLE_S_BK", "SETTABLE", "SETTABLE_BK", "SETTABLE_N", "SETTABLE_N_BK"):
            text = f"r{a}[{rk(fn, b)}] = {rk(fn, c)}"
        else:
            text = f"a={a} b={b} c={c}"
        out.append(f"  {pc:4} {op:<16} {text}")
    for i, ch in enumerate(fn["children"]):
        show(ch, f"{path}.{i}", out)
    return out


def load(data):
    r = R(data)
    assert r.take(4) == b"\x1bLua", "not Lua bytecode"
    r.take(10)
    for _ in range(r.i32()):
        r.i32()
        r.take(r.i32())
    return read_function(r), r.p, len(data)


if __name__ == "__main__":
    main, pos, size = load(open(sys.argv[1], "rb").read())
    print("\n".join(show(main)))
    print(f"-- read {pos} of {size} bytes", file=sys.stderr)
