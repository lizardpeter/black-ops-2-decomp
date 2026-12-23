#!/usr/bin/env python3
"""tools/match/twins.py refuses what it should: python3 tests/test_twins.py [originals-dir]

Zombies functions it carries over are checked again with one thing made wrong at a time: each symbol the function
uses moved by 8 bytes, a byte of the original changed, a constant it reads changed, and the reconstruction's code
changed. Every one of those must be refused.
"""
import collections
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools" / "match"))
import twins  # noqa: E402
from twins import BASE, REFERENCE  # noqa: E402

BUILD = "t6zm_msstore"


def main():
    originals = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "originals"
    p = twins.Pairing(BUILD, originals)
    recon = twins.Reconstruction(BUILD, {int(r["va"], 16) - BASE for r in p.records})
    ours, theirs = twins.symbol_tables(BUILD)
    at = collections.defaultdict(list)
    for s, va in ours.items():
        at[va].append(s)
    order = sorted(at)
    real = twins.resolve

    def verdict(r, a):
        used = {}
        why = recon.check(r, a, p.pairs[a], used)
        return twins.check_original(p, a, ours, theirs, at, order, used) or why

    good = [(r, a) for r in p.records if (a := int(r["va"], 16) - BASE) in p.pairs and verdict(r, a) is None]
    assert len(good) > 400, len(good)
    sample, tried = good[::9], collections.Counter()
    for r, a in sample:
        b, n = p.pairs[a], p.size(a)
        refs = list(zip(p.mp.parse(a, n)[2], p.other.parse(b, n)[2]))
        for x, y in refs:
            names = [s for s in at.get(x.target, ()) if real(BUILD, s) == y.target]
            if names and x.target not in p.mp.imports:  # the symbol recorded at another address
                saved = {s: theirs[s] for s in names if s in theirs}
                theirs.update({s: v + 8 for s, v in saved.items()})
                twins.resolve = lambda build, s, t=y.target: (
                    t + 8 if build == BUILD and real(build, s) == t else real(build, s))
                assert verdict(r, a) is not None, f"{r['va']}: {names[0]} moved"
                twins.resolve = real
                theirs.update(saved)
                tried["symbol"] += 1
            elif x.kind == "data" and x.size and p.mp.section(x.target) == ".rdata" and x.target not in p.mp.imports \
                    and x.target not in p.mp.fixed:
                old = p.other.image[y.target]
                image = bytearray(p.other.image)
                image[y.target] = old ^ 1
                p.other.image, kept = image, p.other.image
                # (a constant two functions share stays paired one-to-one, so the contents alone decide)
                refused = p.mp.image[x.target:x.target + x.size] != p.other.image[y.target:y.target + x.size]
                assert refused and verdict(r, a) is not None, f"{r['va']}: constant {BASE + y.target:X} changed"
                p.other.image = kept
                tried["constant"] += 1
        # an instruction of the other original changed: no longer the same code
        code, mask, _, _ = p.other.parse(b, n)
        k = next(i for i in range(n) if i not in mask)
        p.other._parsed.clear()
        image = bytearray(p.other.image)
        image[b + k] ^= 1
        p.other.image, kept = image, p.other.image
        assert not p.same(a, b), f"{r['va']}: code changed"
        p.other.image = kept
        p.other._parsed.clear()
        tried["code"] += 1
        # the reconstruction compiles to something else for this build
        obj = Path(r["src"]).relative_to("src").with_suffix(".obj")
        first, second, same = recon.load(obj)
        mine = next(f for f in first if real(REFERENCE, f) == a)
        changed = dict(second)
        changed[mine] = (second[mine][0] + ["nop"], second[mine][1])
        recon.objects[obj] = first, changed, False
        assert recon.check(r, a, b, {}) is not None, f"{r['va']}: reconstruction changed"
        recon.objects[obj] = first, second, same
        tried["reconstruction"] += 1
        assert verdict(r, a) is None
    assert all(tried[k] for k in ("symbol", "constant", "code", "reconstruction")), tried
    print(f"twins.py: {len(good)} carried over; {len(sample)} of them refused with any of "
          + ", ".join(f"{v} {k} changes" for k, v in tried.items()))


if __name__ == "__main__":
    main()
