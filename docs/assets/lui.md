# LUI scripts (the menus)

The menus are Havok Script (HKS 5.1) bytecode in raw files: `ui/t6/*.lua` and `ui_mp/t6/*.lua`, mostly in
`patch_mp.ff` and `patch_ui_mp.ff`. `package.path` is `ui_mp/?.lua; ui/?.lua;`, so `require("T6.Menus.OptionsSettings")`
loads `ui/t6/menus/optionssettings.lua`; every load goes through `LUI_CoD_GetRawFile` (`src/lui/lui_cod_fileio.cpp`).

`tools/assets/hks.py` lists a script's functions, instructions and constants. The menu functions are named by the
`SETFIELD` that stores each closure (`CoD.OptionsSettings.CreateAdvancedTab = closure #41`), and the calls show the
widgets' arguments. What the enhanced build's settings rows (P0024) rely on, read that way:

| Function | Arguments |
|---|---|
| `buttonList:addHardwareProfileLeftRightSelector` | label, hardware profile member (a dvar name), hint |
| `buttonList:addHardwareProfileLeftRightSlider` | label, member, min, max, hint |
| `buttonList:addDvarLeftRightSelector` | controller, label, dvar, hint |
| `buttonList:addDvarLeftRightSlider` | controller, label, dvar, min, max, hint |
| hardware profile selector `:addChoice` | label, value |
| dvar selector `:addChoice` | controller, label, value |
| slider | `setNumericDisplayFormatString(fmt)`, `setStepValue(step)`, `setRoundToFraction(f)` |

Choices are matched to the current value through `tonumber`, so numeric choices match a dvar's string. The settings
menu's tabs (`CreateGraphicsTab`, `CreateAdvancedTab`) take (menu, controller), set `menu.buttonList`, and return
their container; Max FPS's choices come from `Button_AddChoices_MaxFPS` (originally Unlimited and 30 to 120).

`LUI_CoD_Init` (Store MP 1406AA840) requires `T6.CoDRoot`, then `T6.main` (or `T6.HUD` in a game), then
`T6.ffotdmp`, Treyarch's "fastfile of the day" patch script. The LUI state isn't created secure (its settings leave
the secure mode 0), so the loader accepts source text as well as bytecode.
