"""client/cl_main.cpp: CL_UploadStatsForController (Store MP 1401B35B0), with the event log's startMatch and flushCheck
inlined.

Each controller's sign-in and lobby state, a demo playing or shutting down, the log's configuration, its first match, a
later one and too little room for each of the texts, stats that aren't ready, the log sent or not, and the players met.
Every call is faked and observed but Com_sprintf, whose texts are compared in the log's buffer.
"""
import struct

from harness import OBJECTS
from unicorn import x86_const as x86

BUILDS = ["t6mp_msstore"]
USERS, LOG, DEMO, SHUTDOWN = 0x143051570, 0x1425817A0, 0x1425A3308, 0x1425CE168
DISABLED, OFFSET, BUFFER, DVAR = 0x142581770, 0x144275934, OBJECTS + 0x1000, OBJECTS + 0x3000
VALID = "?validConfig@eventAccumulator@@QEAA_NXZ"
BEGIN = "?beginObject@jsonWriter@@QEAAXXZ"
CATEGORY = "?writeCategoryValue@eventAccumulator@@QEAA_NPEAD0_N@Z"
END = "?endMatch@eventAccumulator@@QEAAXXZ"
CAN_FLUSH = "?canFlush@eventAccumulator@@QEAA_NXZ"
FLUSH = "?flush@eventAccumulator@@QEAA_NXZ"
state = {}


def answer(name):
    return lambda mu: state.get(name, 1)


def begin(mu):
    """jsonWriter::beginObject: a level deeper, and a character"""
    at = mu.reg_read(x86.UC_X86_REG_RCX)
    depth, = struct.unpack("<i", bytes(mu.mem_read(at + 0x20, 4)))
    mu.mem_write(at + 0x20, struct.pack("<i", depth + 1))
    cursor, = struct.unpack("<Q", bytes(mu.mem_read(at + 0x10, 8)))
    mu.mem_write(cursor, b"{")
    mu.mem_write(at + 0x10, struct.pack("<Q", cursor + 1))
    return 0


def upload(mu):
    """LiveStats_CompareStatsVsStableBuffer: the connection can be gone after it"""
    if "lost" in state:
        controller = mu.reg_read(x86.UC_X86_REG_RCX) & 0xffffffff
        mu.mem_write(USERS + 0x1170 * controller + state["lost"][0], struct.pack("<i", state["lost"][1]))
    return 1


def setup(controller=0, connection=2, demonware=6, demo=0, shutdown=0, ok=1, matches=0, depth=0, room=200, disabled=None,
          number=1, **answers):
    def go(w):
        state.clear()
        state.update(answers)
        w.write(USERS, bytes(0x1170 * 4))
        w.write(USERS + 0x1170 * controller, struct.pack("<iii", demonware, 0, connection))
        w.write(DEMO, struct.pack("<i", demo))
        w.write(SHUTDOWN, bytes([shutdown]))
        w.write(OFFSET, struct.pack("<i", -3600))
        w.write(BUFFER, bytes([0x5A]) * 0x200)
        log = bytearray([0x33]) * 0x80
        struct.pack_into("<i", log, 0, number)
        struct.pack_into("<QQi", log, 0x18, BUFFER, BUFFER + room, depth)
        log[0x35] = ok
        struct.pack_into("<iiQ", log, 0x68, matches, 0, 12345678901234567)
        w.write(LOG + 0x80 * controller, bytes(log))
        w.write(DISABLED, struct.pack("<Q", 0 if disabled is None else DVAR))
        w.write(DVAR + 0x18, struct.pack("<i4xi", 1, disabled or 0))
    return go


def va(mu):
    mu.mem_write(OBJECTS + 0x4000, b"text\0")
    return OBJECTS + 0x4000


CALLS = {"va": "sq", "dwGetTwitchService": "i", "bdLobbyService_getStatus": "q", VALID: "q",
         BEGIN: "q", CATEGORY: "qsqb",
         "LiveStats_CompareStatsVsStableBuffer": "ib", "LiveStorage_StatsReadyToWrite": "i",
         "LiveStorage_WritePlayerStats": "i", END: "q", CAN_FLUSH: "q",
         FLUSH: "q", "DDL_Lookup_MoveTo": "qs", "GamerProfile_SetUInt": "i-iq",
         "LiveMetPlayer_UploadMetPlayerListNeeded": "i", "LiveMetPlayer_UploadMetPlayerList": "i"}
FAKES = {name: answer(name) for name in CALLS}
FAKES.update({"va": va, "dwGetTwitchService": lambda mu: 0x7000, "bdLobbyService_getStatus": lambda mu: state.get("service", 2),
              BEGIN: begin, "LiveStats_CompareStatsVsStableBuffer": upload})
INPUTS = [{}, {"controller": 3, "number": 2}, {"connection": 0}, {"connection": 1}, {"connection": -1}, {"demonware": 5},
          {"service": 1}, {"demo": 2}, {"demo": 1}, {"shutdown": 1}, {VALID: 0}, {"ok": 0},
          {"matches": 1}, {"matches": 1, "room": 0}, {"matches": 0, "depth": 1}, {"room": 1}, {"room": 4}, {"room": 0},
          {"matches": -1}, {"LiveStorage_StatsReadyToWrite": 0}, {"lost": (8, 0)}, {"lost": (8, 1)}, {"lost": (0, 3)},
          {"disabled": 1}, {"disabled": 0}, {CAN_FLUSH: 0}, {FLUSH: 0},
          {"DDL_Lookup_MoveTo": 0}, {"LiveMetPlayer_UploadMetPlayerListNeeded": 0},
          {"demo": 2, "LiveMetPlayer_UploadMetPlayerListNeeded": 0}]
CASES = [{"name": "CL_UploadStatsForController", "ret": "void", "builds": BUILDS, "observe": CALLS, "fakes": FAKES,
          "imports": {"api-ms-win-crt-time-l1-1-0.dll!_time64":
                      (lambda m, mu: mu.reg_write(x86.UC_X86_REG_RAX, 1798632000), 0)},
          "inputs": [{"args": [kw.get("controller", 0)], "setup": setup(**kw)} for kw in INPUTS]}]
