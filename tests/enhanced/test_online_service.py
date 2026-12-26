"""P0167 and P0168: the online server. Without one (online_server empty, not an address, or a server that doesn't
answer) the game starts its networking with a loopback public address and sends nothing to anyone, as P0010 and P0015
have it. Once one has answered, its answer is the public address, and the game's datagrams go out as the original's
do. It is asked once, and not before the setting is there.

When it also answers over UDP, the game's networking asks it for the public address and for introductions (P0168): no
address set beforehand, its port, and its address for the first of the names of Demonware's own such servers. When it
doesn't, all is as said above."""
import struct

import test_demonware_net_start as faithful

from unicorn import x86_const as x86

PATCH = "P0168"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
RCX, RDX, R8, R9, RAX, RSP = (getattr(x86, "UC_X86_REG_" + r) for r in ("RCX", "RDX", "R8", "R9", "RAX", "RSP"))
PUBLIC_ADDRESS, PUBLIC_PORT, DISCOVERY_PORT = 56, 188, 32
ADDRESS = bytes([203, 0, 113, 11])
ANSWER = ADDRESS + struct.pack("<H", 3080)
INTRODUCER = bytes([203, 0, 113, 1])
SERVERS = [b"cod7-stun.us.demonware.net\0", b"cod7-stun.eu.demonware.net\0", b"stun.us.demonware.net\0"]


def wide(mu, a):
    data = bytes(mu.mem_read(a, 512))
    return data[:next(i for i in range(0, 512, 2) if data[i:i + 2] == b"\0\0")].decode("utf-16le")


class Game:
    """One run of the game: each call finds what the ones before it wrote."""

    def __init__(self, ctx, url, status=200, answer=ANSWER, udp=False, resolves=True):
        self.ctx, self.url, self.memory = ctx, url, {}
        self.asked, self.sent, self.threads, self.names, self.questions = [], [], 0, [], []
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

        def lookup(_, mu):
            self.names.append(bytes(mu.mem_read(mu.reg_read(RCX), 256)).split(b"\0")[0].decode())
            if resolves:
                mu.mem_write(self.found + 0x20, struct.pack("<QQ", 0, self.found + 0x40))     # ai_canonname, ai_addr
                mu.mem_write(self.found + 0x10, struct.pack("<Q", 16))
                mu.mem_write(self.found + 0x18, struct.pack("<QQQ", 0, self.found + 0x40, 0))
                mu.mem_write(self.found + 0x40, struct.pack("<HH", 2, 0) + INTRODUCER + bytes(8))
                mu.mem_write(mu.reg_read(R9), struct.pack("<Q", self.found))
            mu.reg_write(RAX, 0 if resolves else 11001)

        def letter(_, mu):
            mu.reg_write(RAX, chr(mu.reg_read(RCX) & 0xFF).isalpha())

        def connected(mu):
            self.questions.append(bytes(mu.mem_read(mu.reg_read(RDX), 8)))

        def question(_, mu):
            size = mu.reg_read(R8) & 0xFFFFFFFF
            self.questions.append(bytes(mu.mem_read(mu.reg_read(RDX), size)))
            mu.reg_write(RAX, size)

        def receive(_, mu):
            data = b"\x1f\2\0" + ADDRESS + b"\2\x0c" if udp else b""
            mu.mem_write(mu.reg_read(RDX), data)
            mu.reg_write(RAX, len(data) if udp else 0xFFFFFFFF)

        def htons(_, mu):
            mu.reg_write(RAX, int.from_bytes(struct.pack("<H", mu.reg_read(RCX) & 0xFFFF), "big"))
        ctx.imports({
            "winhttp.dll!WinHttpOpen": returns(1 if status else 0, 5), "winhttp.dll!WinHttpSetTimeouts": returns(1, 5),
            "winhttp.dll!WinHttpConnect": returns(2, 4, connect),
            "winhttp.dll!WinHttpOpenRequest": returns(3, 7, opened),
            "winhttp.dll!WinHttpSendRequest": returns(1, 7), "winhttp.dll!WinHttpReceiveResponse": returns(1, 2),
            "winhttp.dll!WinHttpQueryHeaders": (query, 6), "winhttp.dll!WinHttpReadData": (read, 4),
            "winhttp.dll!WinHttpCloseHandle": returns(1, 1), "bcrypt.dll!BCryptGenRandom": (random, 4),
            "kernel32.dll!InitializeCriticalSection": returns(0, 1),
            "kernel32.dll!VirtualAlloc": returns(0x1000, 4),
            "kernel32.dll!CreateThread": returns(0, 6, thread), "kernel32.dll!CloseHandle": returns(1, 1),
            "kernel32.dll!OutputDebugStringA": returns(0, 1), "ws2_32.dll!sendto": (send, 6),
            "ws2_32.dll!htons": (htons, 1), "ws2_32.dll!getaddrinfo": (lookup, 4),
            "api-ms-win-crt-string-l1-1-0.dll!isalpha": (letter, 1), "ws2_32.dll!freeaddrinfo": returns(0, 1),
            "ws2_32.dll!WSAGetLastError": returns(11001, 0),
            "ws2_32.dll!socket": returns(5, 3), "ws2_32.dll!setsockopt": returns(0, 5),
            "ws2_32.dll!connect": returns(0, 3, connected), "ws2_32.dll!send": (question, 4),
            "ws2_32.dll!recv": (receive, 4), "ws2_32.dll!closesocket": returns(0, 1)})
        self.fakes = ctx.hooks({
            **faithful.CASES[0]["fakes"], "_Dvar_RegisterString": lambda mu: self.dvar,
            "BdPlatformLog": lambda mu: 0,
            "BdParseSocketAddress": lambda mu: mu.mem_write(faithful.reg(mu, 0), b"\x7f\0\0\1") or 0})

    def call(self, function, args, ret):
        def setup(w):
            for a, d in self.memory.items():
                w.write(a, d)
            self.dvar, self.found = w.alloc(bytes(0x100)), w.alloc(bytes(0x60))
            w.ptr(self.dvar + 0x20, w.cstr(self.url))
        got = self.ctx.m.call(function, args, ret, setup, self.fakes)
        assert not isinstance(got[0], str), got[0]
        self.memory.update(got[2])
        return got

    def register(self):
        self.call(self.ctx.enhanced("OnlineService_Register"), [], "void")

    def params(self):
        args = faithful.CASES[0]["inputs"][0]
        return bytes(self.call(self.ctx.enhanced("BdInitNetStartParams"), args, "uint64")[1][0])

    def start(self):
        return self.params()[PUBLIC_ADDRESS:PUBLIC_ADDRESS + 4]

    def resolve(self, name):
        count, blobs = self.call(self.ctx.enhanced("BdGetHostByName"), [name, bytes(0x84), 1], "int")[:2]
        return bytes(blobs[1][:4]) if count else None

    def send(self, family=2):
        to = ADDRESS + bytes(124) + struct.pack("<HH", family, 0)
        return self.call(self.ctx.enhanced("BdSendTo"), [9, to, 3074, b"test", 4], "int")[0]


LOOPBACK = b"\x7f\0\0\1"


def check_without_a_server(ctx):
    """No setting, one that is no address, a server that doesn't answer or answers something else: as without one."""
    for url, status, answer, asks in (
            ("", 200, ANSWER, False), ("203.0.113.1", 200, ANSWER, False), ("ftp://a", 200, ANSWER, False),
            ("http://", 200, ANSWER, False), ("http://a:99999", 200, ANSWER, False), ("http://a/b", 200, ANSWER, False),
            ("http://" + "a" * 300, 200, ANSWER, False), ("http://a", 0, ANSWER, False),
            ("http://a", 404, ANSWER, True), ("http://a", 200, b"", True),
            ("http://a", 200, ANSWER[:3], True), ("http://a", 200, ADDRESS, True)):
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
        assert game.start() == ADDRESS
        assert game.asked == [(host, port), ("GET", "/v1/address", secure)], game.asked
        # asked once; it says it is on, and signs in, on threads of their own
        assert (game.start(), len(game.asked), game.threads) == (ADDRESS, 2, 2), game.asked
        assert game.send() == 4
        assert game.sent == [(b"test", struct.pack("<H", 2) + struct.pack(">H", 3074) + ADDRESS)], game.sent


def check_message_of_the_day(ctx):
    """What the local service asks the server for its message of the day and the image it names: this game's, and only
    a server that has answered."""
    game_name = "zm" if ctx.build == "t6zm_msstore" else "mp"
    text, image = ctx.enhanced("OnlineMotd@LocalService"), ctx.enhanced("OnlineMotdImage@LocalService")
    none = 0xFFFFFFFF
    game = Game(ctx, "")
    game.register()
    assert game.start() == LOOPBACK
    assert game.call(text, [bytes(64), 64], "uint")[0] == none and not game.asked
    assert game.call(image, [b"motd_a\0" + bytes(32), bytes(64), 64], "uint")[0] == none and not game.asked
    game = Game(ctx, "http://203.0.113.1:3080")
    game.register()
    assert game.start() == ADDRESS
    del game.asked[:]
    got = game.call(text, [bytes(64), 64], "uint")
    assert got[0] == len(ANSWER) and got[1][0][:len(ANSWER)] == ANSWER, got[:2]
    name = b"motd_" + b"a" * 26
    assert game.call(image, [name + b"\0", bytes(64), 64], "uint")[0] == len(ANSWER)
    assert game.call(image, [name + b"a\0", bytes(64), 64], "uint")[0] == none, "a name longer than the game's"
    assert [a[1] for a in game.asked] == [f"/v1/motd/{game_name}", "/v1/motd/image/" + name.decode()], game.asked


def check_introductions(ctx):
    """Its UDP side answers: the game's networking asks it for the rest."""
    for url, answer, host in (("http://t6.example:3080", ANSWER, "t6.example"),
                              ("https://t6.example/", ANSWER, "t6.example"),
                              ("https://t6.example", ANSWER + b"udp.example", "udp.example")):
        game = Game(ctx, url, answer=answer, udp=True)
        game.start()
        assert [game.resolve(n) for n in SERVERS] == [None] * 3
        game.register()
        params = game.params()
        assert params[PUBLIC_ADDRESS:PUBLIC_ADDRESS + 4] != ADDRESS and params[PUBLIC_ADDRESS] != 127, params.hex()
        assert struct.unpack_from("<H", params, DISCOVERY_PORT)[0] == 3080, params.hex()
        assert game.names == [host], game.names
        to = struct.pack("<H", 2) + struct.pack(">H", 3080) + INTRODUCER
        assert game.questions == [to, b"\x1e\2\0"], game.questions
        assert [game.resolve(n) for n in SERVERS] == [INTRODUCER, None, None]
        assert game.params()[DISCOVERY_PORT:DISCOVERY_PORT + 2] == params[DISCOVERY_PORT:DISCOVERY_PORT + 2]
        assert len(game.questions) == 2                              # once


def check_no_introductions(ctx):
    """It doesn't, or has no such side: the address it gave over HTTP, and no more to look up."""
    for answer, options, questions in ((ANSWER, {}, 1 + 4), (ANSWER, {"udp": True, "resolves": False}, 0),
                                       (ADDRESS + b"\0\0", {"udp": True}, 0)):
        game = Game(ctx, "http://t6.example", answer=answer, **options)
        game.register()
        params = game.params()
        assert params[PUBLIC_ADDRESS:PUBLIC_ADDRESS + 4] == ADDRESS, params.hex()
        assert struct.unpack_from("<H", params, PUBLIC_PORT)[0] == 3074, params.hex()
        assert [game.resolve(n) for n in SERVERS] == [None] * 3
        assert len(game.questions) == questions, game.questions


CHECKS = [check_without_a_server, check_with_a_server, check_introductions, check_no_introductions,
          check_message_of_the_day]
