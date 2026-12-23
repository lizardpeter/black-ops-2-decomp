"""P0167: the online server. Without one (online_server empty, not an address, or a server that doesn't answer) the
game starts its networking with a loopback public address and sends nothing to anyone, as P0010 and P0015 have it. Once
one has answered, its answer is the public address, and the game's datagrams go out as the original's do. It is asked
once, and not before the setting is there."""
import struct

import test_demonware_net_start as faithful

from unicorn import x86_const as x86

PATCH = "P0167"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
RCX, RDX, R8, R9, RAX, RSP = (getattr(x86, "UC_X86_REG_" + r) for r in ("RCX", "RDX", "R8", "R9", "RAX", "RSP"))
PUBLIC_ADDRESS = 56
ANSWER = bytes([203, 0, 113, 11])


def wide(mu, a):
    data = bytes(mu.mem_read(a, 512))
    return data[:next(i for i in range(0, 512, 2) if data[i:i + 2] == b"\0\0")].decode("utf-16le")


class Game:
    """One run of the game: each call finds what the ones before it wrote."""

    def __init__(self, ctx, url, status=200, answer=ANSWER):
        self.ctx, self.url, self.memory = ctx, url, {}
        self.asked, self.sent, self.threads = [], [], 0
        body = [b""]

        def returns(value, nargs, note=None):
            def model(_, mu):
                if note:
                    note(mu)
                mu.reg_write(RAX, value)
            return model, nargs

        def connect(mu):
            self.asked.append((wide(mu, mu.reg_read(RDX)), mu.reg_read(R8) & 0xFFFF))

        def opened(mu):
            flags = struct.unpack("<I", mu.mem_read(mu.reg_read(RSP) + 0x38, 4))[0]
            self.asked.append((wide(mu, mu.reg_read(RDX)), wide(mu, mu.reg_read(R8)), bool(flags & 0x800000)))
            body[0] = answer

        def thread(mu):
            self.threads += 1

        def query(_, mu):
            mu.mem_write(mu.reg_read(R9), struct.pack("<I", status))
            mu.reg_write(RAX, 1)

        def read(_, mu):
            data, body[0] = body[0], b""
            mu.mem_write(mu.reg_read(RDX), data)
            mu.mem_write(mu.reg_read(R9), struct.pack("<I", len(data)))
            mu.reg_write(RAX, 1)

        def random(_, mu):
            mu.mem_write(mu.reg_read(RDX), bytes(range(1, 1 + (mu.reg_read(R8) & 0xFFFFFFFF))))
            mu.reg_write(RAX, 0)

        def send(_, mu):
            size = mu.reg_read(R8) & 0xFFFFFFFF
            to = struct.unpack("<Q", mu.mem_read(mu.reg_read(RSP) + 0x28, 8))[0]
            self.sent.append((bytes(mu.mem_read(mu.reg_read(RDX), size)), bytes(mu.mem_read(to, 8))))
            mu.reg_write(RAX, size)

        def htons(_, mu):
            mu.reg_write(RAX, int.from_bytes(struct.pack("<H", mu.reg_read(RCX) & 0xFFFF), "big"))
        ctx.imports({
            "winhttp.dll!WinHttpOpen": returns(1 if status else 0, 5), "winhttp.dll!WinHttpSetTimeouts": returns(1, 5),
            "winhttp.dll!WinHttpConnect": returns(2, 4, connect),
            "winhttp.dll!WinHttpOpenRequest": returns(3, 7, opened),
            "winhttp.dll!WinHttpSendRequest": returns(1, 7), "winhttp.dll!WinHttpReceiveResponse": returns(1, 2),
            "winhttp.dll!WinHttpQueryHeaders": (query, 6), "winhttp.dll!WinHttpReadData": (read, 4),
            "winhttp.dll!WinHttpCloseHandle": returns(1, 1), "bcrypt.dll!BCryptGenRandom": (random, 4),
            "kernel32.dll!CreateThread": returns(0, 6, thread), "kernel32.dll!CloseHandle": returns(1, 1),
            "kernel32.dll!OutputDebugStringA": returns(0, 1), "ws2_32.dll!sendto": (send, 6),
            "ws2_32.dll!htons": (htons, 1)})
        self.fakes = ctx.hooks({
            **faithful.CASES[0]["fakes"], "_Dvar_RegisterString": lambda mu: self.dvar,
            "BdParseSocketAddress": lambda mu: mu.mem_write(faithful.reg(mu, 0), b"\x7f\0\0\1") or 0})

    def call(self, function, args, ret):
        def setup(w):
            for a, d in self.memory.items():
                w.write(a, d)
            self.dvar = w.alloc(bytes(0x100))
            w.ptr(self.dvar + 0x20, w.cstr(self.url))
        got = self.ctx.m.call(function, args, ret, setup, self.fakes)
        assert not isinstance(got[0], str), got[0]
        self.memory.update(got[2])
        return got

    def register(self):
        self.call(self.ctx.enhanced("OnlineService_Register"), [], "void")

    def start(self):
        params = faithful.CASES[0]["inputs"][0]
        return bytes(self.call(self.ctx.enhanced("BdInitNetStartParams"), params, "uint64")[1][0]
                     [PUBLIC_ADDRESS:PUBLIC_ADDRESS + 4])

    def send(self, family=2):
        to = ANSWER + bytes(124) + struct.pack("<HH", family, 0)
        return self.call(self.ctx.enhanced("BdSendTo"), [9, to, 3074, b"test", 4], "int")[0]


LOOPBACK = b"\x7f\0\0\1"


def check_without_a_server(ctx):
    """No setting, one that is no address, a server that doesn't answer or answers something else: as without one."""
    for url, status, answer, asks in (
            ("", 200, ANSWER, False), ("203.0.113.1", 200, ANSWER, False), ("ftp://a", 200, ANSWER, False),
            ("http://", 200, ANSWER, False), ("http://a:99999", 200, ANSWER, False), ("http://a/b", 200, ANSWER, False),
            ("http://" + "a" * 300, 200, ANSWER, False), ("http://a", 0, ANSWER, False),
            ("http://a", 404, ANSWER, True), ("http://a", 200, b"", True),
            ("http://a", 200, ANSWER[:3], True), ("http://a", 200, ANSWER * 2, True)):
        game = Game(ctx, url, status, answer)
        game.register()
        assert game.start() == LOOPBACK, url
        assert bool(game.asked) == asks, (url, game.asked)
        assert game.send() == -5 and not game.sent and not game.threads, url


def check_with_a_server(ctx):
    for url, host, port, secure in (("http://203.0.113.1:3080", "203.0.113.1", 3080, False),
                                    ("http://t6.example/", "t6.example", 80, False),
                                    ("https://t6.example", "t6.example", 443, True)):
        game = Game(ctx, url)
        assert game.start() == LOOPBACK and not game.asked      # the game makes its object before the settings are read
        assert game.send() == -5
        game.register()
        assert game.start() == ANSWER
        assert game.asked == [(host, port), ("GET", "/v1/address", secure)], game.asked
        assert (game.start(), len(game.asked), game.threads) == (ANSWER, 2, 1), (game.asked, game.threads)  # asked once
        assert game.send() == 4
        assert game.sent == [(b"test", struct.pack("<H", 2) + struct.pack(">H", 3074) + ANSWER)], game.sent


CHECKS = [check_without_a_server, check_with_a_server]
