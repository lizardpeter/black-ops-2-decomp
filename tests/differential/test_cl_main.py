"""client/cl_main.cpp: CL_DrawTextWithCursor (server 00506940).

ScrPlace_ApplyRect is faked (it scales the four values it is given, so the draw sees placed ones) and observed;
the text-with-cursor command is faked and observed with every argument.
"""
import struct

from harness import OBJECTS
from unicorn import x86_const as x86

SERVER = ["CoDMPServer_PC"]
PLACE = OBJECTS + 0x100
COLOR = OBJECTS + 0x200


def arg(mu, i):
    return struct.unpack("<I", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_ESP) + 4 + 4 * i, 4)))[0]


def apply_rect(mu):
    for i, k in zip(range(1, 5), (2.0, 1.5, 0.5, 0.25)):
        p = arg(mu, i)
        v = struct.unpack("<f", bytes(mu.mem_read(p, 4)))[0]
        mu.mem_write(p, struct.pack("<f", v * k + 3.0))


CASES = [{"name": "CL_DrawTextWithCursor", "ret": "void", "builds": SERVER,
          "fakes": {"ScrPlace_ApplyRect": apply_rect, "R_AddCmdDrawTextWithCursorInternal": lambda mu: None},
          "observe": {"ScrPlace_ApplyRect": "qxxxxii", "R_AddCmdDrawTextWithCursorInternal": "siqffffffqiibf"},
          "inputs": [{"args": [PLACE, b"map mp_raid", n, 0x00C00000, ("f", x), ("f", y), h, v, ("f", xs), ("f", ys),
                               COLOR, style, cur, ord(c)]}
                     for n, x, y, h, v, xs, ys, style, cur, c in (
                         (256, 8.0, 470.0, 5, 5, 1.0, 1.0, 0, 3, "|"), (9, 0.5, -2.0, 1, 1, 0.625, 0.7, 3, 0, "_"),
                         (0x7FFFFFFF, 100.0, 12.25, 4, 2, 2.0, 2.0, 3, -1, "|"))]}]
