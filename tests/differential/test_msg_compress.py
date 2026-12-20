"""qcommon/msg.cpp: MSG_ReadBitsCompress (Store 1403AC490; server 006CA2E0 has the same body with a fourth
toSizeBytes argument). Store-only case: the Store function takes (from, size, to) and uses a 0x10000-byte output.

Mode 0 copies size-1 bytes; mode 1 walks the Huffman tree at msgHuff_decompressorTree (node left/right at +0/+8,
symbol at +0x1C, 0x101 internal) over size*8-8 bits; mode 2 calls Com_DecompressWithZLib(from+1, size-1, to,
0x10000), faked here with a return value that depends on its input and output sizes; any other mode returns 0.
"""
import struct

from harness import OBJECTS
from store_globals import at, STORE_BUILDS

STORE = list(STORE_BUILDS)
HUFF_TREE = at(0x142085878)
NODES = OBJECTS + 0x10000


def node(left, right, symbol):
    return struct.pack("<QQ12xI", left, right, symbol)


def tree_setup(spec):
    """spec: list of (left_index_or_0, right_index_or_0, symbol); pointers resolved to NODES + index*0x20."""
    def setup(w):
        for i, (left, right, symbol) in enumerate(spec):
            w.write(NODES + i * 0x20,
                    node(NODES + left * 0x20 if left else 0, NODES + right * 0x20 if right else 0, symbol))
        w.ptr(HUFF_TREE, NODES)
    return setup


# One-bit codes: bit 0 -> 'A', bit 1 -> 'B'.
ONE_BIT = [(1, 2, 0x101), (0, 0, ord("A")), (0, 0, ord("B"))]
# Two-bit codes: 00 -> 'C', 01 -> 'D', 10 -> 'E', 11 -> 'F'.
TWO_BIT = [(1, 2, 0x101),
           (3, 4, 0x101),
           (5, 6, 0x101),
           (0, 0, ord("C")), (0, 0, ord("D")), (0, 0, ord("E")), (0, 0, ord("F"))]


def zlib_fake(mu):
    from unicorn import x86_const as x
    in_size = mu.reg_read(x.UC_X86_REG_RDX) & 0xFFFFFFFF
    out_size = mu.reg_read(x.UC_X86_REG_R9) & 0xFFFFFFFF
    # Return depends on both sizes: (inSize & 0xff) + 1000 if outSize is 0x10000.
    return ((in_size & 0xFF) + (1000 if out_size == 0x10000 else 0)) & 0xFFFFFFFF


def inputs():
    out = []
    # mode 0: copy n bytes (size = n + 1).
    for n in (0, 1, 2, 3, 7, 8, 15, 16, 31, 64, 127):
        data = bytes((i * 37 + 11) & 0xFF for i in range(n))
        out.append({"args": [bytes([0]) + data, n + 1, bytearray(160)]})
    # mode 1: one-bit tree over masks for each bit position (0x00, 0xff, 0x55, 0xaa, patterns).
    for data in (b"\x00", b"\xff", b"\x55", b"\xaa", b"\x01\x80", b"\x0f\xf0\x33\xcc", b"abc\x00\xff"):
        out.append({"args": [bytes([1]) + data, len(data) + 1, bytearray(80)],
                    "setup": tree_setup(ONE_BIT)})
    # mode 1: two-bit tree (mask wraps past bit 7 on longer data), several sizes.
    for data in (b"\x00", b"\x1b", b"\xe4", b"\x00\xff\x55\xaa", b"\x12\x34\x56\x78\x9a"):
        out.append({"args": [bytes([1]) + data, len(data) + 1, bytearray(64)],
                    "setup": tree_setup(TWO_BIT)})
    # mode 1 with n = 0: bits = 0, nothing written, returns 0.
    out.append({"args": [b"\x01", 1, bytearray(8)], "setup": tree_setup(ONE_BIT)})
    # mode 2 (zlib): fake Com_DecompressWithZLib checks arguments.
    for payload in (b"", b"a", b"abc", bytes(range(20))):
        out.append({"args": [bytes([2]) + payload, len(payload) + 1, bytearray(32)]})
    # unknown modes return 0.
    for mode in (3, 4, 0x10, 0x7F, 0xFF):
        out.append({"args": [bytes([mode]) + b"abcdef", 7, bytearray(16)]})
    return out


FAKES = {"Com_DecompressWithZLib": zlib_fake}
OBSERVE = {"Com_DecompressWithZLib": "xixi"}

CASES = [{"name": "MSG_ReadBitsCompress", "ret": "int", "builds": STORE, "inputs": inputs(),
          "fakes": FAKES, "observe": OBSERVE}]
