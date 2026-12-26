"""P0024: the enhanced build's settings menu options, served as LUI's FFOTD script (Store MP; Zombies serves its own
FFOTD script's name, ui_mp/t6/zombie/ffotdzm.lua, and requires the original as T6.Zombie.ffotdzm_original).

LUI_CoD_GetRawFile in the enhanced build against the original (test_lui_cod_fileio.py's fakes):
- any other name: the same lookup, with the same lowercased name, and the same result;
- ui_mp/t6/ffotdmp.lua (any letter case): no lookup; a RawFile in the DLL named so, whose buffer is Lua source of
  its stated length;
- ui_mp/t6/ffotdmp_original.lua: the lookup of the real ui_mp/t6/ffotdmp.lua.
The served Lua, read from the emulated DLL, is run by Lua 5.1 against stand-ins for what it uses (CoD.OptionsSettings
and its tab builders, the button list's selector and slider constructors, Engine, UIExpression, require):
- the game's own FFOTD script is required first, under its alias, and a failure there doesn't stop the rest;
- Max FPS offers Unlimited and 30 to 1000, plus the current value when it's none of those, in order;
- the Advanced tab gains com_menuMaxFps and com_loadingMaxFps selectors (with the controller, as dvar selectors take
  it) after the original's rows, the Graphics tab a cg_fovScale slider from 0.2 to 2 shown as %.2f, step 0.05;
- each tab still returns what the original returned, and running the script twice wraps nothing twice.
LUI_CoD_FFReader (B0124): every other raw file is read as the original reads it (test_lui_cod_fileio.py's inputs);
the served script is handed over once, then the chunk ends (null, size 0) until LUI_CoD_GetRawFile gives it out again.
"""
from store_globals import store_file  # the build under test's file names
import json
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

import test_lui_cod_fileio as lf

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0024"
NAME = 0x31000000 + 0x1E0000  # in the harness's OBJECTS region


def get(ctx, fn, name):
    def setup(w):
        w.write(NAME, name.encode("latin-1") + b"\0")
        lf.F.update(found=1)
    got = ctx.m.call(fn, [NAME], "uint64", setup, ctx.hooks({"DB_FindXAssetHeader": lf.find}),
                     ctx.hooks({"DB_FindXAssetHeader": "isbi"}))
    assert not isinstance(got[0], str), got[0]
    return got


def lookups(got):
    return [c[1:] for c in got[3]]


def check_other_names_unchanged(ctx):
    ctx.imports(lf.IMPORTS)
    for inp in lf.inputs():
        name = inp["args"][0][:-1].decode("latin-1")
        if name.lower() in (store_file("ffotd"), store_file("ffotd_original")):
            continue  # the two names the patch serves (the checks below)
        want = get(ctx, ctx.original("LUI_CoD_GetRawFile"), name)
        got = get(ctx, ctx.enhanced("LUI_CoD_GetRawFile"), name)
        assert got[0] == want[0] and lookups(got) == lookups(want), (name, got[0], want[0], got[3], want[3])


def served(ctx):
    got = get(ctx, ctx.enhanced("LUI_CoD_GetRawFile"), store_file("ffotd").upper())  # any letter case
    assert not got[3], f"looked up: {got[3]}"
    raw = got[0]
    mu = ctx.m.mu
    name_ptr, length, buffer = struct.unpack("<Qi4xQ", bytes(mu.mem_read(raw, 0x18)))
    name = bytes(mu.mem_read(name_ptr, 64)).split(b"\0")[0].decode()
    text = bytes(mu.mem_read(buffer, length + 1))
    assert text[-1] == 0, "not terminated"
    return name, text[:-1].decode()


def check_ffotd_name_serves_the_lua(ctx):
    ctx.imports(lf.IMPORTS)
    name, text = served(ctx)
    assert name == store_file("ffotd"), name
    assert text.startswith("--") and "CoD.OptionsSettings" in text and "\x1b" not in text, text[:80]


def check_alias_gives_the_real_script(ctx):
    ctx.imports(lf.IMPORTS)
    got = get(ctx, ctx.enhanced("LUI_CoD_GetRawFile"), store_file("ffotd_original").replace("t6", "T6"))
    assert lookups(got) == [(41, store_file("ffotd").encode(), 0, 0)], lookups(got)
    assert got[0] == 0x7700, hex(got[0])


# stand-ins for the game's Lua, then the served script (run twice), then a report as JSON on stdout
HARNESS = r"""
local log = {}
local function note(...) local t = {...} for i = 1, select("#", ...) do t[i] = tostring(t[i]) end log[#log + 1] = table.concat(t, " ") end
local dvars = { com_menuMaxFps = "%MENU%", com_loadingMaxFps = "240", r_refreshRate = "%REFRESH%",
  r_refreshRates = "%RATES%", r_displayRefreshRate = "%DISPLAY%", r_lowLatencyModes = %MODES%, r_lowLatency = "%LATENCY%",
  r_lateLatch = "2", r_hdrState = %HDR% }
Engine = {
  Localize = function(k) return "loc:" .. k end,
  GetHardwareProfileValueAsString = function(k)
    note("hwget", k)
    if k == "r_fullscreen" then return "%FULLSCREEN%" end
    return "%MAXFPS%"
  end,
  SetDvar = function(k, v) note("setdvar", k, v) dvars[k] = tostring(v) end,
}
UIExpression = { DvarString = function(controller, name) return dvars[name] end }
local function newSelector(kind)
  local s = { choices = {} }
  if kind == "hw" then
    function s:addChoice(label, value) self.choices[#self.choices + 1] = label .. "=" .. tostring(value) end
  else
    s.callbacks = {}
    function s:addChoice(controller, label, value, extra, callback)
      self.choices[#self.choices + 1] = tostring(controller) .. ":" .. label .. "=" .. tostring(value)
      self.callbacks[#self.callbacks + 1] = { callback = callback, value = value }
    end
    function s:disableSelector() self.disabled = true end
    function s:enableSelector() self.disabled = false end
  end
  return s
end
local function newList()
  local list = { rows = {} }
  function list:addDvarLeftRightSelector(controller, label, dvar, hint)
    local s = newSelector("dvar") self.rows[#self.rows + 1] = { "selector", controller, label, dvar, hint ~= nil, s } return s
  end
  function list:addDvarLeftRightSlider(controller, label, dvar, min, max, hint)
    local s = { }
    function s:setNumericDisplayFormatString(f) self.format = f end
    function s:setStepValue(v) self.step = v end
    self.rows[#self.rows + 1] = { "slider", controller, label, dvar, min, max, hint ~= nil, s } return s
  end
  return list
end
CoD = { OptionsSettings = {}, Options = {} }
local spacers = {}
CoD.Options.CreateButtonList = function()
  local list = newList()
  function list:addSpacer(height) spacers[#spacers + 1] = height end
  return list
end
local originalCreateButtonList = CoD.Options.CreateButtonList
local tabs = {}
CoD.OptionsSettings.CreateAdvancedTab = function(menu, controller)
  menu.buttonList = CoD.Options.CreateButtonList() menu.buttonList:addSpacer(36) menu.buttonList.rows[1] = { "original advanced" } tabs.advanced = { tag = "advanced" } return tabs.advanced
end
CoD.OptionsSettings.CreateGraphicsTab = function(menu, controller)
  -- Resolution, its choices, then Display Mode (the original's order)
  menu.buttonList = CoD.Options.CreateButtonList() menu.buttonList.rows[1] = { "original resolution" }
  menu.buttonList:addSpacer(15)
  CoD.OptionsSettings.Button_AddChoices_Resolution({})
  menu.buttonList.rows[#menu.buttonList.rows + 1] = { "original display mode" }
  tabs.graphics = { tag = "graphics" } return tabs.graphics
end
CoD.OptionsSettings.Button_AddChoices_Resolution = function() note("resolution choices") end
CoD.OptionsSettings.SelectorChanged = function(menu, event) note("selector changed", event.selector.m_profileVarName) end
CoD.OptionsSettings.ApplyPopup_DeclineApply = function() note("decline") end
CoD.OptionsSettings.Button_AddChoices_MaxFPS = function() error("original max fps choices") end
local required = {}
require = function(name)
  required[#required + 1] = name
  if name == "%FFOTD_ORIGINAL%" and %FFOTD_FAILS% then error("no ffotd") end
end
local chunk = assert(loadstring(%SCRIPT%, "@ffotdmp.lua"))
chunk() chunk()
local report = { required = required }
local hw = newSelector("hw") CoD.OptionsSettings.Button_AddChoices_MaxFPS(hw) report.maxfps = hw.choices
local menu = {}
report.advancedReturn = CoD.OptionsSettings.CreateAdvancedTab(menu, 2) == tabs.advanced
report.advancedSpacers = spacers spacers = {}
report.advanced = {}
for i, row in ipairs(menu.buttonList.rows) do
  if row[1] == "selector" then report.advanced[i] = { row[1], row[2], row[3], row[4], row[5], row[6].choices } else report.advanced[i] = { row[1] } end
end
local menu2 = { addApplyPrompt = function(self) note("apply prompt") end }
report.graphicsReturn = CoD.OptionsSettings.CreateGraphicsTab(menu2, 3) == tabs.graphics
report.graphics = {}
local refresh = nil
for i, row in ipairs(menu2.buttonList.rows) do
  if row[1] == "slider" then report.graphics[i] = { row[1], row[2], row[3], row[4], row[5], row[6], row[7], row[8].format, row[8].step }
  elseif row[1] == "selector" then report.graphics[i] = { row[1], row[2], row[3], row[4], row[5], row[6].choices, row[6].disabled == true } if row[4] == "r_refreshRate" then refresh = row[6] end
  else report.graphics[i] = { row[1] } end
end
-- a monitor change calls the choices again: no second row
CoD.OptionsSettings.Button_AddChoices_Resolution({})
report.graphicsRows = #menu2.buttonList.rows
if refresh then
  local c = refresh.callbacks[#refresh.callbacks]
  c.callback({ value = c.value }, false)  -- the selector showing its value: no Apply
  report.needAfterShow = CoD.OptionsSettings.NeedVidRestart == true
  c.callback({ value = c.value }, true)   -- the player picks it
  report.needAfterPick = CoD.OptionsSettings.NeedVidRestart == true
  report.picked = dvars.r_refreshRate
  CoD.OptionsSettings.SelectorChanged(menu2, { selector = { m_profileVarName = "r_fullscreen", getCurrentValue = function() return "2" end } })
  report.disabledBorderless = refresh.disabled == true
  CoD.OptionsSettings.SelectorChanged(menu2, { selector = { m_profileVarName = "r_fullscreen", getCurrentValue = function() return "1" end } })
  report.disabledFullscreen = refresh.disabled == true
  CoD.OptionsSettings.ApplyPopup_DeclineApply()
  report.declined = dvars.r_refreshRate
end
report.spacers = spacers
report.listRestored = CoD.Options.CreateButtonList == originalCreateButtonList
report.latency = dvars.r_lowLatency
report.log = log
local function enc(v)
  local t = type(v)
  if t == "table" then
    local n, parts = #v, {}
    local isList = n > 0 or next(v) == nil
    for k in pairs(v) do if type(k) ~= "number" then isList = false end end
    if isList then for i = 1, n do parts[i] = enc(v[i]) end return "[" .. table.concat(parts, ",") .. "]" end
    for k, x in pairs(v) do parts[#parts + 1] = string.format("%q", tostring(k)) .. ":" .. enc(x) end
    return "{" .. table.concat(parts, ",") .. "}"
  elseif t == "string" then return string.format("%q", v)
  elseif t == "number" or t == "boolean" then return tostring(v)
  else return "null" end
end
print(enc(report))
"""


def run_lua(script, maxfps="144", menu="0", ffotd_fails=False, fullscreen="1", refresh="0", rates="500 240 144 60",
            display="500", modes=None, latency="-1", hdr=None):
    lua = shutil.which("lua5.1") or shutil.which("lua")
    assert lua, "lua5.1 is needed (apt install lua5.1)"
    code = (HARNESS.replace("%SCRIPT%", "[==[" + script + "]==]").replace("%MAXFPS%", maxfps)
            .replace("%MENU%", menu).replace("%FFOTD_FAILS%", "true" if ffotd_fails else "false")
            .replace("%FFOTD_ORIGINAL%", store_file("ffotd_original_module"))
            .replace("%FULLSCREEN%", fullscreen).replace("%REFRESH%", refresh).replace("%RATES%", rates)
            .replace("%DISPLAY%", display).replace("%LATENCY%", latency)
            .replace("%HDR%", "nil" if hdr is None else f'"{hdr}"')
            .replace("%MODES%", "nil" if modes is None else f'"{modes}"'))
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "harness.lua"
        path.write_text(code)
        out = subprocess.run([lua, str(path)], capture_output=True, text=True, timeout=60)
    assert out.returncode == 0, out.stderr
    return json.loads(out.stdout.replace("\\\n", "\\n"))


FPS = [30, 60, 75, 90, 100, 120, 144, 165, 200, 240, 280, 300, 360, 480, 500, 1000]


def check_lua_menu_rows(ctx):
    ctx.imports(lf.IMPORTS)
    _, script = served(ctx)
    for ffotd_fails in (False, True):
        r = run_lua(script, ffotd_fails=ffotd_fails)
        assert r["required"][:2] == [store_file("ffotd_original_module"), "T6.Menus.OptionsSettings"], r["required"]
        assert r["maxfps"] == ["loc:MENU_UNLIMITED=0"] + [f"{f}={f}" for f in FPS], r["maxfps"]
        assert r["advancedReturn"] and r["graphicsReturn"], r
        adv = r["advanced"]
        assert adv[0] == ["original advanced"] and len(adv) == 3, adv
        for row, dvar in zip(adv[1:], ["com_menuMaxFps", "com_loadingMaxFps"]):
            assert row[:5] == ["selector", 2, row[2], dvar, True], row
            assert row[5][0] == "2:SAME AS MAX FPS=0" and row[5][1:] == [f"2:{f}={f}" for f in FPS], row[5]
        gfx = r["graphics"]
        assert gfx[0] == ["original resolution"] and gfx[2] == ["original display mode"] and len(gfx) == 4, gfx
        assert gfx[1] == ["selector", 3, "REFRESH RATE", "r_refreshRate", True,
                          ["3:HIGHEST (500 HZ)=0", "3:500 HZ=500", "3:240 HZ=240", "3:144 HZ=144", "3:60 HZ=60"], False], gfx[1]
        assert gfx[3] == ["slider", 3, "FIELD OF VIEW SCALE", "cg_fovScale", 0.2, 2, True, "%.2f", 0.05], gfx[3]
        assert r["graphicsRows"] == 4, r["graphicsRows"]


def check_lua_keeps_other_values(ctx):
    """A value set elsewhere (the console, a config) stays a choice, in order; 0 and listed values add nothing."""
    ctx.imports(lf.IMPORTS)
    _, script = served(ctx)
    for value in ("333", "15", "2000", "144", "0", "nonsense"):
        r = run_lua(script, maxfps=value, menu=value)
        v = int(value) if value.isdigit() else 0
        values = sorted(set(FPS) | ({v} if v else set()))
        assert r["maxfps"] == ["loc:MENU_UNLIMITED=0"] + [f"{f}={f}" for f in values], (value, r["maxfps"])
        menu = r["advanced"][1][5]
        assert menu == ["2:SAME AS MAX FPS=0"] + [f"2:{f}={f}" for f in values], (value, menu)


def check_lua_hdr_rows(ctx):
    """HDR (P0194) at the end of the Advanced tab where the renderer registered r_hdrState; white and peak only while the
    picture is HDR, and the tab's gaps closed for them."""
    ctx.imports(lf.IMPORTS)
    _, script = served(ctx)
    assert run_lua(script)["advancedSpacers"] == [36]
    for state in "0123":
        r = run_lua(script, hdr=state)
        rows = r["advanced"][3:]
        assert rows[0] == ["selector", 2, "HDR", "r_hdr", True, ["2:OFF=0", "2:ON=1"]], rows
        assert r["advancedSpacers"] == [2 if state == "2" else 36] and r["listRestored"], r["advancedSpacers"]
        assert [row[2:4] for row in rows[1:]] == ([["HDR WHITE", "r_hdrWhite"], ["HDR PEAK", "r_hdrPeak"]] if state == "2" else [])
        for row in rows[1:]:
            assert row[5][0] == "2:AUTO=0" and "2:400 NITS=400" in row[5], row


def check_reader_unchanged_for_other_files(ctx):
    ctx.imports(lf.IMPORTS)
    for inp in lf.reader_inputs("t6mp_msstore"):
        runs = []
        for fn in (ctx.original("LUI_CoD_FFReader"), ctx.enhanced("LUI_CoD_FFReader")):
            got = ctx.m.call(fn, inp["args"], "uint64", inp["setup"], ctx.hooks({"LUI_ChecksumContinue": lf.crc}),
                             ctx.hooks({"LUI_ChecksumContinue": "qii"}))
            assert not isinstance(got[0], str), got[0]
            runs.append((got[0], got[1], got[3]))
        assert runs[0] == runs[1], runs


SIZE = 0x31000000 + 0x1F0000  # in the harness's OBJECTS region


class Session:
    """Calls whose writes to the images (the DLL's globals) carry over to the next call, as in the game: the harness
    rolls each call back, so each call's setup puts back what the calls before it left."""

    def __init__(self, ctx):
        self.ctx, self.state = ctx, {}

    def call(self, fn, args, setup=None, fakes=None):
        def full(w):
            for a, v in self.state.items():
                w.write(a, v)
            if setup:
                setup(w)
        got = self.ctx.m.call(fn, args, "uint64", full, self.ctx.hooks(fakes or {}))
        assert not isinstance(got[0], str), got[0]
        self.state.update({a: v for a, v in got[2].items() if not SIZE <= a < SIZE + 8})
        return got

    def lookup(self, name):
        def setup(w):
            w.write(NAME, name.encode("latin-1") + b"\0")
            lf.F.update(found=1)
        return self.call(self.ctx.enhanced("LUI_CoD_GetRawFile"), [NAME], setup, {"DB_FindXAssetHeader": lf.find})[0]

    def read(self, raw):
        got = self.call(self.ctx.enhanced("LUI_CoD_FFReader"), [0, raw, SIZE],
                        lambda w: w.u64(SIZE, 0xEEEEEEEEEEEEEEEE), {"LUI_ChecksumContinue": lf.crc})
        size = b"".join(got[2].get(SIZE + i, bytes(self.ctx.m.mu.mem_read(SIZE + i, 1))) for i in range(8))
        return got[0], struct.unpack("<Q", size)[0]


def check_reader_ends_the_served_script(ctx):
    ctx.imports(lf.IMPORTS)
    session = Session(ctx)
    raw = session.lookup(store_file("ffotd"))
    _, length, buffer = struct.unpack("<Qi4xQ", bytes(ctx.m.mu.mem_read(raw, 0x18)))
    for _ in range(2):  # each load: looked up, then read until the reader ends the chunk
        assert session.lookup(store_file("ffotd")) == raw
        assert session.read(raw) == (buffer, length)
        assert session.read(raw) == (0, 0)
        assert session.read(raw) == (0, 0)


def check_lua_refresh_rate_row(ctx):
    """Refresh Rate (P0028, B0131) right below Resolution: Highest and the listed rates in fullscreen, a value set
    elsewhere kept as a choice, the desktop's rate (disabled) in a window or borderless; a pick asks for Apply (a
    renderer restart), showing the value doesn't, Display Mode enables and disables the row, declining puts it back."""
    ctx.imports(lf.IMPORTS)
    _, script = served(ctx)
    r = run_lua(script, refresh="240")
    assert r["graphics"][1][5] == ["3:HIGHEST (500 HZ)=0", "3:500 HZ=500", "3:240 HZ=240", "3:144 HZ=144", "3:60 HZ=60"], r
    assert not r["needAfterShow"] and r["needAfterPick"] and r["picked"] == "60", r
    assert "apply prompt" in r["log"], r["log"]
    assert r["disabledBorderless"] and not r["disabledFullscreen"] and r["declined"] == "240", r
    r = run_lua(script, refresh="165")
    assert r["graphics"][1][5][-1] == "3:165 HZ=165", r["graphics"][1]
    r = run_lua(script, rates="", display="0")
    assert r["graphics"][1][5] == ["3:HIGHEST=0"], r["graphics"][1]
    r = run_lua(script, display="", rates="")  # the Direct3D build: no r_displayRefreshRate, no row
    assert [row[0] for row in r["graphics"]] == ["original resolution", "original display mode", "slider"], r["graphics"]
    for mode in ("0", "2"):
        r = run_lua(script, fullscreen=mode, refresh="240", display="165")
        assert r["graphics"][1][5] == ["3:165 HZ (DESKTOP)=240"] and r["graphics"][1][6], (mode, r["graphics"][1])


def check_lua_latency_rows(ctx):
    """Late Latch and Low Latency Mode (P0165, P0166) at the end of Graphics: only the modes the renderer lists, the
    automatic one named; a mode the GPU doesn't have goes back to automatic; the tab's gaps halved to make room, and
    only its; none of it without the renderer's dvars (the Direct3D build)."""
    ctx.imports(lf.IMPORTS)
    _, script = served(ctx)
    r = run_lua(script)
    assert len(r["graphics"]) == 4 and r["spacers"] == [15] and r["listRestored"], r
    latch = ["selector", 3, "LATE LATCH", "r_lateLatch", True, ["3:OFF=0", "3:CPU=1", "3:GPU=2"], False]
    for modes, latency, automatic, listed, left in (
            ("0 1 ", "-1", "BUILT-IN", ["OFF=0", "BUILT-IN=1"], "-1"),
            ("0 1 2 3 ", "3", "NVIDIA REFLEX", ["OFF=0", "BUILT-IN=1", "NVIDIA REFLEX=2", "NVIDIA REFLEX + BOOST=3"], "3"),
            ("0 1 4 ", "2", "AMD ANTI-LAG 2", ["OFF=0", "BUILT-IN=1", "AMD ANTI-LAG 2=4"], "-1"),
            ("0 1 5 ", "5", "INTEL XELL", ["OFF=0", "BUILT-IN=1", "INTEL XELL=5"], "5")):
        r = run_lua(script, modes=modes, latency=latency)
        gfx = r["graphics"]
        assert len(gfx) == 6 and gfx[3][0] == "slider" and gfx[4] == latch, gfx
        assert gfx[5] == ["selector", 3, "LOW LATENCY MODE", "r_lowLatency", True,
                          [f"3:AUTO ({automatic})=-1"] + ["3:" + c for c in listed], False], gfx[5]
        assert r["latency"] == left and r["spacers"] == [8] and r["listRestored"] and r["graphicsReturn"], r


CHECKS = [check_other_names_unchanged, check_reader_unchanged_for_other_files, check_reader_ends_the_served_script, check_ffotd_name_serves_the_lua, check_alias_gives_the_real_script,
          check_lua_menu_rows, check_lua_keeps_other_values, check_lua_hdr_rows, check_lua_refresh_rate_row, check_lua_latency_rows]
