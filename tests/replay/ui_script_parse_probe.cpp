#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "ui/ui_shared.h"
#include <cstring>
#include <cstdlib>
#define MS __attribute__((ms_abi))

void Script_Open(LocalClientNum_t, UiContext *, itemDef_s *, const char **);
void Script_OpenImmediate(LocalClientNum_t, UiContext *, itemDef_s *, const char **);
void Script_OpParse(int *, const char **);

static dvar_t dvar;
static UiContext dc;
static bool exists;
static const char *tokens[8];
static unsigned calls, pos;
static char opened[1024], searched[1024];

extern "C" int MS Parse(const char **p, char *out, int len)
{
	calls = calls * 7 + (len == 1024 ? 1 : 2);
	const char *token = tokens[pos++];
	*p = token;
	if (token)
		I_strncpyz(out, token, len);
	return token != nullptr;
}
int String_Parse(const char **p, char *out, int len) { return Parse(p, out, len); }
extern "C" dvar_t *MS Find(const char *name)
{
	calls = calls * 7 + 3;
	I_strncpyz(searched, name, sizeof(searched));
	return exists ? &dvar : nullptr;
}
const dvar_t *Dvar_FindVar(const char *name) { return name && *name ? Find(name) : nullptr; }
extern "C" int MS Open(LocalClientNum_t client, UiContext *context, const char *name)
{
	calls = calls * 7 + (client == LOCAL_CLIENT_0 && context == &dc ? 4 : 5);
	I_strncpyz(opened, name, sizeof(opened));
	return 1;
}
extern "C" int MS Immediate(LocalClientNum_t client, UiContext *context, const char *name)
{
	calls = calls * 7 + 6;
	return Open(client, context, name);
}
int Menus_OpenByName(LocalClientNum_t c, UiContext *d, const char *n) { return Open(c, d, n); }
int Menus_OpenImmediateByName(LocalClientNum_t c, UiContext *d, const char *n) { return Immediate(c, d, n); }
extern "C" int MS ToInt(const char *s) { return std::atoi(s); }

extern "C" int CheckParse(void *original, unsigned op, unsigned seed)
{
	unsigned rng = seed;
	auto next = [&]() { rng = rng * 1664525u + 1013904223u; return rng >> 8; };
	char longText[1100];
	std::memset(longText, 'w', sizeof(longText));
	longText[sizeof(longText) - 1] = 0;
	const char *values[] = {"popup", "menu", "", longText};
	exists = (next() % 5) != 0;
	if (next() & 1)
	{
		dvar.type = DVAR_TYPE_ENUM;
		dvar.domain.enumeration.stringCount = next() % 5 ? 4 : 0;
		dvar.domain.enumeration.strings = values;
		dvar.current.integer = next() % 4;
	}
	else
	{
		dvar.type = DVAR_TYPE_STRING;
		dvar.current.string = next() % 5 ? values[next() % 4] : nullptr;
	}
	std::memset(tokens, 0, sizeof(tokens));
	if (op < 2)
	{
		const char *commands[] = {nullptr, "menu", "", "dvarstring", "DvArStRiNg", "DVARSTRING", longText};
		tokens[0] = commands[seed % 7];
		unsigned count = next() % 5;
		for (unsigned i = 0; i < count; ++i)
			tokens[i + 1] = next() & 1 ? "(" : "\"";
		tokens[count + 1] = values[next() % 4];
		tokens[count + 2] = ")";
	}
	else
	{
		const char *ops[] = {"+", "-", ")", "*", "", "++"};
		const char *nums[] = {"-10", "42a", "0", "", "+0", " 101", "2147483647", nullptr};
		tokens[0] = ops[seed % 6];
		tokens[1] = nums[next() % 8];
		tokens[2] = ")";
	}
	int a = (int)(next() << 8), b = a;
	const char *args = nullptr;
	calls = pos = 0;
	opened[0] = searched[0] = 0;
	if (op < 2)
		((void (MS *)(LocalClientNum_t, UiContext *, itemDef_s *, const char **))original)(LOCAL_CLIENT_0, &dc, nullptr, &args);
	else
		((void (MS *)(int *, const char **))original)(&a, &args);
	char menu[1024], name[1024];
	std::strcpy(menu, opened);
	std::strcpy(name, searched);
	const char *end = args;
	const auto trace = calls;
	calls = pos = 0;
	opened[0] = searched[0] = 0;
	args = nullptr;
	if (op < 2)
		(op ? Script_OpenImmediate : Script_Open)(LOCAL_CLIENT_0, &dc, nullptr, &args);
	else
		Script_OpParse(&b, &args);
	return a != b || end != args || trace != calls || std::strcmp(menu, opened) || std::strcmp(name, searched);
}
