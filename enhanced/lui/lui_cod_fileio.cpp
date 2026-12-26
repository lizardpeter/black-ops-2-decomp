// lui/lui_cod_fileio.cpp, enhanced: the enhanced build's own menu options (P0024; Store MP, ZM and SP).
//
// LUI loads its Lua through LUI_CoD_GetRawFile (src/lui/lui_cod_fileio.cpp). LUI_CoD_Init requires "T6.ffotdmp" once
// the menus are loaded (Treyarch's "fastfile of the day" patch script, ui_mp/t6/ffotdmp.lua). Here that name gives a
// raw file of Lua source (the Store's LUI state isn't secure, so source compiles like the game's bytecode): it first
// requires the game's own script under another name ("T6.ffotdmp_original", which gives the real
// ui_mp/t6/ffotdmp.lua), then adds to the settings menu (CoD.OptionsSettings). Zombies requires its own,
// "T6.Zombie.ffotdzm" (ui_mp/t6/zombie/ffotdzm.lua), so there the names are that one's; its settings menu is the same
// script (ui/t6/menus/optionssettings.lua is the same 39626 bytes in patch_mp.ff, patch_zm.ff and the campaign's
// patch.ff). The campaign requires "T6.ffotdsp" (ui/t6/ffotdsp.lua, an empty script; its search path is "ui_sp/?.lua;
// ui/?.lua;", and nothing is under ui_sp).
// - Max FPS (Advanced, com_maxfps in the hardware profile) offers 30 to 1000 instead of the original's 30 to 120,
//   and the current value when it's another (set in the console or a config);
// - Advanced gains Menu FPS Limit (com_menuMaxFps) and Loading Screen FPS Limit (com_loadingMaxFps, P0021);
// - Graphics gains Field of View Scale (cg_fovScale, P0018), a slider from 0.2 to 2;
// - Graphics gains Refresh Rate right below Resolution (r_refreshRate: the Vulkan renderer's P0028 and the Direct3D
//   renderer's P0034, so only where the renderer registered r_displayRefreshRate: Highest or a rate the monitor lists at the resolution, labelled with the rate the
//   display runs at; disabled outside exclusive fullscreen; a change asks for Apply and restarts the renderer like a
//   resolution change);
// - Graphics gains Late Latch (r_lateLatch, P0165) and Low Latency Mode (r_lowLatency, P0166: the modes this GPU has),
//   where the renderer registered them (the Vulkan build);
// - Graphics gains Renderer (r_renderer, P0191), where the DLL has more than one; a change waits for the next start.
// - Advanced gains HDR (r_hdr, P0194), and while it is on the brightness of white and the display's peak.
// The message of the day's menu shows no spinner for a picture there isn't (P0162).
// Zombies also gets the menus' side of map packs with more start locations than the game has room for (P0151)
// and the scores of more than four players (P0187).
// Lua source is read by the reader below, which hands the text over once per load (the original's reader never ends a
// chunk: B0124). The new rows set their dvars directly, which t6_enhanced.cfg keeps (P0023). Everything else is the original's.
#if defined(T6_STORE)
#define T6_SOURCE "lui/lui_cod_fileio.cpp"

#include "database/db_registry.h"
#include "universal/dvar.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

namespace
{
// the FFOTD script each build's LUI_CoD_Init requires (its own string), the alias the original is required under, and
// the files those names give
#if defined(T6_STORE_ZM)
#define T6_FFOTD_ORIGINAL_MODULE "T6.Zombie.ffotdzm_original"
#define T6_FFOTD_FILE "ui_mp/t6/zombie/ffotdzm.lua"
#define T6_FFOTD_ORIGINAL_FILE "ui_mp/t6/zombie/ffotdzm_original.lua"
#elif defined(T6_STORE_SP)
#define T6_FFOTD_ORIGINAL_MODULE "T6.ffotdsp_original"
#define T6_FFOTD_FILE "ui/t6/ffotdsp.lua"
#define T6_FFOTD_ORIGINAL_FILE "ui/t6/ffotdsp_original.lua"
#else
#define T6_FFOTD_ORIGINAL_MODULE "T6.ffotdmp_original"
#define T6_FFOTD_FILE "ui_mp/t6/ffotdmp.lua"
#define T6_FFOTD_ORIGINAL_FILE "ui_mp/t6/ffotdmp_original.lua"
#endif

#ifdef T6_STORE_SP
#define T6_FOV_SCALE_HINT "\"Multiplies the field of view. 1 is the game's own, which its scenes are framed for.\""
#else
#define T6_FOV_SCALE_HINT "\"Multiplies the field of view. 1 is the game's own; the enhanced build's default is 1.6.\""
#endif

const char s_enhancedLua[] = R"lua(-- t6_enhanced: the enhanced build's settings menu options (enhanced/lui/lui_cod_fileio.cpp)
)lua" "pcall(require, \"" T6_FFOTD_ORIGINAL_MODULE "\")" R"lua(
require("T6.Menus.OptionsSettings")

local OptionsSettings = CoD.OptionsSettings
if OptionsSettings and not OptionsSettings.T6EnhancedOptions then
	OptionsSettings.T6EnhancedOptions = true

	local fpsChoices = { 30, 60, 75, 90, 100, 120, 144, 165, 200, 240, 280, 300, 360, 480, 500, 1000 }

	-- the frame rate choices, and the current value when it's none of them; add(label, value) adds one
	local function addFpsChoices(add, zeroLabel, current)
		local value = tonumber(current) or 0
		local listed = value == 0
		add(zeroLabel, 0)
		for _, fps in ipairs(fpsChoices) do
			if not listed and value < fps then
				add(tostring(value), value)
				listed = true
			end
			listed = listed or value == fps
			add(tostring(fps), fps)
		end
		if not listed then
			add(tostring(value), value)
		end
	end

	OptionsSettings.Button_AddChoices_MaxFPS = function(selector)
		-- a hardware profile selector: addChoice(label, value)
		addFpsChoices(function(label, value) selector:addChoice(label, value) end, Engine.Localize("MENU_UNLIMITED"),
			Engine.GetHardwareProfileValueAsString("com_maxfps"))
	end

	-- HDR (P0194), under Advanced. r_hdrState: 0 the display isn't in HDR, 1 it is, 2 the picture is too, 3 the driver refused.
	local function hdrState()
		local ok, state = pcall(UIExpression.DvarString, nil, "r_hdrState")
		return ok and tonumber(state) or nil
	end

	local function addHdrRows(list, controller)
		local state = hdrState()
		if not state or not (list and list.addDvarLeftRightSelector) then
			return
		end
		local hints = {
			[0] = "This display isn't in HDR. Turn on HDR in Windows' display settings, then restart the game.",
			"Shows highlights brighter than white. Restart the game to change it.",
			"Shows highlights brighter than white. Restart the game to change it. On now.",
			"The graphics driver has no HDR for this display. Restart the game to try again.",
		}
		local selector = list:addDvarLeftRightSelector(controller, "HDR", "r_hdr", hints[state])
		if selector then
			selector:addChoice(controller, "OFF", 0)
			selector:addChoice(controller, "ON", 1)
		end
		if state ~= 2 then
			return
		end
		local function addNits(label, dvar, hint, choices)
			local row = list:addDvarLeftRightSelector(controller, label, dvar, hint)
			if row then
				row:addChoice(controller, "AUTO", 0)
				for _, nits in ipairs(choices) do
					row:addChoice(controller, nits .. " NITS", nits)
				end
			end
		end
		addNits("HDR WHITE", "r_hdrWhite", "How bright menus and the HUD are. Auto: as bright as Windows shows other programs.",
			{ 100, 150, 200, 250, 300, 400, 500 })
		addNits("HDR PEAK", "r_hdrPeak", "The brightest your display gets. Auto: what the display says.",
			{ 400, 600, 800, 1000, 1500, 2000, 3000, 4000 })
	end

	-- a tab made by the original's function with the gaps between its groups `height` high (nil: as they are): room for the
	-- rows added to it
	local function createWithGaps(height, create, menu, controller)
		local options, createButtonList = CoD.Options, nil
		if height and options and options.CreateButtonList then
			createButtonList = options.CreateButtonList
			options.CreateButtonList = function(...)
				local list = createButtonList(...)
				local addSpacer = list and list.addSpacer
				if addSpacer then
					list.addSpacer = function(self, _, ...)
						return addSpacer(self, height, ...)
					end
				end
				return list
			end
		end
		local ok, tab = pcall(create, menu, controller)
		if createButtonList then
			options.CreateButtonList = createButtonList
		end
		return ok, tab
	end

	local createAdvancedTab = OptionsSettings.CreateAdvancedTab
	OptionsSettings.CreateAdvancedTab = function(menu, controller)
		local ok, tab = createWithGaps(hdrState() == 2 and 2 or nil, createAdvancedTab, menu, controller)
		if not ok then
			error(tab, 0)
		end
		local list = menu and menu.buttonList
		if list and list.addDvarLeftRightSelector then
			local rows = {
				{ "MENU FPS LIMIT", "com_menuMaxFps", "Frame rate limit in the menus. Same as Max FPS: no limit of its own." },
				{ "LOADING SCREEN FPS LIMIT", "com_loadingMaxFps", "Frame rate limit while loading. Same as Max FPS: no limit of its own." },
			}
			for _, row in ipairs(rows) do
				local selector = list:addDvarLeftRightSelector(controller, row[1], row[2], row[3])
				if selector then
					-- a dvar selector: addChoice(controller, label, value)
					addFpsChoices(function(label, value) selector:addChoice(controller, label, value) end,
						"SAME AS MAX FPS", UIExpression.DvarString(nil, row[2]))
				end
			end
		end
		addHdrRows(list, controller)
		return tab
	end

	-- Refresh Rate, right below Resolution (B0131): r_refreshRate's choices are Highest (0) and the rates the monitor
	-- lists at the resolution (r_refreshRates, which the renderer writes); the labels show the rate the display is
	-- running at (r_displayRefreshRate). Exclusive fullscreen only: in a window or borderless the desktop's rate is
	-- shown and the row is disabled. A change asks for Apply, which restarts the renderer, as a resolution change does.
	local function dvarNumber(name)
		return tonumber(UIExpression.DvarString(nil, name)) or 0
	end

	local function listedRates()
		local rates, text, at = {}, UIExpression.DvarString(nil, "r_refreshRates") or "", 1
		while true do
			local first, last = string.find(text, "%d+", at)
			if not first then
				break
			end
			rates[#rates + 1] = tonumber(string.sub(text, first, last))
			at = last + 1
		end
		return rates
	end

	local function fullscreenChosen()
		return Engine.GetHardwareProfileValueAsString("r_fullscreen") == "1"
	end

	local refreshRow = nil  -- { menu, controller, selector, value when the tab was made }

	local function addRefreshRateRow(menu, controller)
		local list = menu and menu.buttonList
		if not (list and list.addDvarLeftRightSelector) then
			return
		end
		-- the renderer registers the refresh rate dvars (Vulkan P0028, Direct3D P0034); without them there is no row
		local ok, shown = pcall(UIExpression.DvarString, nil, "r_displayRefreshRate")
		if not ok or tonumber(shown) == nil then
			return
		end
		local display = dvarNumber("r_displayRefreshRate")
		local current = dvarNumber("r_refreshRate")
		local rates = listedRates()
		local hint = "The display's refresh rate in fullscreen. Highest is the most the monitor offers at this resolution."
		if display > 0 then
			hint = hint .. " Running at " .. display .. " Hz now."
		end
		local selector = list:addDvarLeftRightSelector(controller, "REFRESH RATE", "r_refreshRate", hint)
		if not selector then
			return
		end
		local function changed(choice, userRequested)
			Engine.SetDvar("r_refreshRate", choice.value)
			if userRequested then
				OptionsSettings.NeedVidRestart = true
				if menu.addApplyPrompt then
					menu:addApplyPrompt()
				end
			end
		end
		local function add(label, value)
			selector:addChoice(controller, label, value, nil, changed)
		end
		local fullscreen = fullscreenChosen()
		if not fullscreen then
			-- the desktop's rate, whatever r_refreshRate holds
			add(display > 0 and (display .. " HZ (DESKTOP)") or "DESKTOP", current)
		else
			local highest = rates[1] or display
			add(highest > 0 and ("HIGHEST (" .. highest .. " HZ)") or "HIGHEST", 0)
			local listed = current == 0
			for _, rate in ipairs(rates) do
				listed = listed or rate == current
				add(rate .. " HZ", rate)
			end
			if not listed then
				add(current .. " HZ", current)  -- set in the console or a config, not listed at this size
			end
		end
		if not fullscreen and selector.disableSelector then
			selector:disableSelector()
		end
		refreshRow = { menu = menu, controller = controller, selector = selector, value = current }
	end

	-- the original adds Resolution's choices right after its row, so a row added here comes next
	local addResolutionChoices = OptionsSettings.Button_AddChoices_Resolution
	local pendingGraphicsTab = nil
	OptionsSettings.Button_AddChoices_Resolution = function(selector, ...)
		local result = addResolutionChoices(selector, ...)
		local tab = pendingGraphicsTab
		pendingGraphicsTab = nil  -- once per tab (a monitor change in the menu calls this again)
		if tab then
			addRefreshRateRow(tab.menu, tab.controller)
		end
		return result
	end

	-- Display Mode changed in the menu: the row is usable in fullscreen only
	local selectorChanged = OptionsSettings.SelectorChanged
	OptionsSettings.SelectorChanged = function(menu, event, ...)
		local result = selectorChanged(menu, event, ...)
		local row = refreshRow
		if row and row.menu == menu and event and event.selector and event.selector.m_profileVarName == "r_fullscreen" then
			local enable = event.selector.getCurrentValue and event.selector:getCurrentValue() == "1"
			if enable and row.selector.enableSelector then
				row.selector:enableSelector()
			elseif not enable and row.selector.disableSelector then
				row.selector:disableSelector()
			end
		end
		return result
	end

	-- declining the changes puts the rate back too
	for _, name in ipairs({ "ApplyPopup_DeclineApply", "LeaveApplyPopup_DeclineApply" }) do
		local decline = OptionsSettings[name]
		if decline then
			OptionsSettings[name] = function(...)
				local row = refreshRow
				if row then
					Engine.SetDvar("r_refreshRate", row.value)
				end
				return decline(...)
			end
		end
	end

	-- Late Latch and Low Latency Mode (P0165, P0166), at the end of the tab: the Vulkan and Direct3D 12 renderers register their dvars and
	-- say which modes this GPU has (r_lowLatencyModes: their numbers); without them there are no rows.
	local function latencyModes()
		local ok, listed = pcall(UIExpression.DvarString, nil, "r_lowLatencyModes")
		if not ok or type(listed) ~= "string" or listed == "" then
			return nil
		end
		local modes = {}
		for number in string.gmatch(listed, "%d+") do
			modes[tonumber(number)] = true
		end
		return modes
	end

	local function addLatencyRows(list, controller)
		local modes = latencyModes()
		if not (modes and list and list.addDvarLeftRightSelector) then
			return
		end
		local latch = list:addDvarLeftRightSelector(controller, "LATE LATCH", "r_lateLatch",
			"Turns the camera by the newest mouse movement after a frame is built. GPU does it latest.")
		if latch then
			latch:addChoice(controller, "OFF", 0)
			if UIExpression.DvarString(nil, "r_rendererRunning") == "2" then
				latch:addChoice(controller, "CPU", 2)  -- Direct3D 12 has the one way; GPU, the default, means it there
			else
				latch:addChoice(controller, "CPU", 1)
				latch:addChoice(controller, "GPU", 2)
			end
		end
		local names = { [0] = "OFF", "BUILT-IN", "NVIDIA REFLEX", "NVIDIA REFLEX + BOOST", "AMD ANTI-LAG 2", "INTEL XELL" }
		local automatic = modes[2] and 2 or modes[4] and 4 or modes[5] and 5 or 1
		local current = tonumber(UIExpression.DvarString(nil, "r_lowLatency")) or -1
		if current ~= -1 and not modes[current] then
			Engine.SetDvar("r_lowLatency", -1)  -- another GPU's: the renderer uses the automatic one already
		end
		local latency = list:addDvarLeftRightSelector(controller, "LOW LATENCY MODE", "r_lowLatency",
			"Keeps frames from queuing for the GPU. Lists what this GPU offers; Built-in works on any, Intel's included.")
		if latency then
			latency:addChoice(controller, "AUTO (" .. names[automatic] .. ")", -1)
			for mode = 0, 5 do
				if modes[mode] then
					latency:addChoice(controller, names[mode], mode)
				end
			end
		end
	end

	-- Renderer (P0191): the ones this DLL has (r_renderers: their numbers); with one there is no row. The loader picks it
	-- as the game starts, so a change waits for the next start.
	local rendererNames = { [0] = "DIRECTX 11", "VULKAN", "DIRECTX 12" }

	local function addRendererRow(list, controller)
		local ok, listed = pcall(UIExpression.DvarString, nil, "r_renderers")
		if not ok or type(listed) ~= "string" or #listed < 2 or not (list and list.addDvarLeftRightSelector) then
			return
		end
		local running = tonumber(UIExpression.DvarString(nil, "r_rendererRunning"))
		local selector = list:addDvarLeftRightSelector(controller, "RENDERER", "r_renderer",
			"Restart the game to change it. Running now: " .. (rendererNames[running] or "") .. ".")
		if selector then
			for number in string.gmatch(listed, "%d+") do
				selector:addChoice(controller, rendererNames[tonumber(number)], tonumber(number))
			end
		end
	end

	local createGraphicsTab = OptionsSettings.CreateGraphicsTab
	OptionsSettings.CreateGraphicsTab = function(menu, controller)
		pendingGraphicsTab = { menu = menu, controller = controller }
		-- room for the latency rows: the gaps between the tab's groups halved
		local ok, tab = createWithGaps(latencyModes() and 8 or nil, createGraphicsTab, menu, controller)
		pendingGraphicsTab = nil
		if not ok then
			error(tab, 0)
		end
		local list = menu and menu.buttonList
		if list and list.addDvarLeftRightSlider then
			local slider = list:addDvarLeftRightSlider(controller, "FIELD OF VIEW SCALE", "cg_fovScale", 0.2, 2,
				)lua" T6_FOV_SCALE_HINT R"lua()
			if slider then
				slider:setNumericDisplayFormatString("%.2f")
				slider:setStepValue(0.05)
			end
		end
		addRendererRow(list, controller)
		addLatencyRows(list, controller)
		return tab
	end
end

)lua"
#ifndef T6_STORE_SP
R"lua(
-- Theater's Render Video (P0139): offered always (the original asks for a measured upload speed), and the message at
-- the end says where the film is (the original: on YouTube)
pcall(require, "T6.Menus.TheaterLobby")
local TheaterLobby = CoD.TheaterLobby
if TheaterLobby and TheaterLobby.RenderComplete and not TheaterLobby.T6EnhancedRender then
	TheaterLobby.T6EnhancedRender = true
	TheaterLobby.CanRenderVideo = function()
		return true
	end
	local renderComplete = TheaterLobby.RenderComplete
	TheaterLobby.RenderComplete = function(lobby, event)
		if event.success ~= true or event.cancelled == true then
			return renderComplete(lobby, event)
		end
		Engine.ExecNow(event.controller, "demo_clearrenderflag")
		lobby:openPopup("popup_render_complete", event.controller, {
			message = "Your video has been saved in " .. UIExpression.DvarString(nil, "t6_videosFolder")
		})
	end
end

-- The message of the day's pictures (P0162, B0166): once the list of them is here, the original shows each picture's
-- place and starts its download even when the message has no picture or names one that isn't listed (both give the file
-- ID "0"), and the loading spinner there never ends. Without its name the original leaves a picture hidden, as it is
-- made.
pcall(require, "T6.Menus.MOTD")
local MOTD = CoD.MOTD
if MOTD and MOTD.DescriptorsDone and MOTD.GetImageFileID and not MOTD.T6EnhancedPictures then
	MOTD.T6EnhancedPictures = true
	local descriptorsDone = MOTD.DescriptorsDone
	MOTD.DescriptorsDone = function(menu, event)
		for _, name in ipairs({ "imageID", "bannerImageID" }) do
			if menu[name] ~= nil and (MOTD.GetImageFileID(menu[name]) or "0") == "0" then
				menu[name] = nil
			end
		end
		return descriptorsDone(menu, event)
	end
end
)lua"
#endif
#if !defined(T6_STORE_ZM) && !defined(T6_STORE_SP)
R"lua(
-- P0190 (B0234): the leaderboards. The Store's functions for them do nothing; these are the original's over
-- Engine.T6Leaderboard (enhanced/live/live_leaderboard_dw.cpp), whose answers are lines of text.
if rawget(Engine, "T6Leaderboard") and not rawget(Engine, "T6EnhancedLeaderboards") then
	Engine.T6EnhancedLeaderboards = true

	local function ask(...)
		local lines = {}
		for line in string.gmatch(Engine.T6Leaderboard(...) or "", "([^\n]*)\n") do
			lines[#lines + 1] = line
		end
		return lines
	end

	-- the page asks for each board whether to leave it out
	Engine.IsLeaderboardHidden = function()
		return false
	end
	Engine.LoadLeaderboard = function(name, track)
		ask("load", 0, name, track)
	end

	-- the answers come later: the menus wait for an event
	local waiting = {}
	local function request(controller, group, filter, tell)
		if waiting[group] then
			waiting[group]:close()
		end
		-- the menus' root: a match leaves the HUD's, UIRoot0, in LUI.roots, and nothing runs its timers here
		local root = LUI.roots.UIRootFull
		local asked = ask("request", group, filter)[1] == "1"
		local timer = LUI.UITimer.new(50, "t6_leaderboard_wait", false)
		timer:registerEventHandler("t6_leaderboard_wait", function()
			local answer = asked and ask("poll", group) or { "-1", "0" }
			if answer[1] ~= nil then
				timer:close()
				waiting[group] = nil
				local event = tell(answer)
				event.controller = controller
				root:processEvent(event)
			end
			return true
		end)
		waiting[group] = timer
		root:addElement(timer)
	end

	-- what the menus say for a time
	local function abbreviated(minutes, large, small, a, b)
		return string.format("%02d%s %02d%s", math.floor(minutes / large), Engine.Localize("MENU_" .. a .. "_ABBREVIATION"),
			math.floor(minutes % large / small), Engine.Localize("MENU_" .. b .. "_ABBREVIATION"))
	end
	local function time(seconds)
		local minutes = math.floor(seconds / 60)
		if minutes >= 1440 then
			return string.format("%d%s ", math.floor(minutes / 1440), Engine.Localize("MENU_DAYS_ABBREVIATION")) ..
				abbreviated(minutes % 1440, 60, 1, "HOURS", "MINUTES")
		elseif minutes >= 60 then
			return abbreviated(minutes, 60, 1, "HOURS", "MINUTES")
		elseif minutes >= 1 then
			return abbreviated(seconds, 60, 1, "MINUTES", "SECONDS")
		end
		return string.format("%.2f%s", seconds, Engine.Localize("MENU_SECONDS_ABBREVIATION"))
	end

	local function getHeaders(slot)
		local headers = ask("headers", slot)
		headers.count = #headers + 1
		return headers
	end
	local function getRow(slot, index)
		local row = ask("row", slot, index)
		if row[1] == nil then
			return nil
		end
		row.xuid = table.remove(row, 1)
		row.prestige = 0
		local rank = 0
		for _, text in ipairs(row) do
			row.prestige = tonumber(string.match(text, "^prestige:(%d+)$")) or row.prestige
			rank = tonumber(string.match(text, "^level:(%d+)$")) or rank
		end
		for i, text in ipairs(row) do
			local seconds = string.match(text, "^time:(%d+)$")
			if seconds then
				row[i] = time(tonumber(seconds))
			elseif string.match(text, "^prestige:%d+$") then
				row[i] = UIExpression.TableLookup(nil, "mp/rankIconTable.csv", 0, rank, row.prestige + 1)
			elseif string.match(text, "^level:%d+$") then
				row[i] = UIExpression.TableLookup(nil, "mp/rankTable.csv", 0, rank, 14)
			end
		end
		return row
	end

	Engine.RequestLeaderboardData = function(controller, filter)
		request(controller, 0, filter or 0, function(answer)
			local event = { name = "leaderboardlist_update", error = answer[1] == "-1" }
			if not event.error then
				event.numresults = tonumber(answer[1])
				event.totalresults = event.numresults
				if answer[2] ~= "0" then
					event.pivot = tonumber(answer[2])
				end
			end
			return event
		end)
	end
	Engine.GetLeaderboardHeaders = function()
		return { lbheaders = getHeaders(0) }
	end
	Engine.GetLeaderboardRow = function(controller, index)
		local row = getRow(0, index)
		return row and { lbrow = row }
	end

	-- the first rows of up to five boards, or those around the player, among the friends
	Engine.RequestMultiLeaderboardData = function(controller, kind, filter, boards)
		for slot = 1, 5 do
			local board = boards[slot]
			ask("load", slot, board and board.lbDef, board and board.lbFilter)
		end
		request(controller, 1, filter or 1, function(answer)
			local event = { name = "multi_read_update", error = false, leaderboards = {} }
			for slot = 1, 5 do
				local count, own = tonumber(answer[2 * slot - 1]) or -1, tonumber(answer[2 * slot]) or 0
				if boards[slot] and count > 0 then
					local rows = {}
					local first = math.max(1, math.min(own - 1, count - 2))
					for index = first, math.min(first + 2, count) do
						rows[#rows + 1] = getRow(slot, index)
					end
					local columns = ask("columns", slot)
					columns.count = #columns
					event.leaderboards[#event.leaderboards + 1] = {
						def = boards[slot].lbDef, filter = boards[slot].lbFilter, lbheaders = getHeaders(slot),
						lbrowheaders = columns,
						userrank = own, numranks = count, lbrows = rows
					}
				end
			end
			event.error = event.leaderboards[1] == nil
			return event
		end)
	end
end
)lua"
#endif
#ifdef T6_STORE_ZM
R"lua(
-- P0151 (B0212, B0213): the game keeps the start locations of zm/gametypestable.csv in an array of 16, which its own table
-- fills, and reads the map and location tables only as the menus start, before the map packs load theirs. So the
-- locations and their game modes are read from the table itself, whatever their number, and the list of maps is read
-- again (the game's own loadMaps command) when a menu asks for it.
-- (rawget: Engine has a function for every name it doesn't know, so a plain test of it is always true.)
if rawget(Engine, "GetStartLocsZombie") and not rawget(Engine, "T6EnhancedStartLocs") then
	Engine.T6EnhancedStartLocs = true

	-- the first row of the table whose columns hold these values: its cell in the last column named, "" for none
	local function cell(...)
		return UIExpression.TableLookup(nil, CoD.gametypesTable, ...) or ""
	end

	-- f(row number, start location) for each start location of the map (rows "5, number, map, location, name...")
	local function eachStartLoc(map, f)
		local row = 0
		while true do
			local rowMap = cell(0, 5, 1, row, 2)
			if rowMap == "" then
				return
			end
			if rowMap == map and f(row, cell(0, 5, 1, row, 3)) then
				return
			end
			row = row + 1
		end
	end

	Engine.GetStartLocsZombie = function(map)
		if map == nil or map == "" then
			return
		end
		local found = {}
		eachStartLoc(map, function(row, location)
			found[row + 1] = { ref = location, name = cell(0, 5, 1, row, 4) }
		end)
		return found
	end

	-- the location's game modes (rows "6, number, map, location, mode..."), as many as its own row says
	Engine.GetGamemodesZombie = function(map, location)
		if map == nil or map == "" or location == nil or location == "" then
			return
		end
		local found = nil
		eachStartLoc(map, function(row, rowLocation)
			if rowLocation ~= location then
				return false
			end
			found = {}
			local modes = tonumber(cell(0, 5, 1, row, 7)) or 0
			for modeRow = 0, (tonumber(cell(0, "startloc_gamemode_map", 1)) or 0) - 1 do
				if #found >= modes then
					break
				end
				if cell(0, 6, 1, modeRow, 2) == map and cell(0, 6, 1, modeRow, 3) == location then
					local mode = cell(0, 6, 1, modeRow, 4)
					found[#found + 1] = { ref = mode, name = cell(0, 0, 1, mode, 2) }
				end
			end
			return true
		end)
		return found
	end

	local getMaps = Engine.GetMaps
	Engine.GetMaps = function(...)
		Engine.ExecNow(0, "loadMaps")
		return getMaps(...)
	end
end

-- P0155 (B0214): the scoreboard has a picture for each map of the packs that were released, and TranZit's for all others,
-- which only TranZit's files have. The unreleased maps' own are in their pack.
if not CoD.T6EnhancedMapPictures then
	CoD.T6EnhancedMapPictures = {
		zm_prototype = "faction_nacht",
		zm_asylum = "faction_asylum",
		zm_sumpf = "faction_sumpf",
		zm_factory = "faction_factory",
		zm_theater = "faction_theater",
		zm_pentagon = "faction_pentagon",
		zm_cosmodrome = "faction_cosmodrome",
		zm_temple = "faction_temple",
		zm_moon = "faction_moon"
	}
	local registerMaterial = RegisterMaterial
	RegisterMaterial = function(name, ...)
		if name == "faction_tranzit" then
			name = CoD.T6EnhancedMapPictures[UIExpression.DvarString(nil, "mapname")] or name
		end
		return registerMaterial(name, ...)
	end
end

-- P0187 (B0407): the scores of up to eight players in one team (P0185). The list on the HUD has eight rows for the modes
-- with two teams and four for the others, and when there are more scores than rows none of them changes any more. A row
-- without a score is not drawn, so eight rows look the same for up to four players. A row's color is its place's in
-- PlayerColors, which has four. The scoreboard went round those four; its rows get the same colors as the HUD's.
if CoD.CompetitiveScoreboard and CoD.Zombie and CoD.Zombie.PlayerColors and #CoD.Zombie.PlayerColors == 4 then
	CoD.CompetitiveScoreboard.TeamPlayerCount = 8
	local colors = CoD.Zombie.PlayerColors
	colors[5] = { r = 1, g = 0.553, b = 0.341, a = 1 }
	colors[6] = { r = 0.78, g = 0.6, b = 1, a = 1 }
	colors[7] = { r = 1, g = 0.62, b = 0.8, a = 1 }
	colors[8] = { r = 0.63, g = 0.72, b = 0.63, a = 1 }
	local row = CoD.ScoreboardRow
	local rowColor = row and row.GetRowTextColor
	if rowColor then
		row.GetRowTextColor = function(index)
			if UIExpression.DvarString(nil, "ui_gametype") == CoD.Zombie.GAMETYPE_ZGRIEF then
				return rowColor(index)
			end
			local color = colors[(index - 1) % 8 + 1]
			return color.r, color.g, color.b
		end
	end
end
)lua"
#endif
;

// what the game's own require("T6.ffotdmp") gets, and the name the script requires the original under
const char s_ffotdName[] = T6_FFOTD_FILE;
const char s_originalName[] = T6_FFOTD_ORIGINAL_FILE;
RawFile s_enhancedFile = {s_ffotdName, (int)sizeof(s_enhancedLua) - 1, s_enhancedLua};
// the served script was handed to the Lua loader since LUI_CoD_GetRawFile last gave it out (LUI loads on one thread)
bool s_enhancedFileRead;
}  // namespace

// src: Store MP 1406B1680 LUI_CoD_GetRawFile. Enhanced (P0024): the FFOTD script's name gives the enhanced build's Lua,
// and the alias the real script. P0114 (B0052): no file has a name that doesn't fit the buffer, so such a name finds
// none; the original wrote it past the buffer. Otherwise the original's.
#if !defined(T6_STORE_ZM) && !defined(T6_STORE_SP)
void LiveLeaderboard_RegisterLua();  // enhanced/live/live_leaderboard_dw.cpp
#endif
XAssetHeader LUI_CoD_GetRawFile(const char *filename)
{
	char lowered[1024];
	const size_t len = strlen(filename);
	if (len >= sizeof(lowered))
	{
		XAssetHeader none;
		none.rawfile = nullptr;
		return none;
	}
	for (size_t i = 0; i < len; i++)
		lowered[i] = (char)tolower(filename[i]);
	lowered[len] = 0;
	if (!strcmp(lowered, s_ffotdName))
	{
#if !defined(T6_STORE_ZM) && !defined(T6_STORE_SP)
		LiveLeaderboard_RegisterLua();  // the script uses it (P0190)
#endif
		s_enhancedFileRead = false;  // luaL_loadfile looks the file up just before reading it
		XAssetHeader header;
		header.rawfile = &s_enhancedFile;
		return header;
	}
	if (!strcmp(lowered, s_originalName))
		return DB_FindXAssetHeader(ASSET_TYPE_RAWFILE, s_ffotdName, false, 0);
	return DB_FindXAssetHeader(ASSET_TYPE_RAWFILE, lowered, false, 0);
}

struct lua_State;
extern const dvar_t *lui_checksum_enabled;
extern unsigned int s_luiChecksum;
unsigned int LUI_ChecksumContinue(const char *data, int len, unsigned int crc);

// src: Store MP 1406B15F0 LUI_CoD_FFReader. Enhanced (P0024, B0124): the served script's text is handed over once
// per load, then the end of the chunk (null, size 0). The original hands over the whole buffer on every call, which
// only works for the game's bytecode (its loader reads exactly what the header says and stops); Lua source is read
// until the reader says there is no more, so the original made the compiler see the script again and again until it
// gave up ("too many registers"). Every other file is read as in the original.
const char *LUI_CoD_FFReader(lua_State *L, void *ud, size_t *size)
{
	(void)L;
	const RawFile *rawfile = static_cast<const RawFile *>(ud);
	if (!rawfile)
		return nullptr;
	if (rawfile == &s_enhancedFile)
	{
		if (s_enhancedFileRead)
		{
			*size = 0;
			return nullptr;
		}
		s_enhancedFileRead = true;
	}
	*size = rawfile->len;
	if (!rawfile->len)
		return nullptr;
	const dvar_t *checksum = lui_checksum_enabled;
	if (checksum && (checksum->type == DVAR_TYPE_BOOL ? checksum->current.enabled : atoi(checksum->current.string) != 0))
		s_luiChecksum = LUI_ChecksumContinue(rawfile->buffer, rawfile->len, s_luiChecksum);
	return rawfile->buffer;
}
#endif
