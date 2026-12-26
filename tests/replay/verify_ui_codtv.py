"""Replay COD TV menu reads against Store MP and Zombies, including partial reads and ordered filter overrides."""
import ctypes as C
import json
from pathlib import Path

import replay

FUNCTIONS = [(build, va, "UI_Codtv_" + name)
             for build, vas in [("t6mp_msstore", ["1403EC480", "1403EC300", "1403EBF10"]),
                                ("t6zm_msstore", ["1403EC630", "1403EC4B0", "1403EC0C0"])]
             for va, name in zip(vas, ("ReadFolder", "ReadFolderImage", "ReadFolderContentVideo"), strict=True)]


def menus():
    title = {"noloc": "Title"}
    button = dict(name=title, type="custombutton", action="A" * 45)
    video = dict(name=title, url="film")
    user = dict(name=title, type="dwfolder", filters=["user", "clips"])
    yield {}
    yield dict(name=title, type="invalid")
    yield dict(ref=[], **button)
    yield dict(name=title, type="custombutton", action={})
    for category in ("material", "bad", []):
        for name in ("a" * 50, [], ""):
            yield dict(name=title, type="custombutton", imgCategory=category, imgName=name, action="play")
    for key in ("all self otherplayer friends pooled user films clips screenshots customgames emblems bookmarked "
                "victories highestrated trending staffpick clan leagueteam ingamestore mappacks avatars themes "
                "storagepacks weaponpacks callingcardpacks ghosts unknown").split():
        yield dict(user, filters=["pooled", key.upper()])
    for filters in ([], "films", ["clips"], ["user"], [{}], ["clips", "trending"], ["ingamestore", "pooled"]):
        yield dict(user, filters=filters)
    for contents in ([], video, [video, video], [dict(video, postfix="$LANG")], [dict(video, postfix="eu")],
                     [dict(video, name={"noloc": ""})], [dict(video, url=[])], [dict(video, url="u" * 140)]):
        yield dict(name=title, type="videofolder", content=contents)
    for contents in ([], user, [button, user], [user, {}], "bad", [""], [dict(name=title, type="folder", content=user)]):
        yield dict(ref="r" * 32, name={"en_": "English", "noloc": "x" * 85}, type="Folder", content=contents)


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("ui_codtv_probe.cpp", tmp, ["ui/ui_codtv_store.cpp", "ui/ui_codtv_folder_store.cpp",
                           "json/json.cpp"], defines)
        lib.CodtvRead.argtypes = [C.c_void_p, C.c_bool, C.c_char_p, C.c_int, C.c_int, C.c_int, C.c_void_p]
        lib.CodtvRead.restype = None
        a, b = (C.create_string_buffer(lib.CodtvSize()) for _ in range(2))
        accepted = rejected = 0
        for menu in menus():
            for language, folders, dw in [(-1, 0, 0), (0, 0, 0), (1, 1, 0), (15, 0, 63), (16, 69, 64), (-2, 70, 5)]:
                args = json.dumps(menu, separators=(",", ":")).encode(), language, folders, dw
                lib.CodtvRead(mem.addr, True, *args, a)
                lib.CodtvRead(mem.addr, False, *args, b)
                assert int.from_bytes(a.raw[4:8], "little", signed=True) > 0
                assert a.raw == b.raw, (args, next(i for i, (x, y) in enumerate(zip(a.raw, b.raw)) if x != y))
                if a.raw[0]:
                    accepted += 1
                else:
                    rejected += 1
        assert min(accepted, rejected) > 50
        print(f"{build} COD TV folders: {accepted} accepted, {rejected} rejected")
