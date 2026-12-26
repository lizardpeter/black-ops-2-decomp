"""The enhanced build's in-process Demonware service (enhanced/demonware/local_service.cpp): its protocol core built for
the host, replaying parity_vectors.json (the lobby traffic in vectors.py and the core's recorded replies: the
protocol's contract, which any other implementation replays too), plus the checks the vectors don't cover (auth
tickets and their one use, the publisher folder, the globe's heatmap).

    python3 tests/demonware/test_local_service.py originals/t6mp_msstore.exe [--write]

--write records the core's replies to vectors.py's traffic as the new parity_vectors.json (after a deliberate change
to the protocol: review the diff).
"""
import ctypes as C
import hashlib
import hmac
import json
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

from cryptography.hazmat.decrepit.ciphers.algorithms import TripleDES
from cryptography.hazmat.primitives.ciphers import Cipher, modes

import tiger
import vectors as traffic

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "tools" / "assets"))
import wad  # noqa: E402

# the account the test platform keeps (any user ID an account file holds; the recorded client traffic carries this one)
LOCAL_USER = 0x2100000000000001
U8P = C.POINTER(C.c_ubyte)


class Platform:
    """What the Windows side provides, in Python: CNG's Triple DES and HMAC-SHA1, the client's Tiger IV, a queue of
    random bytes, the clocks, the profile's files and a publisher folder."""

    def __init__(self, boxes):
        self.boxes = boxes
        self.random = bytearray()
        self.unix, self.ms = 1_700_000_000, 0
        self.profile, self.publisher, self.folder = {}, {}, False
        self.location = None  # (latitude, longitude) in hundredths of a degree
        self.account = account_file(LOCAL_USER)  # the account file (None: none yet)
        self.name = b"Player"  # the name setting
        self.traces = []

    def des(self, encrypt, key, iv, data, size):
        buf = bytes(data[:size])
        c = Cipher(TripleDES(bytes(key[:24])), modes.CBC(bytes(iv[:8])))
        out = (c.encryptor() if encrypt else c.decryptor()).update(buf)
        C.memmove(data, out, size)
        return 1

    def hmac(self, key, n, data, size, out):
        C.memmove(out, hmac.new(bytes(key[:n]), bytes(data[:size]), hashlib.sha1).digest(), 20)
        return 1

    def iv(self, seed, out):
        C.memmove(out, tiger.tiger(struct.pack("<I", seed), self.boxes), 24)

    def rand(self, out, size):
        if len(self.random) < size:
            self.random += b"\x5a" * (size - len(self.random))
        C.memmove(out, bytes(self.random[:size]), size)
        del self.random[:size]
        return 1

    def clock(self, monotonic):
        return self.ms if monotonic else self.unix

    def read(self, publisher, name, out, capacity):
        if publisher == 2:
            data = self.account
        else:
            files = self.publisher if publisher else self.profile
            data = files.get(C.string_at(name).decode("latin-1"))
        if data is None:
            return -1
        if len(data) > capacity:
            return -2
        C.memmove(out, data, len(data))
        return len(data)

    def where(self, latitude, longitude):
        if self.location is None:
            return 0
        latitude[0], longitude[0] = self.location
        return 1

    def write(self, name, data, size):
        self.profile[C.string_at(name).decode("latin-1")] = bytes(data[:size]) if size else b""
        return 1

    def write_account(self, data, size):
        self.account = bytes(data[:size])
        return 1

    def player_name(self, out, size):
        C.memmove(out, self.name[:size - 1] + b"\0", min(len(self.name) + 1, size))


def account_file(user):
    """An account file as local_account.cpp keeps it: "T6AC", version 1, the user ID."""
    return struct.pack("<4sIQ", b"T6AC", 1, user)


def build(tmp):
    so = Path(tmp) / "local_service.so"
    subprocess.run(["clang++", "-std=c++17", "-O1", "-fPIC", "-shared", "-DT6_HOST_TEST", "-Wall", "-Werror",
                    f"-I{ROOT / 'include'}", str(ROOT / "enhanced/demonware/local_service.cpp"),
                    str(ROOT / "enhanced/demonware/local_playlists.cpp"),
                    str(ROOT / "enhanced/demonware/local_motd.cpp"),
                    str(ROOT / "enhanced/demonware/local_codtv.cpp"),
                    str(ROOT / "enhanced/demonware/local_fileshare.cpp"),
                    str(ROOT / "enhanced/demonware/local_motd_image.cpp"),
                    str(ROOT / "enhanced/demonware/local_leaderboards.cpp"),
                    str(ROOT / "enhanced/demonware/local_profiles.cpp"),
                    str(ROOT / "enhanced/demonware/local_account.cpp"),
                    str(HERE / "host_shim.cpp"), "-o", str(so)], check=True)
    return C.CDLL(str(so))


class Service:
    def __init__(self, lib, platform):
        self.lib, self.p = lib, platform
        types = [C.CFUNCTYPE(C.c_int, C.c_int, U8P, U8P, U8P, C.c_uint),
                 C.CFUNCTYPE(C.c_int, U8P, C.c_uint, U8P, C.c_uint, U8P),
                 C.CFUNCTYPE(None, C.c_uint, U8P),
                 C.CFUNCTYPE(C.c_int, U8P, C.c_uint),
                 C.CFUNCTYPE(C.c_ulonglong, C.c_int),
                 C.CFUNCTYPE(None, C.c_char_p),
                 C.CFUNCTYPE(C.c_int, C.c_int, C.c_char_p, U8P, C.c_uint),
                 C.CFUNCTYPE(C.c_int, C.c_char_p, U8P, C.c_uint),
                 C.CFUNCTYPE(C.c_int),
                 C.CFUNCTYPE(C.c_int, C.POINTER(C.c_int), C.POINTER(C.c_int)),
                 C.CFUNCTYPE(C.c_int, U8P, C.c_uint),
                 C.CFUNCTYPE(None, U8P, C.c_uint)]
        fns = [platform.des, platform.hmac, platform.iv, platform.rand, platform.clock,
               lambda e: platform.traces.append(e), platform.read, platform.write, lambda: platform.folder,
               platform.where, platform.write_account, platform.player_name]
        self.callbacks = [t(f) for t, f in zip(types, fns)]  # kept alive
        lib.Setup(*self.callbacks)
        lib.TestAnswerAuth.restype = C.c_uint
        lib.TestHandleFrame.restype = C.c_int
        self.reply = C.create_string_buffer(65535 + 8)

    def auth(self, title, seed=0):
        out = C.create_string_buffer(0x1400)
        n = self.lib.TestAnswerAuth(title, seed, out, len(out))
        return out.raw[:n].decode() if n else None

    def handshake(self, hello, frame):
        session, ack = C.create_string_buffer(32), C.create_string_buffer(15)
        ok = self.lib.TestHandshake(hello, frame, len(frame), session, ack)
        return (session, ack.raw) if ok else (None, None)

    def frame(self, session, frame, seed):
        self.p.random = bytearray(seed)  # the reply's seed (frames that get no reply use none)
        n = self.lib.TestHandleFrame(session, frame, len(frame), self.reply)
        return "close" if n < 0 else self.reply.raw[:n].hex()


def decrypt_reply(key, reply):
    seed, data = reply[5:9], reply[9:]
    return Cipher(TripleDES(key), modes.CBC(tiger.tiger(seed, BOXES)[:8])).decryptor().update(data)


def bundle_entries(file):
    magic, _, count, version = struct.unpack_from("<4I", file)
    assert magic == 0x543377AB and version == 0xFFFFFFFF, file[:16].hex()
    out = []
    for i in range(count):
        record = file[16 + 44 * i:60 + 44 * i]
        size, length, offset = struct.unpack(">3I", record[32:44])
        text = zlib.decompress(file[offset:offset + size])
        assert len(text) == length
        out.append({"name": record[:32].rstrip(b"\0").decode(), "text": text.decode()})
    return out


def replay(svc, boxes):
    """The core's answers to vectors.py's traffic: the auth frames (title and ticket where the lobby accepts one) and
    the replies to the task frames, in order on one connection."""
    hello = bytes([200, 0, 0, 0, 255, 255, 0, 0])
    auth = []
    for payload in traffic.auth_payloads():
        decoded = traffic.decode_lobby_auth(payload)
        vector = {"payload": payload.hex(), "title": 0, "ticket": ""}
        # (a title of 0 decodes, but the service signs in no one without a title, so there's no ticket for it)
        if decoded and decoded[0]:
            svc.p.random += bytes(24) + decoded[1]
            assert svc.auth(decoded[0]), "the service issued no ticket"
        session, ack = svc.handshake(hello, payload)
        if session is not None:
            assert ack[:7] == bytes([11, 0, 0, 0, 0, 4, 10]), ack.hex()
            assert svc.handshake(hello, payload)[0] is None, "a ticket was accepted twice"
            vector["title"], vector["ticket"] = decoded[0], decoded[1].hex()
        auth.append(vector)
    session = C.create_string_buffer(struct.pack("<Q", 1) + traffic.KEY)
    frames = [{"name": name, "frame": frame.hex(), "seed": seed.hex(), "reply": svc.frame(session, frame, seed)}
              for name, frame, seed in traffic.frames(boxes)]
    return {"key": traffic.KEY.hex(), "auth": auth, "frames": frames, "bundles": traffic.BUNDLES}


def check_vectors(got, vectors):
    assert vectors["key"] == got["key"] and vectors["bundles"] == got["bundles"]
    for what in ("auth", "frames"):
        assert len(vectors[what]) == len(got[what]), (what, len(vectors[what]), len(got[what]))
        for want, have in zip(vectors[what], got[what]):
            assert want == have, (what, want.get("name"), {k: str(v)[:120] for k, v in want.items()},
                                  {k: str(v)[:120] for k, v in have.items()})
    # what the replies say, beyond being the recorded bytes: the time is the platform's, the bundles hold BUNDLES
    key = bytes.fromhex(vectors["key"])
    for v in got["frames"]:
        if v["name"] == "time":
            g = decrypt_reply(key, bytes.fromhex(v["reply"]))
            assert struct.unpack_from("<I", g, len(g) - 8)[0] == 1_700_000_000, g.hex()
        elif v["name"].startswith("bundle "):
            g = decrypt_reply(key, bytes.fromhex(v["reply"]))
            assert g[21:31] == bytes([8, 1, 0, 0, 0, 8, 1, 0, 0, 0]), g[:40].hex()
            size = struct.unpack_from("<I", g, 33)[0]
            expect = next(b for b in vectors["bundles"] if b["name"] == f"online_tu17_{v['name'][7:]}_english.wad")
            assert bundle_entries(g[37:37 + size]) == expect["entries"], v["name"]
    print(f"vectors: {len(vectors['auth'])} auth frames and {len(vectors['frames'])} lobby frames as recorded",
          flush=True)


def check_auth(svc):
    """The sign-in tickets: their contents, one use each, for their title, within a minute, 128 waiting at most."""
    response = json.loads(svc.auth(2410, 21))
    assert (response["auth_task"], response["code"], response["iv_seed"]) == (45, 700, 21), response
    import base64
    client, server = base64.b64decode(response["client_ticket"]), base64.b64decode(response["server_ticket"])
    assert len(client) == len(server) == 128
    assert client[:4] == bytes([0xDE, 0xAD, 0xBD, 0xEF]) and struct.unpack_from("<I", client, 5)[0] == 2410
    assert struct.unpack_from("<Q", client, 25)[0] == LOCAL_USER and client[33:40] == b"Player\0", client[25:45]
    assert json.loads(response["extra_data"]) == {"sbx": "RETAIL", "dpi": "LOCAL"}
    assert svc.auth(0) is None, "a sign-in without a title was answered"

    # a ticket opens the lobby once, for its title, within a minute
    def frame_for(title, ticket):
        bits = bytearray(138)

        def put(start, count, value):
            for b in range(count):
                if value >> b & 1:
                    bits[(start + b) // 8] |= 1 << ((start + b) % 8)
        put(0, 1, 1), put(1, 5, 8), put(6, 32, title), put(38, 5, 8)
        for i, byte in enumerate(ticket):
            put(75 + 8 * i, 8, byte)
        return bytes([0, 7]) + bytes(bits)
    hello = bytes([200, 0, 0, 0, 255, 255, 0, 0])
    for case, title, delay in (("used", 2410, 0), ("wrong title", 2405, 0), ("expired", 2410, 60_000)):
        ticket = bytes([0x33]) * 128
        svc.p.random += bytes(24) + ticket
        assert svc.auth(2410)
        svc.p.ms += delay
        session, _ = svc.handshake(hello, frame_for(title, ticket))
        assert (session is not None) == (case == "used"), case
    assert svc.handshake(bytes(8), frame_for(2410, bytes(128)))[0] is None, "a wrong hello was accepted"
    # at most 128 sign-ins wait at once (expired ones don't count)
    svc.p.ms += 61_000
    issued = sum(1 for i in range(130) if svc.auth(2410))
    assert issued == 128, issued
    svc.p.ms += 61_000
    assert svc.auth(2410), "expired sign-ins were still counted"
    print("auth: tickets, their one use, title, expiry and the 128 pending limit", flush=True)


def globe_pixels(heatmap):
    """The globe's heatmap as the Store client draws it onto the playlistpop image, in Python: the steps of
    UI_GeneratePlaylistPopulationTextureInternal (Store MP 140405380, src/ui_mp/ui_main_mp_store.cpp). The zlib
    stream's count, then 5-byte points (latitude, longitude in hundredths of a degree, a player count) binned onto a
    1024 x 1024 grid, the point inflate returns with the end of the stream dropped (B0108); sorted by cell, each
    cell's counts added up into its first point, the mean over every cell but the last, then every point but the
    first shaded by its count's distance from the mean in standard deviations (-1..1 to 65..191). {(x, row): shade}."""
    data = zlib.decompress(heatmap)
    f32 = lambda v: struct.unpack("<f", struct.pack("<f", v))[0]
    if len(data) == 4:
        return {}  # the count's inflate returns the end of the stream: nothing drawn
    count = struct.unpack_from("<I", data)[0]
    points = []
    for p in range(count):
        if 4 + 5 * p + 5 > len(data):
            break
        lat, lon, weight = struct.unpack_from("<hhB", data, 4 + 5 * p)
        if 4 + 5 * p + 5 == len(data):
            break  # this point comes with the end of the stream
        x = int(f32(f32(lon * f32(0.028444445)) + 512.0)) & 0x3FF
        y = int(f32(f32(lat * f32(0.056888889)) + 512.0)) & 0x3FF
        points.append([x, y, weight])
    points.sort(key=lambda p: (p[0], p[1]))
    if len(points) <= 1:
        return {}
    head, cells, total = 0, 0, 0.0
    for i in range(1, len(points)):
        if points[i][:2] == points[head][:2]:
            points[head][2] += points[i][2]
            points[i][2] = 0
        else:
            cells, total, head = cells + 1, total + points[head][2], i
    cells = max(cells, 2)
    mean = total / cells
    spread = (sum((p[2] - mean) ** 2 for p in points[1:] if p[2]) / (cells - 1)) ** 0.5
    return {(p[0], 0x3FF - p[1]): int(max(-1.0, min(1.0, (p[2] - mean) / spread)) * 63 + 128) & 0xFF
            for p in points[1:] if p[2]}


def check_heatmap(svc, key):
    """The Online menu's globe: largeheatmap.raw, generated from where the local player is."""
    session = C.create_string_buffer(struct.pack("<Q", 1) + key)

    def get():
        plain = bytes([0x0A, 3, 7, 16]) + b"largeheatmap.raw\0"
        plain = bytes(4) + plain + bytes(-(4 + len(plain)) % 8)
        mac = hmac.new(key, plain[5:], hashlib.sha1).digest()[:4]
        seed = bytes([1, 2, 3, 4])
        data = Cipher(TripleDES(key), modes.CBC(tiger.tiger(seed, BOXES)[:8])).encryptor().update(mac + plain[4:])
        reply = decrypt_reply(key, bytes.fromhex(svc.frame(session, b"\x01" + seed + data, seed)))
        assert struct.unpack_from("<I", reply, 15)[0] == 0 and reply[31:33] == bytes([19, 8]), reply[:40].hex()
        return reply[37:37 + struct.unpack_from("<I", reply, 33)[0]]
    svc.p.location = None
    assert zlib.decompress(get()) == bytes(4), "a heatmap with no location has points"
    for latitude, longitude in ((4071, -7401), (-3387, 15121), (0, 0), (9000, 18000), (-8999, -17999)):
        svc.p.location = (latitude, longitude)
        pixels = globe_pixels(get())
        assert len(pixels) == 1 and list(pixels.values()) == [191], (latitude, longitude, pixels)
    svc.p.location = (4071, -7401)  # New York: column 512 - 210.5, row 1023 - (512 + 231.6)
    assert list(globe_pixels(get())) == [(301, 280)], globe_pixels(get())
    svc.p.location = (9001, 0)  # out of range: no point
    assert zlib.decompress(get()) == bytes(4)
    svc.p.location = None
    print("heatmap: the local player's place on the globe, drawn as the client draws it", flush=True)


def check_store_items():
    """Both playlist files switch the store items on, as the client reads it: a settings block, before anything else
    but the version, with setdvar."""
    for bundle in traffic.BUNDLES:
        lines = [line for line in bundle["entries"][0]["text"].split("\n") if line]
        assert lines[0].startswith("version ") and lines[1:3] == ["settings", "setdvar tu8_mtx_enabled 1"], lines[:4]
    print("store items: switched on by both playlist files")


def check_motd():
    """The generated message of the day against the Store client's MOTD parser (14040A860): its five header pairs
    first (version 3), then "data", each entry "vis" (a function the menus define) then "motd" of known keys within
    their buffers, and an expiration still ahead; the parser takes strings as written, so no escapes."""
    versions = []
    for text in (traffic.BUNDLES[0]["entries"][2]["text"], traffic.motd(online=True)):
        assert "\\" not in text, "the message of the day has an escape the parser would keep as written"
        pairs = json.loads(text, object_pairs_hook=list)
        header = {"version", "motdVersion", "singleView", "expiration", "imageCategory"}
        names = [k for k, _ in pairs]
        assert set(names[:5]) == header and names[5] == "data" and len(names) in (6, 7), names
        fields = dict(pairs[:5])
        assert fields["version"] == 3 and fields["motdVersion"] >= 1 and fields["expiration"] > 2_000_000_000
        limits = {"title": 64, "message": 1024, "image": 32, "action": 31, "actionContext": 32, "actionString": 32}
        for entry in pairs[5][1]:
            assert entry[0][0] == "vis" and entry[0][1] in ("MOTD_ShowDefaultMsg", "MOTD_ShowTrialDLC1Msg"), entry[0]
            assert entry[1][0] == "motd", entry[1][0]
            motd = dict(entry[1][1])
            assert set(motd) <= set(limits) and motd.get("message"), motd.keys()
            # the image is a publisher file of that name, which the service lists (check_motd_image)
            assert motd.get("image") == MOTD_IMAGE, motd.get("image")
            for k, v in motd.items():
                assert isinstance(v, str) and len(v) <= limits[k], (k, len(v))
        versions.append(fields["motdVersion"])
    assert versions[0] != versions[1], "a player who has seen one of the two messages wouldn't be shown the other"
    print("message of the day: the client parser's layout, keys and limits")


MOTD_IMAGE = "motd_local"  # motdImageName


def read_png(data):
    """A PNG's size, colour type and rows (unfiltered), each chunk's CRC checked."""
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    i, chunks = 8, []
    while i < len(data):
        length, kind = struct.unpack_from(">I4s", data, i)
        body = data[i + 8:i + 8 + length]
        assert struct.unpack_from(">I", data, i + 8 + length)[0] == zlib.crc32(kind + body), kind
        chunks.append((kind, body))
        i += 12 + length
    assert [k for k, _ in chunks] == [b"IHDR", b"IDAT", b"IEND"], [k for k, _ in chunks]
    width, height, depth, colour, method, filters, interlace = struct.unpack(">IIBBBBB", chunks[0][1])
    assert (depth, method, filters, interlace) == (8, 0, 0, 0)
    raw = zlib.decompress(chunks[1][1])
    stride = 1 + width * 4
    assert len(raw) == height * stride
    rows = []
    for y in range(height):
        kind, line = raw[y * stride], bytearray(raw[y * stride + 1:(y + 1) * stride])
        assert kind == 1, kind  # Sub
        for x in range(4, len(line)):
            line[x] = (line[x] + line[x - 4]) & 0xFF
        rows.append(bytes(line))
    return width, height, colour, rows


def check_motd_image(svc, key):
    """The message of the day's image: a 256 x 256 RGBA PNG (what the thumbnail viewer reads) within the client's
    128 KB download, listed by listAllPublisherFiles under the MOTD's image name, its URL from
    preDownloadPublisherFile (0x0A, as the client asks: file ID, its buffer size), and served over HTTP."""
    lib = svc.lib
    lib.TestMotdImage.restype = C.c_uint
    lib.TestFileshareHttp.restype = C.c_uint
    out = C.create_string_buffer(0x20000)
    size = lib.TestMotdImage(out, len(out))
    assert 0 < size <= 0x20000, size
    image = out.raw[:size]
    width, height, colour, rows = read_png(image)
    assert (width, height, colour) == (256, 256, 6)
    assert all(rows[y][x * 4 + 3] == 255 for y in range(0, 256, 17) for x in range(0, 256, 13)), "not opaque"
    node, corner = rows[128][128 * 4:128 * 4 + 3], rows[0][:3]
    assert min(node) > 230 and max(corner) < 40, (node, corner)
    assert lib.TestMotdImage(out, size - 1) == 0, "an image that doesn't fit was cut"

    def task(number, args):
        return lobby_task(svc, key, bytes([0x32, 3, number]) + args + b"\0")

    def u16(v): return b"\x06" + struct.pack("<H", v)
    def u32(v): return b"\x08" + struct.pack("<I", v)
    def u64(v): return b"\x0a" + struct.pack("<Q", v)

    status, count, results = task(3, u32(0) + u16(10) + u16(0) + u16(0))  # as MOTD_GetImageDescriptors_f asks
    assert (status, count) == (0, 1), (status, count)
    meta = Typed(results).metadata()
    assert meta["name"] == MOTD_IMAGE and meta["size"] == size and meta["category"] == 0, meta
    assert meta["url"] == "https://fileshare.demonware.local/publisher/1" and meta["owner"] == 0, meta
    for args in (u32(0) + u16(10) + u16(0) + u16(5), u32(0) + u16(10) + u16(1) + u16(0), u32(0) + u16(0) + u16(0) + u16(0)):
        assert task(3, args)[:2] == (0, 0), "listed for another category, past the offset, or with max 0"
    status, count, results = task(0x0A, u64(meta["id"]) + u32(0x20000))
    assert (status, count) == (0, 1) and Typed(results).metadata() == meta, (status, count)
    assert task(0x0A, u64(meta["id"] + 1) + u32(0x20000))[0] == 2000, "an unknown publisher file"

    got = C.c_uint(0)
    assert lib.TestFileshareHttp(meta["url"].encode(), None, 0, out, len(out), C.byref(got)) == 200
    assert out.raw[:got.value] == image
    assert lib.TestFileshareHttp(meta["url"].encode(), None, 0, out, size - 1, C.byref(got)) == 413
    assert lib.TestFileshareHttp(b"https://fileshare.demonware.local/publisher/2", None, 0, out, len(out),
                                 C.byref(got)) == 404
    print(f"motd image: a 256 x 256 RGBA PNG of {size} bytes, listed, its URL, served")


def check_online_motd(tmp):
    """The online server's message of the day and its image, each in a run of its own: the server's text goes into the
    WAD as it is, asked for once however often the game asks for the file (a file that changed would close the
    player's lobby), its image is listed under the name the text gives and served once; a server with no message, or
    one the game has no room for, leaves the service's own; a name that isn't one, or an image that doesn't come,
    leaves no image."""
    key = traffic.KEY
    own = traffic.motd(online=True)

    def text(image, body="One\n\nTwo's"):
        return ('{"version":3,"motdVersion":1797465600,"singleView":true,"expiration":2147483647,"imageCategory":0,'
                '"data":[{"vis":"MOTD_ShowDefaultMsg","motd":{"title":"T","message":"%s"%s}}]}'
                % (body, "" if image is None else ',"image":"%s"' % image))
    picture = bytes(range(256)) * 400
    long_name = "motd_" + "a" * 26
    for i, (given, name, data, want, listed, asked) in enumerate((
            (text("motd_holidays-2012"), "motd_holidays-2012", picture, None, "motd_holidays-2012", 2),
            (text(long_name), long_name, picture, None, long_name, 2),
            (text("motd_local"), "", b"", None, "motd_local", 1),
            (text(None), "", b"", None, None, 1),
            (text("motd_gone"), "motd_other", picture, None, None, 2),
            (text("../../v1/time"), "../../v1/time", picture, None, None, 1),
            (text(long_name + "a"), long_name + "a", picture, None, None, 1),
            ("", "", b"", own, "motd_local", 1),
            (text("motd_a", "b" * 3000), "motd_a", picture, own, "motd_local", 1))):
        so = Path(tmp) / f"online_motd_{i}.so"  # a run of the game: nothing kept from the one before
        shutil.copy(Path(tmp) / "local_service.so", so)
        lib = C.CDLL(str(so))
        svc = Service(lib, Platform(BOXES))
        lib.TestMotdServer(given.encode(), name.encode(), data, len(data))
        wads = []
        for _ in range(2):
            for mode in ("mp", "zm"):
                status, _, results = lobby_task(svc, key, bytes([0x0A, 3, 7, 16]) +
                                                f"online_tu17_{mode}_english.wad".encode() + b"\0")
                assert status == 0, status
                size = struct.unpack_from("<I", results, 2)[0]
                header, files = wad.read(results[6:6 + size])
                assert files[f"motd-{mode}-english.json"].decode() == (want or given), (i, mode)
                wads.append(results[6:6 + size])
        assert wads[:2] == wads[2:], i
        ask = bytes([0x32, 3, 3, 8, 0, 0, 0, 0, 6, 10, 0, 6, 0, 0, 6, 0, 0, 0])
        for _ in range(2):
            status, count, results = lobby_task(svc, key, ask)
            assert (status, count) == (0, 1 if listed else 0), (i, status, count)
            if listed:
                meta = Typed(results).metadata()
                assert meta["name"] == listed, (i, meta)
                out, got = C.create_string_buffer(0x20000), C.c_uint(0)
                assert lib.TestFileshareHttp(meta["url"].encode(), None, 0, out, len(out), C.byref(got)) == 200
                assert got.value == meta["size"] and (listed == "motd_local" or out.raw[:got.value] == picture), i
        assert lib.TestMotdAsked() == asked, (i, lib.TestMotdAsked())
    print("online message of the day: the server's text and image, asked for once; the service's own without one")


def check_codtv():
    """The generated COD TV tree against the Store client's parser (1403EDE00, 1403EC480): version 7, each item's
    keys in the parser's order, known types and filters, each dwfolder with a place and a kind of file, the limits,
    and a root for each ref the menus open."""
    text = next(e["text"] for e in traffic.BUNDLES[0]["entries"] if e["name"] == "codtv-mp.json")
    tree = json.loads(text, object_pairs_hook=list)
    assert [k for k, _ in tree] == ["version", "menus"] and dict(tree)["version"] == 7
    where, what = {"user", "pooled", "ingamestore"}, {"films", "clips", "screenshots", "customgames", "emblems"}
    filters = where | what | {"all", "self", "otherplayer", "friends", "staffpick", "clan", "leagueteam",
                              "bookmarked", "victories", "highestrated", "trending"}
    count = {"items": 0, "dwfolders": 0}
    buttons = []

    def item(pairs):
        count["items"] += 1
        keys = [k for k, _ in pairs]
        fields = dict(pairs)
        if keys[0] == "ref":
            assert len(fields["ref"]) <= 15, fields["ref"]
            keys = keys[1:]
        assert keys[:2] == ["name", "type"], keys
        assert [k for k, _ in fields["name"]] in (["noloc"], ["en_"]), fields["name"]
        kind = fields["type"]
        rest = {"folder": ["content"], "videofolder": ["content"], "dwfolder": ["filters"],
                "custombutton": ["action"]}[kind]
        if keys[2:4] == ["imgCategory", "imgName"]:
            keys[2:4] = []
        assert keys[2:] == rest, (kind, keys)
        if kind == "custombutton":  # codtv.lua's; without an image the emblem button is a script error
            assert fields["action"] in ("newemblem", "filemanager", "buystorage"), fields
            assert fields["action"] != "newemblem" or (fields["imgCategory"], bool(fields["imgName"])) == ("material", True)
            buttons.append(fields["action"])
        if kind == "dwfolder":
            count["dwfolders"] += 1
            assert set(fields["filters"]) <= filters, fields["filters"]
            assert set(fields["filters"]) & where and set(fields["filters"]) & what, fields["filters"]
        if kind == "folder":
            assert sum(dict(c)["type"] == "dwfolder" for c in fields["content"]) <= 32
            for child in fields["content"]:
                item(child)
    menus = dict(tree)["menus"]
    for m in menus:
        item(m)
    assert count["items"] <= 70 and count["dwfolders"] <= 64, count
    assert "newemblem" in buttons, "the only way to the emblem editor"
    roots = {dict(m).get("ref") for m in menus}
    assert {"recents", "community", "playerchannel", "customgames", "emblems", "combatrecord",
            "leagueidentity"} <= roots, roots
    print("COD TV: the client parser's order, types, filters and limits, and every root the menus open")


def check_account_owner(svc, key):
    """A profile file is served to the player: owner 0, which is how the client reads its own files (its file
    operations set m_ownerID to 0), or the account's user ID; to any other owner there is none. Refusing 0 made every
    start a fresh profile, written over the saved one."""
    svc.p.profile["mine"] = b"\x07"
    try:
        session = C.create_string_buffer(struct.pack("<Q", 1) + key)

        def get(owner):
            plain = bytes([0x0A, 3, 3, 16]) + b"mine\0" + bytes([10]) + struct.pack("<Q", owner)
            plain = bytes(4) + plain + bytes(-(4 + len(plain)) % 8)
            mac = hmac.new(key, plain[5:], hashlib.sha1).digest()[:4]
            seed = bytes([1, 2, 3, 4])
            data = Cipher(TripleDES(key), modes.CBC(tiger.tiger(seed, BOXES)[:8])).encryptor().update(mac + plain[4:])
            reply = decrypt_reply(key, bytes.fromhex(svc.frame(session, b"\x01" + seed + data, seed)))
            return struct.unpack_from("<I", reply, 15)[0]
        assert get(0) == 0, "the client's own read (owner 0) wasn't served"
        assert get(LOCAL_USER) == 0, "the account's file wasn't served"
        assert get(LOCAL_USER + 1) == 1000, "another owner's file was served"
    finally:
        del svc.p.profile["mine"]
    print("profile owner: the client's own reads (owner 0) and the account's user ID, nobody else")


def check_account(svc):
    """The account: read from its file; made the first time (an online-shaped user ID, 0x0009 and 48 random bits,
    saved); the same again from the file; a file that isn't an account replaced; the ticket carries it."""
    lib, p = svc.lib, svc.p
    lib.TestAccountUserId.restype = C.c_ulonglong
    try:
        assert lib.TestAccountUserId() == LOCAL_USER
        p.account = None
        lib.TestForgetAccount()
        p.random += bytes([0xFF, 0xFF, 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC])
        made = lib.TestAccountUserId()
        assert made == 0x0009123456789ABC, hex(made)
        assert p.account == account_file(made), p.account
        lib.TestForgetAccount()
        assert lib.TestAccountUserId() == made, "the account wasn't read back"
        p.name = b"Someone"
        client = __import__("base64").b64decode(json.loads(svc.auth(2410, 21))["client_ticket"])
        assert struct.unpack_from("<Q", client, 25)[0] == made and client[33:41] == b"Someone\0", client[25:45]
        for bad in (b"T6AC" + bytes(12), b"XXXX" + account_file(1)[4:], account_file(5)[:15], struct.pack("<4sIQ", b"T6AC", 2, 5)):
            p.account = bad
            lib.TestForgetAccount()
            p.random += bytes(8)  # all zero: the smallest ID
            assert lib.TestAccountUserId() == 0x0009000000000001 and p.account == account_file(0x0009000000000001), bad
    finally:
        p.account, p.name = account_file(LOCAL_USER), b"Player"
        lib.TestForgetAccount()
    print("account: read, made (0x0009 and 48 random bits) and saved, read back, a bad file replaced, in the ticket")


class Typed:
    """Reads bdByteBuffer typed values (a reply's results) in order."""

    def __init__(self, data):
        self.d, self.i = data, 0

    def take(self, kind, size):
        assert self.d[self.i] == kind, (self.i, self.d[self.i], kind, self.d[self.i:self.i + 16].hex())
        value = self.d[self.i + 1:self.i + 1 + size]
        self.i += 1 + size
        return value

    def u16(self): return struct.unpack("<H", self.take(6, 2))[0]
    def u32(self): return struct.unpack("<I", self.take(8, 4))[0]
    def u64(self): return struct.unpack("<Q", self.take(10, 8))[0]

    def string(self):
        assert self.d[self.i] == 16
        end = self.d.index(0, self.i + 1)
        text = self.d[self.i + 1:end].decode()
        self.i = end + 1
        return text

    def blob(self):
        assert self.d[self.i] == 19
        self.i += 1
        size = self.u32()
        data = self.d[self.i:self.i + size]
        self.i += size
        return data

    def u64s(self):
        assert self.d[self.i] == 110
        self.i += 1
        size = self.u32()
        count = struct.unpack_from("<I", self.d, self.i)[0]
        assert size == count * 8
        values = list(struct.unpack_from(f"<{count}Q", self.d, self.i + 4))
        self.i += 4 + size
        return values

    def url(self):
        return {"url": self.string(), "type": self.u16(), "index": self.string(), "id": self.u64()}

    def metadata(self):
        keys = ("id", "created", "modified", "size", "owner", "owner_name", "slot", "name", "url", "category",
                "metadata", "summary_size", "tags", "copies", "origin")
        readers = (self.u64, self.u32, self.u32, self.u32, self.u64, self.string, self.u16, self.string,
                   self.string, self.u16, self.blob, self.u32, self.u64s, self.u32, self.u64)
        return {k: r() for k, r in zip(keys, readers)}


def lobby_task(svc, key, plain):
    """One task frame on a fresh connection: the reply's status and its results (decrypted, padding included)."""
    session = C.create_string_buffer(struct.pack("<Q", 1) + key)
    plain = bytes(4) + plain + bytes(-(4 + len(plain)) % 8)
    mac = hmac.new(key, plain[5:], hashlib.sha1).digest()[:4]
    seed = bytes([1, 2, 3, 4])
    data = Cipher(TripleDES(key), modes.CBC(tiger.tiger(seed, BOXES)[:8])).encryptor().update(mac + plain[4:])
    reply = decrypt_reply(key, bytes.fromhex(svc.frame(session, b"\x01" + seed + data, seed)))
    status = struct.unpack_from("<I", reply, 15)[0]
    if len(reply) < 31:
        return status, 0, b""  # no results
    return status, struct.unpack_from("<I", reply, 27)[0], reply[31:]


def check_player_counts(svc, key):
    """P0183: with an online server the player's groups go to it and its counts are the menus'; when it refuses, the
    local player's own."""
    def u32(v): return b"\x08" + struct.pack("<I", v)

    def ids(*groups):
        return b"\x6c\x08" + struct.pack("<II", 4 * len(groups), len(groups)) + struct.pack(f"<{len(groups)}I", *groups)

    def task(number, args):
        return lobby_task(svc, key, bytes([0x1C, 3, number]) + args)

    def asked():
        out = C.create_string_buffer(256)
        size = svc.lib.TestOnlineAsked(out, len(out))
        return out.raw[:size]
    own = task(1, ids(0, 293)), task(4, ids(0, 293))
    counts = u32(0) + u32(12) + u32(293) + u32(3)
    good, refused = struct.pack("<II", 0, 2) + counts, struct.pack("<II", 1, 0)
    svc.lib.TestOnline(good, len(good))
    assert task(1, ids(0, 293)) == own[0] and asked().startswith(b"\x1c\1" + ids(0, 293)), asked()
    status, count, results = task(4, ids(0, 293))
    assert (status, count, results[:len(counts)]) == (0, 2, counts), results
    assert asked().startswith(b"\x1c\4" + ids(0, 293)), asked()
    svc.lib.TestOnline(refused, len(refused))
    assert (task(1, ids(0, 293)), task(4, ids(0, 293))) == own
    svc.lib.TestOnline(None, 0)
    assert task(4, ids(0, 293)) == own[1] and not own[1][2].startswith(counts)
    print("player counts: the online server's, or the local player's", flush=True)


def check_push(svc, key):
    """P0184: another player's message is a push frame (2) of kind 0x15, once: the sender, its name, the message."""
    session = C.create_string_buffer(struct.pack("<Q", 1) + key)
    data = b"1f" + bytes(range(0x60))
    message = struct.pack("<Q16s", 0x9000012345678, b"Bravo") + data
    svc.p.random = bytearray([5, 6, 7, 8])
    size = svc.lib.TestPushFrame(session, message, svc.reply)
    frame = svc.reply.raw[:size]
    assert frame[:9] == struct.pack("<IB", size - 4, 1) + bytes([5, 6, 7, 8]), frame[:9].hex()
    want = (b"\xef\xbe\xad\xde\x02" + b"\x08" + struct.pack("<I", 0x15) + b"\x0a" + struct.pack("<Q", 0x9000012345678) +
            b"\x10Bravo\0" + b"\x13\x08" + struct.pack("<I", len(data)) + data)
    plain = decrypt_reply(key, frame)
    assert plain == want + bytes(-len(want) % 8), plain.hex()
    assert svc.lib.TestPushFrame(session, None, svc.reply) == 0
    print("push: another player's message, once", flush=True)


def check_fileshare(svc, key):
    """The fileshare end to end: a custom game saved (preUpload, the PUT, postUpload), listed, downloaded, its
    summary put and fetched, then deleted, each as the client asks; and the HTTP side's paths."""
    lib = svc.lib
    lib.TestFileshareHttp.restype = C.c_uint
    lib.TestFileshareFile.restype = C.c_int
    out = C.create_string_buffer(1 << 16)

    def http(url, body=b""):
        size = C.c_uint(0)
        status = lib.TestFileshareHttp(url.encode(), body, len(body), out, len(out), C.byref(size))
        return status, out.raw[:size.value]

    def task(service, number, args):
        return lobby_task(svc, key, bytes([service, 3, number]) + args + b"\0")

    def s(text): return b"\x10" + text.encode() + b"\0"
    def u16(v): return b"\x06" + struct.pack("<H", v)
    def u32(v): return b"\x08" + struct.pack("<I", v)
    def u64(v): return b"\x0a" + struct.pack("<Q", v)
    def blob(data): return b"\x13" + u32(len(data)) + data
    def u64s(values): return b"\x6e" + u32(8 * len(values)) + struct.pack(f"<I{len(values)}Q", len(values), *values)
    owner = 0x2100000000000001
    game = bytes(range(256)) * 12  # 3072 bytes, as the save's preUpload says
    pre = s("CustomGame_400") + u16(400) + u32(len(game)) + u16(5) + blob(b"7abd" * 8) + s("")

    status, count, results = task(0x32, 5, pre)
    assert (status, count) == (0, 1), (status, count)
    put = Typed(results).url()
    assert put["url"] == "https://fileshare.demonware.local/put/400" and put["id"] & 0xFFFF == 400, put
    assert http(put["url"], game[:-1])[0] == 400, "a short PUT was taken"
    assert http(put["url"], game)[0] == 200
    tags = [1, 2, 3, 4]
    # postUpload as the Store client sends it: name, slot, the bdURL's server type and index, size, category,
    # metadata, tags (pairs), a string
    post = s("CustomGame_400") + u16(400) + u16(0) + s("") + u32(len(game)) + u16(5) + blob(b"meta") + u64s(tags) + s("")
    status, count, results = task(0x32, 6, post)
    assert (status, count) == (0, 1) and Typed(results).u64() == put["id"], (status, count)
    assert lib.TestFileshareFile(b"file400", out, len(out)) == len(game) and out.raw[:len(game)] == game

    def listing(category=0, who=owner):
        status, count, results = task(0x32, 14, u64s([who]) + u32(0) + u16(100) + u16(0) + u16(category))
        assert status == 0, status
        reader = Typed(results)
        return [reader.metadata() for _ in range(count)]
    files = listing()
    assert len(files) == 1, files
    f = files[0]
    assert (f["id"], f["size"], f["slot"], f["name"], f["category"], f["metadata"], f["tags"], f["owner"]) == \
        (put["id"], len(game), 400, "CustomGame_400", 5, b"meta", tags, owner), f
    assert f["url"].endswith("/get/400") and f["summary_size"] == 0
    assert listing(category=5) and not listing(category=3), "the category filter"
    assert not listing(who=0x0009000000000001), "another player's files were listed"

    status, count, results = task(0x32, 9, u64(put["id"]) + u32(len(game)))
    assert (status, count) == (0, 1)
    assert http(Typed(results).metadata()["url"]) == (200, game), "the download"
    assert task(0x32, 9, u64(put["id"] + 1) + u32(1))[0] == 2000, "an unknown file was offered"
    status, count, results = task(0x32, 1, u32(2) + u64(put["id"]) + u64(put["id"] + 1))
    assert (status, count) == (0, 1) and Typed(results).metadata()["slot"] == 400
    assert task(0x32, 1, u32(2) + u64(put["id"]))[0] != 0 and task(0x32, 1, u32(65) + u64(1) * 65)[0] != 0

    summary = b"a thumbnail and a description"
    status, count, results = task(0x32, 0x11, u64(put["id"]) + u32(len(summary)) + u64s(tags) + blob(b"h" * 32))
    assert (status, count) == (0, 1)
    summary_url = Typed(results).url()["url"]
    assert summary_url.endswith("/summary-put/400") and http(summary_url, summary)[0] == 200
    assert task(0x32, 0x12, u64(put["id"]) + u32(len(summary)))[0] == 0
    assert listing()[0]["summary_size"] == len(summary)
    status, count, results = task(0x32, 0x13, u64(put["id"]))
    meta = Typed(results).metadata()
    assert (status, meta["size"]) == (0, len(summary)) and http(meta["url"]) == (200, summary)

    # Create a Copy of one of the player's own files, without a summary (an emblem has none), then its deletion
    original = task(0x32, 9, u64(put["id"]) + u32(1 << 20))
    status, count, results = task(0x32, 0x14, u64(put["id"]) + u16(409))
    source = Typed(results).url()
    target = "https://fileshare.demonware.local/copy/409"
    assert status == 0 and source["url"].endswith("/get/400") and target.encode() in results
    assert svc.lib.TestFileshareCopy(source["url"].encode(), target.encode()) == 201
    got = http(Typed(original[2]).metadata()["url"])[1]
    status, count, results = task(0x32, 0x10, s("copy") + u16(409) + u16(source["type"]) + s(source["index"]) +
                                  u32(len(got)) + u16(5) + u32(0) + blob(b"") + u64s([]) + b"\x01\x01" + u64(put["id"]))
    assert (status, count) == (0, 1), status
    copy = Typed(task(0x32, 9, Typed(results).take(10, 8) and u64(0x5436460000000000 | 409) + u32(1 << 20))[2]).metadata()
    assert http(copy["url"]) == (200, got) and len(listing()) == 2
    status, count, results = task(0x32, 8, u16(409))
    assert status == 0 and len(listing()) == 2, "deleted before the DELETE"
    assert task(0x32, 0x14, u64(put["id"] + 1) + u16(409))[0] == 2000
    gone = Typed(results).url()["url"]
    assert gone.endswith("/delete/409") and http(gone)[0] == 200 and len(listing()) == 1

    base = "https://fileshare.demonware.local/"
    for path in ("get/401", "get/", "get/4x0", "get/../index", "put/400", "summary-put/401", "index", "delete/401"):
        assert http(base + path)[0] in (404, 400), path
    assert http("https://example.com/get/400")[0] == 0, "a URL that isn't the service's was answered"

    status, count, results = task(0x32, 8, u16(400))
    assert (status, count) == (0, 1)
    delete_url = Typed(results).url()["url"]
    assert delete_url.endswith("/delete/400") and http(delete_url)[0] == 200
    assert not listing() and task(0x32, 8, u16(400))[0] == 2000
    assert lib.TestFileshareFile(b"file400", out, len(out)) == -1 and lib.TestFileshareFile(b"summary400", out, 1) == -1
    assert lib.TestFileshareFile(b"index", out, len(out)) > 0, "the index wasn't kept"
    print("fileshare: a custom game saved, listed, downloaded, its summary, deleted; the HTTP paths", flush=True)


def check_films(svc, key):
    """A match's film, as the client's pooled storage tasks send it (0x3A): preUpload with no size, the film in pieces,
    postUpload, its metadata and tags with its summary, then its download. Films given up aren't kept, and only the
    newest 50 are."""
    lib = svc.lib
    lib.TestFileshareHttp.restype = C.c_uint
    lib.TestFileshareFile.restype = C.c_int
    lib.TestFilmUpload.restype = C.c_bool
    out = C.create_string_buffer(1 << 16)

    def task(number, args):
        return lobby_task(svc, key, bytes([0x3A, 3, number]) + args + b"\0")

    def s(text): return b"\x10" + text.encode() + b"\0"
    def u16(v): return b"\x06" + struct.pack("<H", v)
    def u32(v): return b"\x08" + struct.pack("<I", v)
    def u64(v): return b"\x0a" + struct.pack("<Q", v)
    def blob(data): return b"\x13" + u32(len(data)) + data
    def u64s(values): return b"\x6e" + u32(8 * len(values)) + struct.pack(f"<I{len(values)}Q", len(values), *values)

    def upload():
        # as the Store client sends it (recorded in the Wine run): name, category 1, no tags yet, no cluster
        status, count, results = task(5, s("tdm_mp_la_12_22_2026_2_0.dem") + u16(1) + u64s([]) + s(""))
        assert (status, count) == (0, 1), (status, count)
        return Typed(results).url()

    def piece(url, data, total, last=False):
        return lib.TestFilmUpload(url.encode(), data, len(data), total, last)

    put = upload()
    assert put["url"] == "https://fileshare.demonware.local/pool-put/1", put
    pieces = [bytes([i]) * 4096 for i in range(3)] + [b"end"]
    film = b"".join(pieces)
    post = u64(put["id"]) + u16(0) + s("") + u32(len(film))
    total = 0
    for p in pieces:
        total += len(p)
        assert piece(put["url"], p, total)
    assert task(6, post)[0] == 2000, "a film still being sent was recorded"
    assert piece(put["url"], b"", total, True) and not piece(put["url"], b"x", total + 1)
    status, count, results = task(6, post)
    assert (status, count) == (0, 1) and Typed(results).u64() == put["id"], (status, count)

    summary, metadata = b"the summary", bytes(range(255))
    tags = [v for i in range(60) for v in (i, 0x0009000000000000 + i)]  # as many as bdFileMetaData holds
    status, count, results = task(0x11, u64(put["id"]) + u32(len(summary)) + blob(metadata) + u64s(tags))
    assert (status, count) == (0, 1), (status, count)
    url = Typed(results).url()["url"]
    assert url.endswith("/pool-summary-put/1")
    size = C.c_uint(0)
    assert lib.TestFileshareHttp(url.encode(), summary, len(summary), out, len(out), C.byref(size)) == 200
    assert task(0x12, u64(put["id"]) + u32(len(summary)))[0] == 0
    for number, args, bytes_ in ((9, b"", film), (0x13, b"", summary)):
        status, count, results = task(number, u64(put["id"]) + args)
        assert (status, count) == (0, 1), (number, status, count)
        meta = Typed(results).metadata()
        assert (meta["size"], meta["metadata"], meta["tags"]) == (len(bytes_), metadata, tags), meta
        assert lib.TestFileshareHttp(meta["url"].encode(), None, 0, out, len(out), C.byref(size)) == 200
        assert out.raw[:size.value] == bytes_
    url, whole = b"https://fileshare.demonware.local/pool-get/1", C.c_uint(0)  # in parts, as Theater asks
    for offset, count, part in ((0, 5000, film[:5000]), (5000, 5000, film[5000:10000]), (10000, 5000, film[10000:])):
        assert lib.TestFileshareRead(url, offset, out, count, C.byref(size), C.byref(whole)) == 200
        assert (out.raw[:size.value], whole.value) == (part, len(film))
    assert lib.TestFileshareRead(url, len(film), out, 1, C.byref(size), C.byref(whole)) == 416
    assert lib.TestFileshareRead(url[:-1] + b"9", 0, out, 1, C.byref(size), C.byref(whole)) == 404
    status, count, results = task(1, u64s([put["id"]]))
    assert (status, count) == (0, 1) and Typed(results).metadata()["name"] == "tdm_mp_la_12_22_2026_2_0.dem"

    def search(tags, where=2, offset=0, count=10):
        # as Theater's Recent Games asks: pooled storage (2), offset, count, newest first
        status, found, results = lobby_task(svc, key, bytes([0x34, 3, 5]) + u32(where) + u32(offset) + u32(count) +
                                            b"\x01\x01" + u64s(tags) + b"\0")
        assert status == 0, status
        reader = Typed(results)
        return [reader.u64() for _ in range(found)]

    me = 0x0009000000000004  # the film's tags have it under 4, a winner; Theater asks for 8, 9 and 4, and 13 as it is
    assert search([8, me, 9, me, 4, me, 13, 0x000900000000000D]) == [put["id"]]
    assert not search([8, me, 9, me, 4, me, 13, 0]), "a tag that isn't the film's"
    assert not search([8, me + 1, 9, me + 1, 4, me + 1]), "a player who wasn't in it"
    assert not search([4, me], where=1) and not search([4, me], offset=1) and not search([4, me], count=0)

    given_up = upload()
    assert piece(given_up["url"], b"part", 4) and not piece(given_up["url"], b"", 0, True)
    assert lib.TestFileshareFile(b"film2", out, len(out)) == -1, "a film given up was kept"
    for _ in range(50):
        u = upload()
        assert piece(u["url"], b"film", 4) and piece(u["url"], b"", 4, True)
        assert task(6, u64(u["id"]) + u16(0) + s("") + u32(4))[0] == 0
    assert lib.TestFileshareFile(b"film1", out, len(out)) == -1 and task(9, u64(put["id"]))[0] == 2000
    assert lib.TestFileshareFile(b"film51", out, len(out)) == 4, "the newest film isn't there"

    # Save, on a film of Recent Games: copied to a slot of the player's (0x32/0F, an HTTP COPY for the film and one for
    # its summary, 0x32/10), as the client's bdContentStreaming sends them
    assert task(0x11, u64(u["id"]) + u32(len(summary)) + blob(b"") + u64s([]))[0] == 0
    url = f"https://fileshare.demonware.local/pool-summary-put/{u['id'] & 0xFFFF}"
    assert lib.TestFileshareHttp(url.encode(), summary, len(summary), out, len(out), C.byref(size)) == 200
    assert task(0x12, u64(u["id"]) + u32(len(summary)))[0] == 0
    pre = bytes([0x32, 3, 0x0F]) + u64(u["id"]) + u16(201) + b"\0"
    post = bytes([0x32, 3, 0x10]) + s("film") + u16(201) + u16(0) + s("") + u32(4) + u16(1) + u32(len(summary)) + \
        blob(b"copied") + u64s([1, 2]) + b"\x01\x01" + u64(u["id"]) + b"\0"
    status, count, results = lobby_task(svc, key, pre)
    assert (status, count) == (0, 2), (status, count)
    assert lobby_task(svc, key, post)[0] == 2000, "a file not copied yet was recorded"
    reader = Typed(results)
    for _ in range(count):
        source, target = reader.url()["url"], reader.string()
        reader.u32()
        assert lib.TestFileshareCopy(source.encode(), target.encode()) == 201, (source, target)
        assert lib.TestFileshareCopy(source.encode(), target[:-1].encode() + b"9") == 404
    status, count, results = lobby_task(svc, key, post)
    assert (status, count) == (0, 1)
    saved = Typed(results).u64()
    for number, bytes_ in ((9, b"film"), (0x13, summary)):
        status, count, results = lobby_task(svc, key, bytes([0x32, 3, number]) + u64(saved) + b"\0")
        meta = Typed(results).metadata()
        assert (status, meta["slot"], meta["metadata"], meta["tags"]) == (0, 201, b"copied", [1, 2]), meta
        assert lib.TestFileshareHttp(meta["url"].encode(), None, 0, out, len(out), C.byref(size)) == 200
        assert out.raw[:size.value] == bytes_
    assert lobby_task(svc, key, pre.replace(u64(u["id"]), u64(u["id"] + 9)))[0] == 2000

    # an edited film, saved to a slot of the player's (0x32) as Theater sends it: no size first, then streamed. The
    # slot's film before stays until the new one is whole.
    def edited(content, give_up=False):
        args = s("Film_c.demo") + u16(200) + u32(0) + u16(2) + blob(b"") + s("")
        status, count, results = lobby_task(svc, key, bytes([0x32, 3, 5]) + args + b"\0")
        assert (status, count) == (0, 1), (status, count)
        url = Typed(results).url()["url"]
        assert url.endswith("/put/200") and piece(url, content[:5], 5)
        if give_up:
            return piece(url, b"", 0, True)
        assert piece(url, content[5:], len(content)) and piece(url, b"", len(content), True)
        args = s("Film_c.demo") + u16(200) + u16(0) + s("") + u32(len(content)) + u16(2) + blob(b"m") + u64s([]) + s("")
        return lobby_task(svc, key, bytes([0x32, 3, 6]) + args + b"\0")[0] == 0

    def kept():
        size = lib.TestFileshareFile(b"file200", out, len(out))
        return out.raw[:size]
    assert edited(b"the first film") and not edited(b"another", give_up=True)
    assert kept() == b"the first film"
    assert edited(b"the second") and lib.TestFileshareFile(b"upload200", out, len(out)) == -1
    assert kept() == b"the second"
    print("films: streamed, recorded, summary and tags, downloaded; given up; the newest 50 kept", flush=True)


def check_leaderboards(svc, key):
    """bdStats: each way of merging a row, the three reads, ranks and names, and what is refused."""
    me, file = 0x2100000000000001, 0x5436460000000190

    def task(number, args):
        return lobby_task(svc, key, bytes([4, 3, number]) + args + b"\0")

    def u32(v): return b"\x08" + struct.pack("<I", v)
    def u64(v): return b"\x0a" + struct.pack("<Q", v)

    def row(board, entity, how, rating, columns):
        return u32(board) + u64(entity) + bytes([3, how, 9]) + struct.pack("<q", rating) + \
            b"".join(b"\x07" + struct.pack("<i", c) for c in columns)

    def rows(results, count, columns):
        out = []
        for _ in range(count):
            assert results[0] == 10 and results[9] == 9 and results[18] == 10 and results[27] == 16, results[:40]
            entity, rating, rank = (struct.unpack_from("<Q", results, 1)[0], struct.unpack_from("<q", results, 10)[0],
                                    struct.unpack_from("<Q", results, 19)[0])
            end = results.index(b"\0", 28)
            name = results[28:end]
            assert results[end + 1] == 8
            age = struct.unpack_from("<I", results, end + 2)[0]
            results = results[end + 6:]
            values = []
            for _ in range(columns):
                assert results[0] == 7
                values.append(struct.unpack_from("<i", results, 1)[0])
                results = results[5:]
            out.append((entity, rating, rank, name, age, values))
        return out, results

    def read(board, columns=10):
        status, count, results = task(3, u32(board) + u64(0x9000000000001) + u64(me))
        assert status == 0, status
        return rows(results, count, columns)[0]
    # P0190: a row of a week, a month or a day (board + 1000, 2000, 6000 by its track) is gone in the next one, UTC
    def days_later(when, then):
        svc.p.unix = when
        boards = [31234 + 1000 * track for track in range(-1, 7)]
        assert task(1, b"".join(row(board, me, 0, 5, [1] * 10) for board in boards))[0] == 0
        assert all(read(board) for board in boards)
        svc.p.unix = then
        return [track + 1 for track, board in enumerate(boards, -1) if read(board)]
    before = svc.p.unix
    sunday, new_year = 1735516799, 1735689600  # the last second of Sunday 29 December 2024, and 1 January 2025
    assert days_later(sunday - 3600, sunday) == list(range(8))
    assert days_later(sunday, sunday + 1) == [0, 2, 3, 5], "a new week"  # tracks 1 and 4 are a week's, 6 and 7 a day's
    assert days_later(new_year - 1, new_year) == [0, 1, 3, 4], "a new month"
    svc.p.unix = before
    a, b = [5, -3, 7, 0, 0, 0, 0, 0, 0, 9], [2, 4, 9, 0, 0, 0, 0, 0, 0, -1]
    assert read(7) == [], "a row nobody wrote"
    # one write of eight boards, as many as there are bdWriteType values, then another over them, 60 seconds later
    assert task(1, b"".join(row(100 + how, me, how, 50, a) for how in range(8)))[0] == 0
    svc.p.unix += 60
    assert task(1, b"".join(row(100 + how, me, how, 40, b) for how in range(8)))[0] == 0
    svc.p.unix += 5
    merged = [(40, b), (90, [x + y for x, y in zip(a, b)]), (50, [max(x) for x in zip(a, b)]),
              (40, [min(x) for x in zip(a, b)])]
    for how, (rating, columns) in enumerate(merged):
        assert read(100 + how) == [(me, rating, 1, b"Player", 5, columns)], (how, read(100 + how))
        # ..._WHEN_RATING_INCREASE: 40 isn't over 50
        assert read(104 + how) == [(me, 50, 1, b"Player", 65, a)], (how, read(104 + how))
    assert task(1, row(105, me, 5, 60, b))[0] == 0
    assert read(105) == [(me, 110, 1, b"Player", 0, merged[1][1])], read(105)

    # ranks: by rating, on the board's own rows; a board with other columns
    assert task(1, row(200, file, 0, 3, [1, 2]) + row(200, me, 0, 8, [3, 4]))[0] == 0
    status, count, results = task(4, u32(200) + u64(1) + u32(301))
    got, rest = rows(results, count, 2)
    assert [(e, r, k, n, c) for e, r, k, n, _, c in got] == [(me, 8, 1, b"Player", [3, 4]), (file, 3, 2, b"", [1, 2])]
    status, count, results = task(4, u32(200) + u64(2) + u32(1))
    assert (status, count) == (0, 1) and rows(results, 1, 2)[0][0][0] == file

    # the pairs read: a row, or an error and the entity's ID
    status, count, results = task(11, u32(2) + u64(file) + u64(5) + u32(1) + u32(200))
    assert (status, count) == (0, 2)
    assert results[:10] == u32(200) + u32(0)
    got, rest = rows(results[10:], 1, 2)
    assert got[0][0] == file and rest[:5] == u32(200) and rest[5:10] != u32(0) and rest[10:19] == u64(5), rest

    # refused, and nothing of it kept
    for bad in (b"", row(300, me, 0, 1, a) + row(301, me, 8, 1, a), row(300, me, 0, 1, a) + u32(301),
                row(300, me, 0, 1, a * 2)):
        assert task(1, bad)[0] != 0, bad
    assert read(300) == []
    assert task(9, u32(1))[0] == 108

    # votes: a like on a saved custom game, its likes, the history, and none left once it is deleted
    def vote(number, args): return lobby_task(svc, key, bytes([0x37, 3, number]) + args + b"\0")
    def u16(v): return b"\x06" + struct.pack("<H", v)
    def s(text): return b"\x10" + text + b"\0"
    def blob(data): return b"\x13" + u32(len(data)) + data
    def fileshare(number, args): return lobby_task(svc, key, bytes([0x32, 3, number]) + args + b"\0")

    def save(slot):
        assert fileshare(5, s(b"g") + u16(slot) + u32(4) + u16(5) + blob(b"7abd" * 8) + s(b""))[0] == 0
        out, size = C.create_string_buffer(64), C.c_uint(0)
        url = f"https://fileshare.demonware.local/put/{slot}".encode()
        assert svc.lib.TestFileshareHttp(url, b"game", 4, out, 64, C.byref(size)) == 200
        assert fileshare(6, s(b"g") + u16(slot) + u16(0) + s(b"") + u32(4) + u16(5) + blob(b"") +
                         b"\x6e" + u32(0) + bytes(4) + s(b""))[0] == 0
        return 0x5436460000000000 | slot

    def likes(entity):
        status, count, results = task(11, u32(1) + u64(entity) + u32(1) + u32(4_000_000_005))
        assert (status, count) == (0, 1) and results[:5] == u32(4_000_000_005)
        if results[5:10] != u32(0):
            return None
        got, rest = rows(results[10:], 1, 0)
        assert got[0][0] == entity and rest[:9] == u64(me) and rest[9:17] == s(b"Player"), rest[:40]
        average, total = struct.unpack_from("<I", rest, 18)[0], struct.unpack_from("<I", rest, 23)[0]
        up = int(total * average / 1000 + 0.5)  # 1407F94C0
        return up, total - up

    def history(category, offset=0, most=200):
        status, count, results = vote(3, u16(category) + u32(offset) + u32(most))
        assert status == 0, status
        return [(struct.unpack_from("<Q", results, 14 * i + 1)[0], results[14 * i + 10],
                 struct.unpack_from("<H", results, 14 * i + 12)[0]) for i in range(count)]
    game = save(401)
    assert history(0) == [] and likes(game) is None
    assert vote(1, u64(game) + b"\x03\x0a")[0] == 0 and vote(2, u64(77) + b"\x03\x00" + u16(4))[0] == 0
    assert likes(game) == (1, 0) and likes(77) == (0, 1)
    assert history(0) == [(game, 10, 5), (77, 0, 4)] and history(5) == [(game, 10, 5)] and history(0, 1) == [(77, 0, 4)]
    assert vote(1, u64(game) + b"\x03\x00")[0] == 0 and likes(game) == (0, 1), "a changed vote"
    assert vote(1, u64(game) + b"\x03\x0b")[0] != 0 and vote(1, b"")[0] != 0
    save(401)
    assert likes(game) is None, "the file saved over it kept its vote"
    print("leaderboards: rows merged each way, gone with their week, month or day, read by player, rank and pairs; votes: likes, history, gone with the file")


def check_profiles(svc, key):
    """bdProfiles and bdCounter: no profile until the player's is set, then as it was set; counters add up. And the
    small ones: no linked YouTube or Twitch account, the event log acknowledged."""
    me, other = LOCAL_USER, 0x9000000000001

    def task(service, number, args): return lobby_task(svc, key, bytes([service, 3, number]) + args + b"\0")
    def u32(v): return b"\x08" + struct.pack("<I", v)
    def u64(v): return b"\x0a" + struct.pack("<Q", v)
    def i64(v): return b"\x09" + struct.pack("<q", v)
    def profile(data): return b"\x07" + struct.pack("<i", 2) + b"\x13" + u32(len(data)) + data
    assert task(8, 1, u64(me))[:2] == (800, 0), "BD_NO_PROFILE_INFO_EXISTS makes the client start a profile"
    card = bytes(i * 7 & 0xFF for i in range(1024))
    assert task(8, 3, profile(card[:1000]))[0] != 0 and task(8, 3, b"")[0] != 0 and task(8, 1, b"")[0] == 4
    assert task(8, 1, u64(me))[0] == 800
    assert task(8, 3, profile(card))[0] == 0
    status, count, results = task(8, 1, u64(other) + u64(me))
    want = u64(me) + profile(card)
    assert (status, count) == (0, 1) and results[:len(want)] == want
    assert task(8, 1, u64(other))[:2] == (800, 0)
    assert task(8, 9, b"")[0] == 108

    def totals(ids):
        status, count, results = task(0x17, 2, b"".join(map(u32, ids)))
        assert (status, count) == (0, len(ids))
        assert all(results[14 * i:14 * i + 5] == u32(c) and results[14 * i + 5] == 9 for i, c in enumerate(ids))
        return [struct.unpack_from("<q", results, 14 * i + 6)[0] for i in range(count)]
    assert totals([5, 6]) == [0, 0]
    assert task(0x17, 1, u32(5) + i64(3) + u32(9) + i64(1 << 40))[0] == 0
    assert task(0x17, 1, u32(5) + i64(-1))[0] == 0
    assert task(0x17, 1, u32(5) + i64(100) + u32(6))[0] != 0 and task(0x17, 1, b"")[0] != 0
    assert totals([9, 5, 6]) == [1 << 40, 2, 0]
    assert len(totals(list(range(474)))) == 474, "all of the game's counters"

    status, count, results = task(0x1F, 3, b"")
    assert (status, count) == (0, 1) and results[:2] == b"\x01\x00"
    assert task(0x43, 5, u32(1))[:2] == (0, 0)
    print("profiles: started, kept and read; counters added up; no linked Twitch account", flush=True)


def check_videos(svc, key):
    """Theater's rendered videos (P0139): streamed to a slot of the fileshare, then published to the videos folder."""
    def task(service, number, args): return lobby_task(svc, key, bytes([service, 3, number]) + args + b"\0")
    def s(text): return b"\x10" + text + b"\0"
    def u16(v): return b"\x06" + struct.pack("<H", v)
    def u32(v): return b"\x08" + struct.pack("<I", v)
    def u64(v): return b"\x0a" + struct.pack("<Q", v)

    def blob(data): return b"\x13" + u32(len(data)) + data
    lib, out = svc.lib, C.create_string_buffer(1 << 20)
    lib.TestFileshareFile.restype = C.c_int
    lib.TestFilmUpload.restype = C.c_bool

    def files(name):
        size = lib.TestFileshareFile(name, out, len(out))
        return None if size == -1 else out.raw[:size]

    def metadata(title):
        return (int.from_bytes(title, "little") << 769).to_bytes(400, "little")

    def save(slot, category, title, content):
        status, count, results = task(0x32, 5, s(b"render.webm") + u16(slot) + u32(0) + u16(category) + blob(b"") + s(b""))
        assert (status, count) == (0, 1), (status, count)
        url = results[1:results.index(b"\0")]
        assert lib.TestFilmUpload(url, content, len(content), len(content), False)
        assert lib.TestFilmUpload(url, b"", 0, len(content), True)
        data = metadata(title)
        status, count, results = task(0x32, 6, s(b"render.webm") + u16(slot) + u16(0) + s(b"") + u32(len(content)) +
                                      u16(category) + blob(data) + b"\x6e" + u32(0) + bytes(4) + s(b""))
        assert (status, count) == (0, 1), (status, count)
        return struct.unpack_from("<Q", results, 1)[0]

    def publish(file): return task(0x21, 4, u64(file) + b"\x01\x01" + u32(0))
    assert task(0x21, 2, b"")[:2] == (0, 1) and task(0x21, 2, b"")[2][:2] == b"\x01\x01", "an account"
    status, count, results = task(0x21, 6, b"")
    assert (status, count) == (0, 1) and results.count(b"local") == 4
    for slot, category, title, name in ((100, 0x8000, b"My: best/film?..\\", b"video:My bestfilm"),
                                        (101, 0x8001, b"", b"video:Video"), (102, 0x8000, b" " * 64, b"video:Video")):
        file = save(slot, category, title, b"\x1aE\xdf\xa3" + name)
        assert files(b"file%d" % slot)
        assert publish(file)[:2] == (0, 0)
        assert files(name) == b"\x1aE\xdf\xa3" + name and files(b"file%d" % slot) is None, "moved"
        assert publish(file)[0] != 0, "its slot is free again"
    # the length the game leaves out: the last block's time and the step to it
    def element(id_, data, size=None): return bytes.fromhex(id_) + bytes([0x80 | len(data)] if size is None else size) + data
    unknown = [1] + [0xFF] * 7

    def film(info, blocks, width=4):  # the game's Info has a 4-byte size
        clusters = b"".join(element("1f43b675", b"", unknown) + element("e7", struct.pack(">H", time)) +
                            b"".join(element("a3", b"\x81" + struct.pack(">H", at) + b"\x80data") for at in steps)
                            for time, steps in blocks)
        return (element("1a45dfa3", b"\x42\x82\x84webm") + element("18538067", b"", unknown) +
                element("1549a966", info, (len(info) | 1 << 7 * width).to_bytes(width, "big")) + element("1654ae6b", b"tracks") + clusters)
    app, blocks = element("4d80", b"Call of duty"), [(0, [0, 0, 33, 66]), (1000, [0, 33, 33])]
    long = element("4489", struct.pack(">f", 1066.0))
    for given, want in ((film(app, blocks), film(long + app, blocks)), (film(app, blocks) + b"\xa3\x90cut", None),
                        (film(app + long, blocks), film(app + long, blocks)), (film(app, []), film(app, [])),
                        (film(app, blocks, 1), film(long + app, blocks, 1)),
                        (film(app * 7 + app, blocks, 1), film(app * 7 + app, blocks, 1)),  # no room in the size
                        (film(app + element("2ad7b1", b"\1"), blocks), film(app + element("2ad7b1", b"\1"), blocks))):
        assert publish(save(100, 0x8000, b"Long", given))[0] == 0
        want = want or film(long + app, blocks) + b"\xa3\x90cut"
        assert files(b"video:Long") == want, (files(b"video:Long").hex(), want.hex())
    screenshot = save(300, 3, b"shot", b"jpeg")
    assert publish(screenshot)[0] != 0 and files(b"file300") == b"jpeg", "only videos"
    assert publish(0)[0] != 0 and task(0x21, 4, b"")[0] != 0 and task(0x21, 1, b"")[0] == 108
    print("videos: published to the player's folder under their titles, their slots free again", flush=True)


def check_bandwidth(svc, key):
    """The bandwidth test as bdBandwidthTestClient reads it: both replies are the untyped kind (5, then the transaction
    ID). The first (140800D50) asks for no packets and leaves no time a zero the client divides by; the second
    (140802F60) gives the speed (140803070, times 1000 in 1405B5070). The speed is over what twenty updates a second to
    18 players take (band_18players x sv_rateBoostingMinUploadScale) and under livestreaming's least (webm_lq_bandwidth),
    and both playlist files switch those updates on."""
    def ask(payload):
        session = C.create_string_buffer(struct.pack("<Q", 1) + key)
        plain = bytes(4) + bytes([0x12, 1]) + payload
        plain += bytes(-len(plain) % 8)
        mac = hmac.new(key, plain[5:], hashlib.sha1).digest()[:4]
        seed = bytes([1, 2, 3, 4])
        data = Cipher(TripleDES(key), modes.CBC(tiger.tiger(seed, BOXES)[:8])).encryptor().update(mac + plain[4:])
        reply = decrypt_reply(key, bytes.fromhex(svc.frame(session, b"\x01" + seed + data, seed)))
        assert reply[:4] == b"\xEF\xBE\xAD\xDE"
        return reply[4], reply[13:]
    # as the client sent it (a Wine run)
    kind, body = ask(bytes.fromhex("000000000100000038748c40010000000101"))
    accepted, size, count, _, duration = struct.unpack_from("<B4I", body)
    assert (kind, accepted, count) == (5, 0, 0) and size > 12 and duration > 0 and len(body) >= 43, body.hex()
    kind, body = ask(b"\x01" + struct.pack("<5I", 0, 1, 0xFFFFFFFF, 0, 0))
    accepted, received, ms = struct.unpack_from("<B2I", body)
    assert (kind, accepted) == (5, 0) and len(body) >= 21, body.hex()
    speed = int(received * 8 / (max(1, ms) / 1000) / 1024 * 1000)
    assert 580_000 * 1.8 < speed < 1_500_000, speed
    for payload in (b"\x01" + bytes(4), b"\x00\x01", b"\x02\x00"):  # short results, a download test, no such request
        assert ask(payload)[0] == 1, payload
    for bundle in traffic.BUNDLES:
        settings = bundle["entries"][0]["text"].split("\n\n")[1].split("\n")
        assert settings[0] == "settings" and "setdvar sv_rateBoostingEnabled 1" in settings, settings
    print(f"bandwidth test: no packets asked for, {speed} bits a second, twenty updates a second switched on")


def check_file_list(svc, key):
    """listAllPublisherFiles as the client asks for the online WAD's entry: one bdFileInfo, whose modified time stays
    while the file does and changes with it. The key archive has no best league, and there is no solo team."""
    ask = bytes.fromhex("0a0306" "0800000000" "060100" "060000") + b"\x10online_tu17_mp_english.wad\0"

    def entry(request=ask):
        status, count, results = lobby_task(svc, key, request)
        assert status == 0
        if not count:
            return None
        assert count == 1
        tags = [results[i] for i in (0, 5, 14, 19, 24, 26, 35)]
        assert tags == [8, 10, 8, 8, 1, 10, 16], results.hex()
        size, modified = struct.unpack_from("<I", results, 1)[0], struct.unpack_from("<I", results, 20)[0]
        assert results[36:].split(b"\0")[0] == b"online_tu17_mp_english.wad"
        return size, modified
    generated = entry()
    svc.p.unix += 100
    assert generated == entry() and generated[1], "the generated file's time isn't its own"
    assert entry(ask.replace(b"\x06\x00\x00", b"\x06\x01\x00")) is None, "a second result"
    svc.p.folder, svc.p.publisher = True, {"online_tu17_mp_english.wad": b"one"}
    one = entry()
    svc.p.publisher = {"online_tu17_mp_english.wad": b"two"}
    two = entry()
    svc.p.publisher = {}
    assert one[0] == two[0] == 3 and len({generated[1], one[1], two[1]}) == 3 and entry() is None
    svc.p.folder = False
    assert lobby_task(svc, key, ask[:14])[0] != 0
    archive = bytes.fromhex("0f03020a8140cdf7546c0900060300010006e80306e903")
    assert lobby_task(svc, key, archive)[:2] == (0, 0)
    team = bytes.fromhex("5103016e0808000000010000008140cdf7546c0900")
    assert lobby_task(svc, key, team)[0] != 0
    print("file list: the online WAD's entry, its time with its contents; no best league, no solo team")


def check_publisher_folder(svc, key):
    """A folder of publisher files in place of the generated ones."""
    svc.p.folder = True
    svc.p.publisher = {"startup.wad": bytes([42, 53]), "big.wad": bytes(65492), "online_tu17_mp_english.wad": b"x"}
    session = C.create_string_buffer(struct.pack("<Q", 1) + key)

    def get(name):
        plain = bytes([0x0A, 3, 7, 16]) + name.encode() + b"\0"
        plain = bytes(4) + plain + bytes(-(4 + len(plain)) % 8)
        mac = hmac.new(key, plain[5:], hashlib.sha1).digest()[:4]
        seed = bytes([1, 2, 3, 4])
        data = Cipher(TripleDES(key), modes.CBC(tiger.tiger(seed, BOXES)[:8])).encryptor().update(mac + plain[4:])
        reply = decrypt_reply(key, bytes.fromhex(svc.frame(session, b"\x01" + seed + data, seed)))
        status = struct.unpack_from("<I", reply, 15)[0]
        return status, reply[31:37 + struct.unpack_from("<I", reply, 33)[0]] if status == 0 else None
    assert get("startup.wad") == (0, bytes([19, 8, 2, 0, 0, 0, 42, 53]))
    assert get("online_tu17_mp_english.wad") == (0, bytes([19, 8, 1, 0, 0, 0]) + b"x"), "the bundle wasn't the folder's"
    for name in ("missing.wad", "../startup.wad", "..\\startup.wad", "a:b", "..", "NUL", "con.txt"):
        assert get(name)[0] == 1000, name
    assert get("big.wad")[0] == 108, "an oversized file was served"
    svc.p.folder = False
    print("publisher folder: files by name, no paths or device names, the size limit", flush=True)


def main(exe, write=False):
    global BOXES
    BOXES = tiger.load_sboxes(exe)
    path = HERE / "parity_vectors.json"
    with tempfile.TemporaryDirectory() as tmp:
        lib = build(tmp)
        svc = Service(lib, Platform(BOXES))
        got = replay(svc, BOXES)
        if write:
            path.write_text(json.dumps(got, indent=1) + "\n")
            print(f"wrote {path.relative_to(ROOT)}: {len(got['auth'])} auth frames, {len(got['frames'])} lobby frames")
        check_vectors(got, json.loads(path.read_text()))
        check_auth(svc)
        check_publisher_folder(svc, traffic.KEY)
        check_bandwidth(svc, traffic.KEY)
        check_file_list(svc, traffic.KEY)
        check_heatmap(svc, traffic.KEY)
        check_store_items()
        check_motd()
        check_codtv()
        check_player_counts(svc, traffic.KEY)
        check_push(svc, traffic.KEY)
        check_fileshare(svc, traffic.KEY)
        check_films(svc, traffic.KEY)
        check_leaderboards(svc, traffic.KEY)
        check_profiles(svc, traffic.KEY)
        check_videos(svc, traffic.KEY)
        check_motd_image(svc, traffic.KEY)
        check_online_motd(tmp)
        check_account_owner(svc, traffic.KEY)
        check_account(svc)
        assert svc.p.profile.get("a b/../c:d") == bytes([4]), "a profile file's name wasn't kept as given"


if __name__ == "__main__":
    main(sys.argv[1], "--write" in sys.argv)
