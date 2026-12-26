"""Store MP post-match JSON writer. Compare the entire log and buffer, including failed writes."""
import ctypes as C
import itertools
import struct
import sys

import replay

ENTRIES = [(0x57B8F0, "jsonWriter::beginObject"), (0x57B960, "jsonWriter::terminate"),
           (0x57BA00, "jsonWriter::checkJSON"), (0x57BA80, "eventAccumulator::validConfig"),
           (0x57BB00, "eventAccumulator::writeCategoryValue"),
           (0x57BC20, "eventAccumulator::endMatch"), (0x57BD80, "eventAccumulator::endCategory"),
           (0x57BEC0, "eventAccumulator::flush")]
FUNCTIONS = [("t6mp_msstore", f"{0x140000000 + addr:X}", name) for addr, name in ENTRIES]


class SendResult(C.Structure):
    _fields_ = [("trace", C.c_char * 32)] + [(name, C.c_uint) for name in
                ("inputLength", "capacity", "category", "length", "references")] + [
                ("sent", C.c_bool), ("input", C.c_char * 64), ("payload", C.c_ubyte * 8)]


def main(exe):
    with replay.tempdir() as tmp, replay.map_image(exe) as mem:
        lib = replay.build("event_writer_probe.cpp", tmp, ["live/live_eventaccumulator_store.cpp",
                                                        "live/live_event_flush_store.cpp", "json/json.cpp"])
        lib.WriterRun.argtypes = [C.c_void_p, C.c_int, C.c_void_p, C.c_void_p, C.c_char_p, C.c_int, C.c_bool]
        lib.WriterRun.restype = C.c_int
        replay.hook(mem, 0x471EC0, C.cast(lib.PrintHook, C.c_void_p).value)
        replay.hook(mem, 0x472000, C.cast(lib.PrefixHook, C.c_void_p).value)
        replay.set_pointer(mem, 0x8A7DC0, C.cast(lib.AtoiHook, C.c_void_p).value)
        replay.hook(mem, 0x870A4E, C.cast(lib.ClearHook, C.c_void_p).value)
        replay.hook(mem, 0x870AA2, C.cast(lib.CopyHook, C.c_void_p).value)
        replay.set_pointer(mem, 0x2581748, 0)
        mem[0x8706C0:0x8706C1] = b"\xc3"  # __chkstk
        buf, log, dvar = C.create_string_buffer(4160), C.create_string_buffer(128), C.create_string_buffer(96)
        addr = C.addressof(buf)
        cases = 0

        def check(op, text=b'"p":3', arg=0, allow=True, pos=0, size=128, end=120, depth=2, empty=True,
                  ok=True, disable=None, event=1, ident=9, null=False):
            nonlocal cases
            dvar_ptr = 0 if disable is None else C.addressof(dvar)
            if isinstance(disable, bytes):
                dvar[64:64 + len(disable) + 1] = disable + b"\0"
                struct.pack_into("<i4xQ", dvar, 24, 7, dvar_ptr + 64)
            else:
                struct.pack_into("<i4xQ", dvar, 24, 1, disable or 0)
            replay.set_pointer(mem, 0x2581770, dvar_ptr)
            results = []
            for fn in (replay.base_of(mem) + ENTRIES[op][0], None):
                C.memset(buf, 0xA5, len(buf))
                C.memset(log, 0, len(log))
                struct.pack_into("<Qi4xQQiii???", log, 8, 0 if null else addr, size, addr + pos, addr + end,
                                 depth, 1, 2, empty, ok, True)
                struct.pack_into("<Qi", log, 0x70, ident, event)
                if op in (5, 6):
                    buf[:len(text) + 1] = text + b"\0"
                    struct.pack_into("<QQi", log, 0x50 if op == 5 else 0x38, addr, 0, arg)
                ret = lib.WriterRun(fn, op, log, dvar_ptr, text, arg, allow)
                results.append((ret, log.raw, buf.raw))
            assert results[0] == results[1], (ENTRIES[op], cases, text[:30] if text else None, depth, ok, pos)
            cases += 1
            return results[0][0]

        for depth, ok, pos in itertools.product((0, 1, 3, 4, 5), (False, True), (0, 119, 120, 127, 128)):
            check(0, depth=depth, ok=ok, pos=pos)
            for minimum in (0, 2, 5):
                check(1, arg=minimum, depth=depth, ok=ok, pos=pos)
        for text in (None, b"", b"{}", b"[]", b'{"a":[1,true]}', b'{"a":', b'"unterminated', b"}",
                     b"[" + b"0," * 1022 + b"0]", b"[" + b"0," * 1023 + b"0]"):
            check(2, text=text)
        for event, disable in itertools.product((-1, 0, 1, 440, 441), (None, 0, 1, b"0", b"2")):
            check(3, event=event, disable=disable)
        for changes in (dict(null=True), dict(size=0), dict(size=-1), dict(end=0), dict(ident=0)):
            assert not check(3, **changes)
        for text, empty, count, pos in itertools.product((None, b"", b'"p":3'), (False, True), (0, 1),
                                                       (0, 113, 114, 115, 116, 120)):
            check(4, text=text, empty=empty, arg=count, pos=pos)
        for changes in (dict(allow=False), dict(ok=False), dict(disable=True), dict(ident=0)):
            check(4, arg=1, **changes)
        for op, text, ok, items, room in itertools.product(
                (5, 6), (b"", b"{", b'{"k":2', b',{"k":2', b',', b'{"k":', b"x", b"{}",
                         b'{"k":"' + b"x" * 4086 + b'"', b'{"k":"' + b"x" * 4087 + b'"'),
                (True, False), (0, 1), (0, 8)):
            for extra in (0, 1, 2):
                check(op, text=text, ok=ok, arg=items, depth=op - 4 + extra, pos=len(text),
                      size=len(text) + room)
        for pos, hook in ((0x7EFDD0, lib.ConstructHook), (0x7EFE00, lib.DestroyHook),
                          (0x222480, lib.ServiceHook), (0x7ED150, lib.LogHook), (0x7EFBC0, lib.RecordHook),
                          (0x4B1E80, lib.InitHook), (0x4B2250, lib.DeflateHook), (0x4B2530, lib.EndHook)):
            replay.hook(mem, pos, C.cast(hook, C.c_void_p).value)
        lib.SendRun.argtypes = [C.c_void_p, C.c_void_p, C.c_int, C.c_void_p, C.POINTER(SendResult)]
        lib.SendRun.restype = None
        for (text, depth), matches, disabled, ok, mode in itertools.product(
                ((b'{"k":3', 1), (b'{"k":3}', 0), (b"{", 1), (b"a\0b", 0), (b"", 0), (b"{", 3)),
                (0, 1), (False, True), (False, True), range(10)):
            # A complete object with nothing to close retains its existing terminateStatus.
            dvar_ptr = C.addressof(dvar) if disabled else 0
            struct.pack_into("<i4xQ", dvar, 24, 1, 1)
            replay.set_pointer(mem, 0x2581770, dvar_ptr)
            results = []
            for fn in (replay.base_of(mem) + ENTRIES[7][0], None):
                buf.raw = text + bytes(128 - len(text)) + b"\x79" * (len(buf) - 128)
                C.memset(log, 0x11, len(log))
                struct.pack_into("<i", log, 0, 2)
                struct.pack_into("<Qi4xQQiii???", log, 8, addr, 128, addr + len(text), addr + 123, depth,
                                 1, 2, True, ok, True)
                struct.pack_into("<i4xQi", log, 0x68, matches, 12345, 217)
                res = SendResult()
                lib.SendRun(fn, log, mode, dvar_ptr, C.byref(res))
                results.append((bytes(res), log.raw, buf.raw))
            assert results[0] == results[1], (text, depth, matches, disabled, ok, mode, [r[0] for r in results])
            if matches and not disabled and text == b'{"k":3':
                assert res.sent == (mode in (0, 9)), (mode, res.trace)
            cases += 1
        print(f"{cases} event writer cases passed")


if __name__ == "__main__":
    main(sys.argv[1])
