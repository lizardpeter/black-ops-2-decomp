#include "ui_choice_fixture.h"
int Item_YesNo_HandleKey(UiContext *, itemDef_s *, int);
int Item_DvarEnum_HandleKey(UiContext *, itemDef_s *, int);
int Item_Multi_HandleKey(UiContext *, itemDef_s *, int);
int Item_ProfileMulti_HandleKey(LocalClientNum_t, UiContext *, itemDef_s *, int);

extern "C" int CheckChoice(void *original, ClientGameState *states, unsigned op, unsigned seed)
{
	static const char *strings[] = {"ON", "off", "20", "3.5", "-1", "2", "6.25", "200", "no", "ONE", "ten", "0"};
	static const char *values[] = {nullptr, "", "On", "OFF", "20", "3.5", "-1", "2", "6.25", "NaN", "0", "200",
	                               "                         1"};
	static const int keys[] = {13, 22, 23, 30, 31, 156, 157, 163, 164, 200, 201, 202, 9, 191, 0, -1};
	for (int pass = 0; pass < 2; ++pass)
	{
		std::memset(&s, 0, sizeof(s));
		unsigned rng = seed;
		auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
		clientGameStates[0].controllerIndex = (ControllerIndex_t)next(4);
		clientGameStates[0].localClientNum = next(3) ? LOCAL_CLIENT_0 : (LocalClientNum_t)-1;
		states[0] = clientGameStates[0];
		s.dc.cursor = {next(640) / 3.f, next(480) / 7.f};
		s.dc.isCursorVisible = next(3);
		s.inside = next(2);
		s.value = values[next(13)];
		s.exists = next(4);
		s.hasDomain = next(4);
		s.var.current.integer = next(256);
		s.item.window.dynamicFlags[0] = next(4) ? 6 : next(32);
		s.item.dvar = next(6) ? "current" : next(2) ? "" : nullptr;
		s.item.profileVar = "preference";
		s.item.dataType = op == 1 ? 11 : op == 3 ? 22 : 10;
		s.item.typeData.textDef = &s.text;
		s.text.textTypeData.focusItemDef = &s.focus;
		s.multi.count = next(13);
		s.multi.strDef = next(2);
		s.multi.actionOnEnterPressOnly = !next(6);
		for (int i = 0; i < 12; ++i)
		{
			// A nonempty first label ensures the skip loop can terminate (B1319).
			s.multi.dvarList[i] = !i || next(3) ? strings[i] : next(2) ? "" : nullptr;
			s.multi.dvarStr[i] = strings[i];
			s.multi.dvarValue[i] = i * 1.25f;
		}
		if (next(8))
			s.focus.focusTypeData.multi = &s.multi;
		if (op == 1)
		{
			s.focus.focusTypeData.enumDvar = &s.enumeration;
			s.enumeration.enumDvarName = next(5) ? "options" : nullptr;
			s.domain.type = next(4) ? DVAR_TYPE_ENUM : DVAR_TYPE_INT;
			s.domain.domain.enumeration.stringCount = next(16);
			s.index = next(15);
		}
		const int key = seed % 5 ? keys[next(16)] : next(256);
		if (op == 3)
			s.result = pass ? Item_ProfileMulti_HandleKey(LOCAL_CLIENT_0, &s.dc, &s.item, key)
			                : ((int (MS *)(LocalClientNum_t, UiContext *, itemDef_s *, int))original)(
			                      LOCAL_CLIENT_0, &s.dc, &s.item, key);
		else
		{
			int (*handlers[])(UiContext *, itemDef_s *, int) = {
				Item_YesNo_HandleKey, Item_DvarEnum_HandleKey, Item_Multi_HandleKey};
			s.result = pass ? handlers[op](&s.dc, &s.item, key)
			                : ((int (MS *)(UiContext *, itemDef_s *, int))original)(&s.dc, &s.item, key);
		}
		if (!pass)
			std::memcpy(&expected, &s, sizeof(s));
	}
	return std::memcmp(&s, &expected, sizeof(s));
}
