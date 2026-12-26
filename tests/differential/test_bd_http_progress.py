"""HTTP response lifetime, worker defaults and transfer progress in the Store executables."""
from harness import OBJECTS

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
ONLINE = STORES[:2]
WRAPPER = OBJECTS + 0x61000
RESPONSE = WRAPPER + 0x1000
HANDLER = RESPONSE + 0x200
VTABLE = HANDLER + 0x100
DESTROY = VTABLE + 0x100
ABORT = DESTROY + 16
OUT = ABORT + 0x100


def state(status=0, code=200, refs=1, operation=1, time=2.5):
    def setup(w):
        w.write(WRAPPER, b"\xa5" * 0x860)
        w.write(RESPONSE, b"\x5a" * 0x88)
        w.ptr(WRAPPER + 16, RESPONSE if refs else 0)
        w.u32(WRAPPER + 24, 17)
        w.u8(WRAPPER + 28, operation & 1)
        w.u32(WRAPPER + 32, operation)
        w.ptr(RESPONSE, VTABLE)
        w.u32(RESPONSE + 8, refs)
        w.u32(RESPONSE + 20, code)
        w.u8(RESPONSE + 24, 7)
        w.ptr(RESPONSE + 88, HANDLER if refs else 0)
        w.u32(RESPONSE + 96, 0xf0000001)
        w.u32(RESPONSE + 100, 0x1123456)
        w.f32(RESPONSE + 112, time)
        w.u32(RESPONSE + 124, status)
        w.ptr(HANDLER, VTABLE)
        w.ptr(VTABLE, DESTROY)
        w.ptr(VTABLE + 16, ABORT)
    return setup


CASES = []


def case(name, ret, inputs, builds=ONLINE, hooks=None):
    hooks = hooks or {}
    CASES.append({"name": "Bd" + name, "ret": ret, "builds": builds, "inputs": inputs,
                  "observe": {k: v[0] for k, v in hooks.items()},
                  "fakes": {k: v[1] for k, v in hooks.items()}})


def calls(args, refs=(0, 1, 2)):
    return [{"args": a, "setup": state(refs=n)} for a in args for n in refs]


case("ConstructHttpResponse", "ptr", calls([[RESPONSE, i] for i in (0, 1, 3, 0xffffffff)]),
     STORES, {"BdClockMicroseconds": ("", lambda _: 0x1234567890)})
owned = {DESTROY: ("qi", lambda _: 0), "BdFree": ("q", lambda _: 0)}
case("DestroyHttpOwnedObject", "void", calls([[RESPONSE + 88]]), STORES, owned)
destroy = dict(owned, BdDestroyReferencable=("q", lambda _: 0))
case("DestroyHttpResponse", "void", calls([[RESPONSE]]), STORES, destroy)
case("DeleteHttpResponse", "ptr", calls([[RESPONSE, i] for i in range(8)]), STORES, destroy)
case("ConstructCSHTTPWrapperImpl", "ptr", calls([[WRAPPER]]))
case("DestroyCSHTTPWrapperImpl", "void", calls([[WRAPPER]]), hooks=destroy)
for kind in ("CSHTTPWrapper", "CSHTTPWrapperImpl"):
    case("Delete" + kind, "ptr", calls([[WRAPPER, f] for f in range(8)]), hooks=destroy)
case("CSHttpAbortOperation", "void", calls([[WRAPPER]], (1, 2)), hooks={ABORT: ("q", lambda _: 0)})
case("CSHttpGetResponse", "ptr", calls([[WRAPPER, OUT]]))

for name, ret in (("GetError", "uchar"), ("GetLastHTTPError", "uint"), ("AbortInProgress", "bool"),
                  ("GetTransferProgress", "uint"), ("Ready", "bool")):
    case("CSHttp" + name, ret, [{"args": [WRAPPER], "setup": state(status, 409, refs, op)}
                               for refs in (0, 1) for status in range(4) for op in (0, 1, 2)])

for name, obj, ret in (("HttpResponseFailed", RESPONSE, "bool"), ("CSHttpGetStatus", WRAPPER, "uint")):
    case(name, ret, [{"args": [obj], "setup": state(status, code, refs)}
                     for status in (0, 1, 2, 3, 4, 0xffffffff) for code in (199, *range(200, 208), 500)
                     for refs in ((0, 1) if obj == WRAPPER else (1,))])

for name, obj in (("HttpResponseDownloadRate", RESPONSE), ("HttpResponseUploadRate", RESPONSE),
                  ("CSHttpGetTransferSpeed", WRAPPER)):
    case(name, "float", [{"args": [obj], "setup": state(status, 200, refs, op, time)}
                         for refs, op in (((0, 0), (1, 1), (1, 2)) if obj == WRAPPER else ((1, 0),))
                         for status in range(4) for time in (-1, 0, 3.25)],
         hooks={"BdStopwatchElapsed": ("q", lambda _: 1.5)})

for name, ret in (("ConstructHttpWorkerImpl", "ptr"), ("DestroyHttpWorkerImpl", "void")):
    case(name, ret, calls([[WRAPPER]]), hooks={"BdPlatformLog": ("issssis", lambda _: 0)})
case("HttpSetDownloadHandler", "bool", calls([[WRAPPER, handler] for handler in (0, HANDLER)]))
case("HttpSetUploadHandler", "bool", calls([[WRAPPER, handler, n, flag, 77, OUT, 33]
                                            for handler in (0, HANDLER) for flag in (0, 1) for n in (0, 41)]))
