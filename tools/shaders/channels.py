#!/usr/bin/env python3
"""What a pixel shader does with each channel of each texture it samples: a data-flow pass over the SM4 code
(tools/shaders/sm4.py decodes it).

Every component of every sample result is labelled (texture register, channel). Labels follow the data through the
code, component by component (a dot product's result depends on all the components it reads), and where a labelled
value ends up is recorded:

- `color` / `alpha`: it reaches the first render target's RGB / alpha (o0);
- `output`: it reaches another output;
- `discard`: it decides a discard (alpha test, clip);
- `branch`: it decides a branch or a select;
- `coord`: it is part of another sample's coordinates (a normal looking up a probe or lighting volume);
- `lod`: it sets another sample's mip level (gloss choosing the reflection probe's blur);
- `squared`: the shader multiplies it by itself straight after sampling (the game's gamma 2: colours are stored as
  the square root of linear and squared on read, and the result is written back through sqrt).

Straight-line flow is exact; inside an if, a write joins the old labels with the new ones; loop bodies are run
twice. That over-approximates where data can go, never under.

    python3 tools/shaders/channels.py <shader.dxbc>
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sm4  # noqa: E402

COMPONENTWISE = {
    "ADD", "MUL", "MAD", "MIN", "MAX", "MOV", "DIV", "EXP", "LOG", "FRC", "SQRT", "RSQ", "ROUND_NE", "ROUND_NI",
    "ROUND_PI", "ROUND_Z", "FTOI", "FTOU", "ITOF", "UTOF", "AND", "OR", "XOR", "NOT", "IADD", "IMUL", "IMAD", "IMAX",
    "IMIN", "INEG", "ISHL", "ISHR", "USHR", "UMAX", "UMIN", "UDIV", "EQ", "NE", "LT", "GE", "IEQ", "INE", "ILT",
    "IGE", "ULT", "UGE", "DERIV_RTX", "DERIV_RTY", "MOVC",
}
DOTS = {"DP2": 2, "DP3": 3, "DP4": 4}
SAMPLES = {"SAMPLE", "SAMPLE_B", "SAMPLE_L", "SAMPLE_D", "SAMPLE_C", "SAMPLE_C_LZ", "LD", "LD_MS", "GATHER4"}


class Flow:
    def __init__(self, shader: sm4.Shader):
        self.s = shader
        self.regs = {}            # (kind, index, component) -> frozenset of labels
        self.uses = {}            # label -> set of sinks
        self.depth = 0            # conditional nesting: writes join instead of replacing
        self.sampled = {}         # texture register -> channels the code samples

    def _key(self, o, c):
        if o.type == "TEMP":
            return ("r", o.indices[0][0], c)
        if o.type == "INDEXABLE_TEMP":
            return ("x", o.indices[0][0], c)      # the whole array, per component
        if o.type == "OUTPUT":
            return ("o", o.indices[0][0], c)
        return None

    def read(self, o, comps):
        out = set()
        for c in comps:
            k = self._key(o, c)
            if k is not None:
                out |= self.regs.get(k, frozenset())
        for _, rel in o.indices:
            if rel is not None:
                out |= self.read(rel, rel.leading(1))
        return out

    def src(self, o, mask):
        """Per destination component (of mask) the labels its source component carries."""
        return {i: self.read(o, [o.comps_for_mask(1 << i)[0]]) for i in range(4) if mask >> i & 1}

    def write(self, o, i, labels):
        k = self._key(o, i)
        if k is None:
            return
        if k[0] == "x" or self.depth:
            labels = set(labels) | self.regs.get(k, frozenset())
        self.regs[k] = frozenset(labels)
        if k[0] == "o":
            sink = ("alpha" if i == 3 else "color") if k[1] == 0 else "output"
            for lab in labels:
                self.uses.setdefault(lab, set()).add(sink)

    def sink(self, labels, what):
        for lab in labels:
            self.uses.setdefault(lab, set()).add(what)

    def run(self):
        code = self.s.code
        # loops: run each body twice by unrolling the instruction list
        expanded, stack = [], []
        for ins in code:
            expanded.append(ins)
        self._run(expanded)
        # second pass over loop bodies
        starts = [i for i, ins in enumerate(code) if ins.name == "LOOP"]
        for st in starts:
            depth, j = 0, st
            while j < len(code):
                if code[j].name == "LOOP":
                    depth += 1
                elif code[j].name == "ENDLOOP":
                    depth -= 1
                    if depth == 0:
                        break
                j += 1
            self.depth += 1
            self._run(code[st + 1:j])
            self.depth -= 1
        return self

    def _run(self, code):
        last_sample = {}          # temp component -> the label it holds unchanged since its sample (mov, mul by
        #                           a value with no texture label such as a vertex colour)
        for ins in code:
            n, ops = ins.name, ins.operands
            if n in ("IF", "LOOP", "SWITCH"):
                if n == "IF":
                    self.sink(self.read(ops[0], ops[0].leading(1)), "branch")
                self.depth += 1
                continue
            if n in ("ENDIF", "ENDLOOP", "ENDSWITCH"):
                self.depth -= 1
                continue
            if n in ("BREAKC", "CONTINUEC", "RETC"):
                self.sink(self.read(ops[0], ops[0].leading(1)), "branch")
                continue
            if n == "DISCARD":
                self.sink(self.read(ops[0], ops[0].leading(1)), "discard")
                continue
            if not ops:
                continue
            dest = ops[0]
            mask = dest.dest_mask()
            if n in SAMPLES:
                coord, res = ops[1], ops[2]
                treg = res.indices[0][0]
                self.sink(self.read(coord, [0, 1, 2]), "coord")
                if n == "SAMPLE_L":
                    self.sink(self.read(ops[4], ops[4].leading(1)), "lod")
                elif n == "SAMPLE_B":
                    self.sink(self.read(ops[4], ops[4].leading(1)), "lod")
                elif n == "SAMPLE_D":
                    self.sink(self.read(ops[4], [0, 1, 2]) | self.read(ops[5], [0, 1, 2]), "lod")
                elif n in ("SAMPLE_C", "SAMPLE_C_LZ"):
                    self.sink(self.read(ops[4], ops[4].leading(1)), "coord")
                fresh = {k: v for k, v in last_sample.items()
                         if not (dest.type == "TEMP" and k[0] == dest.indices[0][0] and mask >> k[1] & 1)}
                for i in range(4):
                    if mask >> i & 1:
                        ch = res.comps_for_mask(1 << i)[0]
                        self.sampled.setdefault(treg, set()).add(ch)
                        lab = (treg, ch)
                        self.write(dest, i, {lab})
                        if dest.type == "TEMP":
                            fresh[(dest.indices[0][0], i)] = lab
                last_sample = fresh
                continue
            if n == "SINCOS":
                srcs = self.src(ops[2], ops[0].dest_mask() | ops[1].dest_mask())
                for d in (ops[0], ops[1]):
                    for i, labs in srcs.items():
                        if d.dest_mask() >> i & 1:
                            self.write(d, i, labs)
                last_sample = self._forget(last_sample, ops[0], ops[0].dest_mask())
                last_sample = self._forget(last_sample, ops[1], ops[1].dest_mask())
                continue
            if n in DOTS:
                k = DOTS[n]
                labs = set()
                for o in ops[1:]:
                    labs |= self.read(o, o.leading(k))
                for i in range(4):
                    if mask >> i & 1:
                        self.write(dest, i, labs)
                last_sample = self._forget(last_sample, dest, mask)
                continue
            if n in ("RESINFO", "SAMPLE_INFO", "SAMPLE_POS", "LOD"):
                for i in range(4):
                    if mask >> i & 1:
                        self.write(dest, i, set())
                last_sample = self._forget(last_sample, dest, mask)
                continue
            if n not in COMPONENTWISE:
                raise sm4.Unsupported(f"channels: {n}")
            per = [self.src(o, mask) for o in ops[1:]]
            if n == "MOVC":
                for i, labs in per[0].items():
                    self.sink(labs, "branch")
            if n == "MUL" and len(ops) == 3:
                a, b = ops[1], ops[2]
                if a.type == b.type == "TEMP" and a.indices == b.indices and a.modifier == b.modifier:
                    for i in range(4):
                        if mask >> i & 1 and a.comps_for_mask(1 << i) == b.comps_for_mask(1 << i):
                            lab = last_sample.get((a.indices[0][0], a.comps_for_mask(1 << i)[0]))
                            if lab is not None:
                                self.sink({lab}, "squared")
            new_last = {}
            for i in range(4):
                if mask >> i & 1:
                    labs = set()
                    for p in per:
                        labs |= p[i]
                    self.write(dest, i, labs)
            # a sample's value passes through a plain mov or a multiply by a vertex colour unchanged for this purpose
            if n in ("MOV", "MUL") and dest.type == "TEMP":
                for i in range(4):
                    if mask >> i & 1:
                        a = ops[1]
                        if a.type == "TEMP" and (n == "MOV" or not per[1][i]):
                            lab = last_sample.get((a.indices[0][0], a.comps_for_mask(1 << i)[0]))
                            if lab is not None:
                                new_last[(dest.indices[0][0], i)] = lab
            last_sample = {**self._forget(last_sample, dest, mask), **new_last}

    @staticmethod
    def _forget(last, dest, mask):
        """last without the components dest overwrites."""
        if dest.type != "TEMP":
            return last
        return {k: v for k, v in last.items() if not (k[0] == dest.indices[0][0] and mask >> k[1] & 1)}


def channels(dxbc: bytes):
    """{texture register: {channel: sorted sinks}} for every channel the shader samples (an empty list: sampled and
    never used)."""
    f = Flow(sm4.Shader(dxbc)).run()
    out = {}
    for treg, chans in sorted(f.sampled.items()):
        out[treg] = {"xyzw"[c]: sorted(f.uses.get((treg, c), ())) for c in sorted(chans)}
    return out


if __name__ == "__main__":
    import json
    print(json.dumps(channels(Path(sys.argv[1]).read_bytes())))
