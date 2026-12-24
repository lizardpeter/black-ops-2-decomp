"""The lobby traffic the local Demonware service's vectors (parity_vectors.json) are made of: the auth frames and a
fixed sequence of task frames on one connection, as the Store client sends them. test_local_service.py --write runs
the service's protocol core (enhanced/demonware/local_service.cpp) on them and records its replies; without it, it
checks the core still gives the recorded ones. The file is the protocol's contract: any other implementation of the
service (a future online server) replays it too. Everything here is deterministic: the key, the seeds, the tickets.
"""
import hashlib
import hmac
import struct

from cryptography.hazmat.decrepit.ciphers.algorithms import TripleDES
from cryptography.hazmat.primitives.ciphers import Cipher, modes

import tiger

LOCAL_USER = 0x2100000000000001
KEY = bytes((0x31 + i * 13) & 0xFF for i in range(24))


def lobby_auth(title, ticket):
    """The client's lobby auth frame (after its length): 0, 7, then bits least significant first: a 1, the 5-bit
    width 8, the 32-bit title, the width 8 again, and from bit 75 the 128-byte server ticket."""
    bits = bytearray(138)

    def put(start, count, value):
        for b in range(count):
            if value >> b & 1:
                bits[(start + b) // 8] |= 1 << ((start + b) % 8)
    put(0, 1, 1), put(1, 5, 8), put(6, 32, title), put(38, 5, 8)
    for i, byte in enumerate(ticket):
        put(75 + 8 * i, 8, byte)
    return bytes([0, 7]) + bytes(bits)


def decode_lobby_auth(payload):
    """(title, ticket) from an auth frame, or None when it isn't one."""
    if len(payload) != 140 or payload[0] != 0 or payload[1] != 7:
        return None
    bits = payload[2:]

    def read(start, count):
        return sum((bits[(start + i) // 8] >> ((start + i) % 8) & 1) << i for i in range(count))
    if read(0, 1) != 1 or read(1, 5) != 8 or read(38, 5) != 8:
        return None
    return read(6, 32), bytes(read(75 + 8 * i, 8) for i in range(128))


def auth_payloads():
    good = bytes((i * 7 ^ 0x5A) & 0xFF for i in range(128))
    valid = lobby_auth(2410, good)
    out = [valid, valid[:139], valid + b"\0"]
    for index, value in ((0, 1), (1, 6), (2, valid[2] ^ 1), (2, valid[2] ^ 2), (6, valid[6] ^ 0x40),
                         (3, valid[3] ^ 0x10)):
        p = bytearray(valid)
        p[index] = value
        out.append(bytes(p))
    return out + [lobby_auth(2405, good), lobby_auth(0, bytes(128))]


def client_frame(boxes, seed, task):
    """A task frame as the client sends it: the task padded to the cipher block, a truncated HMAC-SHA1 of all but
    the task's first byte, Triple DES CBC with the seed's Tiger IV."""
    plain = bytes(4) + task
    plain += bytes(-len(plain) % 8)
    mac = hmac.new(KEY, plain[5:], hashlib.sha1).digest()[:4]
    data = Cipher(TripleDES(KEY), modes.CBC(tiger.tiger(seed, boxes)[:8])).encryptor().update(mac + plain[4:])
    return b"\x01" + seed + data


def typed_task(service, task, payload=b""):
    return bytes([service, 3, task]) + payload


def frames(boxes):
    """[(name, frame, seed)] in the order they go down one connection."""
    out = [("keepalive", b"", bytes(4))]
    n = 0

    def seed_of(i):
        return bytes([i & 0xFF, i >> 8 & 0xFF, 0x5C, 0xA3])

    def task(name, data):
        nonlocal n
        n += 1
        out.append((name, client_frame(boxes, seed_of(n), data), seed_of(n)))

    def u64(prefix, value):
        return bytes(prefix) + struct.pack("<Q", value)

    def blob(*data):
        return bytes([19, 8]) + struct.pack("<I", len(data)) + bytes(data)

    def file(name):
        return b"\x10" + name.encode() + b"\0"
    owner = u64([10], LOCAL_USER)

    task("console report", typed_task(0x26, 4, bytes([1, 2, 3])))
    task("presence query before any", typed_task(0x44, 2, owner))
    task("presence set", typed_task(0x44, 1, u64([10], 0) + blob(2, 6, 7)))
    task("presence set too large", typed_task(0x44, 1, u64([10], 0) + blob(*bytes(33))))
    task("presence set short", typed_task(0x44, 1, u64([10], 0) + bytes([19, 8, 3, 0, 0, 0, 2])))
    task("presence set wrong user", typed_task(0x44, 1, u64([10], 5) + blob(1)))
    task("presence query", typed_task(0x44, 2, owner))
    task("presence query two", typed_task(0x44, 2, owner + u64([10], 123)))
    task("presence query trailing", typed_task(0x44, 2, owner + bytes([1, 2, 3])))
    task("presence query bad tag", typed_task(0x44, 2, owner + u64([9], 1)))
    task("presence query eight over", typed_task(0x44, 2, owner + bytes(8)))
    task("presence query empty", typed_task(0x44, 2))
    task("presence query 65 users", typed_task(0x44, 2, u64([10], 7) * 65))
    for id_ in (2, 6, 8, 3):
        task("league", typed_task(0x51, id_, b"\x01"))
    task("profile get missing", typed_task(0x0A, 3, file("mpdata") + owner))
    task("profile upload", typed_task(0x0A, 1, file("mpdata") + bytes([1, 1]) + blob(7, 11, 13)))
    task("profile get", typed_task(0x0A, 3, file("mpdata") + owner))
    task("profile get foreign", typed_task(0x0A, 3, file("mpdata") + u64([10], 99)))
    task("profile get no owner", typed_task(0x0A, 3, file("mpdata")))
    task("profile get bad name", typed_task(0x0A, 3, bytes([15, ord("a"), 0]) + owner))
    task("profile get unterminated", typed_task(0x0A, 3, b"\x10abc"))
    # As the client ends an upload: its closing zero byte, then seven bytes of padding (the frame needs none more)
    task("profile upload end and full padding",
         typed_task(0x0A, 1, file("padded") + bytes([1, 0]) + blob(9) + bytes([0, 20, 20, 20, 20, 20, 20, 20])))
    task("profile get padded", typed_task(0x0A, 3, file("padded") + owner))
    # The Store client names its own files by its XUID (here 0: the platform signed in no GDK user), as it read
    # mpdatabk0000 at startup: 10 6D70...0000 00 0A 0000000000000000, then the padding
    task("profile get as the client sends it, by its XUID",
         bytes.fromhex("0a0303" "106d7064617461626b30303030000a0000000000000000"))
    task("profile upload too long a tail", typed_task(0x0A, 1, file("padded") + bytes([1, 0]) + blob() + bytes(9)))
    task("profile upload with owner", typed_task(0x0A, 1, file("cmn") + bytes([1, 0]) + blob(1, 2) + owner))
    task("profile upload foreign owner", typed_task(0x0A, 1, file("cmn") + bytes([1, 0]) + blob(1, 2) + u64([10], 3)))
    task("profile upload bad visibility", typed_task(0x0A, 1, file("cmn") + bytes([1, 2]) + blob(1)))
    task("profile upload short", typed_task(0x0A, 1, file("cmn") + bytes([1, 1, 19, 8, 9, 0, 0, 0, 1])))
    task("profile upload empty", typed_task(0x0A, 1, file("empty") + bytes([1, 1]) + blob()))
    task("profile get empty", typed_task(0x0A, 3, file("empty") + owner))
    task("profile overwrite", typed_task(0x0A, 1, file("mpdata") + bytes([1, 1]) + blob(9)))
    task("profile get overwritten", typed_task(0x0A, 3, file("mpdata") + owner))
    task("profile name with symbols", typed_task(0x0A, 1, file("a b/../c:d") + bytes([1, 1]) + blob(4)))
    task("profile get symbols", typed_task(0x0A, 3, file("a b/../c:d") + owner))
    for i in range(126):
        name = "f" + chr(ord("A") + i // 26) + chr(ord("a") + i % 26)
        task("profile fill", typed_task(0x0A, 1, file(name) + bytes([1, 1]) + blob(i)))
    task("profile upload one more", typed_task(0x0A, 1, file("toomany") + bytes([1, 1]) + blob(1)))
    task("profile overwrite when full", typed_task(0x0A, 1, file("mpdata") + bytes([1, 1]) + blob(5)))
    for name in ("ffotd_tu17_mp_147.ff.00", "largeheatmap.raw", "online_tu17_mp_french.wad", "../x"):
        task("publisher " + name, typed_task(0x0A, 7, file(name)))
    task("publisher bad name", typed_task(0x0A, 7, bytes([16, 0])))
    task("region", typed_task(0x1B, 3))
    task("unknown service", typed_task(0x33, 1, b"\x01"))
    task("unknown task", typed_task(0x0A, 9))
    task("bandwidth test", bytes([0x12, 1]) + bytes(16))
    task("untyped", bytes([0x0A, 2, 3]))
    task("too short", bytes([0x0A]))
    task("time", typed_task(0x0C, 6))
    for mode in ("mp", "zm"):
        task("bundle " + mode, typed_task(0x0A, 7, file(f"online_tu17_{mode}_english.wad")))
    # groups: the player counts (a typed array: tag 108, element type 8 (uint32), its size in bytes, its count, the
    # IDs: the Store client's setGroups for groups 0 and 293 is 6C 08 08000000 02000000 00000000 25010000)
    def ids(*values, size=None, count=None, tag=108, kind=8):
        raw = b"".join(struct.pack("<I", v) for v in values)
        return bytes([tag, kind]) + struct.pack("<II", len(raw) if size is None else size,
                                               len(values) if count is None else count) + raw
    task("group counts before any", typed_task(0x1C, 4, ids(0, 1, 293)))
    task("groups set", typed_task(0x1C, 1, ids(0, 293)))
    task("group counts", typed_task(0x1C, 4, ids(0, 1, 293, 1023)))
    task("groups set again", typed_task(0x1C, 1, ids(1, 31, 32, 1023)))
    task("group counts after", typed_task(0x1C, 4, ids(0, 1, 31, 32, 293, 1023)))
    task("group counts none", typed_task(0x1C, 4, ids()))
    task("group counts past the table", typed_task(0x1C, 4, ids(5, 1024)))
    task("groups set past the table", typed_task(0x1C, 1, ids(4, 4096)))
    task("group counts kept after a bad set", typed_task(0x1C, 4, ids(1, 4)))
    task("groups set wrong size", typed_task(0x1C, 1, ids(1, 2, size=4)))
    task("groups set short", typed_task(0x1C, 1, ids(1, 2, size=800, count=200)))  # 200 IDs claimed, 2 sent
    task("groups set wrong tag", typed_task(0x1C, 1, ids(1, tag=109)))
    task("groups set wrong element type", typed_task(0x1C, 1, ids(1, kind=10)))
    task("groups set as the client sends it", bytes.fromhex("1c0301" "6c080800000002000000000000002501000000"))
    task("group counts as the client set them", typed_task(0x1C, 4, ids(0, 293, 294)))
    task("groups set 1025", typed_task(0x1C, 1, ids(*range(1025))))
    task("groups set none", typed_task(0x1C, 1, ids()))
    task("group counts after none", typed_task(0x1C, 4, ids(1, 31)))
    # matchmaking (bdMatchMaking, 0x15): Find Match searches (findSessions, 5), finds none, hosts (createSession, 1:
    # the reply is the session's 8-byte ID, a typed blob), then updates its session (2) and its players (12) and
    # deletes it (3) when the lobby ends. The service reads none of their payloads (the client's search parameters and
    # its bdMatchMakingInfo): these stand in for them.
    task("find sessions", typed_task(0x15, 5, bytes.fromhex("0801000000" "0814000000")))
    task("create session", typed_task(0x15, 1, bytes.fromhex("1308000000" "0102030405060708")))
    task("update session", typed_task(0x15, 2, bytes.fromhex("1308000000" "0102030405060708")))
    task("update session players", typed_task(0x15, 12, bytes.fromhex("1308000000" "0102030405060708")))
    task("delete session", typed_task(0x15, 3, bytes.fromhex("1308000000" "0102030405060708")))
    task("matchmaking, another task", typed_task(0x15, 7))
    # the fileshare (content streaming, 0x32), with the Store client's own bytes where they were recorded: its slots
    # as Custom Games' Save lists them (listFilesByOwners: its XUID, start date, max 100, offset, category 0: any),
    # the save's preUpload (CustomGame_400, slot 400, 3072 bytes, category 5, its 32-byte hash, a string), a
    # the save's postUpload, its own 377 bytes, with no PUT before it (BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE), metadata for an unknown file ID,
    # and the MOTD's image descriptors (listAllPublisherFiles: none); then vote history (category, offset, count)
    task("files by owners", bytes.fromhex("32030e" "6e0808000000010000000100000000000021"
                                          "0800000000" "066400" "060000" "060000" "00"))
    task("preUpload as Custom Games' Save sends it",
         bytes.fromhex("320305" "10437573746f6d47616d655f34303000" "069001" "08000c0000" "060500"
                       "130820000000" "3761626435333933666436613935386432386666653536616162346564303062" "1000" "00"))
    task("postUpload as Custom Games' Save sends it, with nothing put", bytes.fromhex("320306"
        "10437573746f6d47616d655f34303000069001060000100008000c00000605001308ff00000000000000000000070100"
        "0002beef00000000000000000000000000000000000000000000000000000000000000000000a0d8c2f2cae400000000"
        "000000000000000000000000000000000000000000000200000000000042000000000000000000000000000000000000"
        "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
        "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
        "000000000000000000000000000000000000000000000000000040544a59030000000000000000000000000000000000"
        "00000000006e084000000008000000030000000000000005000000000000000d00000000000000000000000000000001"
        "0000000000000001000000000000000f000000000000000100000000000021100000"))
    task("file metadata, an unknown ID", typed_task(0x32, 1, bytes.fromhex("6e0808000000010000000700000000000000")))
    task("publisher files", typed_task(0x32, 3, bytes.fromhex("0800000000" "060a00" "060000" "060000")))
    # the MOTD image's download, as the thumbnail viewer asks: its file ID, then its 128 KB buffer's size
    task("publisher file download", typed_task(0x32, 0x0a, bytes.fromhex("0a0100000000503654" "0800000200")))
    task("vote history", typed_task(0x37, 3, bytes.fromhex("060100" "0800000000" "0864000000")))
    # frames the service drops the connection for (each would end it: they're checked on their own)
    bad = bytearray(client_frame(boxes, seed_of(1), typed_task(0x0C, 6)))
    bad[-1] ^= 1
    bad = bytes(bad)
    for name, frame in (("bad mac", bad), ("short", bad[:12]), ("not encrypted", b"\0" + bad[1:]),
                        ("unaligned", bad[:-1])):
        out.append(("close: " + name, frame, seed_of(1)))
    return out


# What the generated publisher bundles hold (the bundle replies are checked against it as well): the
# playlists are enhanced/demonware/local_playlists.cpp's
def _playlists(mode):
    from pathlib import Path
    text = (Path(__file__).resolve().parents[2] / "enhanced/demonware/local_playlists.cpp").read_text()
    text = text[text.index(f"playlists{mode}[] = "):]
    return text[text.index('R"(') + 3:text.index(')";')]


def _raw(source, name=None):
    """The raw string literals of an enhanced/demonware source, or of the array of that name, joined: the text it
    serves."""
    import re
    from pathlib import Path
    text = (Path(__file__).resolve().parents[2] / "enhanced/demonware" / source).read_text()
    if name:
        text = text[text.index(f" {name}[] ="):].split("\nextern ")[0]
    return "".join(re.findall(r'R"\((.*?)\)"', text, re.S))


def motd(online=False):
    return _raw("local_motd.cpp", "motdOnline" if online else "motd")


BUNDLES = [{"name": f"online_tu17_{mode}_english.wad", "entries": [
    {"name": f"playlists_{mode}.info", "text": _playlists(mode.capitalize())},
    {"name": "leagues.info", "text": '{"version":1,"leagues":[{"name":"Local"}],"divisions":[{"name":"Local"}]}'},
    {"name": f"motd-{mode}-english.json", "text": motd()},
    {"name": f"codtv-{mode}.json", "text": _raw("local_codtv.cpp")},
]} for mode in ("mp", "zm")]
