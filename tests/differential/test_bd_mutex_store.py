"""bdMutex and platform critical section calls on all three Store builds."""
from harness import OBJECTS
from test_service_lifecycle import reg

SELF = OBJECTS + 0x7a000
HANDLE = SELF + 0x100
CASES = []


def setup(handle):
    def write(w):
        w.write(SELF, b"\xa5" * 64)
        w.ptr(SELF + 40, handle)
        w.ptr(SELF + 56, handle)
    return write


def observe(name):
    def callback(machine, mu):
        spin = reg(mu, 1) & 0xffffffff if name == "SetCriticalSectionSpinCount" else 0
        machine.observed.append((name, reg(mu, 0), spin))
    return callback


def add(method, ret, start=SELF, args=None):
    names = ("InitializeCriticalSection", "SetCriticalSectionSpinCount", "DeleteCriticalSection",
             "EnterCriticalSection", "LeaveCriticalSection")
    CASES.append({"name": "Bd" + method, "ret": ret,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": [start] + a, "setup": setup(handle)}
                             for handle in (0, SELF, HANDLE) for a in (args or [[]])],
                  "imports": {"kernel32.dll!" + name: (observe(name), 0) for name in names},
                  "fakes": {"BdFree": lambda _: 0}, "observe": {"BdFree": "q"}})


add("ConstructMutex", "ptr")
add("DestroyMutex", "void")
add("MutexGetHandle", "ptr")
add("MutexLock", "void")
add("MutexUnlock", "void")
add("PlatformMutexCreate", "ptr")
for method in ("Destroy", "Lock", "Unlock"):
    add("PlatformMutex" + method, "bool", SELF + 40)
add("DeleteCVMutex", "ptr", args=[[n] for n in (0, 1, 4, 5)])
