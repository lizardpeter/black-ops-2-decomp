"""P0139: Theater's Render Video keeps its films in the player's videos folder (Store MP and ZM). The service's side,
publishing a video to the folder with its length written in, is tests/demonware/test_local_service.py check_videos; this
is the menu's: the served Lua (test_lui_options.py) run by Lua 5.1 against stand-ins.

- Render Video is offered without a measured upload speed;
- a finished render's message names the folder (t6_videosFolder), clears the render flag and opens the original's popup;
- a failed or cancelled one is the original's; without a Theater menu nothing happens.
"""
import shutil
import subprocess
import tempfile
from pathlib import Path

import test_lui_cod_fileio as lf
import test_lui_options as options

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0139"

HARNESS = r"""
local required, log = {}, {}
CoD = {}
Engine = { ExecNow = function(controller, command) log[#log + 1] = controller .. " " .. command end }
UIExpression = { DvarString = function(controller, name) return name == "t6_videosFolder" and [[C:\Save\videos\]] or "" end }
require = function(name)
  if name ~= "T6.Menus.TheaterLobby" then return end
  if %NONE% then error("no theater") end
  CoD.TheaterLobby = CoD.TheaterLobby or {
    CanRenderVideo = function() return false end,
    RenderComplete = function(lobby, event) log[#log + 1] = "original " .. tostring(event.success) .. " " .. tostring(event.cancelled) end,
  }
end
local chunk = assert(loadstring(%SCRIPT%, "@ffotdmp.lua"))
chunk() chunk()
if not %NONE% then
  assert(CoD.TheaterLobby.CanRenderVideo(0) == true)
  local lobby = { openPopup = function(self, name, controller, properties)
    log[#log + 1] = name .. " " .. controller .. " " .. properties.message end }
  for _, event in ipairs({ { success = true }, { success = false }, { cancelled = true }, { success = true, cancelled = true }, {} }) do
    event.controller = 2
    CoD.TheaterLobby.RenderComplete(lobby, event)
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


def check_render_message_names_the_folder(ctx):
    ctx.imports(lf.IMPORTS)
    _, script = options.served(ctx)
    got = run(script)
    assert got == ["2 demo_clearrenderflag", "popup_render_complete 2 Your video has been saved in C:\\Save\\videos\\",
                   "original false nil", "original nil true", "original true true", "original nil nil"], got


def check_render_without_theater(ctx):
    ctx.imports(lf.IMPORTS)
    _, script = options.served(ctx)
    assert run(script, none=True) == [""]


CHECKS = [check_render_message_names_the_folder, check_render_without_theater]
