"""File and summary descriptors, tag arrays and the pooled-storage progress interface."""
import struct

from test_bd_result_codec import (ONLINE, RESULT, BUFFER, REF, TRACE, VTABLE, DESTROY, STEP, FAIL,
                                  codec, state, reg, get32)

TAG_READER = DESTROY + 32
CASES = [codec("SummaryMetaHandler", "String UInt32", ONLINE)]


def descriptor(count, fail):
    def setup(w):
        state("FileMetaData", fail, 1)(w)
        w.ptr(VTABLE + 8, TAG_READER)
        for i in range(60):
            w.ptr(RESULT + 0x478 + 24 * i, VTABLE)
        w.u32(TRACE, count)
    return setup


def read_array(mu):
    step = get32(mu, STEP) + 1
    mu.mem_write(STEP, struct.pack("<I", step))
    if get32(mu, FAIL) == step:
        return 0
    mu.mem_write(reg(mu, 2), bytes(mu.mem_read(TRACE, 4)))
    return 1


def tag_reader(mu):
    step = get32(mu, STEP) + 1
    mu.mem_write(STEP, struct.pack("<I", step))
    mu.mem_write(BUFFER + 8, struct.pack("<I", get32(mu, BUFFER + 8) - 1))
    return int(step != get32(mu, FAIL))


file_info = codec("FileMetaData", "UInt64 UInt32 String UInt16 Blob", ONLINE)
file_info["fakes"].update({"BdByteBufferReadArrayStart": read_array, "BdByteBufferArrayEnd": lambda _: 0,
                           TAG_READER: tag_reader})
file_info["observe"].update({"BdByteBufferReadArrayStart": "qbq", "BdByteBufferArrayEnd": "q", TAG_READER: "qx"})
file_info["inputs"] = [{"args": [RESULT, REF], "setup": descriptor(count, fail)}
                       for count in (0, 1, 4, 7) for fail in range(20)]
CASES.append(file_info)


def add(name, ret, inputs, hooks=None):
    hooks = hooks or {}
    CASES.append({"name": "Bd" + name, "builds": ONLINE, "ret": ret, "inputs": inputs,
                  "fakes": hooks, "observe": {k: "q" for k in hooks}})


def calls(args):
    return [{"args": a, "setup": descriptor(0, 0)} for a in args]


for name in ("FileMetaData", "SummaryMetaHandler"):
    for verb in ("Construct", "Destroy", "Delete"):
        hooks = {}
        if name == "FileMetaData":
            base = "Construct" if verb == "Construct" else "Destroy"
            hooks["Bd" + base + "Tag"] = lambda mu: reg(mu, 0)
            hooks["Bd" + base + "TaskResult"] = lambda mu: reg(mu, 0)
        else:
            hooks["BdConstructFileMetaData" if verb == "Construct" else "BdDestroyFileMetaData"] = lambda _: RESULT
        args = [[RESULT]]
        if verb == "Delete":
            hooks["BdFree"] = lambda _: 0
            args = [[RESULT, f] for f in range(8)]
        add(verb + name, "void" if verb == "Destroy" else "ptr", calls(args), hooks)

add("FileMetaDataReset", "void", calls([[RESULT]]))
add("SummaryMetaHandlerSizeOf", "uint", [[RESULT]])

SERVICE = RESULT + 0x6000
TABLE = SERVICE + 0x3000
QUERY = TABLE + 0x100
OUT = QUERY + 0x100


def service(operation, ready):
    def setup(w):
        w.write(SERVICE, b"\x55" * 0x2070)
        w.ptr(SERVICE + 0x2018, TABLE)
        for slot in (5, 11, 12, 14):
            w.ptr(TABLE + slot * 8, QUERY + slot * 16)
        w.u32(SERVICE + 8, operation)
        w.u8(SERVICE + 0x2068, ready)
        w.ptr(SERVICE + 0x20, 0x123456789abcdef0)
        w.ptr(OUT, 0x55667788)
    return setup


def streams(*args):
    return [{"args": [SERVICE, *args], "setup": service(op, ready)}
            for op in (0, 1, 8) for ready in (0, 1)]


for kind in ("PooledStorage", "ContentStreaming"):
    add(kind + "GetMaxMetaDataSize", "uint", streams())
    add("Delete" + kind, "ptr", calls([[SERVICE, f] for f in range(8)]),
        {"BdDestroyContentStreamingBase": lambda _: 0, "BdFree": lambda _: 0})

add("ContentStreamingBaseEmptyTask", "ptr", streams(OUT))
add("ContentStreamingCheckProgress", "void", streams(OUT, OUT + 4),
    {QUERY + 11 * 16: lambda _: 0x442233, QUERY + 12 * 16: lambda _: 5.25})
add("ContentStreamingGetLastHTTPError", "int", streams(), {QUERY + 14 * 16: lambda _: 503})
add("ContentStreamingReady", "bool", streams(),
    {QUERY + 5 * 16: lambda mu: int(mu.mem_read(SERVICE + 0x2068, 1)[0])})
add("PooledStorageHandlePreHTTPComplete", "void", streams(),
    {"BdContentStreamingBaseHandlePreHTTPComplete": lambda _: 0})
add("PooledStorageIsFileIDReady", "bool", streams())
add("PooledStorageGetFileID", "uint64", streams())
