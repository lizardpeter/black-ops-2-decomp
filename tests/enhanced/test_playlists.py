"""P0158: room for 64 categories (Zombies: start locations) in the playlists, where the game has 32 (B0215).

The game's own reader, Playlist_ParsePlaylists, reads playlist files with the original's Com_BeginParseSession and with
what the enhanced one leaves, and the original's and the enhanced functions make the menus' lists from the result, for
several states of the player's map packs, tiers and locks. From a file with up to 32 categories both give the same
lists, but for the supercategories' indices, 32 higher. The local service's own file, with 37, gives them all, each with what
the file says; the original's list can't. Every category's rules are the file's, so the text isn't written over."""
import random
import re
import struct

import symbols

from unicorn import x86_const as x86

BUILDS = ["t6zm_msstore"]
PATCH = "P0158"
ROW, FIRST = 0x70, 32
RCX, RDX, R8, R9, RAX = (getattr(x86, "UC_X86_REG_" + r) for r in ("RCX", "RDX", "R8", "R9", "RAX"))
CONTROLLER = 0


def service_text():
    text = (symbols.ROOT / "enhanced/demonware/local_playlists.cpp").read_text()
    text = text[text.index("playlistsZm[] = R\"(") + len("playlistsZm[] = R\"("):]
    return re.sub(r"(?m)^setdvar .*\n", "", text[:text.index(")\";")])      # the settings go to other code


def blocks(text, word):
    """{id: [lines]} of the file's blocks of a kind."""
    found = {}
    for block in text.split("\n\n"):
        lines = block.strip("\n").split("\n")
        if lines[0].startswith(word + " "):
            found[lines[0].split()[1]] = lines[1:]
    return found


def value(lines, word):
    line = next((x for x in lines if x.startswith(word + " ")), None)
    return None if line is None else re.sub(r"^\w+ (english )?", "", line).strip('"')


def without(text, categories):
    """The file without some categories and their playlists."""
    keep = []
    for block in text.split("\n\n"):
        lines = block.strip("\n").split("\n")
        if lines[0].startswith("category ") and lines[0].split()[1] in categories:
            continue
        if lines[0].startswith("playlist ") and value(lines, "category") in categories:
            continue
        keep.append(block)
    return "\n\n".join(keep)


def address(ctx, name):
    return symbols.resolve(ctx.build, name)[0]


def parse(ctx, text, enhanced):
    """What the game's reader wrote."""
    ctx.imports({"api-ms-win-crt-string-l1-1-0.dll!tolower":
                 (lambda _, mu: mu.reg_write(RAX, ord(chr(mu.reg_read(RCX) & 0x7F).lower())), 1)})
    session = address(ctx, "?Com_GetParseThreadInfo@@YAPEAUStoreParseThreadInfo@@XZ")
    begin = address(ctx, "?Com_BeginParseSession@@YAXPEBD@Z")
    state, writes = {}, {}

    def setup(w):
        state["info"] = w.alloc(bytes(0x4408))
    fakes = {session: lambda mu: state["info"]}
    if enhanced:
        # what the replacement writes, for the reader to find when it calls the original
        opened = ctx.m.call(ctx.enhanced("Com_BeginParseSession"), [b"playlists\0"], "void", setup, fakes)
        assert not isinstance(opened[0], str), opened[0]
        writes = {a: d for a, d in opened[2].items() if a < ctx.recon.base}
        info = bytes(ctx.m.mu.mem_read(state["info"], 0x4408))

        def opens(mu):
            for a, d in writes.items():
                for i, old in enumerate(bytes(mu.mem_read(a, len(d)))):
                    ctx.m._journal.setdefault(a + i, bytes([old]))      # as if the function called had written it
                mu.mem_write(a, d)
            mu.mem_write(state["info"], info)
            return 0
        fakes[begin] = opens
    errors = []
    fakes[address(ctx, "Com_Error")] = lambda mu: errors.append(ctx.m.read_cstr(mu.reg_read(RDX))) or 0
    got = ctx.m.call(ctx.original("Playlist_ParsePlaylists"), [text.encode() + b"\0"], "void", setup, fakes,
                     limit=400_000_000)
    assert not isinstance(got[0], str) and not errors, (got[0], errors)
    return got[2]


def menu(ctx, name, args, world, state):
    """The table a list function fills, as Python values, and the other calls it makes."""
    tables, calls = {1: {}}, []
    s = {}
    m = ctx.m

    def text(mu, register):
        return m.read_cstr(mu.reg_read(register)).decode("latin-1")

    def top(mu):
        return struct.unpack("<Q", mu.mem_read(s["s"] + 0x48, 8))[0]

    def read(mu, n):
        """The nth value from the top."""
        tag, _, bits = struct.unpack("<IIQ", mu.mem_read(top(mu) - 16 * n, 16))
        if tag == 0:
            return None
        if tag == 1:
            return bool(bits & 0xFFFFFFFF)
        if tag == 2:
            return ("icon", bits)
        if tag == 3:
            return struct.unpack("<f", struct.pack("<I", bits & 0xFFFFFFFF))[0]
        return s["strings"][bits] if tag == 4 else tables[bits]

    def pop(mu, n):
        mu.mem_write(s["s"] + 0x48, struct.pack("<Q", top(mu) - 16 * n))

    def new_table(mu):
        tables[len(tables) + 1] = {}
        return len(tables)

    def push_string(mu):
        data = bytes(mu.mem_read(mu.reg_read(RDX), mu.reg_read(R8))).decode("latin-1")
        s["strings"].append(data)
        mu.mem_write(top(mu), struct.pack("<IIQ", 4, 0, len(s["strings"]) - 1))
        pop(mu, -1)
        return 0

    def set_field(mu):
        assert mu.reg_read(RCX) == s["s"] and mu.reg_read(RDX) & 0xFFFFFFFF == 0xFFFFFFFE
        read(mu, 2)[text(mu, R8)] = read(mu, 1)
        pop(mu, 1)
        return 0

    def set_table(mu):
        assert mu.reg_read(RDX) & 0xFFFFFFFF == 0xFFFFFFFD
        read(mu, 3)[read(mu, 2)] = read(mu, 1)
        pop(mu, 2)
        s["left"] = (top(mu) - struct.unpack("<Q", mu.mem_read(s["s"] + 0x50, 8))[0]) // 16
        return 0

    def format_string(mu):
        dest, size, form = mu.reg_read(RCX), mu.reg_read(RDX) & 0xFFFFFFFF, text(mu, R8)
        data = (form % text(mu, R9)).encode("latin-1")[:size - 1]
        mu.mem_write(dest, data + b"\0")
        return len(data)

    def strings(prefix):
        def call(mu):
            calls.append((prefix, text(mu, RCX)))
            return s["cstr"][prefix + text(mu, RCX)]
        return call

    def print_number(mu):
        mu.mem_write(mu.reg_read(RCX), (text(mu, RDX) % (mu.reg_read(R8) & 0xFFFFFFFF)).encode() + b"\0")
        return 0

    def same(mu):
        assert text(mu, RCX) == "%s"
        return mu.reg_read(RDX)

    def replace(mu):
        count, first = struct.unpack("<IxxxxQ", mu.mem_read(mu.reg_read(RDX), 16))
        assert count == 1 and not any(mu.mem_read(mu.reg_read(RDX) + 16, 64))
        mu.mem_write(mu.reg_read(R8), text(mu, RCX).encode() + b"<" + m.read_cstr(first) + b">\0")
        return 0

    def playlists(mu):
        assert mu.reg_read(RDX) == s["s"]
        read(mu, 1)["of"] = mu.reg_read(RCX) & 0xFFFFFFFF
        return 0

    def lock(mu):
        calls.append(("lock", mu.reg_read(RCX) & 0xFFFFFFFF))
        return state["locks"][(mu.reg_read(RDX) & 0xFFFFFFFF) % len(state["locks"])]

    def setup(w):
        for a, d in world.items():
            w.write(a, d)
        stack = w.alloc(bytes(0x1000))
        s["s"], s["strings"] = w.alloc(bytes(0x100)), []
        w.write(stack, struct.pack("<IIQ", 5, 0, 1))
        w.u64(s["s"] + 0x48, stack + 16)
        w.u64(s["s"] + 0x50, stack)
        w.u64(address(ctx, "LUI_luaVM"), s["s"])
        w.u8(address(ctx, "s_playlistsReady"), state["ready"])
        w.u32(address(ctx, "store_sessionModeFlags"), state["mode"])
        w.u32(address(ctx, "s_contentPacksExtra"), state["extra"])
        for i, (flag, kind, installed, owned) in enumerate(state["packs"]):
            row = address(ctx, "s_contentPacks") + 0x11C * i
            w.write(row, struct.pack("<I", flag))
            w.write(row + 0x114, struct.pack("<IBB", kind, installed, owned))
        w.u32(address(ctx, "s_userTiers") + 0x1170 * CONTROLLER, state["tier"])
        client = address(ctx, "store_uiRefresh_controllerTable")
        w.write(client, struct.pack("<III", 1, 0, CONTROLLER))
        w.u32(address(ctx, "store_uiRefresh_primaryClient"), 0)
        s["cstr"] = {"~" + r: w.cstr("text of " + r) for r in (
            "MP_PLAYLIST_MAPS_NOT_ENABLED", "MPUI_PLAYLIST_REQUIRES_DLC", "CLASS_PRESTIGE_UNLOCK_DESC",
            "UIPLS_PLAYLIST_NOTVISIBLE_DESC")}
        s["level"] = w.cstr("until a level")
    fakes = ctx.hooks({
        "lua_newtableobject": new_table, "hksi_lua_pushlstring": push_string, "lua_setfield": set_field,
        "lua_settable": set_table, "UI_SafeTranslateString": strings("~"),
        "UI_ReplaceConversions": replace, "Playlist_PushPlaylists": playlists, "Playlist_GetCategoryLockState": lock,
        "Playlist_GetUnlockLevelText": lambda mu: calls.append(("level", mu.reg_read(RDX))) or s["level"],
        "Playlist_GetPlayerCount": lambda mu: (mu.reg_read(RCX) & 0xFFFFFFFF) + 1,
        "Material_RegisterHandle": lambda mu: calls.append((text(mu, RCX), mu.reg_read(RDX) & 0xFFFFFFFF,
                                                            mu.reg_read(R9) & 0xFFFFFFFF)) or 0x777,
        "UI_OpenErrorPopup": lambda mu: calls.append(("popup", text(mu, RDX))) or 0,
        "Party_GetMapPacks": lambda mu: state["party"], "sprintf": print_number, "va": same})
    fakes[address(ctx, "?Com_sprintf@@YAHPEADHPEBDZZ")] = format_string
    function = ctx.enhanced(name) if state["enhanced"] else ctx.original(name)
    slots = [("int", args[0])] if args else []
    # the state's address is only known in setup, which always allocates the same way
    m.call(function, [], "void", lambda w: (setup(w), m.end_call()), None, None, {}, limit=1)
    got = m.call(function, slots + [("int", s["s"])], "void", setup, fakes, limit=50_000_000)
    assert not isinstance(got[0], str), got[0]
    assert not tables[1] or s["left"] == 1      # the table alone is left on the stack
    return tables[1], calls


def moved(lists):
    """The original's lists with the supercategories' indices where the enhanced build has them."""
    supers, categories = lists
    table, calls = supers
    return ({k: dict(v, index=v["index"] + FIRST) for k, v in table.items()}, calls), categories


def states(rnd, n):
    yield dict(locks=[0], ready=1, mode=0, extra=0, packs=[(0x1FC, 0, 1, 1)], tier=1, party=0xFFFF)
    for _ in range(n):
        yield dict(locks=[rnd.randrange(12) for _ in range(7)], ready=rnd.random() < .8, mode=rnd.choice((0, 2, 4, 6)),
                   extra=rnd.choice((0, 0, 0x100)), tier=rnd.randrange(4), party=rnd.choice((0, 0x1FE, 0xFF)),
                   packs=[(rnd.choice((1, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100)), rnd.randrange(3), rnd.random() < .8,
                           rnd.random() < .8) for _ in range(rnd.randrange(12))])


def lists(ctx, world, state, enhanced, supercategory=-1):
    state = dict(state, enhanced=enhanced)
    if supercategory != -1 and enhanced:
        supercategory += FIRST
    return (menu(ctx, "Playlist_PushSupercategories", [], world, state),
            menu(ctx, "Playlist_PushCategories", [supercategory & 0xFFFFFFFF], world, state))


def difference(got, want):
    for (a, calls), (b, others) in zip(got, want):
        for k in sorted(set(a) | set(b)):
            if a.get(k) != b.get(k):
                return k, a.get(k), b.get(k)
        if calls != others:
            return calls, others


def check_files_the_original_has_room_for(ctx):
    rnd = random.Random(158)
    text = service_text()
    names = list(blocks(text, "category"))
    # what the service's file doesn't use, for the menus to show
    more = "\nicon menu_icon\nminusertier 2\nunlockPLevel 3\ndirecttostoreifmissingdlc \"title\" \"text\"\n"
    for turn in range(3):
        file = without(text, rnd.sample(names, len(names) - 32 + turn * 9))
        file = re.sub(r"(?m)^(category (\w+))$", lambda m: m[1] if rnd.random() < .7 else m[1] + "@", file)
        file = re.sub(r"(?m)@\n(supercategory \w+)\n", lambda m: "\n" + m[1] + more, file).replace("@", "")
        before, after = parse(ctx, file, False), parse(ctx, file, True)
        for state in states(rnd, 12):
            one = rnd.randrange(FIRST)
            for of in (-1, one):
                want = moved(lists(ctx, before, state, False, of))
                got = lists(ctx, after, state, True, of)
                assert got == want, (turn, state, of, difference(got, want))
        assert len(menu(ctx, "Playlist_PushCategories", [0xFFFFFFFF], before, dict(
            locks=[0], ready=1, mode=0, extra=0x1FF, packs=[], tier=1, party=0, enhanced=False))[0]) == 32 - 9 * turn


def check_the_services_file(ctx):
    text = service_text()
    categories, supers = blocks(text, "category"), blocks(text, "supercategory")
    assert len(categories) == 37 and not set(categories) & set(supers)
    world = parse(ctx, text, True)
    everything = dict(locks=[0], ready=1, mode=0, extra=0x1FF, packs=[], tier=1, party=0xFFFF)
    (supertable, _), (table, _) = lists(ctx, world, everything, True)
    index = {}
    assert len(supertable) == len(supers) and len(table) == len(categories)
    for (name, lines), row in zip(supers.items(), supertable.values()):
        # its description isn't kept: the reader puts it with the last category's as the server's does
        assert (row["loadName"], row["name"], row["filter"]) == (
            name, f"\x15{value(lines, 'name')}\x14", value(lines, "filter"))
        index[name] = int(row["index"])
    for (name, lines), row in zip(categories.items(), table.values()):
        assert (row["ref"], row["name"], row["description"], row["filter"], row["locked"]) == (
            name, f"\x15{value(lines, 'name')}\x14", f"\x15{value(lines, 'description')}\x14", value(lines, "filter"),
            False), (name, row)
        own = lists(ctx, world, everything, True, index[value(lines, "supercategory")] - FIRST)[1][0]
        assert name in [r["ref"] for r in own.values()] and all(
            value(categories[r["ref"]], "supercategory") == value(lines, "supercategory") for r in own.values()), name
    # without the pack, the released maps only
    released = dict(everything, extra=0xFF)
    assert len(lists(ctx, world, released, True)[1][0]) == 37 - 18
    # the original has no room: the supercategories' first rows are written over
    assert lists(ctx, parse(ctx, text, False), everything, False) != (supertable, table)
    # each playlist's rules, as the file has them
    rows, memory = address(ctx, "playlists"), {a + i: b for a, d in world.items() for i, b in enumerate(d)}

    def written(at, n):
        return bytes(memory.get(a, 0) for a in range(at, at + n))
    for n, lines in blocks(text, "playlist").items():
        at, rules = struct.unpack("<Q", written(rows + 0x78 * int(n) + 0x20, 8))[0], b""
        while (byte := written(at + len(rules), 1)) != b"\0":
            rules += byte
        assert rules.decode() == "".join(x[5:] + ";" for x in lines if x.startswith("rule ")), (n, rules)


def check_other_parse_sessions_are_the_originals(ctx):
    session = address(ctx, "?Com_GetParseThreadInfo@@YAPEAUStoreParseThreadInfo@@XZ")
    rnd = random.Random(1580)
    junk = bytes(rnd.randrange(1, 256) for _ in range(0x4400))
    for depth in (0, 1, 7, 14, 15):
        results = []
        for function in (ctx.original("Com_BeginParseSession"), ctx.enhanced("Com_BeginParseSession")):
            at, errors = {}, []

            def setup(w):
                at["info"] = w.alloc(junk + struct.pack("<I", depth) + bytes(0x500))
            state = []

            def error(mu):
                errors.append((mu.reg_read(RCX) & 0xFFFFFFFF, ctx.m.read_cstr(mu.reg_read(RDX)),
                               ctx.m.read_cstr(mu.reg_read(R8))))
                ctx.m.end_call()        # it doesn't return
            fakes = {session: lambda mu: at["info"], address(ctx, "Com_Error"): error}
            got = ctx.m.call(function, [b"maps/mp/a.csv\0"], "void", setup, fakes)
            assert isinstance(got[0], str) == (depth == 15) or errors, got[0]
            info = bytes(ctx.m.mu.mem_read(at["info"], 0x4900))
            for a, d in got[2].items():
                assert a >= ctx.recon.base, hex(a)      # nothing in the exe's data
            # the empty strings are each build's own
            for i in range(16):
                for field in (0x410, 0x418, 0x420):
                    pointer = struct.unpack_from("<Q", info, 0x440 * i + field)[0]
                    if i == depth + 1:
                        assert ctx.m.read_cstr(pointer) == b""
                        info = info[:0x440 * i + field] + bytes(8) + info[0x440 * i + field + 8:]
            results.append((info, errors, state))
        assert results[0] == results[1], depth


CHECKS = [check_other_parse_sessions_are_the_originals, check_files_the_original_has_room_for, check_the_services_file]
