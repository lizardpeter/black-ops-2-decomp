// lui/lui_cod_fileio.cpp, enhanced: the enhanced build's own menu options (P0024; Store MP).
//
// LUI loads its Lua through LUI_CoD_GetRawFile (src/lui/lui_cod_fileio.cpp). LUI_CoD_Init requires "T6.ffotdmp" once
// the menus are loaded (Treyarch's "fastfile of the day" patch script, ui_mp/t6/ffotdmp.lua). Here that name gives a
// raw file of Lua source (the Store's LUI state isn't secure, so source compiles like the game's bytecode): it first
// requires the game's own script under another name ("T6.ffotdmp_original", which gives the real
// ui_mp/t6/ffotdmp.lua), then adds to the settings menu (CoD.OptionsSettings):
// - Max FPS (Advanced, com_maxfps in the hardware profile) offers 30 to 1000 instead of the original's 30 to 120,
//   and the current value when it's another (set in the console or a config);
// - Advanced gains Menu FPS Limit (com_menuMaxFps) and Loading Screen FPS Limit (com_loadingMaxFps, P0021);
// - Graphics gains Field of View Scale (cg_fovScale, P0018), a slider from 0.2 to 2.
// The new rows set their dvars directly, which t6_enhanced.cfg keeps (P0023). Everything else is the original's.
#if defined(T6_STORE) && !defined(T6_STORE_ZM)
#define T6_SOURCE "lui/lui_cod_fileio.cpp"

#include "database/db_registry.h"

#include <ctype.h>
#include <string.h>

namespace
{
const char s_enhancedLua[] = R"lua(-- t6_enhanced: the enhanced build's settings menu options (enhanced/lui/lui_cod_fileio.cpp)
pcall(require, "T6.ffotdmp_original")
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

	local createAdvancedTab = OptionsSettings.CreateAdvancedTab
	OptionsSettings.CreateAdvancedTab = function(menu, controller)
		local tab = createAdvancedTab(menu, controller)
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
		return tab
	end

	local createGraphicsTab = OptionsSettings.CreateGraphicsTab
	OptionsSettings.CreateGraphicsTab = function(menu, controller)
		local tab = createGraphicsTab(menu, controller)
		local list = menu and menu.buttonList
		if list and list.addDvarLeftRightSlider then
			local slider = list:addDvarLeftRightSlider(controller, "FIELD OF VIEW SCALE", "cg_fovScale", 0.2, 2,
				"Multiplies the field of view. 1 is the game's own; the enhanced build's default is 1.6.")
			if slider then
				slider:setNumericDisplayFormatString("%.2f")
				slider:setStepValue(0.05)
			end
		end
		return tab
	end
end
)lua";

// what the game's own require("T6.ffotdmp") gets, and the name the script requires the original under
const char s_ffotdName[] = "ui_mp/t6/ffotdmp.lua";
const char s_originalName[] = "ui_mp/t6/ffotdmp_original.lua";
RawFile s_enhancedFile = {s_ffotdName, (int)sizeof(s_enhancedLua) - 1, s_enhancedLua};
}  // namespace

// src: Store MP 1406B1680 LUI_CoD_GetRawFile. Enhanced (P0024): the FFOTD script's name gives the enhanced build's Lua,
// and the alias the real script. Otherwise the original's, its missing length check included (B0052).
XAssetHeader LUI_CoD_GetRawFile(const char *filename)
{
	char lowered[1024];
	const size_t len = strlen(filename);
	for (size_t i = 0; i < len; i++)
		lowered[i] = (char)tolower(filename[i]);
	lowered[len] = 0;
	if (!strcmp(lowered, s_ffotdName))
	{
		XAssetHeader header;
		header.rawfile = &s_enhancedFile;
		return header;
	}
	if (!strcmp(lowered, s_originalName))
		return DB_FindXAssetHeader(ASSET_TYPE_RAWFILE, s_ffotdName, false, 0);
	return DB_FindXAssetHeader(ASSET_TYPE_RAWFILE, lowered, false, 0);
}
#endif
