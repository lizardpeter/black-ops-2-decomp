"""P0032: PartyHost_HandleJoinPartyRequest drops the requests the original only asserted against (B0120, B0134).

The requests are test_partyhost.py's (tests/differential): a real msg_t read by the exe's own MSG_Read* functions,
PartyHost_AttemptJoinParty faked, the replies observed with the text va() made of them.

- The redirect: the exe's handler (1401E7820) is in the runtime's redirect table, aimed at the enhanced function, so
  the game runs the fix (a check the direct calls below can't make: P0027's first two overrides weren't redirected).
- B0120: a subparty count the stack array can't hold (19 and up; 18 too, which the original's own bounds assert
  rejects) is dropped after the header, before a subparty is read: no reply, nothing more read. The original reads
  every entry the count names, past the 18 the array holds.
- B0134: a request cut short anywhere (in the header, the subparties, before the ban loop's bits, inside an xuid) is
  dropped. The original either never comes back from it (its ban loop takes MSG_ReadBit's -1 for another xuid) or, when
  a leftover byte gives the loop a 0 bit, handles it as a whole request with the overrun reads' -1 as its values.
- Every well-formed request (all of test_partyhost.py's Store inputs) is handled exactly as the original handles it:
  the same message read, the same calls, the same replies.
"""
from store_globals import at  # Store MP globals at the build under test
import struct

from unicorn import x86_const as x86

import test_partyhost as T  # tests/differential is on sys.path (tests/enhanced/run.py adds it)

PATCH = "P0032"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
NAME = "PartyHost_HandleJoinPartyRequest"
HEADER = 28           # netVersion, msgChecksum, playlistVersion, lanChalRespKey, playlistID, ping, clientChangelist, count
ENTRY = 9             # a subparty: byte, long, float
HANG_LIMIT = 3_000_000
REPLIES = ("PartyHost_AttemptJoinParty", "NET_OutOfBandPrint", "Party_CountMembersAtAddr", "dwCloseConnection")


def args():
    return [T.PARTY, 0, T.netadr(), T.MSG]


def field(writes, va):
    """An int msg_t field after a call, from the call's own writes (the setup's are undone afterwards; it set them
    to 0)."""
    raw = b"".join(writes.get(va + i, b"\0") for i in range(4))
    return struct.unpack("<i", raw)[0]


def run(ctx, va, data, limit=None, **options):
    fakes, observe = ctx.hooks(T.STORE_FAKES), ctx.hooks(T.STORE_SEEN)
    kw = {"limit": limit} if limit else {}
    got = ctx.m.call(va, args(), "void", T.setup(data, **options), fakes, observe, **kw)
    return got, (field(got[2], T.MSG + 0x24), field(got[2], T.MSG))  # readcount, overflowed


def calls_to(ctx, observed, names):
    targets = {va for n in names for va in ctx.hooks({n: None})}
    return [c for c in observed if c[0] in targets]


def check_handler_is_redirected(ctx):
    exe = ctx.m.images[0]
    table = ctx.recon.exports["t6_redirects"]
    count, = struct.unpack("<Q", bytes(ctx.m.mu.mem_read(table, 8)))
    entries = {}
    for k in range(count):
        rva, target = struct.unpack("<QQ", bytes(ctx.m.mu.mem_read(table + 8 + 32 * k, 16)))
        entries[exe.base + rva] = target
    original = ctx.original(NAME)
    assert original == at(0x1401E7820), f"{NAME} identified at {original:X}"
    assert original in entries, f"{NAME} isn't in the runtime's redirect table: the game would run the original"
    assert entries[original] == ctx.enhanced(NAME), "the redirect doesn't reach the enhanced handler"


def check_oversized_subparty_count_is_dropped(ctx):
    for count in (18, 19, 20, 40, 255):
        data = T.join_message(subparties=T.subparties(count), xuids=(7,))
        got, (readcount, overflowed) = run(ctx, ctx.enhanced(NAME), data)
        assert not (isinstance(got[0], str) and got[0].startswith("fault")), f"count {count}: enhanced {got[0]}"
        assert readcount == HEADER and not overflowed, f"count {count}: enhanced read {readcount} bytes"
        assert not calls_to(ctx, got[3], REPLIES), f"count {count}: enhanced answered: {got[3]}"
        orig, (o_read, _) = run(ctx, ctx.original(NAME), data, limit=HANG_LIMIT)
        if count > 18:
            # the original reads every entry the count names: the ones past the array land over its stack
            faulted = isinstance(orig[0], str) and orig[0].startswith("fault")
            assert faulted or o_read >= HEADER + ENTRY * count, (
                f"count {count}: expected the original to read all {count} entries (read {o_read})")


def truncated_messages():
    full = T.join_message(subparties=T.subparties(3), xuids=(0x44, 0x55))
    bits_at = HEADER + 3 * ENTRY
    two = T.join_message(subparties=T.subparties(2))
    return {"in the header": full[:10], "before the count": full[:HEADER - 1], "in a subparty": full[:HEADER + 13],
            "before the ban bits": full[:bits_at], "in the first xuid": full[:bits_at + 1 + 3],
            "before the second xuid": full[:bits_at + 1 + 8], "empty": b"",
            # the second subparty's count byte and half its long: the ban loop's first bit comes from a 0 byte, so it
            # leaves the loop at once with the message overrun
            "in the second subparty, on a 0 byte": two[:HEADER + ENTRY] + b"\x05\x00\x00"}


def check_truncated_request_is_dropped(ctx):
    hung = answered = 0
    for where, data in truncated_messages().items():
        got, (readcount, overflowed) = run(ctx, ctx.enhanced(NAME), data)
        assert not (isinstance(got[0], str) and got[0].startswith("fault")), f"cut {where}: enhanced {got[0]}"
        assert overflowed, f"cut {where}: the enhanced handler should have read to the end"
        assert not calls_to(ctx, got[3], REPLIES), f"cut {where}: enhanced answered: {got[3]}"
        # the original either never comes back (its ban loop takes -1 for another xuid) or, leaving the loop on a
        # stray 0 bit, handles the cut request as a whole one
        orig, _ = run(ctx, ctx.original(NAME), data, limit=HANG_LIMIT)
        if isinstance(orig[0], str) and "no return within" in orig[0]:
            hung += 1
        else:
            assert calls_to(ctx, orig[3], ("PartyHost_AttemptJoinParty",)), (
                f"cut {where}: expected the original to hang or to take the request, got {orig[0]!r} {orig[3]}")
            answered += 1
    assert hung and answered, f"the cuts should show both of the original's failures ({hung} hung, {answered} taken)"


def check_well_formed_requests_unchanged(ctx):
    fakes, observe = ctx.hooks(T.STORE_FAKES), ctx.hooks(T.STORE_SEEN)
    # every request test_partyhost.py compares, but the one with 18 subparties: the original takes it (the array just
    # holds it), the fix drops it (the original's own bound)
    inputs = [{"args": [T.PARTY, 0, *T.netadr_args(T.STORE, adr), T.MSG], "setup": T.setup(data, **options)}
              for data, options, adr in T.request_inputs() if data[HEADER - 1] < 18]
    assert len(inputs) >= 15
    # the game's own function copies the address it is passed with movaps, so the copy has to be aligned (B0236)
    attempt = ctx.original("PartyHost_AttemptJoinParty")
    accept, addresses = fakes[attempt], []

    def aligned(mu):
        addresses.append(mu.reg_read(x86.UC_X86_REG_R8))
        return accept(mu)
    fakes[attempt] = aligned
    for k, inp in enumerate(inputs):
        want = ctx.m.call(ctx.original(NAME), inp["args"], "void", inp["setup"], fakes, observe)
        got = ctx.m.call(ctx.enhanced(NAME), inp["args"], "void", inp["setup"], fakes, observe)
        got_calls = [(ctx.canon.code(c[0]),) + tuple(ctx.canon.code(x) if kind == "q" and isinstance(x, int) else x
                                                     for kind, x in zip(observe.get(c[0], ""), c[1:])) for c in got[3]]
        assert want[0] == got[0], f"input {k}: {want[0]!r} != {got[0]!r}"
        assert want[1] == got[1], f"input {k}: buffers differ"
        assert ctx.canon.writes(want[2]) == ctx.canon.writes(got[2]), f"input {k}: writes differ"
        assert want[3] == got_calls, f"input {k}: calls differ\n  original {want[3]}\n  enhanced {got_calls}"
    assert addresses and not any(a % 16 for a in addresses), [hex(a) for a in addresses if a % 16]


CHECKS = [
    check_handler_is_redirected,
    check_oversized_subparty_count_is_dropped,
    check_truncated_request_is_dropped,
    check_well_formed_requests_unchanged,
]
