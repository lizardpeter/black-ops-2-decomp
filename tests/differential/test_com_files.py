"""universal/com_files.cpp: FS_ListFiles (server 0075EB20; the Store inlines it).

FS_ListFilteredFiles is faked (it returns a list address) and observed with every argument; fs_searchpaths is set
to a few values.
"""
from harness import OBJECTS

SERVER = ["CoDMPServer_PC"]
FS_SEARCHPATHS = 0x07966394
S = {}


def setup(paths):
    def run(w):
        w.u32(FS_SEARCHPATHS, paths)
    return run


CASES = [{"name": "FS_ListFiles", "ret": "uint", "builds": SERVER,
          "fakes": {"FS_ListFilteredFiles": lambda mu: OBJECTS + 0x2000},
          "observe": {"FS_ListFilteredFiles": "qssqiqi"},
          "inputs": [{"args": [path, ext, behavior, OBJECTS + 0x100, track], "setup": setup(paths)}
                     for path, ext in ((b"maps/mp", b"ff"), (b"", b"cfg"), (b"players", b"/"))
                     for behavior in (0, 1) for track in (12, 0)
                     for paths in (0, OBJECTS + 0x3000)]}]
