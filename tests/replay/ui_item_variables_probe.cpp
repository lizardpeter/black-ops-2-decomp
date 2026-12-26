#include "universal/q_shared.h"
#include "ui/ui_shared.h"
#include <cstring>

#define MS __attribute__((ms_abi))

int ItemParse_dvar(itemDef_s *, int);
int ItemParse_profile(itemDef_s *, int);
int ItemParse_border(itemDef_s *, int);
int MenuParse_border(menuDef_t *, int);

static pc_token_s token;
static int expectedHandle;
static bool haveToken, haveString;
static unsigned trace;

extern "C" int MS ReadToken(int handle, pc_token_s *out)
{
	trace = trace * 5 + (handle == expectedHandle ? 1 : 2);
	*out = token;
	return haveToken;
}
int PC_ReadTokenHandle(int h, pc_token_s *t) { return ReadToken(h, t); }

extern "C" const char *MS Intern(const char *name)
{
	trace = trace * 5 + (std::strcmp(name, token.string) ? 3 : 4);
	return haveString ? token.string : nullptr;
}
const char *String_Alloc(const char *name) { return Intern(name); }

extern "C" int CheckItemVariable(void *original, unsigned op, unsigned seed)
{
	expectedHandle = seed % 37;
	haveToken = (seed % 7) != 0;
	haveString = (seed % 13) != 0;
	token.type = PC_NUMBER;
	token.intvalue = seed & 255;
	std::strcpy(token.string, seed % 3 ? "test_value" : "");
	textDef_s text = {};
	focusItemDef_s focus = {};
	editFieldDef_s edit;
	text.textTypeData.focusItemDef = &focus;
	focus.focusTypeData.editField = &edit;
	itemDef_s item = {};
	item.type = item.dataType = int(seed % 40) - 3;
	if (item.type != 0)
		item.typeData.textDef = &text;
	item.dvar = "old_dvar";
	item.profileVar = "old_profile";
	item.window.border = 42;
	menuDef_t menu = {};
	menu.window.border = 42;
	const auto initial = item;
	std::memset(&edit, seed >> 4, sizeof(edit));
	trace = 0;
	int a = op == 3 ? ((int (MS *)(menuDef_t *, int))original)(&menu, expectedHandle)
	                : ((int (MS *)(itemDef_s *, int))original)(&item, expectedHandle);
	const auto calls = trace;
	const auto expectedItem = item;
	const auto expectedEdit = edit;
	const auto expectedMenu = menu;
	item = initial;
	menu.window.border = 42;
	std::memset(&edit, seed >> 4, sizeof(edit));
	trace = 0;
	int (*handlers[])(itemDef_s *, int) = {ItemParse_dvar, ItemParse_profile, ItemParse_border};
	int b = op == 3 ? MenuParse_border(&menu, expectedHandle) : handlers[op](&item, expectedHandle);
	return a != b || calls != trace || std::memcmp(&item, &expectedItem, sizeof(item))
	    || std::memcmp(&edit, &expectedEdit, sizeof(edit)) || std::memcmp(&menu, &expectedMenu, sizeof(menu));
}
