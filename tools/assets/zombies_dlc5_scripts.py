#!/usr/bin/env python3
"""The loose scripts of the community PC port's Zombies maps, compiled into the maps (zombies_dlc5.py uses this).

In the port, Plutonium compiles the scripts in raw/scripts/zm and usermaps/<map>/scripts/zm as the map starts, runs
every main() and then, once the level has started, every init(). The game can do neither, so a converted map holds
them compiled (gsc.py), made for that map:

- scripts/zm/<script> as the port has them, less those that do nothing on this map;
- scripts/zm/<map>_port, which includes them all, and whose one function starts every main() and init(), each in a
  thread of its own and in the order of their names, as Plutonium does. The map's own script includes it. The function
  is marked autoexec, a mark of the game's own: it runs such functions of every loaded script right after the map's
  main() (Scr_LoadLevel, CScr_LoadLevel). So a main() runs later here than in the port. Theirs only replace
  functions, which is already done by then, and set a dvar;
- the functions that the scripts replace, led to the new ones where they are (gsc.edit). Where that is a script of
  patch_zm, the map gets a copy of it, which takes the original's place while the map is loaded (P0152);
- raw/maps/mp/..., scripts that take the place of the game's, on the maps with dogs, which is what they are for.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fastfile  # noqa: E402
import fastfile_encrypted  # noqa: E402
import gsc  # noqa: E402
import script_to_store as S  # noqa: E402

START = "port_scripts_start"
PATCH = "patch_zm.ff"
PACK = Path("mods", "dlc5", "mod_load.ff")


def exports(data):
    script = S.Script(data)
    return {script.text(name): count for _, _, name, count, _ in script.exports}


def scripts_of(source):
    """name -> x86 script, for the scripts in one of the port's fastfiles."""
    return S.in_zone(fastfile_encrypted.read_zone(source.read_bytes(), source.stem)["data"], 4)


def game_scripts(patch):
    with patch.open("rb") as file:
        return S.in_zone(bytes(fastfile.read_zone(file)[1]), 8)


def pack_edits(source, patch):
    """The pack's zone is loaded for every map. Where it has a script that patch_zm has too, it gets patch_zm's, so the
    game's own maps run as before; the nine maps get the pack's (MapScripts)."""
    game = game_scripts(patch)
    return {name: lambda _, name=name: game[name] for name in scripts_of(source) if name in game}


class MapScripts:
    """edits and added: what x86_to_store.convert takes, for the map whose x86 fastfile is `source`."""

    def __init__(self, port, name, source, patch):
        self.name = name
        self.own, self.game = scripts_of(source), game_scripts(patch)
        self.functions = {}
        includes, redirects, self.compiled = {}, {}, []
        pluto = port / "PLUTO_T6"
        self.added = {path: S.convert(data) for path, data in scripts_of(pluto / PACK).items() if path not in self.own}
        folders = [pluto / "raw" / "scripts" / "zm", pluto / "usermaps" / name / "scripts" / "zm"]
        self.replace(pluto / "raw")
        for kind, level in ((".gsc", f"maps/mp/{name}"), (".csc", f"clientscripts/mp/{name}")):
            loader = self.compile(kind, folders, redirects)
            if loader:
                includes[level + kind] = [loader]
        self.edits = {}
        for path in sorted(set(includes) | set(redirects)):
            self.edit(path, includes.get(path, []), redirects.get(path, {}))

    def resolve(self, kind):
        def has(file, function):
            path = file + kind
            if path not in self.functions:
                data = self.own.get(path) or self.game.get(path)
                self.functions[path] = exports(data) if data else {}
            return function in self.functions[path]
        return has

    def source(self, file, name):
        text = file.read_text(encoding="latin1")
        return gsc.compile_script(text, name, {"mapname": self.name}, self.resolve(file.suffix))

    def compile(self, kind, folders, redirects):
        """Compile the folders' scripts of a kind and what starts them; its name, or None if there are none."""
        files = sorted((f for folder in folders for f in folder.glob("*" + kind)), key=lambda f: f.name)
        starts = {"main": [], "init": []}
        for file in files:
            script = self.source(file, f"scripts/zm/{file.name}")
            for path, function, own in script.replaced:
                redirects.setdefault(path + kind, {})[function] = (f"scripts/zm/{file.stem}", own)
            does = {c.name for c in script.functions if c.name in starts and len(c.out) > len(EMPTY)}
            if not does and not script.replaced:
                continue
            for function in does:
                starts[function].append(f"scripts/zm/{file.stem}")
            self.added[script.name] = script.bytes()
            self.compiled.append(script.name)
        calls = "".join(f"\tlevel thread {file}::{function}();\n" for function in ("main", "init")
                        for file in starts[function])
        if not calls:
            return None
        name = f"scripts/zm/{self.name}_port"
        self.added[name + kind] = gsc.compile_script(f"{START}()\n{{\n{calls}}}\n", name + kind).bytes({START})
        return name

    def replace(self, raw):
        """raw/maps/mp/...: whole scripts of the game's, replaced on the maps with dogs."""
        if not any("dog" in path for path in self.own):
            return
        for file in sorted((raw / "maps").rglob("*.gsc")):
            path = file.relative_to(raw).as_posix()
            script = self.source(file, path)
            lost = set(exports(self.own.get(path) or self.game[path])) - {c.name for c in script.functions}
            if lost:
                raise gsc.CompileError(f"{path} has no {', '.join(sorted(lost))}, which the game's has")
            self.added[path] = script.bytes()
            self.compiled.append(path)

    def edit(self, path, includes, redirects):
        if path in self.own:
            self.edits[path] = lambda data: gsc.edit(data, includes, redirects)
        else:
            self.added[path] = gsc.edit(self.game[path], includes, redirects)


EMPTY = gsc.Code("", [], []).finish().out
