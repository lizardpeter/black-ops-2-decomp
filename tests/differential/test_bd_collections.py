"""Reference arrays, ordered destruction of chained nodes and interface cleanup."""
from harness import OBJECTS

SELF = OBJECTS + 0x7e000
ARRAY = SELF + 0x100
MAP = ARRAY + 0x100
BUCKETS = MAP + 0x100
QUEUE = BUCKETS + 0x100
FIRST = QUEUE + 0x100
SECOND = FIRST + 0x100
TABLE = SECOND + 0x100
DELETE = TABLE + 16
CASES = []


def setup(count, refs):
    def write(w):
        w.write(SELF, b"\xa5" * 32)
        w.ptr(SELF, ARRAY)
        w.u32(SELF + 12, count)
        w.u32(MAP, count)
        w.u32(MAP + 4, 4)
        w.ptr(MAP + 16, BUCKETS)
        w.ptr(BUCKETS + 16, FIRST if count else 0)
        w.ptr(QUEUE, FIRST if count else 0)
        w.ptr(QUEUE + 8, SECOND if count == 2 else FIRST)
        w.u32(QUEUE + 16, count)
        w.ptr(TABLE, DELETE)
        for i, node in enumerate((FIRST, SECOND)):
            w.ptr(ARRAY + i * 8, node + 32 if refs else 0)
            for field in (0, 8):
                obj = node + 32 + field * 4
                w.ptr(node + field, obj if refs else 0)
                w.ptr(obj, TABLE)
                w.u32(obj + 8, refs)
            w.ptr(node + 16, SECOND if not i and count == 2 else 0)
            w.ptr(node + 24, SECOND if not i and count == 2 else 0)
    return write


def add(method, addr, ret="void", extra=None):
    CASES.append({"name": "Bd" + method, "ret": ret,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": [addr] + a, "setup": setup(count, refs)}
                             for a in (extra or [[]]) for count in range(3) for refs in range(3)],
                  "fakes": {"BdFree": lambda _: 0, DELETE: lambda _: 0},
                  "observe": {"BdFree": "q", DELETE: "qi"}})


add("ConstructNetArray", SELF, "ptr")
for name in ("DestroyNetArray", "DestroyAddressHandles", "DestroyAddressMap", "DestroyRouterReferences"):
    add(name, SELF)
add("ReleaseAddressHandles", SELF, extra=[[ARRAY, n] for n in range(3)])
add("ClearControlQueue", QUEUE)
add("DestroyRouterSet", MAP - 8)
for name in ("ClearRouterMap", "DestroyRouterMap", "ClearRouterReferencePairs"):
    add(name, MAP)
add("ConstructUploadInterceptor", SELF, "ptr")
add("DestroyUploadInterceptor", SELF)
add("DeleteUploadInterceptor", SELF, "ptr", [[0], [1], [4], [5]])
