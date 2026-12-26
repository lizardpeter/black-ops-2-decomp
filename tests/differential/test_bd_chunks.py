"""Demonware control chunk construction, header sizing, cursors and short buffers."""
from harness import OBJECTS

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
CHUNK = OBJECTS + 0x42000
VTABLE = CHUNK + 0x100
SERIALIZE = VTABLE + 0x100
DATA = SERIALIZE + 0x100
OFFSET = DATA + 0x100
TYPES = (0, 2, 7, 0x102, 0xffffffff)


def state(code=2, offset=0):
    def write(w):
        w.write(CHUNK, b"\xa5" * 64)
        w.ptr(CHUNK, VTABLE)
        w.ptr(VTABLE + 16, SERIALIZE)
        w.u32(CHUNK + 16, code)
        w.u32(CHUNK + 24, code ^ 0x55)
        w.write(DATA, bytes(range(255, 239, -1)))
        w.u32(OFFSET, offset)
    return write


def case(name, ret, inputs, fakes=None, observe=None):
    return {"name": "Bd" + name, "builds": STORES, "ret": ret, "inputs": inputs,
            "fakes": fakes or {}, "observe": observe or {}}


CASES = [
    case("ConstructChunk", "ptr", [{"args": [CHUNK, t], "setup": state()} for t in TYPES]),
    case("DestroyChunk", "void", [{"args": [CHUNK], "setup": state()}],
         {"BdDestroyReferencable": lambda _: 0}, {"BdDestroyReferencable": "q"}),
    case("ChunkIsControl", "bool", [{"args": [CHUNK], "setup": state(t)} for t in TYPES]),
    case("ChunkGetSerializedSize", "uint", [{"args": [CHUNK], "setup": state()}],
         {SERIALIZE: lambda _: 0x5588}, {SERIALIZE: "qqi"}),
    case("ChunkGetType", "uint", [{"args": [DATA, n], "setup": state()} for n in (0, 1, 12)],
         {"BdPlatformLog": lambda _: 0}, {"BdPlatformLog": "issssis"}),
]

for kind in ("Chunk", "CookieAckChunk", "HeartbeatChunk", "HeartbeatAckChunk",
             "ShutdownChunk", "ShutdownAckChunk", "ShutdownCompleteChunk"):
    if kind != "Chunk":
        CASES.append(case("Construct" + kind, "ptr", [{"args": [CHUNK], "setup": state()}]))
    base = "BdDestroyReferencable" if kind == "Chunk" else "BdDestroyChunk"
    CASES.append(case("Delete" + kind, "ptr",
                      [{"args": [CHUNK, flags], "setup": state()} for flags in range(8)],
                      {base: lambda _: 0, "BdFree": lambda _: 0}, {base: "q", "BdFree": "q"}))

for kind in ("Chunk", "ControlChunk"):
    CASES.append(case(kind + "Serialize", "uint",
                      [{"args": [CHUNK, data, n], "setup": state(t)}
                       for t in TYPES for data in (0, DATA) for n in (0, 1, 2, 3, 4, 8)],
                      {"BdPlatformLog": lambda _: 0}, {"BdPlatformLog": "issssis"}))
    CASES.append(case(kind + "Deserialize", "bool",
                      [{"args": [CHUNK, DATA, n, OFFSET], "setup": state(2, start)}
                       for start in (0, 2, 5) for n in range(start, 12)]))
