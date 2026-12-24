"""P0180, P0181 and P0182: the player's account on the online server. The key is made once and kept, every request is
signed with it (checked here with another ECDSA) for the server's run and time and never for the same time twice, and
nothing secret is traced. Files that change go to the server once each, as they are then; a PC without the leaderboards
gets the server's; with no server, no key or another's key nothing is sent and the game's own service answers. The
friends table is filled from the server's list."""
import struct

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.utils import (Prehashed, decode_dss_signature, encode_dss_signature)
from unicorn import x86_const as x86

import store_globals

PATCH = "P0180"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
RCX, RDX, R8, R9, RAX, RSP = (getattr(x86, "UC_X86_REG_" + r) for r in ("RCX", "RDX", "R8", "R9", "RAX", "RSP"))
HEAP, HEAP_SIZE = 0x7A0000000000, 0x400000
USER = 0x0009123456789ABC
RUN = bytes(range(16, 32))
HEAD = 58
FRIENDS = [(USER + 1, 1, 2410, b"Alpha"), (USER + 2, 1, 2405, b"Bravo"), (USER + 3, 0, 0, b"Charlie the 3rd")]
BOARDS, PROFILE = "leaderboards", "publicprofile"


def number(b):
    return int.from_bytes(b, "big")


class Server:
    """What server/src/accounts.rs does with the requests, as far as the game sees it"""

    def __init__(self, title):
        self.title, self.time, self.last, self.run = title, 500_000, 0, RUN
        self.key, self.files, self.log, self.statuses, self.up = None, {}, [], [], True
        self.messages = []

    def get(self, path):
        assert path == "/v1/time", path
        return (200, self.run + struct.pack("<Q", self.time)) if self.up else (0, b"")

    def post(self, path, body):
        assert path == "/v1/account", path
        if not self.up:
            return 0, b""
        magic, title, token, service, task, user, run, time = struct.unpack_from("<4sI16sBBQ16sQ", body)
        assert (magic, title, user) == (b"T6S2", self.title, USER), body[:HEAD].hex()
        payload, signature = body[HEAD:-64], body[-64:]
        key = self.key or payload[:64]
        public = ec.EllipticCurvePublicNumbers(number(key[:32]), number(key[32:]), ec.SECP256R1()).public_key()
        try:
            public.verify(encode_dss_signature(number(signature[:32]), number(signature[32:])), body[:-64],
                          ec.ECDSA(hashes.SHA256()))
        except InvalidSignature:
            return 403, b""
        if run != self.run or time <= self.last or abs(time - self.time) > 120_000:
            return 409, b""
        self.last = time
        if self.statuses:
            return self.statuses.pop(0), b""
        self.log.append((service, task, payload))
        ok = struct.pack("<II", 0, 0)
        if (service, task) == (0xF0, 1):
            self.key = key
            return 200, struct.pack("<II", 0, 1) + payload[64:] + b" 2"
        if (service, task) == (0xF0, 2):
            name, data = payload[9:].split(b"\0", 1)
            self.files[name.decode()] = (payload[:8], payload[8], data)
            return 200, ok
        if (service, task) == (0xF0, 3):
            assert payload[-1] == 0
            file = self.files.get(payload[8:-1].decode())
            return 200, struct.pack("<II", 0, 1) + file[2] if file else struct.pack("<II", 1000, 0)
        if (service, task) == (0xF0, 4):
            return 200, struct.pack("<II", 0, len(FRIENDS)) + b"".join(
                struct.pack("<QBI", *f[:3]) + f[3] + b"\0" for f in FRIENDS)
        if (service, task) == (0xF0, 5):
            waiting, self.messages = self.messages, []
            return 200, struct.pack("<II", 0, len(waiting)) + b"".join(
                struct.pack("<Q", user) + name + b"\0" + data for user, name, data in waiting)
        return 200, struct.pack("<II", 0, 3) + b"rows"


class Game:
    def __init__(self, ctx, server):
        self.ctx, self.server, self.memory = ctx, server, {}
        self.identity, self.files, self.traces, self.ticks, self.next = {}, {}, [], 1000, HEAP
        self.keys, self.hash, self.request, self.reply = {}, b"", None, b""
        try:
            ctx.m.mu.mem_map(HEAP, HEAP_SIZE)
        except Exception:
            pass    # another check's
        self.imports()

    def imports(self):
        def model(nargs, value=0):
            def wrap(f):
                def run(_, mu):
                    got = f(mu)
                    mu.reg_write(RAX, (value if got is None else got) & 0xFFFFFFFFFFFFFFFF)
                return run, nargs
            return wrap
        read = lambda mu, a, n: bytes(mu.mem_read(a, n))        # noqa: E731
        stack = lambda mu, i: struct.unpack("<Q", mu.mem_read(mu.reg_read(RSP) + 0x28 + 8 * i, 8))[0]   # noqa: E731

        def wide(mu, a):
            data = read(mu, a, 128)
            return data[:next(i for i in range(0, 128, 2) if data[i:i + 2] == b"\0\0")].decode("utf-16le")

        def allocate(mu):
            size = (mu.reg_read(RDX) + 15) & ~15
            if self.next + size > HEAP + HEAP_SIZE:
                self.next = HEAP + 0x40000      # (after the request's own buffer, the first)
            at, self.next = self.next, self.next + size
            mu.mem_write(at, bytes(size))
            return at

        def algorithm(mu):
            algorithm = {"SHA256": 1, "ECDSA_P256": 2}[wide(mu, mu.reg_read(RDX))]
            mu.mem_write(mu.reg_read(RCX), struct.pack("<Q", algorithm))

        def generate(mu):
            assert (mu.reg_read(RCX), mu.reg_read(R8) & 0xFFFFFFFF) == (2, 256)
            self.keys[50] = ec.derive_private_key(0x1234567 + len(self.keys), ec.SECP256R1())
            mu.mem_write(mu.reg_read(RDX), struct.pack("<Q", 50))

        def export(mu):
            assert wide(mu, mu.reg_read(R8)) == "ECCPRIVATEBLOB"
            n = self.keys[mu.reg_read(RCX)].private_numbers()
            blob = b"ECS2" + struct.pack("<I", 32) + b"".join(
                v.to_bytes(32, "big") for v in (n.public_numbers.x, n.public_numbers.y, n.private_value))
            mu.mem_write(mu.reg_read(R9), blob)
            mu.mem_write(stack(mu, 1), struct.pack("<I", len(blob)))

        def import_(mu):
            blob = read(mu, stack(mu, 0), 104)
            assert blob[:8] == b"ECS2\x20\0\0\0" and stack(mu, 1) & 0xFFFFFFFF == 104
            key = ec.derive_private_key(number(blob[72:]), ec.SECP256R1())
            n = key.public_key().public_numbers()
            if (n.x, n.y) != (number(blob[8:40]), number(blob[40:72])):
                return -1
            self.keys[60] = key
            mu.mem_write(mu.reg_read(R9), struct.pack("<Q", 60))

        def create(mu):
            self.hash = b""
            mu.mem_write(mu.reg_read(RDX), struct.pack("<Q", 70))

        def add(mu):
            self.hash += read(mu, mu.reg_read(RDX), mu.reg_read(R8) & 0xFFFFFFFF)

        def finish(mu):
            h = hashes.Hash(hashes.SHA256())
            h.update(self.hash)
            mu.mem_write(mu.reg_read(RDX), h.finalize())

        def sign(mu):
            r, s = decode_dss_signature(self.keys[mu.reg_read(RCX)].sign(
                read(mu, mu.reg_read(R8), 32), ec.ECDSA(Prehashed(hashes.SHA256()))))
            mu.mem_write(stack(mu, 0), r.to_bytes(32, "big") + s.to_bytes(32, "big"))
            mu.mem_write(stack(mu, 2), struct.pack("<I", 64))

        def ticks(mu):
            return self.ticks

        def nap(mu):
            self.ticks += mu.reg_read(RCX) & 0xFFFFFFFF
            self.server.time += mu.reg_read(RCX) & 0xFFFFFFFF
            assert self.ticks < 10_000_000, "waits for ever"

        def text(mu):
            self.traces.append(read(mu, mu.reg_read(RCX), 128).split(b"\0")[0].decode())

        def random(mu):
            mu.mem_write(mu.reg_read(RDX), b"\x5a" * (mu.reg_read(R8) & 0xFFFFFFFF))

        def compare(mu):
            n = mu.reg_read(R8)
            a, b = read(mu, mu.reg_read(RCX), n), read(mu, mu.reg_read(RDX), n)
            return (a > b) - (a < b)

        def compare_text(mu):
            a, b = (read(mu, mu.reg_read(r), 160).split(b"\0")[0] for r in (RCX, RDX))
            return (a > b) - (a < b)
        nothing = model(1)(lambda mu: 0)
        self.ctx.imports({
            "bcrypt.dll!BCryptOpenAlgorithmProvider": model(4)(algorithm),
            "bcrypt.dll!BCryptGenerateKeyPair": model(4)(generate),
            "bcrypt.dll!BCryptFinalizeKeyPair": model(2)(lambda _: 0),
            "bcrypt.dll!BCryptExportKey": model(7)(export), "bcrypt.dll!BCryptImportKeyPair": model(7)(import_),
            "bcrypt.dll!BCryptDestroyKey": nothing, "bcrypt.dll!BCryptCreateHash": model(7)(create),
            "bcrypt.dll!BCryptHashData": model(4)(add), "bcrypt.dll!BCryptFinishHash": model(4)(finish),
            "bcrypt.dll!BCryptDestroyHash": nothing, "bcrypt.dll!BCryptSignHash": model(8)(sign),
            "bcrypt.dll!BCryptGenRandom": model(4)(random),
            "vcruntime140.dll!memcmp": model(3)(compare),
            "api-ms-win-crt-string-l1-1-0.dll!strcmp": model(2)(compare_text),
            "kernel32.dll!InitializeCriticalSection": nothing, "kernel32.dll!EnterCriticalSection": nothing,
            "kernel32.dll!LeaveCriticalSection": nothing, "kernel32.dll!GetTickCount64": model(0)(ticks),
            "kernel32.dll!Sleep": model(1)(nap), "kernel32.dll!VirtualAlloc": model(4)(allocate),
            "kernel32.dll!VirtualFree": model(3)(lambda _: 1), "kernel32.dll!OutputDebugStringA": model(1)(text),
            "kernel32.dll!CreateThread": model(6)(lambda _: 1), "kernel32.dll!CloseHandle": model(1)(lambda _: 1)})

        def request(mu):
            # (path, body, size, reply, capacity, status &)
            body = mu.reg_read(RDX)
            path = wide(mu, mu.reg_read(RCX))
            status, reply = (self.server.post(path, read(mu, body, mu.reg_read(R8) & 0xFFFFFFFF)) if body
                             else self.server.get(path))
            mu.mem_write(stack(mu, 1), struct.pack("<I", status))
            if status != 200:
                return 0xFFFFFFFF
            assert len(reply) < stack(mu, 0) & 0xFFFFFFFF
            mu.mem_write(mu.reg_read(R9), reply)
            return len(reply)

        def string(mu, a):
            return read(mu, a, 160).split(b"\0")[0].decode()

        def reader(files):
            def f(mu):
                data = files.get(string(mu, mu.reg_read(RCX)))
                if data is None or len(data) > mu.reg_read(R8) & 0xFFFFFFFF:
                    return 0xFFFFFFFF
                mu.mem_write(mu.reg_read(RDX), data)
                return len(data)
            return f

        def part(mu):
            data = self.files.get("fileshare/" + string(mu, mu.reg_read(RCX)))
            return 0xFFFFFFFF if data is None else min(len(data), 1)

        def writer(files, prefix=""):
            def f(mu):
                files[prefix + string(mu, mu.reg_read(RCX))] = read(mu, mu.reg_read(RDX), mu.reg_read(R8) & 0xFFFFFFFF)
                return 1
            return f

        def prefixed(prefix):
            return lambda mu: reader({k[len(prefix):]: v for k, v in self.files.items() if k.startswith(prefix)})(mu)
        e = self.ctx.enhanced
        self.fakes = {
            e("OnlineService_Request"): request, e("OnlineService_Start"): lambda mu: self.server is not None,
            e("ReadIdentityFile@LocalService"): reader(self.identity),
            e("WriteIdentityFile@LocalService"): writer(self.identity),
            e("ReadProfileFile@LocalService"): prefixed("profile/"),
            e("ReadFileshareFile@LocalService"): prefixed("fileshare/"),
            e("ReadFileshareFilePart@LocalService"): part,
            e("WriteFileshareFile@LocalService"): writer(self.files, "fileshare/"),
            e("AccountUserId@LocalService"): lambda mu: USER,
            e("AccountName@LocalService"): lambda mu: mu.mem_write(mu.reg_read(RCX), b"Peter\0") or 0}

    def call(self, name, args=(), ret="int"):
        def setup(w):
            for a, d in self.memory.items():
                w.write(a, d)
        got = self.ctx.m.call(self.ctx.enhanced(name), list(args), ret, setup, self.fakes)
        assert not isinstance(got[0], str), got[0]
        self.memory.update(got[2])
        self.ticks += 5
        self.server.time += 5
        return got

    def sign_in(self):
        self.call("OnlineAccount_Start", ret="void")
        return self.call("OnlineAccount_SignIn", ret="bool")[0]

    def changed(self, folder, name, visibility):
        self.call("OnlineFileChanged@LocalService", [folder + b"\0", name.encode() + b"\0", visibility], "void")

    def flush(self, folder, name):
        self.call("OnlineFileFlush@LocalService", [folder + b"\0", name.encode() + b"\0"], "void")

    def fetch(self, owner, name, capacity=64):
        got = self.call("OnlineFileFetch@LocalService",
                        [owner, b"profile/\0", name.encode() + b"\0", bytes(capacity), capacity])
        return got[1][2][:got[0]] if got[0] >= 0 else None

    def task(self, service, task, payload):
        """AccountTask with a Reply {status, results {data, size, capacity, ok}, count}"""
        data = HEAP + HEAP_SIZE - 0x1000
        reply = struct.pack("<IxxxxQIIBxxxxxxxI4x", 0, data, 0, 0x1000, 1, 0)
        got = self.call("AccountTask@LocalService", [service, task, payload, len(payload), reply], "bool")
        status, _, size, _, ok, count = struct.unpack("<IxxxxQIIBxxxxxxxI4x", got[1][1][:len(reply)])
        return got[0] and (status, count, bytes(self.ctx.m.mu.mem_read(data, size)))


def title(ctx):
    return 2410 if ctx.build == "t6zm_msstore" else 2405


def check_signing_in(ctx):
    """The key is made at the first start and used from then on; every request passes the server's checks."""
    server = Server(title(ctx))
    game = Game(ctx, server)
    assert game.sign_in()
    assert set(game.identity) == {"-key", "-device"} and game.identity["-device"] == b"\x5a" * 8, game.identity
    key = game.identity["-key"]
    assert key[:8] == b"T6AK\1\0\0\0" and len(key) == 104 and key[8:72] == server.key
    assert server.log[0] == (0xF0, 1, key[8:72] + b"Peter"), server.log
    assert "T6 Demonware: signed in to the online server as Peter 2\n" in game.traces, game.traces
    secret = key[72:].hex()
    assert not any(secret in t for t in game.traces) and not any(key[72:] in p for _, _, p in server.log)
    assert game.task(4, 4, b"rank") == (0, 3, b"rows")
    assert server.log[-1] == (4, 4, b"rank")
    # the server was started again: its time is asked for, and the request goes again
    server.run, server.time, server.last = bytes(16), 200_000, 0
    assert game.task(4, 3, b"mine") == (0, 3, b"rows")
    again = Game(ctx, server)
    again.identity.update(game.identity)
    server.last = 0
    assert again.sign_in() and again.identity["-key"] == key


def check_no_account(ctx):
    """Another's key, a key file that isn't one, an old server: no account, and nothing else is sent."""
    server = Server(title(ctx))
    server.key = Game(ctx, server).sign_in() and server.key
    other = Game(ctx, server)
    other.keys[1] = other.keys[2] = None      # (so that it makes another key)
    assert not other.sign_in() and any("another key" in t for t in other.traces), other.traces
    count = len(server.log)
    assert not other.task(4, 4, b"rank")
    other.changed(b"profile/", "stats", 1)
    other.flush(b"profile/", "stats")
    assert other.fetch(0, "stats") is None and len(server.log) == count
    broken = Game(ctx, Server(title(ctx)))
    broken.identity["-key"] = b"T6AK"
    assert not broken.sign_in() and broken.identity["-key"] == b"T6AK" and not broken.server.log
    old = Game(ctx, Server(title(ctx)))
    old.server.statuses = [404]
    assert not old.sign_in() and any("has no accounts" in t for t in old.traces)
    late = Game(ctx, Server(title(ctx)))      # too many, then no answer from it: it goes on asking
    late.server.statuses = [429, 500]
    assert late.sign_in() and late.ticks > 60_000


def check_files(ctx):
    """What changes is sent as it is when it is sent, who may read it with it; what isn't there is fetched."""
    server = Server(title(ctx))
    game = Game(ctx, server)
    game.files.update({"fileshare/" + BOARDS: b"T6LB", "profile/stats": b"level 1"})
    game.changed(b"profile/", "stats", 2)     # read before the game has asked for the server
    assert game.sign_in()
    game.changed(b"profile/", "stats", 1)
    game.files["profile/stats"] = b"level 2"
    game.changed(b"profile/", "stats", 2)
    game.flush(b"profile/", "stats")
    assert server.files["profile/stats"] == (b"\x5a" * 8, 1, b"level 2"), server.files
    count = len(server.log)
    game.flush(b"profile/", "stats")          # nothing waits any more
    assert len(server.log) == count
    game.flush(b"fileshare/", BOARDS)
    assert server.files["fileshare/" + BOARDS] == (b"\x5a" * 8, 0, b"T6LB")
    # no answer: it waits on
    game.files["profile/stats"] = b"level 3"
    game.changed(b"profile/", "stats", 0)
    server.up = False
    game.flush(b"profile/", "stats")
    server.up = True
    assert server.files["profile/stats"][2] == b"level 2"
    game.flush(b"profile/", "stats")
    assert server.files["profile/stats"] == (b"\x5a" * 8, 0, b"level 3")
    assert game.fetch(7, "stats") == b"level 3" and server.log[-1][2] == struct.pack("<Q", 7) + b"profile/stats\0"
    assert game.fetch(0, "none") is None and game.fetch(0, "stats", 3) is None      # none, and one that doesn't fit
    # a new PC with the same account
    second = Game(ctx, server)
    second.identity["-key"] = game.identity["-key"]
    server.files["fileshare/" + PROFILE] = (b"", 0, b"T6PP")
    assert second.sign_in()
    assert second.files == {"fileshare/" + BOARDS: b"T6LB", "fileshare/" + PROFILE: b"T6PP"}, second.files


def check_friends(ctx):
    """The menus ask at every turn, the server is asked every 15 seconds, and each answer fills the table once."""
    server = Server(title(ctx))
    game = Game(ctx, server)
    assert game.sign_in()
    table = store_globals.at(0x143033640)
    filled, told = [], []

    def profile(mu):
        p, out = bytes(mu.mem_read(mu.reg_read(RCX), 0xA8)), mu.reg_read(RDX)
        user, name, state = struct.unpack_from("<Q92si", p)
        filled.append((user, name.split(b"\0")[0], state, p[0xA0], (out - table) // 0xE8))
        mu.mem_write(out, struct.pack("<iiQ", 4 * state, 0, user))
        return 1
    e = ctx.original
    game.fakes.update({
        ctx.enhanced("OnlineService_Active"): lambda mu: 1,
        e("LiveFriends_FromProfile"): profile, e("LiveFriends_SetPresenceText"): lambda mu: 0,
        e("FriendsUnified_UpdateList"): lambda mu: told.append("list") or 0,
        e("FriendsUnified_SortList"): lambda mu: told.append("sort") or 0,
        e("LiveFriends_NotifyMenus"): lambda mu: told.append("menus") or 0})

    def update():
        game.call("Live_UpdateFriendsList", [0], "bool")
    update()
    assert not told and not filled                              # asked for, not there yet
    game.call("OnlineAccount_AskFriends", ret="void")
    update()
    here = title(ctx)
    assert filled == [(f[0], f[3], f[1], f[1] and f[2] == here, i) for i, f in enumerate(FRIENDS)], filled
    assert told == ["list", "sort", "menus"]
    count = b"".join(game.memory.get(table + 0x5AA0 + i, b"\0") for i in range(4))
    assert count == struct.pack("<i", 3), count
    update()
    assert len(filled) == 3 and len(told) == 3                  # nothing new
    assert sum(entry[:2] == (0xF0, 4) for entry in server.log) == 1 and server.log[-1][2] == b"*"


def check_messages(ctx):
    """P0184: what the server has for the player is given on once each, in order, and only messages about parties."""
    server = Server(title(ctx))
    game = Game(ctx, server)
    size = 0x62
    party = [b"1f" + bytes([n]) * (size - 2) for n in range(10)]

    def take():
        got = game.call("TakePlayerMessage@LocalService", [bytes(8 + 16 + size + 6)], "bool")
        user, name, data = struct.unpack_from(f"<Q16s{size}s", got[1][0])
        return (user, name.rstrip(b"\0"), data) if got[0] else None
    assert take() is None                                       # not signed in
    assert game.sign_in()
    server.messages = [(USER + 1, b"Alpha", party[0]), (USER + 2, b"Bravo", b"1l" + party[1][2:]),
                       (USER + 3, b"Charlie the 3rd", party[2])]
    game.call("OnlineAccount_AskMessages", ret="void")
    assert [take(), take(), take()] == [(USER + 1, b"Alpha", party[0]), (USER + 3, b"Charlie the 3rd", party[2]), None]
    server.messages = [(USER + 1, b"Alpha", m) for m in party]
    game.call("OnlineAccount_AskMessages", ret="void")
    assert [m and m[2] for m in (take() for _ in range(9))] == party[:8] + [None]
    server.messages = [(USER + 1, b"A name that is too long", party[0])]
    game.call("OnlineAccount_AskMessages", ret="void")
    assert take() is None


def check_permission(ctx):
    """P0184: players of the online server may talk to and invite each other; without a server the answer stays no."""
    game = Game(ctx, Server(title(ctx)))
    for active, user, allowed in ((1, USER, True), (1, 0, False), (0, USER, False)):
        game.fakes[ctx.enhanced("OnlineService_Active")] = lambda mu, active=active: active
        assert game.call("Live_MayCommunicateWith", [struct.pack("<Q", user)], "bool")[0] == allowed


CHECKS = [check_signing_in, check_no_account, check_files, check_friends, check_messages, check_permission]
