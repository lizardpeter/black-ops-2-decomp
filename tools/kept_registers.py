"""Registers the exe's callers expect a replaced function to leave alone.

The Store exe is built with link-time code generation: a caller that knows its callee keeps values in registers the
x64 convention calls volatile (RCX, RDX, R8 to R11, XMM1 to XMM5) across the call when the callee doesn't write them.
A replacement compiled on its own writes them freely, so such a caller then goes on with garbage: R_CullBoxLeaf's
(1407567B0) kept its box pointer in RCX, and the game crashed as a match started (records/bugs.tsv B0178).

kept(pe, sizes, targets) follows the code after every direct call of each target and returns
{target: {register: [call sites]}} for each such register read before it is written. A target reached by a tail
jump is followed from the calls of the function that jumps. Functions called through a pointer need nothing: whoever
calls through a pointer can't know the callee.

    python3 tools/kept_registers.py <exe> [<t6_enhanced.dll>]    lists them for the DLL's redirects
"""
import struct
import sys

import capstone
from capstone import x86

GPR = {name: reg for reg, names in {
    "rax": "rax eax ax al ah", "rcx": "rcx ecx cx cl ch", "rdx": "rdx edx dx dl dh", "r8": "r8 r8d r8w r8b",
    "r9": "r9 r9d r9w r9b", "r10": "r10 r10d r10w r10b", "r11": "r11 r11d r11w r11b"}.items() for name in names.split()}
VOLATILE = {"rcx", "rdx", "r8", "r9", "r10", "r11", *(f"xmm{i}" for i in range(1, 6))}
ARGUMENTS = ("rcx", "rdx", "r8", "r9", "xmm0", "xmm1", "xmm2", "xmm3")
# instructions whose destination is only merged into (the upper lanes) or doesn't matter: a write, not a read
MERGES = ("movss", "movsd", "cvt", "sqrtss", "sqrtsd", "rcpss", "rsqrtss", "movlps", "movhps", "pshuf")
LIMIT = 4000  # instructions followed per call site


def family(name):
    return GPR.get(name, name)


class Code:
    def __init__(self, pe, sizes):
        self.base = pe.OPTIONAL_HEADER.ImageBase
        text = next(s for s in pe.sections if s.Name.startswith(b".text"))
        self.start = self.base + text.VirtualAddress
        self.text = text.get_data()
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
        self.md.detail = True
        self.cache, self.reads, self.homes, self.writes = {}, {}, {}, {}
        self.functions = sorted(sizes)
        self.sizes = sizes

    def at(self, va):
        """(reads, writes, kind, target, next) of the instruction at va, by register family"""
        if va not in self.cache:
            offset = va - self.start
            i = next(self.md.disasm(self.text[offset:offset + 15], va, 1), None) if 0 <= offset < len(self.text) else None
            if i is None:
                self.cache[va] = (set(), set(), "stop", None, va)
                return self.cache[va]
            r, w = i.regs_access()
            reads, writes = ({family(i.reg_name(x)) for x in s} for s in (r, w))
            ops = i.operands
            if ops and ops[0].type == x86.X86_OP_REG:
                first = family(i.reg_name(ops[0].reg))
                if len(ops) >= 2 and ops[1].type == x86.X86_OP_REG and ops[1].reg == ops[0].reg and \
                        i.mnemonic.startswith(("xor", "pxor", "sub", "psub", "pcmpeq")):
                    reads.discard(first)  # a zeroing idiom
                elif i.mnemonic.startswith(MERGES) and (ops[1].type != x86.X86_OP_REG or ops[1].reg != ops[0].reg):
                    if not any(o.type == x86.X86_OP_MEM and first in (family(i.reg_name(o.mem.base) or ""),
                                                                     family(i.reg_name(o.mem.index) or "")) for o in ops):
                        reads.discard(first)
            # a store to the stack: how a variadic function begins, saving RDX, R8 and R9 whatever it was given
            home = i.mnemonic == "mov" and len(ops) == 2 and ops[0].type == x86.X86_OP_MEM and \
                i.reg_name(ops[0].mem.base) in ("rsp", "rax", "rbp") and ops[1].type == x86.X86_OP_REG
            self.homes[va] = {family(i.reg_name(ops[1].reg))} - {"rax"} if home else set()
            kind = ("call" if i.group(capstone.CS_GRP_CALL) else "stop" if i.group(capstone.CS_GRP_RET) or
                    i.mnemonic in ("int3", "ud2") else "jump" if i.mnemonic == "jmp" else
                    "branch" if i.group(capstone.CS_GRP_JUMP) else "")
            target = ops[0].imm if kind in ("call", "jump", "branch") and ops[0].type == x86.X86_OP_IMM else None
            self.cache[va] = (reads, writes, kind, target, va + i.size)
        return self.cache[va]

    def variadic(self, va):
        saved = set()
        for _ in range(8):
            after = self.at(va)[4]
            saved |= self.homes.get(va, set())
            va = after
        return {"r8", "r9"} <= saved

    def read_first(self, va, registers, depth=2):
        """The given registers that code from va reads before it writes them. A call counts as reading the argument
        registers its callee does (looked up depth calls deep), then ends every volatile register."""
        found, seen, todo, steps = set(), {}, [(va, frozenset(registers))], 0
        variadic = depth < 2 and self.variadic(va)
        while todo and steps < LIMIT:
            va, live = todo.pop()
            live = live - found
            if not live or live <= seen.get(va, frozenset()):
                continue
            seen[va] = live | seen.get(va, frozenset())
            steps += 1
            reads, writes, kind, target, after = self.at(va)
            if variadic:
                reads = reads - self.homes.get(va, set())
            found |= live & reads
            live = live - reads - writes
            if kind == "call":
                if target is not None and depth and live & set(ARGUMENTS):
                    key = (target, depth)
                    if key not in self.reads:
                        self.reads[key] = set()  # recursion reads nothing new
                        self.reads[key] = self.read_first(target, ARGUMENTS, depth - 1)
                    found |= live & self.reads[key]
                continue
            if kind == "stop":
                continue
            if target is not None:
                todo.append((target, live))
            if kind != "jump":
                todo.append((after, live))
        return found

    def written(self, va, depth=0):
        """The volatile registers the function at va, or one it calls, writes; all of them once it calls through a
        pointer."""
        if va in self.writes:
            return self.writes[va]
        self.writes[va] = set()  # recursion writes nothing new
        found, seen, todo = set(), set(), [va]
        while todo and not found >= VOLATILE:
            va_ = todo.pop()
            if va_ in seen:
                continue
            seen.add(va_)
            _, writes, kind, target, after = self.at(va_)
            found |= writes & VOLATILE
            if kind in ("call", "jump") and target is None or kind == "call" and depth > 6:
                found = set(VOLATILE)
            elif kind == "call":
                found |= self.written(target, depth + 1)
            if kind != "call" and target is not None:
                todo.append(target)
            if kind not in ("stop", "jump"):
                todo.append(after)
        self.writes[va] = found
        return found

    def branches(self, targets):
        """Every direct call and jump (rel32) in .text to one of targets: {target: [(va, is call)]}"""
        out = {}
        for opcode in (0xE8, 0xE9):
            at = self.text.find(bytes([opcode]))
            while at >= 0:
                if at + 5 <= len(self.text):
                    target = self.start + at + 5 + struct.unpack_from("<i", self.text, at + 1)[0]
                    if target in targets:
                        out.setdefault(target, []).append((self.start + at, opcode == 0xE8))
                at = self.text.find(bytes([opcode]), at + 1)
        return out

    def function(self, va):
        import bisect
        i = bisect.bisect_right(self.functions, va) - 1
        return self.functions[i] if i >= 0 and va < self.functions[i] + self.sizes[self.functions[i]] else None


def kept(pe, sizes, targets):
    code, result = Code(pe, sizes), {t: {} for t in targets}
    pending, done = {t: {t} for t in targets}, set()  # function -> the targets its callers end up in
    while pending:
        sites = code.branches(set(pending))
        following = {}
        for function, reached in pending.items():
            done |= {(function, t) for t in reached}
            for va, is_call in sites.get(function, ()):
                if is_call:
                    for register in code.read_first(va + 5, VOLATILE):
                        for t in reached:
                            result[t].setdefault(register, []).append(va)
                else:
                    outer = code.function(va)
                    if outer is not None and outer != function:
                        new = {t for t in reached if (outer, t) not in done}
                        if new:
                            following.setdefault(outer, set()).update(new)
        pending = following
    for t, registers in result.items():
        for register in set(registers) & code.written(t):
            del registers[register]  # the original writes it, so no caller can count on it
    return {t: r for t, r in result.items() if r}


def pdata(pe):
    table = pe.OPTIONAL_HEADER.DATA_DIRECTORY[3]
    data, base = pe.get_data(table.VirtualAddress, table.Size), pe.OPTIONAL_HEADER.ImageBase
    return {base + b: e - b for b, e, _ in struct.iter_unpack("<III", data) if b}


def main():
    import pefile
    exe, dll = pefile.PE(sys.argv[1], fast_load=True), pefile.PE(sys.argv[2])
    exports = {e.name.decode(): e.address for e in dll.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
    names = {a: n for n, a in exports.items()}
    table = exports["t6_redirects"]
    count, = struct.unpack("<Q", dll.get_data(table, 8))
    targets = {}
    for i in range(count):
        rva, to = struct.unpack("<QQ", dll.get_data(table + 8 + 32 * i, 16))
        # what was listed before the entries that keep them were added is still listed: the callers haven't changed
        targets[exe.OPTIONAL_HEADER.ImageBase + rva] = names.get(to - dll.OPTIONAL_HEADER.ImageBase, hex(to))
    for t, registers in sorted(kept(exe, pdata(exe), targets).items()):
        print(f"{t:X} {targets[t]}: " + "; ".join(f"{r} after {', '.join(f'{v:X}' for v in sorted(set(s))[:4])}"
                                                 for r, s in sorted(registers.items())))


if __name__ == "__main__":
    main()
