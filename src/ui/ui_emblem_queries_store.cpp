// ui/ui_emblem.cpp: the Store editor's layer label and icon filters.
#define T6_SOURCE "ui/ui_emblem.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include "t6_static.h"
#include "bgame/bg_unlockables_store.h"
#include "ui/ui_emblem.h"

T6_STATIC const EmblemFilterState s_filterStates[4] T6_AT("", "s_filterStates");
extern CompositeEmblemLayer s_emblem[MAX_EMBLEM_LAYERS];
unsigned char *UI_EmblemPool_Get(uint64_t fileID);

// 00708F50  ui/ui_emblem.cpp:937 (1403EF6E0)
const char *UI_EmblemGetLayerName(int layer)
{
	if ((unsigned)layer >= MAX_EMBLEM_LAYERS || s_emblem[layer].icon == -1)
		return "";
	// B1327: any other invalid icon sends a null description to the formatter.
	return va("%s", BG_EmblemsGetIconDesc(INVALID_CONTROLLER_PORT, s_emblem[layer].icon));
}

static ResultCache *FilteredIcons(ControllerIndex_t controllerIndex, int state, int category)
{
	// B1328: the two reserved categories leave a zero divisor in a set with no custom categories.
	const int count = s_emblemSet->categoryCount - 2;
	category = (count + category % count) % count;
	const EmblemFilterState &filter = s_filterStates[(4 + state % 4) % 4];
	unsigned short include = filter.include;
	if (category)
		include |= 1u << ((category + 2) & 31);
	return BG_EmblemsGetResults(controllerIndex, include, filter.exclude);
}

// 00709070  ui/ui_emblem.cpp:1048 (1403EF750)
int UI_EmblemGetFilterCount(ControllerIndex_t controllerIndex, int state, int category)
{
	return FilteredIcons(controllerIndex, state, category)->count;
}

// 007090F0  ui/ui_emblem.cpp:1068 (1403EF7E0)
short UI_EmblemGetFilterIconID(ControllerIndex_t controllerIndex, int state, int category, int index)
{
	const ResultCache *results = FilteredIcons(controllerIndex, state, category);
	// B1329: unlike the state and category above, a negative index can produce a negative remainder.
	return results->count > 0 ? results->ids[index % results->count] : -1;
}

// 0070A380  ui/ui_emblem.cpp:2046 (1403F1E30), registered as emblemSetClanIdentity.
void UI_EmblemSetClanIdentity_f()
{
	// B1330: only touches the pool entry. The returned emblem is never applied.
	if (Cmd_Argc() == 2)
		UI_EmblemPool_Get(I_atoi64(Cmd_Argv(1)));
}
#endif
