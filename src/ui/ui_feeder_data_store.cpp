// ui/ui_feeders.cpp and ui_mp/ui_feeders_mp.cpp: data returned by the Store list-box expressions.
#define T6_SOURCE "ui/ui_feeders.cpp"
#ifdef T6_STORE
#include <stdlib.h>
#include <xmmintrin.h>
#include "universal/q_shared.h"
#include "ui/ui_shared.h"

#ifndef T6_STORE_SP
// 0070D530  ui_mp/ui_feeders_mp.cpp:2284 (1403F7800)
bool UI_Project_FeederDataExtended(ControllerIndex_t, UIContextIndex_t, int feeder, listBoxDef_s *, const char *key,
                                   const char **, float *)
{
	// B1310: these four feeders report success for the player fields without writing either output.
	switch (feeder)
	{
	case 3: case 51: case 56: case 63:
		return !I_stricmp(key, "xuid") || !I_stricmp(key, "name");
	default:
		return false;
	}
}
#endif

static int FeederSelection(const listBoxDef_s *list, UIContextIndex_t index)
{
	// B1311: the original indexes cursorPos[-1] if the client is not assigned, reading mousePos.
	return index == INVALID_UI_CONTEXT ? list->mousePos : list->cursorPos[index];
}

// 0070BDB0  ui/ui_feeders.cpp:1611 (1403F4D70), inlined in Campaign.
#ifdef T6_STORE_SP
static
#endif
bool UI_FeederDataExtended(LocalClientNum_t client, itemDef_s *item, const char *key, const char **stringResult,
                           float *floatResult)
{
	listBoxDef_s *list = Item_GetListBoxDef(item);
	if (!list)
		return false;
	const UIContextIndex_t index = Com_LocalClient_GetUIContextIndex(client);
	const int selection = FeederSelection(list, index);
	const int feeder = _mm_cvttss_si32(_mm_set_ss(list->special));
	if (feeder == 54)
	{
		// 0070BD50 UI_FeederDataExtended_DynamicMenu. B1312: neither row nor column is range checked.
		if (!I_stricmp(key, "action"))
		{
			*stringResult = list->rows[selection].eventName;
			return true;
		}
		const int column = atoi(key);
		if (!column)
			return false;
		*stringResult = list->rows[selection].cells[column - 1].stringValue;
		return true;
	}
#ifdef T6_STORE_SP
	return false;
#else
	return UI_Project_FeederDataExtended(Com_LocalClient_GetControllerIndex(client), index, feeder, list, key,
	                                     stringResult, floatResult);
#endif
}

// 0070C3C0  ui/ui_feeders.cpp:1798 (1403F5570)
bool UI_FeederData(LocalClientNum_t client, itemDef_s *item, const char *key, const char **stringResult, float *floatResult)
{
	listBoxDef_s *list = Item_GetListBoxDef(item);
	if (!list)
		return false;
	const UIContextIndex_t index = Com_LocalClient_GetUIContextIndex(client);
	*stringResult = nullptr;
	if (!I_stricmp(key, "count"))
	{
		*floatResult = (float)UI_FeederCount(client, index, list->special, list);
		return true;
	}
	if (!I_stricmp(key, "selection"))
	{
		*floatResult = (float)FeederSelection(list, index);
		return true;
	}
	return UI_FeederDataExtended(client, item, key, stringResult, floatResult);
}
#endif
