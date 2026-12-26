"""bdJSONValue tagged storage and recursive destruction of lists and hash chains."""
from harness import OBJECTS
from test_service_lifecycle import get32, reg

SELF = OBJECTS + 0x76000
TEXT = SELF + 256
STORAGE = TEXT + 256
OBJECT = STORAGE + 256
BUCKETS = OBJECT + 256
NODE = BUCKETS + 256
ARRAY = NODE + 256
ITEMS = ARRAY + 256
MODE = ITEMS + 256
CASES = []


def state(tag, mode):
    def write(w):
        w.u32(MODE, mode)
        w.u32(SELF, tag)
        w.ptr(SELF + 8, {4: ARRAY, 5: OBJECT}.get(tag, TEXT) if mode else 0)
        w.write(TEXT, b" \n\r\t 42\0")
        w.u32(OBJECT, 2)
        w.u32(OBJECT + 4, 4)
        w.ptr(OBJECT + 16, BUCKETS)
        w.ptr(BUCKETS + 16, NODE)
        w.ptr(NODE + 24, NODE + 32)
        w.u32(NODE + 32, 2)
        w.ptr(NODE + 40, TEXT)
        w.ptr(ARRAY, ITEMS)
        w.u32(ARRAY + 8, 3)
        w.u32(ARRAY + 12, 2)
        w.u32(ITEMS, 5)
        w.ptr(ITEMS + 8, OBJECT)
        w.write(STORAGE, bytes([0xaa]) * 32)
    return write


def number(mu):
    digits = str(reg(mu, 3)).encode()
    mu.mem_write(reg(mu, 0), digits + b"\0")
    return len(digits) if get32(mu, MODE) != 2 else -1


hooks = {"BdAllocate": ("q", lambda mu: STORAGE if get32(mu, MODE) != 3 else 0),
         "BdFree": ("q", lambda _: 0), "BdDestroyAuthString": ("q", lambda _: 0),
         "BdInitStringFromCString": ("qs", lambda mu: reg(mu, 0)),
         "BdJsonParseValue": ("qqq", lambda mu: get32(mu, MODE) & 1),
         "BdPlatformLog": ("issssisi", lambda _: 0), "BdFormatAuthRequest": ("xqsq", number)}


def add(name, ret, args, tags=range(7), modes=(0, 1)):
    CASES.append({"name": "BdJson" + name, "ret": ret,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": a, "setup": state(tag, mode)}
                             for a in args for tag in tags for mode in modes],
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})


add("ConstructObject", "ptr", [[OBJECT]], [0])
for method in ("ClearObject", "DestroyObject", "DestroyMap"):
    add(method, "void", [[OBJECT]], [0])
for method in ("Cleanup", "DestroyValue"):
    add(method, "void", [[SELF]])
for method in ("GetString", "GetArray", "GetObject"):
    add(method, "ptr", [[SELF]])
add("Parse", "bool", [[SELF, TEXT, 0], [SELF, TEXT, STORAGE]])
add("AssignString", "ptr", [[SELF, TEXT]], modes=(0, 1, 3))
for method, ret in (("AssignUInt64", "ptr"), ("SetUInt64", "bool")):
    add(method, ret, [[SELF, x] for x in (0, 1234, 2**64 - 1)], modes=range(4))
add("SkipWhitespace", "ptr", [[p] for p in (0, TEXT, TEXT + 5, TEXT + 7)], [0])

DEST = MODE + 256
KEY = DEST + 256
ITER = KEY + 256
CURSOR = ITER + 256
POOL = CURSOR + 256


def copy_state(tag, case):
    def write(w):
        state(tag, 1)(w)
        w.ptr(TEXT, KEY)
        w.write(KEY, b"b\0")
        w.ptr(NODE + 16, KEY)
        w.ptr(NODE + 48, KEY)
        w.ptr(ITER, NODE if case == 0 else NODE + 32)
        w.ptr(DEST, DEST + 64)
        if case == 3:
            w.u32(ARRAY + 12, 0)
        w.u32(DEST + 8, (0, 3, 4, 5, 17)[case])
        w.u32(DEST + 12, (0, 1, 3, 2, 2)[case])
    return write


def allocate(mu):
    cursor = get32(mu, CURSOR)
    mu.mem_write(CURSOR, (cursor + 256).to_bytes(4, "little"))
    return POOL + cursor


hooks.update({"BdAllocate": ("q", allocate), "BdInitEmptyString": ("q", lambda mu: reg(mu, 0)),
              "BdStringLength": ("q", lambda _: 1), "BdJsonInsertNode": ("qqq", lambda _: 1)})


def copies(name, ret, args, tags=(0,)):
    CASES.append({"name": "BdJson" + name, "ret": ret,
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": a, "setup": copy_state(tag, case)}
                             for a in args for tag in tags for case in range(5)],
                  "fakes": {k: v[1] for k, v in hooks.items()},
                  "observe": {k: v[0] for k, v in hooks.items()}})


copies("ConstructValue", "ptr", [[DEST, t] for t in range(7)])
copies("CopyValue", "ptr", [[DEST, SELF]], range(6))
copies("AssignValue", "ptr", [[DEST, SELF], [SELF, SELF]], range(6))
copies("CopyObject", "ptr", [[DEST, OBJECT]])
copies("NextNode", "void", [[OBJECT, ITER]])
copies("DestroyArray", "void", [[ARRAY]])
copies("ClearArray", "void", [[ARRAY]])
copies("CopyArray", "ptr", [[DEST, ARRAY]])
copies("AssignArray", "void", [[DEST, ARRAY], [ARRAY, ARRAY]])


def escape(mu):
    if reg(mu, 1):
        mu.mem_write(reg(mu, 1), b"b\0")
    return 1


def render(mu):
    result = b"null" if bytes(mu.mem_read(reg(mu, 2), 1)) == b"n" else b"b"
    mu.mem_write(reg(mu, 0), result + b"\0")
    return len(result)


hooks.update({"BdJsonEscape": ("qqi", escape), "BdFormatAuthRequest": ("qqs", render),
              "BdStringAssignCString": ("qs", lambda mu: reg(mu, 0))})
for method, address in (("Serialize", SELF), ("SerializeObject", OBJECT), ("SerializeArray", ARRAY)):
    outputs = [[address, 0, 0]] + [[address, STORAGE, n] for n in (0, 1, 3, 4, 5, 64)]
    copies(method, "int", outputs, range(7) if address == SELF else (0,))
copies("ToString", "ptr", [[SELF, DEST]], range(7))


def encoded(data):
    def write(w):
        w.write(TEXT, data + bytes(4))
        w.write(STORAGE, bytes([0xaa]) * 96)
    return write


def format_text(mu):
    fmt = bytes(mu.mem_read(reg(mu, 2), 32)).split(b"\0")[0]
    rendered = fmt % (reg(mu, 3) & 0xffff) if fmt == b"\\u%04x" else fmt
    mu.mem_write(reg(mu, 0), rendered + b"\0")
    return len(rendered)


samples = [b"", b"ascii", b"\n\r\t\f\b\"\\", b"\x01a", "é".encode(), "雪".encode(), "🍎".encode()]
CASES.append({"name": "BdJsonGetCodePoint", "ret": "ptr",
              "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
              "inputs": [{"args": [STORAGE, TEXT], "setup": encoded(s)} for s in samples + ["Ж".encode()]],
              "fakes": {"BdPlatformLog": lambda _: 0}, "observe": {"BdPlatformLog": "issssis"}})
CASES.append({"name": "BdJsonEscape", "ret": "int",
              "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
              "inputs": [{"args": [TEXT, out, size], "setup": encoded(s)} for s in samples
                         for out, size in ((0, 0), (STORAGE, 1), (STORAGE, 6), (STORAGE, 96))],
              "fakes": {"BdFormatAuthRequest": format_text}, "observe": {"BdFormatAuthRequest": "qqs"}})


def insertion(mode):
    def write(w):
        copy_state(0, 0)(w)
        w.u32(MODE, mode)
        w.u32(OBJECT + 8, 0x3f400000)
        w.u32(OBJECT + 12, 2 if mode == 2 else 3)
        w.ptr(DEST, KEY)
    return write


def copy_key(mu):
    mu.mem_write(reg(mu, 0), bytes(mu.mem_read(reg(mu, 1), 8)))
    return reg(mu, 0)


insert = {k: v for k, v in hooks.items() if k != "BdJsonInsertNode"}
insert.update({"BdStringEquals": ("qq", lambda mu: get32(mu, MODE) == 1),
               "BdCopyAuthString": ("qq", copy_key),
               "BdAllocate": ("q", lambda mu: 0 if get32(mu, MODE) == 3 else allocate(mu))})
CASES.append({"name": "BdJsonInsertNode", "ret": "bool",
              "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
              "inputs": [{"args": [OBJECT, DEST, SELF], "setup": insertion(i)} for i in range(4)],
              "fakes": {k: v[1] for k, v in insert.items()},
              "observe": {k: v[0] for k, v in insert.items()}})


def init_key(mu):
    mu.mem_write(reg(mu, 0), reg(mu, 1).to_bytes(8, "little"))
    return reg(mu, 0)


lookup = {"BdInitStringFromCString": ("xs", init_key), "BdDestroyAuthString": ("x", lambda _: 0),
          "BdStringEquals": ("xq", lambda mu: get32(mu, MODE) == 1 or reg(mu, 1) >= POOL),
          "BdCopyAuthString": ("qx", copy_key), "BdAllocate": ("q", allocate),
          "BdStringLength": ("x", lambda _: 1)}
for method, args in (("InitNull", [DEST]), ("FindNode", [OBJECT, DEST]), ("Subscript", [OBJECT, KEY])):
    CASES.append({"name": "BdJson" + method, "ret": "ptr",
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": args, "setup": insertion(i)} for i in (0, 1)],
                  "fakes": {k: v[1] for k, v in lookup.items()},
                  "observe": {k: v[0] for k, v in lookup.items()}})

CASES.append({"name": "BdJsonParseLiteral", "ret": "bool",
              "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
              "inputs": [{"args": [TEXT if s else 0, end, SELF], "setup": encoded(s)}
                         for s in (b"", b"true,", b" false", b"null", b"bad") for end in (0, DEST)],
              "fakes": {"BdInitStringFromCString": lambda mu: reg(mu, 0), "BdAllocate": allocate,
                        "BdPlatformLog": lambda _: 0},
              "observe": {"BdInitStringFromCString": "qs", "BdAllocate": "q", "BdPlatformLog": "issssit"}})


def token(mu):
    if bytes(mu.mem_read(reg(mu, 0), 1)) == b"f":
        return 0
    mu.mem_write(reg(mu, 1), (reg(mu, 0) + 1).to_bytes(8, "little"))
    return 1


CASES.append({"name": "BdJsonParseArray", "ret": "bool",
              "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
              "inputs": [{"args": [ARRAY, TEXT, end], "setup": encoded(s)} for end in (0, DEST)
                         for s in (b"[]", b" [,,]", b"[1, 2,3]", b"[1 f]", b"[1", b"?", b"[!]")],
              "fakes": {"BdAllocate": allocate, "BdFree": lambda _: 0, "BdJsonParseValue": token,
                        "BdPlatformLog": lambda _: 0},
              "observe": {"BdAllocate": "q", "BdFree": "q", "BdJsonParseValue": "qxx", "BdPlatformLog": "issssit"}})

copies("ConstructDocument", "ptr", [[DEST]])
copies("DestroyDocument", "void", [[SELF]], range(6))
CASES.append({"name": "BdJsonContainsKey", "ret": "bool",
              "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
              "inputs": [{"args": [OBJECT, DEST], "setup": insertion(i)} for i in (0, 1)],
              "fakes": {k: v[1] for k, v in lookup.items()},
              "observe": {k: v[0] for k, v in lookup.items()}})
CASES.append({"name": "BdJsonParseDocument", "ret": "bool",
              "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
              "inputs": [{"args": [SELF, TEXT], "setup": state(0, i)} for i in (0, 1)],
              "fakes": {"BdJsonParseValue": lambda mu: get32(mu, MODE), "BdPlatformLog": lambda _: 0},
              "observe": {"BdJsonParseValue": "qqq", "BdPlatformLog": "issssis"}})
CASES.append({"name": "BdJsonSetFieldUInt64", "ret": "bool",
              "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
              "inputs": [{"args": [SELF, KEY, n, flag], "setup": copy_state(tag, 0)}
                         for n in (0, 2**64 - 1) for flag in (0, 1, 2) for tag in (0, 5)],
              "fakes": {"BdJsonSubscript": lambda _: NODE, "BdFormatAuthRequest": number,
                        "BdAllocate": allocate, "BdInitStringFromCString": lambda mu: reg(mu, 0),
                        "BdPlatformLog": lambda _: 0},
              "observe": {"BdJsonSubscript": "qs", "BdFormatAuthRequest": "xqsq", "BdAllocate": "q",
                          "BdInitStringFromCString": "qs", "BdPlatformLog": "issssis"}})


def field_state(tag, found, kind):
    def write(w):
        copy_state(tag, 0)(w)
        w.u32(MODE, found)
        w.u32(NODE, kind)
        w.ptr(NODE + 8, TEXT)
        w.write(KEY, b"4294967296\0")
    return write


convert = "api-ms-win-crt-convert-l1-1-0.dll!strtoul"
fields = {"BdInitStringFromCString": ("xs", init_key), "BdDestroyAuthString": ("x", lambda _: 0),
          "BdStringAssign": ("qq", lambda mu: reg(mu, 0)), "BdJsonSubscript": ("qs", lambda _: NODE),
          "BdJsonContainsKey": ("qx", lambda mu: get32(mu, MODE)), "BdPlatformLog": ("issssit", lambda _: 0),
          convert: ("sqi", lambda _: 0xffffffff)}
for method in ("GetFieldString", "GetFieldUInt64"):
    CASES.append({"name": "BdJson" + method, "ret": "bool",
                  "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
                  "inputs": [{"args": [SELF, KEY, DEST], "setup": field_state(t, f, k)}
                             for t in (0, 5) for f in (0, 1) for k in (1, 2, 3)],
                  "fakes": {k: v[1] for k, v in fields.items()},
                  "observe": {k: v[0] for k, v in fields.items()}})


def serialize_document(mu):
    mu.mem_write(reg(mu, 1), (TEXT if get32(mu, MODE) else 0).to_bytes(8, "little"))
    return reg(mu, 1)


CASES.append({"name": "BdJsonSerializeDocument", "ret": "bool",
              "builds": ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"],
              "inputs": [{"args": [SELF, DEST], "setup": state(0, i)} for i in (0, 1)],
              "fakes": {"BdJsonToString": serialize_document, "BdStringAssign": lambda mu: reg(mu, 0),
                        "BdDestroyAuthString": lambda _: 0, "BdPlatformLog": lambda _: 0},
              "observe": {"BdJsonToString": "qx", "BdStringAssign": "qx",
                          "BdDestroyAuthString": "x", "BdPlatformLog": "issssis"}})
