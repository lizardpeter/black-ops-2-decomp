"""client_mp/partymigrate.cpp: PartyMigrate_ClientRead (server 0052FB30, Store MP 1401EF000).

The party is in OBJECTS (PartyData_s; partyId at +0x9528 server / +0xA0CC Store), g_partyData is the exe's global
(inParty and player at the build's offsets), and s_migrateClientData is the exe's static (008/Store global, same
0x150-byte layout): a real msg_t is read by the exe's own MSG_ReadLong/MSG_ReadBit/MSG_ReadInt64.

Packet layout: 4-byte lasthostTimeMS, then the bit-terminated nominee list: a control byte whose set bits mean
"another XUID follows" (up to 8 bits per byte; after 8 bits the next control byte is read before the next XUID),
with one 8-byte XUID after each set bit. Well-formed lists of 0..18 XUIDs are compared (19+ overruns nominees and
is the enhanced test's attack; a truncated message hangs the original).
"""
import struct

from harness import OBJECTS
from store_globals import at
import test_partyhost as host

SERVER, STORE = "CoDMPServer_PC", host.store_build()
BOTH = [SERVER, STORE]
ADDR = {
    SERVER: {"g_partyData": 0x01321A80, "partyId": 0x9528, "inParty": 0x94F4, "currentHost": 0x9398,
             "hostNum": 0x70, "partyMembers": 0x208, "memberSize": 0x140, "player": 0x30,
             "s_migrateClientData": 0x0132CE60, "nominees": 0x90, "lasthostTimeMS": 0x134},
    STORE: {"g_partyData": at(0x142D66F70), "partyId": 0xA0CC, "inParty": 0xA094, "currentHost": 0x9F38,
            "hostNum": 0x70, "partyMembers": 0x210, "memberSize": 0x148, "player": 0x38,
            "s_migrateClientData": at(0x143C4A650), "nominees": 0x90, "lasthostTimeMS": 0x134},
}
PARTY = host.PARTY
MSG = host.MSG
DATA = host.DATA


def migrate_message(xuids, lasthost=0x12345678):
    out = struct.pack("<i", lasthost)
    if not xuids:
        return out + b"\x00"
    for start in range(0, len(xuids), 8):
        group = xuids[start:start + 8]
        ctrl = 0xFF if len(group) == 8 else (1 << len(group)) - 1
        out += bytes([ctrl])
        for x in group:
            out += struct.pack("<Q", x)
    if len(xuids) % 8 == 0:
        out += b"\x00"  # after 8 bits the next ReadBit consumes a new control byte
    return out


def setup(data, *, party_id=0, in_party=0, host_num=0, player=0xBEEF, lasthost=0x12345678):
    def run(w):
        build, _ = host.common_setup(w)
        host.write_msg(w, data)
        a = ADDR[build]
        w.write(PARTY, bytes(0x1000))
        w.u32(PARTY + a["partyId"], party_id)
        gp = a["g_partyData"]
        w.write(gp, bytes(0x100))
        w.u32(gp + a["inParty"], in_party)
        w.u32(gp + a["currentHost"] + a["hostNum"], host_num)
        w.write(gp + a["partyMembers"] + host_num * a["memberSize"] + a["player"], struct.pack("<Q", player))
        sm = a["s_migrateClientData"]
        w.write(sm, bytes(0x200))
    return run


def inputs():
    xuid_sets = [(), (0x1111111111111111,), (1, 2), tuple(range(7)), tuple(0xABC000 + i for i in range(8)),
                 tuple(0xDEF000 + i for i in range(9)), tuple(0x1000 + i for i in range(17)),
                 tuple(0x2000 + i for i in range(18))]
    out = []
    for xuids in xuid_sets:
        for in_party, host_num, player in ((0, 0, 0), (1, 0, 0x1122334455667788), (1, 3, 0xAABBCCDDEEFF0011)):
            out.append({"args": [PARTY, 0, MSG],
                        "setup": setup(migrate_message(xuids), in_party=in_party, host_num=host_num,
                                       player=player),
                        "xuids": xuids})
    for party_id in (1, -1, 5):
        out.append({"args": [PARTY, 0, MSG], "setup": setup(migrate_message((1, 2)), party_id=party_id)})
    return out


CASES = [{"name": "PartyMigrate_ClientRead", "ret": "void", "builds": BOTH, "inputs": inputs()}]
