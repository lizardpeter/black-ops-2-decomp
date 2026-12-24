"""P0162: the message of the day shows no endless loading spinner where there is no picture (B0166, Store MP and ZM). The
served Lua (test_lui_options.py) is run by Lua 5.1 against a stand-in for the menu's script, whose DescriptorsDone does
what ui_mp/t6/menus/motd.lua's does: for each of the message's and the banner's pictures that has an element and a
name, it shows the element and starts the download of the name's file ID.

- a listed picture is shown and downloaded as before;
- one with no name, or a name that isn't listed, stays hidden and starts no download;
- the menus without a MOTD script load.
"""
import shutil
import subprocess
import tempfile
from pathlib import Path

import test_lui_cod_fileio as lf
import test_lui_options as options

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0162"

HARNESS = r"""
local log = {}
CoD, Engine, UIExpression = {}, {}, {}
require = function(name)
  if name ~= "T6.Menus.MOTD" then return end
  if %NONE% then error("no motd") end
  CoD.MOTD = CoD.MOTD or {
    -- the engine's lookup: a listed name's file ID, "0" for any other
    GetImageFileID = function(name)
      if name == nil or name == "" then return "0" end
      return name == "listed" and "77" or "0"
    end,
    DescriptorsDone = function(menu, event)
      for _, name in ipairs({ "image", "bannerImage" }) do
        if menu[name] ~= nil and menu[name .. "ID"] ~= nil then
          log[#log + 1] = name .. " " .. CoD.MOTD.GetImageFileID(menu[name .. "ID"]) .. " " .. event.controller
        end
      end
    end,
  }
end
local chunk = assert(loadstring(%SCRIPT%, "@ffotdmp.lua"))
chunk() chunk()
if not %NONE% then
  for _, ids in ipairs({ { "listed" }, { "" }, { "other" }, { "listed", "listed" }, { "", "listed" }, { "listed", "other" } }) do
    log[#log + 1] = "-"
    CoD.MOTD.DescriptorsDone({ image = {}, imageID = ids[1], bannerImage = ids[2] and {}, bannerImageID = ids[2] },
                             { controller = 1 })
  end
end
print(table.concat(log, "\n"))
"""


def run(script, none=False):
    lua = shutil.which("lua5.1") or shutil.which("lua")
    assert lua, "lua5.1 is needed (apt install lua5.1)"
    code = HARNESS.replace("%NONE%", "true" if none else "false").replace("%SCRIPT%", "[==[" + script + "]==]")
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "harness.lua"
        path.write_text(code)
        out = subprocess.run([lua, str(path)], capture_output=True, text=True, timeout=60)
    assert out.returncode == 0, out.stderr
    return out.stdout.split("\n")[:-1]


def check_only_listed_pictures_load(ctx):
    ctx.imports(lf.IMPORTS)
    _, script = options.served(ctx)
    assert run(script) == ["-", "image 77 1", "-", "-", "-", "image 77 1", "bannerImage 77 1", "-", "bannerImage 77 1",
                           "-", "image 77 1"]


def check_menus_without_motd(ctx):
    ctx.imports(lf.IMPORTS)
    _, script = options.served(ctx)
    assert run(script, none=True) == [""]


CHECKS = [check_only_listed_pictures_load, check_menus_without_motd]
