"""P0150: the unreleased Zombies map pack registered when its load zone is in the game's folder. P0151: the menus'
start locations and game modes read from zm/gametypestable.csv itself, and the map list read again (B0212, B0213).

Content_RegisterMapPack against the original, for every pack flag and some that aren't, with each combination of the
Season Pass owned and installed, on the dedicated server or not, with free rows or none: the same rows. With
zone\\all\\dlc5_load_zm.ff in the folder, registering DLC 4 also makes the row the original makes for DLC 5 with the
Season Pass owned and installed, in the next free row, and no other flag does.

The served Lua (test_lui_options.py reads it from the DLL) runs in Lua 5.1 on tables in the game's layout. The
expected answers follow the original's loader (Store ZM 1403F83D0) and readers (1406B9530, 1406B97C0) as written out
in `original_locations` and `original_modes`, without the array's limit."""
import json
import random
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

import symbols
import test_dlc
import test_lui_options as lui

from unicorn import x86_const as x86

BUILDS = ["t6zm_msstore"]
PATCH = "P0150"
EXE = test_dlc.EXE
ROWS, ROW = 48, 0x11C
UNRELEASED = ["zm_prototype", "zm_asylum", "zm_sumpf", "zm_factory", "zm_theater", "zm_pentagon", "zm_cosmodrome",
              "zm_temple", "zm_moon"]
FLAGS = (2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x1000, 0x8000)


def register(ctx, function, flag, owned, installed, dedicated=False, used=0, files=(), writes=False):
    """The rows' bytes after the call; or with `writes` what it wrote elsewhere."""
    packs, info = (symbols.resolve(ctx.build, n)[0] for n in ("s_contentPacks", "s_contentPackInfo"))
    seen = []
    assert info

    def module_name(_, mu):
        mu.mem_write(mu.reg_read(x86.UC_X86_REG_RDX), (EXE + "\0").encode("utf-16le"))
        mu.reg_write(x86.UC_X86_REG_RAX, len(EXE))

    def attributes(_, mu):
        data = bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RCX), 160))
        path = data[:next(i for i in range(0, len(data), 2) if data[i:i + 2] == b"\0\0")].decode("utf-16le")
        seen.append(path)
        mu.reg_write(x86.UC_X86_REG_RAX, 0x20 if path in files else 0xFFFFFFFF)
    ctx.imports({"kernel32.dll!GetModuleFileNameW": (module_name, 3),
                 "kernel32.dll!GetFileAttributesW": (attributes, 1)})
    before = b"".join((b"\x02\0\0\0used" + bytes(ROW - 8)) if i < used else bytes(ROW) for i in range(ROWS))

    def setup(w):
        w.write(packs, before)
        w.write(symbols.resolve(ctx.build, "s_contentOwned")[0], bytes([1, owned, 0]))
        w.write(symbols.resolve(ctx.build, "s_contentInstalled")[0], bytes([1, installed, 0]))
    got = ctx.m.call(function, [flag], "void", setup, ctx.hooks({"Com_IsDedicatedServer": lambda mu: int(dedicated)}))
    assert not isinstance(got[0], str), got[0]
    after, elsewhere = bytearray(before), {}
    for address, data in got[2].items():        # what the call wrote
        if not packs <= address < packs + len(after):
            assert ctx.recon.base <= address, hex(address)      # the enhanced build's own state
            elsewhere[address] = data
            continue
        after[address - packs:address - packs + len(data)] = data
    return elsewhere if writes else (bytes(after), seen)


def rows(data):
    out = []
    for i in range(ROWS):
        row = data[i * ROW:(i + 1) * ROW]
        if row[4]:
            out.append((struct.unpack_from("<I", row)[0], row[4:].split(b"\0")[0].decode(), row[0x118], row[0x119]))
    return out


def check_rows_as_the_original(ctx):
    original, enhanced = ctx.original("Content_RegisterMapPack"), ctx.enhanced("Content_RegisterMapPack")
    made = 0
    for flag in FLAGS + (0, 1, 3, 0x200, 0x400, 0x2000, 0x180, 0xFFFFFFFF):
        for owned, installed, dedicated, used in (
                (0, 0, False, 0), (1, 0, False, 3), (0, 1, False, 0), (1, 1, False, 47), (0, 0, True, 1),
                (1, 1, False, 48)):
            want, _ = register(ctx, original, flag, owned, installed, dedicated, used)
            got, _ = register(ctx, enhanced, flag, owned, installed, dedicated, used)
            assert got == want, (hex(flag), owned, installed, dedicated, used, rows(got)[used:], rows(want)[used:])
            made += len(rows(want)) - used
    assert made == 5 * len(FLAGS), made


def check_dlc5_with_its_file(ctx):
    enhanced = ctx.enhanced("Content_RegisterMapPack")
    file = r"C:\Games\Black Ops II\zone\all\dlc5_load_zm.ff"
    want, _ = register(ctx, ctx.original("Content_RegisterMapPack"), 0x100, 1, 1)
    assert rows(want) == [(0x100, "MENU_DLC5_MAPS", 1, 1)], rows(want)
    for season_pass in (0, 1):
        got, seen = register(ctx, enhanced, 0x80, season_pass, season_pass, files=(file,))
        assert seen == [file], seen
        assert rows(got) == [(0x80, "MENU_DLC4_MAPS", season_pass, season_pass)] + rows(want), rows(got)
        assert got[ROW:2 * ROW] == want[:ROW], "not the original's row"
        full, _ = register(ctx, enhanced, 0x80, season_pass, season_pass, used=47, files=(file,))
        assert rows(full)[47:] == [(0x80, "MENU_DLC4_MAPS", season_pass, season_pass)], rows(full)[47:]
    for flag in FLAGS:
        if flag != 0x80:
            got, _ = register(ctx, enhanced, flag, 1, 1, files=(file,))
            assert [r[0] for r in rows(got)] == [flag], (hex(flag), rows(got))


# zm/gametypestable.csv's layout: game modes "0,mode,name", locations "5,number,map,location,name,,,modes", their
# modes "6,number,map,location,mode"
def table(locations):
    maps = ["zm_transit"] * 4 + ["zm_prison"] * 2 + [f"zm_map{i}" for i in range(locations - 6)]
    out = [["maxnum_startloc", "16"], ["0", "zclassic", "CLASSIC"], ["0", "zstandard", "STANDARD"],
           ["0", "zgrief", "GRIEF"]]
    modes = []
    for i, m in enumerate(maps):
        location = f"loc{i}"
        own = ["zclassic", "zstandard", "zgrief"][:1 + i % 3]
        out.append(["5", str(i), m, location, f"NAME{i}", "", "", str(len(own) if i != 4 else 1)])
        modes += [["6", str(len(modes) + k), m, location, mode] for k, mode in enumerate(own)]
    # as the port's table has them: the numbers count up, the rows are in another order
    out[4], out[7] = out[7], out[4]
    return out + [["startloc_gamemode_map", str(len(modes))]] + modes


def lookup(rows_, *args):
    pairs, column = list(zip(args[:-1:2], args[1:-1:2])), args[-1]
    for row in rows_:
        if all(c < len(row) and row[c] == str(v) for c, v in pairs):
            return row[column] if column < len(row) else ""
    return ""


def original_locations(rows_, m, count):
    return {i + 1: [lookup(rows_, 0, 5, 1, i, 3), lookup(rows_, 0, 5, 1, i, 4)] for i in range(count)
            if lookup(rows_, 0, 5, 1, i, 2) == m}


def original_modes(rows_, m, location, count):
    for i in range(count):
        if lookup(rows_, 0, 5, 1, i, 2) == m and lookup(rows_, 0, 5, 1, i, 3) == location:
            limit, found = int(lookup(rows_, 0, 5, 1, i, 7)), []
            for j in range(int(lookup(rows_, 0, "startloc_gamemode_map", 1))):
                if len(found) < limit and lookup(rows_, 0, 6, 1, j, 2) == m and lookup(rows_, 0, 6, 1, j, 3) == location:
                    mode = lookup(rows_, 0, 6, 1, j, 4)
                    found.append([mode, lookup(rows_, 0, 0, 1, mode, 2)])
            return found
    return None


HARNESS = r"""
local rows = %ROWS%
local events = {}
CoD = { gametypesTable = "zm/gametypestable.csv" }
local mapname = "zm_transit"
function RegisterMaterial(name) return name end
UIExpression = { DvarString = function(_, dvar) return dvar == "mapname" and mapname or "" end,
  TableLookup = function(controller, name, ...)
  assert(controller == nil and name == CoD.gametypesTable)
  local args = { ... }
  assert(#args == 3 or #args == 5 or #args == 7, "the expression takes 1 to 3 pairs")
  for _, row in ipairs(rows) do
    local all = true
    for i = 1, #args - 1, 2 do all = all and row[args[i] + 1] == tostring(args[i + 1]) end
    if all then return row[args[#args] + 1] or "" end
  end
  return ""
end }
Engine = {
  GetStartLocsZombie = function() error("the original") end,
  GetGamemodesZombie = function() error("the original") end,
  GetMaps = function(...) events[#events + 1] = "maps " .. table.concat({ ... }, ",") return "the maps" end,
  ExecNow = function(controller, command) events[#events + 1] = command end,
}
-- as the game has it: a function for every name it doesn't know
setmetatable(Engine, { __index = function() return function() end end })
function require() end
for _ = 1, 2 do assert(loadfile(arg[1]))() end  -- the menus can load it again
local function show(t)
  if t == nil then return "null" end
  local out = {}
  for k, v in pairs(t) do out[#out + 1] = string.format('"%d":["%s","%s"]', k, v.ref, v.name) end
  return "{" .. table.concat(out, ",") .. "}"
end
local out = {}
for _, map in ipairs({ %MAPS% }) do
  local modes = {}
  local locations = Engine.GetStartLocsZombie(map)
  for _, l in pairs(locations) do modes[#modes + 1] = string.format('"%s":%s', l.ref, show(Engine.GetGamemodesZombie(map, l.ref))) end
  out[#out + 1] = string.format('"%s":[%s,{%s}]', map, show(locations), table.concat(modes, ","))
end
assert(Engine.GetStartLocsZombie("") == nil and Engine.GetStartLocsZombie(nil) == nil)
assert(Engine.GetGamemodesZombie("zm_transit", "") == nil and Engine.GetGamemodesZombie("zm_transit", "none") == nil)
assert(next(Engine.GetStartLocsZombie("zm_none")) == nil)
assert(Engine.GetMaps(1, 2) == "the maps" and table.concat(events, ";") == "loadMaps;maps 1,2", table.concat(events, ";"))
-- P0155: TranZit's scoreboard picture on an unreleased map is that map's
assert(RegisterMaterial("faction_tranzit") == "faction_tranzit" and RegisterMaterial("white") == "white")
mapname = "zm_moon"
assert(RegisterMaterial("faction_tranzit") == "faction_moon" and RegisterMaterial("faction_tomb") == "faction_tomb")
print("{" .. table.concat(out, ",") .. "}")
"""


def check_start_locations_from_the_table(ctx):
    ctx.imports(lui.lf.IMPORTS)
    _, text = lui.served(ctx)
    lua = next((p for p in map(shutil.which, ("lua5.1", "luajit", "lua")) if p), None)
    assert lua, "no Lua 5.1"
    for count in (16, 20, 40):
        t = table(count)
        maps = sorted({r[2] for r in t if r[0] == "5"})
        literal = "{" + ",".join("{" + ",".join(json.dumps(c) for c in r) + "}" for r in t) + "}"
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "served.lua").write_text(text)
            (Path(d) / "harness.lua").write_text(HARNESS.replace("%ROWS%", literal)
                                                 .replace("%MAPS%", ",".join(json.dumps(m) for m in maps)))
            run = subprocess.run([lua, "harness.lua", "served.lua"], cwd=d, capture_output=True, text=True)
        assert run.returncode == 0, run.stderr
        got = json.loads(run.stdout)
        for m in maps:
            locations = {str(k): v for k, v in original_locations(t, m, count).items()}
            assert got[m][0] == locations, (count, m, got[m][0], locations)
            for location, _ in locations.values():
                modes = original_modes(t, m, location, count)
                assert got[m][1][location] == {str(i + 1): v for i, v in enumerate(modes)}, (count, m, location)


def check_listed_when_loaded(ctx):
    """Content_UpdateUnreleasedPack from the pack's registration on: common_zm is asked for once, when the menus'
    Lua is there, and the maps are listed again once, when the pack's zone is finished. Without the pack: nothing."""
    file = r"C:\Games\Black Ops II\zone\all\dlc5_load_zm.ff"
    names, commands = symbols.resolve(ctx.build, "g_zoneNames")[0], []
    lua, state = symbols.resolve(ctx.build, "LUI_luaVM")[0], {}
    hooks = ctx.hooks({"Cbuf_InsertText": lambda mu: commands.append(
        ctx.m.read_cstr(mu.reg_read(x86.UC_X86_REG_RDX)).decode())})

    def frame(vm, zone):
        def setup(w):
            for address, value in state.items():
                w.write(address, value)
            w.u64(lua, vm)
            w.write(names + 0x4C * 5, struct.pack("<64sIII", b"dlc5_load_zm", 0x80, 0, zone))
        got = ctx.m.call(ctx.enhanced("Content_UpdateUnreleasedPack"), [], "void", setup, hooks)
        assert not isinstance(got[0], str), got[0]
        state.update(got[2])
        out = commands[:]
        commands.clear()
        return out
    for files in ((), (file,)):
        state.clear()
        state.update(register(ctx, ctx.enhanced("Content_RegisterMapPack"), 0x80, 0, 0, files=files, writes=True))
        steps = [frame(0, 0), frame(1, 0), frame(1, 0), frame(1, 2), frame(1, 3), frame(1, 3)]
        want = [[], ["loadcommonff"], [], [], ["loadMaps"], []] if files else [[]] * 6
        assert steps == want, (files, steps)


def check_packs_of_a_playlist(ctx):
    """P0156: Playlist_GetMapPacksUsedByPlaylist for playlists of random official and unknown maps: the original's
    packs; for the unreleased ones the pack 0x100. And in the service's Zombies playlists no list is too long for the
    game, and each unreleased map is in two, for Solo Play and for Public Match."""
    original = ctx.original("Playlist_GetMapPacksUsedByPlaylist")
    enhanced = ctx.enhanced("Playlist_GetMapPacksUsedByPlaylist")
    va = {n: symbols.resolve(ctx.build, n)[0] for n in ("playlists", "playlistEntries")}
    rnd = random.Random(156)

    def packs(function, playlist, maps, base):
        def setup(w):
            w.write(va["playlists"] + 0x78 * playlist + 0x2C, struct.pack("<II", base, len(maps)))
            for i, name in enumerate(maps):
                w.ptr(va["playlistEntries"] + 0x28 * (base + i), w.cstr(name))
        return ctx.m.call(function, [playlist], "int", setup)[0]
    known = ["zm_transit", "zm_nuked", "zm_highrise", "zm_transit_dr", "zm_prison", "zm_buried", "zm_tomb",
             "mp_dockside", "zm_unknown", ""]
    for _ in range(60):
        maps, playlist, base = rnd.choices(known, k=rnd.randrange(5)), rnd.randrange(200), rnd.randrange(50)
        want = packs(original, playlist, maps, base)
        assert packs(enhanced, playlist, maps, base) == want, (maps, want)
        own = rnd.choices(UNRELEASED, k=2)
        assert packs(original, playlist, maps + own, base) == want | 2
        assert packs(enhanced, playlist, maps + own, base) == want | 0x100, (maps, own)
    assert packs(enhanced, 200, ["zm_moon"], 0) == packs(original, 200, ["zm_moon"], 0) == 0

    text = (symbols.ROOT / "enhanced/demonware/local_playlists.cpp").read_text()
    text = text[text.index("playlistsZm[]"):]
    blocks = [b.split("\n") for b in text.split("\n\n")]
    for word, room in (("supercategory", 32), ("category", 64)):        # P0158
        names = [b[0].split()[1] for b in blocks if b[0].startswith(word + " ")]
        assert len(names) == len(set(names)) <= room, (word, len(names))
    for m in UNRELEASED:        # one in Solo Play, one in Public Match, both for one player or more
        own = [b for b in blocks if b[0].startswith("playlist ") and "dlc 7" in b and
               "rule party_minplayers 1" in b and any(line.startswith(m + ",zclassic,") for line in b)]
        assert sorted("rule party_maxplayers 4" in b for b in own) == [False, True], m


CHECKS = [check_rows_as_the_original, check_dlc5_with_its_file, check_start_locations_from_the_table,
          check_listed_when_loaded, check_packs_of_a_playlist]
