"""P0116 (B0203): a saved file's author is the name in use when the file is the local player's, else the one saved in it."""
import struct

from harness import OBJECTS

PATCH = "P0116"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
AUTHOR, OUT, LOCAL = OBJECTS, OBJECTS + 0x100, 0x0009123456789ABC


def name_for(ctx, xuid, saved):
    given = {}

    def assign(mu):
        out, text, size = args(mu)
        given["string"] = struct.unpack("<QQ", bytes(mu.mem_read(out + 0x10, 16)))
        given["text"] = bytes(mu.mem_read(text, size))
        return out

    def setup(w):
        w.write(AUTHOR, struct.pack("<Q", xuid) + saved.ljust(64, b"\0"))
        w.write(OUT, b"\xCC" * 0x20)  # the caller's storage holds nothing yet
    fakes = {"StoreString_Assign": assign, "LocalDemonware_AccountUserId": lambda mu: LOCAL}
    ret = ctx.m.call(ctx.enhanced("store_Live_GetGamertagForXuid"), [OUT, AUTHOR], "ptr", setup, ctx.hooks(fakes))[0]
    assert ret == OUT, ret
    assert given["string"] == (0, 15), given
    return given["text"]


def args(mu):
    from unicorn import x86_const as x86
    return [mu.reg_read(r) for r in (x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8)]


def check_names(ctx):
    assert name_for(ctx, LOCAL, b"Old name") == b"Player"  # the name setting's default
    assert name_for(ctx, LOCAL + 1, b"A friend") == b"A friend"
    assert name_for(ctx, LOCAL + 1, b"x" * 64) == b"x" * 63
    assert name_for(ctx, LOCAL + 1, b"") == b""


CHECKS = [check_names]
