#!/usr/bin/env python3
"""Which registers the exe's code expects a function to leave alone (x64).

The Store exes are built with link-time code generation: a caller that knows its callee's code may keep a value in a
volatile register across the call, when the callee doesn't touch it. A replacement compiled on its own follows the
standard convention and may use every volatile register, so such a caller reads garbage after it.

kept(image, va) returns {register: [call site, ...]} for the volatile registers (rax and xmm0, the results, left out)
that the function at va never writes, in its own code (switches included) or in any it calls, and that some caller reads after the call
before writing them, directly or through the arguments of its next call. The scan follows both sides of each branch
until every register is written. It can report a register nobody needs (a variadic callee stores its unused argument
registers), so a report is to be looked at.

    python3 tools/recon/call_registers.py <exe> <va> [...]
"""
import functools
import re
import struct
import sys

from capstone import CS_AC_READ, CS_AC_WRITE, CS_ARCH_X86, CS_MODE_64, Cs
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG

VOLATILE = {}
for full, parts in {"rcx": "ecx cx cl ch", "rdx": "edx dx dl dh", "r8": "r8d r8w r8b", "r9": "r9d r9w r9b",
                    "r10": "r10d r10w r10b", "r11": "r11d r11w r11b"}.items():
    for name in [full] + parts.split():
        VOLATILE[name] = full
for i in range(1, 6):
    VOLATILE[f"xmm{i}"] = VOLATILE[f"ymm{i}"] = f"xmm{i}"
ALL = frozenset(VOLATILE.values())
ZEROING = {"xor", "sub", "xorps", "xorpd", "pxor", "pcmpeqd", "pcmpeqb", "pcmpeqw", "sbb"}
LIMIT = 400  # instructions followed from one place


class Image:
    def __init__(self, pe):
        self.base = pe.OPTIONAL_HEADER.ImageBase
        self.data = pe.get_memory_mapped_image()
        self.text = [(s.VirtualAddress, s.VirtualAddress + s.Misc_VirtualSize) for s in pe.sections
                     if s.Characteristics & 0x20000000]
        self.md = Cs(CS_ARCH_X86, CS_MODE_64)
        self.md.detail = True
        self.calls = {}
        for start, end in self.text:
            code = self.data[start:end]
            for m in re.finditer(rb"(?=[\xe8\xe9])", code):
                at = m.start()
                if at + 5 <= len(code):
                    to = start + at + 5 + struct.unpack_from("<i", code, at + 1)[0]
                    self.calls.setdefault(self.base + to, []).append((self.base + start + at, code[at]))

    @functools.lru_cache(maxsize=None)
    def at(self, va):
        rva = va - self.base
        if not any(start <= rva < end for start, end in self.text):
            return None
        return next(self.md.disasm(bytes(self.data[rva:rva + 16]), va, 1), None)

    def effect(self, ins):
        """(registers read, registers written) of the volatile ones."""
        reads, writes = set(), set()
        ops = ins.operands
        if ins.mnemonic in ZEROING and len(ops) == 2 and ops[0].type == ops[1].type == X86_OP_REG and \
                ops[0].reg == ops[1].reg:
            name = VOLATILE.get(ins.reg_name(ops[0].reg))
            return (set(), {name} if name else set())
        for op in ops:
            if op.type == X86_OP_REG:
                name = VOLATILE.get(ins.reg_name(op.reg))
                if name:
                    if op.access & CS_AC_READ:
                        reads.add(name)
                    if op.access & CS_AC_WRITE:
                        writes.add(name)
            elif op.type == X86_OP_MEM:
                for reg in (op.mem.base, op.mem.index):
                    name = VOLATILE.get(ins.reg_name(reg)) if reg else None
                    if name:
                        reads.add(name)
        for reg in ins.regs_read:
            name = VOLATILE.get(ins.reg_name(reg))
            if name:
                reads.add(name)
        for reg in ins.regs_write:
            name = VOLATILE.get(ins.reg_name(reg))
            if name:
                writes.add(name)
        return reads, writes

    @functools.lru_cache(maxsize=None)
    def needed(self, va, depth=0):
        """The volatile registers the code from va on reads before it writes them."""
        found, seen, work, steps = set(), {}, [(va, ALL)], 0
        while work and steps < LIMIT:
            at, live = work.pop()
            while live and steps < LIMIT:
                if live <= seen.get(at, frozenset()):
                    break
                seen[at] = seen.get(at, frozenset()) | live
                ins = self.at(at)
                steps += 1
                if ins is None or ins.mnemonic in ("ret", "int3", "ud2"):
                    break
                reads, writes = self.effect(ins)
                found |= reads & live
                live = live - reads - writes
                op = ins.operands[0] if ins.operands else None
                target = op.imm if op is not None and op.type == X86_OP_IMM else None
                if ins.mnemonic == "call":
                    if target is not None and depth < 3:
                        found |= self.needed(target, depth + 1) & live
                    break  # the callee may use what is left
                if ins.mnemonic == "jmp":
                    if target is None:
                        break
                    at = target
                    continue
                if ins.mnemonic[0] == "j" and target is not None:
                    work.append((target, live))
                at += ins.size
        return frozenset(found)


    def jump_table(self, va):
        """Where the switch's jump at va can go: MSVC loads a case's address, from the image's start, with
        mov r32, [base + index*4 + table]; add; jmp. The table ends at the first entry that is not in the code near."""
        for back in range(24, 3, -1):       # a start from which the code reads up to the jump
            run = list(self.md.disasm(bytes(self.data[va - self.base - back:va - self.base]), va - back))
            loads = [i for i in run if i.mnemonic == "mov" and len(i.operands) == 2 and i.operands[1].type == X86_OP_MEM
                     and i.operands[1].mem.scale == 4 and i.operands[1].mem.index and i.operands[1].mem.disp > 0]
            if not run or run[-1].address + run[-1].size != va or not loads:
                continue
            table, out = loads[-1].operands[1].mem.disp, []
            while True:
                rva = struct.unpack_from("<I", self.data, table + 4 * len(out))[0]
                if abs(self.base + rva - va) > 0x4000 or self.at(self.base + rva) is None:
                    return out
                out.append(self.base + rva)
        return []

    def written(self, va, wanted):
        """The volatile registers the function at va may write, with all it calls; all of them if it calls through a
        pointer or is too long to follow. Stops once it has every one of `wanted`."""
        done, seen, functions = set(), set(), [va]
        while functions:
            work = [functions.pop()]
            while work:
                at = work.pop()
                while at not in seen:
                    seen.add(at)
                    ins = self.at(at)
                    if ins is None or len(seen) > 20000:
                        return ALL
                    if ins.mnemonic in ("ret", "int3", "ud2"):
                        break
                    done |= self.effect(ins)[1]
                    if wanted <= done:
                        return frozenset(done)
                    op = ins.operands[0] if ins.operands else None
                    target = op.imm if op is not None and op.type == X86_OP_IMM else None
                    if ins.mnemonic == "call":
                        if target is None:
                            return ALL
                        functions.append(target)
                    elif ins.mnemonic == "jmp":
                        if target is None:
                            cases = self.jump_table(at)
                            if not cases:
                                return ALL
                            work += cases
                            break
                        at = target
                        continue
                    elif ins.mnemonic[0] == "j" and target is not None:
                        work.append(target)
                    at += ins.size
        return frozenset(done)


def kept(image, va):
    # (a tail call's own callers are not followed)
    sites = [(site, image.needed(site + 5)) for site, opcode in image.calls.get(va, []) if opcode == 0xE8]
    wanted = frozenset().union(*(regs for _, regs in sites))
    if not wanted:
        return {}
    out = {}
    for reg in wanted - image.written(va, wanted):
        out[reg] = [site for site, regs in sites if reg in regs]
    return out


def main():
    import pefile
    image = Image(pefile.PE(sys.argv[1], fast_load=True))
    for va in sys.argv[2:]:
        for reg, sites in sorted(kept(image, int(va, 16)).items()):
            print(f"{int(va, 16):X} {reg}: {', '.join(f'{s:X}' for s in sites[:8])}{' ...' if len(sites) > 8 else ''}")


if __name__ == "__main__":
    main()
