"""Exercise the complete poll reader and its handler tables on the original MP and Zombies executables."""
import ctypes as C
import json
from pathlib import Path
import random
import sys

import replay

# In key-table order, then the shared localized string reader and top-level parser.
HANDLERS = ("ParseVersion", "ParseVotingVersion", "ParseExpiration", "ParseImageCategory", "ParseViewCount",
            "ParseVotingInterval", "ParseTitle", "ParseSubtitle", "ParseVoteForString", "ParseVoteItemsArray",
            "ParseVotingItem_ImageName", "ParseVotingItem_IsLocalImage", "ParseVotingItem_CounterName",
            "ParseVotingItem_Position", "ParseVotingItem_SelectStringRef", "SetStringRefAttribute", "Parse")
RVAS = {
    "t6mp_msstore": (0x3F5C30, 0x3F5C60, 0x3F5CA0, 0x3F5D20, 0x3F5D60, 0x3F5CE0, 0x3F5DA0, 0x3F5E60,
                     0x3F5F20, 0x3F6200, 0x3F5FE0, 0x3F6060, 0x3F60C0, 0x3F6170, 0x3F6140, 0x3F5B60, 0x3F67A0),
    "t6zm_msstore": (0x3F5DD0, 0x3F5E00, 0x3F5E40, 0x3F5EC0, 0x3F5F00, 0x3F5E80, 0x3F5F40, 0x3F6000,
                     0x3F60C0, 0x3F63A0, 0x3F6180, 0x3F6200, 0x3F6260, 0x3F6310, 0x3F62E0, 0x3F5D00, 0x3F6940),
}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", "Voting_" + name) for b, row in RVAS.items()
             for name, rva in zip(HANDLERS, row, strict=True)]
# I_stricmp, I_strncpyz, languages, language dvar, main thread id, left/right LargeLocal positions,
# vote item count, poll, LargeLocal storage, JSON value buffer, current token.
LAYOUT = {
    "t6mp_msstore": (0x471C80, 0x471B00, 0xA6AA20, 0x2121178, 0x406FBF0, 0x41B24F8, 0xA63A58,
                     0x40A3274, 0x40A3280, 0x21616C0, 0x3ECFFC0, 0x3ECFFA0),
    "t6zm_msstore": (0x472970, 0x4727F0, 0xA68A50, 0x211F1F8, 0x406DC70, 0x41B0578, 0xA61A88,
                     0x40A12F4, 0x40A1300, 0x215F740, 0x3ECE040, 0x3ECE020),
}
HOOKS = {"t6mp_msstore": (0x8A7DC0, 0x8A79E0, 0x3FF450), "t6zm_msstore": (0x8A5DC0, 0x8A59E0, 0x3FFFF0)}


def poll(seed):
    r = random.Random(seed)
    header = [("version", 1), ("votingVersion", seed), ("expiration", -1), ("imageCategory", 71),
              ("enableOptOutByViewCount", 3), ("votingInterval", 43200)]
    r.shuffle(header)
    text = "z" * r.choice([0, 5, 7, 8, 63, 64, 255, 256, 511, 512, 1024])

    def item():
        return {"imageName": text, "localImage": bool(r.randrange(2)), "counterName": "counter" + text,
                "votingitemposition": "left" + text, "votingitemstring": {"noloc": "choose" + text}}

    items = [item() for _ in range(r.randrange(6))]
    body = {"title": {"noloc": text}, "subtitle": {"noloc": "sub" + text},
            "voteforstring": {"ref": "VOTE"}, "voteitems": items}
    mode = seed % 17
    if mode == 0:
        header[0] = ("version", 2)
    elif mode == 1:
        header[3] = ("bad", 2)
    elif mode == 2:
        header[5] = (header[5][0], False)
    elif mode == 3:
        body["Title"] = {"en": "title"}
    elif mode == 4:
        body["voteforstring"] = {"ref": "MISSING"}
    elif mode == 5:
        body["voteitems"] = 3
    elif mode == 6:
        body["voteitems"] = [{}, {}, {}, {}, {}]
    elif mode == 7:
        items.append({"localImage": 1})
    elif mode == 8:
        items.insert(0, {"imageName": False})
    elif mode == 9:
        items.insert(0, {"unknown": "value"})
    elif mode == 10:
        body = {}
    elif mode == 11:
        body["title"] = {"ref": "TAG"}
    payload = json.dumps(dict(header + [("VOTING" if mode == 12 else "voting", body)])).encode()
    if mode == 13:
        payload = payload[:r.randrange(4, len(payload))]
    return r.choice((b"", b"\xef\xbb\xbf", b"\xff\xfe", b"\xfe\xff", b"\xff\xfe\0\0", b"\0\0\xfe\xff")) + payload


def main(exe):
    build = Path(exe).stem
    layout = (C.c_uint * 13)(*LAYOUT[build], RVAS[build][-1])
    defines = ["T6_STORE"] + (["T6_STORE_ZM"] if build == "t6zm_msstore" else [])
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("ui_voting_probe.cpp", tmp, ["ui/ui_voting_store.cpp", "json/json.cpp",
                                                       "universal/mem_largelocal.cpp"], defines)
        lib.PollStart.argtypes = [C.c_void_p, C.POINTER(C.c_uint)]
        lib.PollTest.argtypes = [C.c_char_p, C.c_uint]
        lib.PollHook.restype = C.c_void_p
        atoi, clear, translate = HOOKS[build]
        replay.set_pointer(mem, atoi, lib.PollHook(0))
        replay.set_pointer(mem, clear, lib.PollHook(1))
        replay.hook(mem, translate, lib.PollHook(2))
        assert not lib.PollStart(mem.addr, layout)
        parsed = 0
        try:
            for seed in range(4096):
                result = lib.PollTest(poll(seed), seed)
                assert result in (0, -5), (seed, result)
                parsed += result == 0
        finally:
            assert not lib.PollEnd()
        assert 0 < parsed < 4096
        print(f"4096 poll files identical, {parsed} accepted")


if __name__ == "__main__":
    main(sys.argv[1])
