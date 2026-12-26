"""P0185 to P0188: Zombies for up to eight players in one team (Store ZM).

- P0185, the scripts' own limit: in a script with the place the limit is at, exactly once, the number becomes
  com_maxclients, and 4 again in a match for four; with no such place or two nothing changes, nor in any other script.
  And the playlists: each "8 Players" one is the four-player playlist of the same name with other numbers.
- P0186, PlayerCmd_spawn against the original: the same spawn for up to four, and on a free place. On an occupied one,
  the first free place around it that a trace reaches and that has a floor; the same place when there is none.
- P0187, the served Lua in Lua 5.1: eight rows and eight different colors, the first four the game's own, and the
  scoreboard's colors as the original gives them in Grief.
- P0188, places on the maps with places for four: the map's text gets four more entities, each a copy of one of its own
  with the next number and moved; the same text again on a restart; the original's in a match for four, on other maps
  and on a map without one of the places. The scripts' fours that count the places become eights, no other byte.
"""
import math
import random
import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

import symbols
import test_lui_options as lui
from harness import SCRATCH

from unicorn import x86_const as x86

BUILDS = ["t6zm_msstore"]
PATCH = "P0185"
HEAP = "api-ms-win-crt-heap-l1-1-0.dll!"
LIMIT = bytes.fromhex("1701aabb04042700280d")
RCX, RDX, R8 = (getattr(x86, "UC_X86_REG_" + r) for r in ("RCX", "RDX", "R8"))
ENTITY = 0x368
TREE = SCRATCH + 0x80000    # behind what the harness hands out
TEXT = TREE + 0x8000   # what malloc gives


def most(ctx, w, players):
    dvar = w.alloc(bytes(0x60))
    w.u32(dvar + 0x18, 6)
    w.u32(dvar + 0x20, players)
    w.ptr(symbols.resolve(ctx.build, "com_maxclients")[0], dvar)


def script(ctx, name, code, players):
    """The code after the script was looked up in a match for so many."""
    def setup(w):
        most(ctx, w, players)
        w.m.mu.mem_write(TREE, struct.pack("<QiiQ", w.cstr(name), len(code), 0, TREE + 0x20))
        w.m.mu.mem_write(TREE + 0x20, code)
    got = ctx.m.call(ctx.enhanced("ZombiesPlayers_Script"), [name.encode() + b"\0", TREE], "void", setup)
    assert not isinstance(got[0], str), got[0]
    return bytes(ctx.m.mu.mem_read(TREE + 0x20, len(code)))


def filler(rnd, n):
    return bytes(rnd.choice((0x10, 0x20, 0x33, 0x51, 0x99, 0xF0)) for _ in range(n))


def check_scripts_limit(ctx):
    rnd = random.Random(185)
    name = "maps/mp/zombies/_zm.gsc"
    for players in (1, 2, 4, 5, 8, 12, 18):
        a, b = filler(rnd, 300), filler(rnd, 77)
        want = LIMIT[:5] + bytes([max(players, 4)]) + LIMIT[6:]
        assert script(ctx, name, a + LIMIT + b, players) == a + want + b, players
        once = a + LIMIT[:5] + b"\x08" + LIMIT[6:] + b      # a match for eight before
        assert script(ctx, name, once, players) == a + want + b, players
        for code in (a + b, a + LIMIT + LIMIT + b, a + LIMIT[:5] + b"\x02" + LIMIT[6:] + b, a + LIMIT[:-1]):
            assert script(ctx, name, code, players) == code
        assert script(ctx, "maps/mp/zombies/_zm_utility.gsc", a + LIMIT + b, players) == a + LIMIT + b


def check_scripts_places(ctx):
    """Through one match after another, with the script left in memory as the match before had it."""
    rnd = random.Random(188)
    less, more, random_end, other = b"\x48\x3b", b"\x4b\x3b", b"\x03\x2e", b"\x2b\x2d"
    scripts = {"maps/mp/zm_theater_teleporter.gsc": [less] * 3 + [more] * 2 + [random_end],
               "maps/mp/zm_factory_teleporter.gsc": [less] * 3 + [more],
               "maps/mp/zm_cosmodrome_lander.gsc": [less] * 3}

    def code(uses, number):
        r = random.Random(1)
        # the script's own 4 that counts something else, and its own 8 that is compared the same way (Ascension's)
        return b"".join(filler(r, 9) + b"\x04" + bytes([4 if u == other else number]) + u for u in uses) + \
            filler(r, 5) + b"\x04\x08" + less + filler(r, 9)

    def matches(name, text, sizes):
        """The script after each match: what the game keeps in its memory goes from one call to the next."""
        keep, out = {}, []
        for players in sizes:
            def setup(w):
                most(ctx, w, players)
                for a, d in keep.items():
                    w.write(a, d)
                w.m.mu.mem_write(TREE, struct.pack("<QiiQ", w.cstr(name), len(text), 0, TREE + 0x20))
                w.m.mu.mem_write(TREE + 0x20, text)
            got = ctx.m.call(ctx.enhanced("ZombiesPlayers_Script"), [name.encode() + b"\0", TREE], "void", setup)
            assert not isinstance(got[0], str), got[0]
            text = bytes(ctx.m.mu.mem_read(TREE + 0x20, len(text)))
            keep.update(got[2])
            out.append(text)
        return out
    for name, uses in scripts.items():
        rnd.shuffle(uses)
        uses.insert(2, other)
        four, eight = code(uses, 4), code(uses, 8)
        assert matches(name, four, (4, 8, 8, 4, 8, 4, 1)) == [four, eight, eight, four, eight, four, four]
        assert script(ctx, "maps/mp/zm_moon_teleporter.gsc", four, 8) == four
        fewer = code([u for i, u in enumerate(uses) if i != uses.index(less)], 4)      # another version of the script
        assert script(ctx, name, fewer, 8).count(b"\x04\x04" + less) == 2


MAPS = {"zm_theater": ["teleport_room_", "projroom_teleport_player", "ee_teleport_player", "theater_teleport_player"],
        "zm_factory": ["teleport_room_", "origin_teleport_player_"], "zm_cosmodrome": ["zipline_spots"]}


def entity(**keys):
    return "{\n" + "".join(f'"{k}" "{v}"\n' for k, v in keys.items()) + "}"


def map_text(rnd, name):
    out = [entity(classname="worldspawn", message="{ not a brace }".replace("{", "(").replace("}", ")"))]
    for group in MAPS.get(name, MAPS["zm_theater"]):
        for i in range(4):
            origin = f"{rnd.randrange(-3000, 3000) / 10:g} {rnd.randrange(-3000, 3000)} {rnd.randrange(99)}.5"
            keys = {"classname": "script_origin", "origin": origin, "angles": "0 90 0"}
            keys |= {"script_noteworthy": group, "targetname": "auto9"} if group == "zipline_spots" else \
                {"targetname": f"{group}{i}"}
            keys = dict(rnd.sample(list(keys.items()), len(keys)))
            out.append(entity(**keys))
        out.append(entity(classname="script_origin", targetname=group + "x", origin="1 2 3"))
        out.append(entity(classname="script_origin", targetname="other_" + group + "1", origin="1 2 3"))
    out[1:] = rnd.sample(out[1:], len(out) - 1)
    return "\n".join(out) + "\n"


def entities(text):
    return [dict(re.findall(r'"([^"]*)" "([^"]*)"', b)) for b in re.findall(r"\{[^}]*\}", text)]


def start(ctx, name, text, players, before=None, fail=False):
    """The map's text after a map start, and what the next start of the same map finds (`before`)."""
    heap = []

    def malloc(_, mu):
        assert mu.reg_read(RCX) < 0x10000
        heap.append("malloc")
        mu.reg_write(x86.UC_X86_REG_RAX, 0 if fail else TEXT)

    def release(_, mu):
        if mu.reg_read(RCX):
            assert mu.reg_read(RCX) == TEXT
            heap.append("free")

    def memcmp(_, mu):
        a, b = (bytes(mu.mem_read(mu.reg_read(r), mu.reg_read(R8))) for r in (RCX, RDX))
        mu.reg_write(x86.UC_X86_REG_RAX, ((a > b) - (a < b)) & 0xFFFFFFFF)

    def atof(m, mu):
        number = re.match(r" *(-?[\d.]+)", m.read_cstr(mu.reg_read(RCX)).decode())
        mu.reg_write(x86.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", float(number[1])))[0])

    def sprintf(mu):
        stack = struct.unpack("<2d", mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 0x28, 16))
        first = struct.unpack("<d", struct.pack("<Q", mu.reg_read(x86.UC_X86_REG_R9)))
        out = ctx.m.read_cstr(mu.reg_read(R8)).decode() % (*first, *stack)
        ctx.m._emulated_write(mu.reg_read(RCX), out.encode() + b"\0")
        return len(out)
    ctx.imports({HEAP + "malloc": (malloc, 1), HEAP + "free": (release, 1),
                 "vcruntime140.dll!memcmp": (memcmp, 3), "api-ms-win-crt-convert-l1-1-0.dll!atof": (atof, 1)})
    ents, own = TREE, TREE + 0x100
    mem = ctx.m.mu
    changed, state = before or ("", {})

    def setup(w):
        most(ctx, w, players)
        for a, d in state.items():
            w.write(a, d)
        mem.mem_write(TREE + 0x40, f"maps/mp/{name}.d3dbsp".encode() + b"\0")
        mem.mem_write(own, text.encode() + b"\0")
        mem.mem_write(TEXT, changed.encode() + b"\0")
        mem.mem_write(ents, struct.pack("<QQi", TREE + 0x40, TEXT if changed else own, len(changed or text) + 1))
        w.ptr(symbols.resolve(ctx.build, "cm")[0] + 0x148, ents)
    got = ctx.m.call(ctx.enhanced("ZombiesPlayers_MapStart"), [], "void", setup, ctx.hooks({"Com_sprintf": sprintf}))
    assert not isinstance(got[0], str), got[0]
    _, now, chars = struct.unpack("<QQi", mem.mem_read(ents, 20))
    after = bytes(mem.mem_read(now, 0x8000)).split(b"\0")[0].decode()
    assert chars == len(after) + 1 and now == (own if after == text else TEXT), (chars, len(after), now)
    if changed:
        assert heap == (["free"] if players <= 4 else ["free", "malloc"]), heap
    return after, (after if now == TEXT else "", {**state, **got[2]})


def check_places(ctx):
    rnd = random.Random(1880)
    for name in list(MAPS) + ["zm_moon", "zm_theater2"]:
        for _ in range(20):
            text = map_text(rnd, name)
            assert start(ctx, name, text, 4)[0] == text
            after, state = start(ctx, name, text, 8)
            if name not in MAPS:
                assert after == text
                continue
            assert start(ctx, name, text, 8, state)[0] == after     # the map again
            assert start(ctx, name, text, 4, state)[0] == text
            if _ == 0:
                assert start(ctx, name, text, 8, state, fail=True)[0] == text
            assert after.startswith(text)
            old, new = entities(text), entities(after[len(text):])
            assert len(new) == 4 * len(MAPS[name])
            for group in MAPS[name]:
                spots = []
                numbered = group != "zipline_spots"
                key = "targetname" if numbered else "script_noteworthy"
                own = [e for e in old if re.fullmatch(group + (r"\d" if numbered else ""), e.get(key, ""))]
                added = [e for e in new if e[key].startswith(group)]
                assert len(own) == len(added) == 4
                for a, b in zip(own, added):
                    assert list(a) == list(b) and {k: v for k, v in a.items() if k not in ("origin", key)} == \
                        {k: v for k, v in b.items() if k not in ("origin", key)}
                    assert b[key] == (group + str(int(a[key][-1]) + 4) if numbered else group)
                    p, q = ([float(x) for x in e["origin"].split()] for e in (a, b))
                    assert p[2] == q[2] and 31 <= math.dist(p, q) <= 64.01, (p, q)
                    spots.append(q)
            broken = text.replace('"' + MAPS[name][-1] + ("2" if name != "zm_cosmodrome" else "") + '"', '"gone"', 1)
            assert start(ctx, name, broken, 8)[0] == broken


def check_spawn(ctx):
    rnd = random.Random(186)
    va = {n: symbols.resolve(ctx.build, n)[0] for n in ("level", "com_maxclients")}
    around = [(1, 0), (0, 1), (-1, 0), (0, -1)] + [(x * math.sqrt(.5), y * math.sqrt(.5))
                                                    for x, y in ((1, 1), (-1, 1), (-1, -1), (1, -1))]
    moved = 0
    for case in range(400):
        players = rnd.choice((4, 8, 8, 8))
        place = (rnd.randrange(-900, 900), rnd.randrange(-900, 900), rnd.randrange(100))
        others = [tuple(c + rnd.choice((0, 0, 20, 40, -40, 80)) for c in place[:2]) + (place[2],)
                  for _ in range(rnd.randrange(players))]
        blocked, holes = rnd.sample(range(24), rnd.choice((0, 4, 12, 24))), rnd.sample(range(24), rnd.choice((0, 5)))
        spots = [(place[0] + d * x, place[1] + d * y) for d in (40, 80, 120) for x, y in around]

        def nearest(x, y):
            return min(range(24), key=lambda i: math.dist(spots[i], (x, y)))
        state = {}

        def setup(w):
            most(ctx, w, players)
            state["ents"] = w.alloc(bytes(ENTITY * 18))
            w.ptr(va["level"] + 8, state["ents"])
            for i, o in enumerate(others):
                e = state["ents"] + ENTITY * (i + 1)
                w.write(e + 0x134, struct.pack("<3f", *o))
                w.ptr(e + 0x158, 0x1234)
                w.u8(e + 0xFB, 1)
                w.u32(e + 0x1C4, 100)
        spawned = []

        def vector(mu):
            which = mu.reg_read(RDX) & 0xFFFFFFFF
            ctx.m._emulated_write(mu.reg_read(R8), struct.pack("<3f", *(place if which == 0 else (1, 2, 3))))

        def trace(mu):
            a, b = (struct.unpack("<3f", mu.mem_read(p, 12)) for p in (mu.reg_read(RDX), struct.unpack(
                "<Q", mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 0x28, 8))[0]))
            down = b[2] < a[2]
            at = nearest(*b[:2])
            hit = at not in holes if down else at in blocked
            ctx.m._emulated_write(mu.reg_read(RCX) + 0x10, struct.pack("<f", .5 if hit else 1.0))

        def spawn(mu):
            spawned.append([struct.unpack("<3f", mu.mem_read(mu.reg_read(r), 12)) for r in (RDX, R8)])
        got = ctx.m.call(ctx.enhanced("PlayerCmd_spawn"), [0], "void", setup, ctx.hooks({
            "GetPlayerEntity": lambda mu: state["ents"], "Scr_GetVector": vector, "SV_Trace": trace,
            "ClientSpawn": spawn}))
        assert not isinstance(got[0], str), got[0]
        assert len(spawned) == 1 and spawned[0][1] == (1, 2, 3)

        def taken(x, y):
            return any(abs(o[0] - x) < 32 and abs(o[1] - y) < 32 for o in others)
        want = place[:2]
        if players > 4 and taken(*want):
            free = [i for i in range(24) if not taken(*spots[i]) and i not in blocked and i not in holes]
            want = spots[free[0]] if free else want
        assert math.dist(spawned[0][0], (*want, place[2])) < .01, (case, spawned, want)
        moved += want != place[:2]
    assert moved > 60, moved


def check_playlists(ctx):
    text = (symbols.ROOT / "enhanced/demonware/local_playlists.cpp").read_text()
    text = text[text.index("playlistsZm[] = R\"("):]
    lists = [b.strip("\n").split("\n") for b in text[:text.index(")\";")].split("\n\n") if b.startswith("playlist ")]
    assert len({b[0] for b in lists}) == len(lists)
    eight = [b for b in lists if ", 8 Players\"" in b[1]]
    others = {"\n".join(b[1:2] + b[3:]) for b in lists if b not in eight}
    maps, short = [], {"Nacht": "Nacht der Untoten", "Kino": "Kino der Toten"}
    for b in eight:
        name = re.search(r'"(.*), 8 Players"', b[1])[1]
        assert len(name) <= 13, name      # the menu wraps longer ones into the description
        assert "maxparty 8" in b and "rule party_maxplayers 8" in b
        assert not any("party_minplayers" in line for line in b)
        four = "\n".join(b[1:2] + b[3:]).replace(name + ", 8 Players", short.get(name, name)) \
            .replace("maxparty 8", "maxparty 4").replace("party_maxplayers 8", "party_maxplayers 4")
        assert four in others or four.replace("maxplayers 4", "maxplayers 4\nrule party_minplayers 1") in others, b
        maps.append(b[-1].split(",")[0])
    assert len(eight) == 16 and not {"zm_prison", "zm_tomb"} & set(maps), maps
    for b in lists:     # every other list with one team is for four
        if b not in eight and any(re.match(r"zm_\w+,(zclassic|zstandard),", line) for line in b):
            assert "rule party_maxplayers 4" in b or "rule party_maxplayers 1" in b, b


HARNESS = r"""
local mode = "zclassic"
RegisterMaterial = function(name) return name end
UIExpression = { DvarString = function(_, dvar) return dvar == "ui_gametype" and mode or "" end }
Engine = {}
CoD = { Zombie = { GAMETYPE_ZGRIEF = "zgrief", PlayerColors = {
  { r = 1, g = 1, b = 1, a = 1 }, { r = .486, g = .812, b = .933, a = 1 }, { r = .965, g = .792, b = .314, a = 1 },
  { r = .514, g = .925, b = .533, a = 1 } } }, CompetitiveScoreboard = { TeamPlayerCount = 4 },
  ScoreboardRow = { GetRowTextColor = function(i) return "original", i end } }
function require() end
local own = { unpack(CoD.Zombie.PlayerColors) }
for _ = 1, 2 do assert(loadfile(arg[1]))() end
local colors = CoD.Zombie.PlayerColors
assert(CoD.CompetitiveScoreboard.TeamPlayerCount == 8 and #colors == 8)
local seen = {}
for i = 1, 16 do
  local c = colors[(i - 1) % 8 + 1]
  if i <= 4 then assert(c == own[i]) end
  local r, g, b = CoD.ScoreboardRow.GetRowTextColor(i)
  assert(r == c.r and g == c.g and b == c.b and c.a == 1)
  local key = r .. "," .. g .. "," .. b
  assert(seen[key] == nil or seen[key] == i - 8)
  seen[key] = i
end
mode = "zgrief"
local a, b = CoD.ScoreboardRow.GetRowTextColor(6)
assert(a == "original" and b == 6)
CoD = { Zombie = {} }  -- without the game's scripts there is nothing to change
assert(loadfile(arg[1]))()
print("done")
"""


def check_scores_of_eight(ctx):
    ctx.imports(lui.lf.IMPORTS)
    _, text = lui.served(ctx)
    lua = next((p for p in map(shutil.which, ("lua5.1", "luajit", "lua")) if p), None)
    assert lua, "no Lua 5.1"
    with tempfile.TemporaryDirectory() as d:
        (Path(d) / "served.lua").write_text(text)
        (Path(d) / "harness.lua").write_text(HARNESS)
        run = subprocess.run([lua, "harness.lua", "served.lua"], cwd=d, capture_output=True, text=True)
    assert run.returncode == 0 and run.stdout == "done\n", run.stderr


CHECKS = [check_scripts_limit, check_scripts_places, check_places, check_spawn, check_playlists, check_scores_of_eight]
