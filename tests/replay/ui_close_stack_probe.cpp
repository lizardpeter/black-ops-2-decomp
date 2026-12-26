#include "universal/q_shared.h"
#include "ui/ui_main_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))

void UI_CloseFromMenuToTopOfStack(LocalClientNum_t, const char *);
uiInfo_s store_uiRefresh_info;

static UiContext *context;
static menuDef_t menus[18], *target;
static int clearAt;
struct Trace
{
	int lookedUp;
	int count;
	int closed[17], depth[17], effects[17];
};
static Trace calls;

extern "C" menuDef_t *MS Find(const UiContext *dc, const char *name)
{
	calls.lookedUp = dc == context && !std::strcmp(name, "wanted") ? 1 : -1;
	return target;
}
menuDef_t *Menus_FindByName(const UiContext *dc, const char *name) { return Find(dc, name); }

extern "C" void MS Close(LocalClientNum_t client, UiContext *dc, menuDef_t *menu)
{
	int i = calls.count++;
	calls.closed[i] = dc == context && client == LOCAL_CLIENT_0 ? int(menu - menus) : -1;
	calls.depth[i] = dc->openMenuCount;
	calls.effects[i] = dc->enableSlideAndFadeEffectForMenu;
	if (i == clearAt)
		dc->openMenuCount = 0;
	else if (dc->openMenuCount)
		--dc->openMenuCount;
}
void Menus_Close(LocalClientNum_t c, UiContext *dc, menuDef_t *m) { Close(c, dc, m); }

extern "C" int CheckCloseStack(void *original, UiContext *dc, unsigned seed)
{
	unsigned rng = seed;
	auto next = [&]() { rng = rng * 1664525u + 1013904223u; return rng >> 8; };
	UiContext initial = {};
	initial.openMenuCount = seed % 17;
	initial.enableSlideAndFadeEffectForMenu = next() & 1;
	for (int i = 0; i < initial.openMenuCount; ++i)
		initial.menuStack[i].menu = &menus[next() % 14];
	target = seed % 7 ? &menus[next() % 18] : nullptr;
	clearAt = next() % 20;
	context = dc;
	*dc = initial;
	calls = {};
	((void (MS *)(LocalClientNum_t, const char *))original)(LOCAL_CLIENT_0, "wanted");
	const auto expected = calls;
	context = &store_uiRefresh_info.uiDC;
	*context = initial;
	calls = {};
	UI_CloseFromMenuToTopOfStack(LOCAL_CLIENT_0, "wanted");
	return std::memcmp(&calls, &expected, sizeof(calls)) || std::memcmp(dc, context, sizeof(*dc));
}
