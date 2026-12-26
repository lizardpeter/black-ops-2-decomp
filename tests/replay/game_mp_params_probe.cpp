// Store MP script parameter handling: compare callbacks and VM error state as well as return values.
#include "clientscript/cscr_memorytree.h"
#include "clientscript/cscr_vm.h"
#include "server/server.h"
#include "universal/dvar.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>

#define MS __attribute__((ms_abi))

serverStatic_t svs;
const dvar_t *tu12_validate_bonus_cards_on_server;
bool IsBonusCardItemActive(int clientNum, int itemIndex, int loadoutClass, int bonusCard);

static int restrictedCall;

bool ItemRestricted(int clientNum, int itemIndex)
{
	restrictedCall = 100 + 10 * clientNum + itemIndex;
	return itemIndex == 2;
}
extern "C" MS bool Restricted(int clientNum, int itemIndex)
{
	return ItemRestricted(clientNum, itemIndex);
}

extern "C" int CheckCard(unsigned char *image, const unsigned *rva)
{
	static client_t clients[2];
	svs.clients = clients;
	*reinterpret_cast<client_t **>(image + rva[2]) = clients;
	auto original = reinterpret_cast<bool (MS *)(int, int, int, int)>(image + rva[0]);
	dvar_t check = {};
	check.type = DVAR_TYPE_BOOL;
	for (int mode = 0; mode < 3; ++mode)
	{
		check.current.enabled = mode == 2;
		tu12_validate_bonus_cards_on_server = mode ? &check : nullptr;
		*reinterpret_cast<const dvar_t **>(image + rva[3]) = tu12_validate_bonus_cards_on_server;
		for (int client = 0; client < 2; ++client)
		for (int item = -1; item < 3; ++item)
		for (int slot = 0; slot < 12; ++slot)
		for (int card = 0; card < 9; ++card)
		{
			if (slot < 10)
				clients[client].bonusCardsActive[slot] = (client ? 0x55 : 0xAA) ^ slot;
			restrictedCall = 0;
			bool expected = original(client, item, slot, card);
			int called = restrictedCall;
			restrictedCall = 0;
			if (IsBonusCardItemActive(client, item, slot, card) != expected || called != restrictedCall)
				return 1;
		}
	}
	return 0;
}

enum meansOfDeath_t : int;
meansOfDeath_t G_MeansOfDeathFromScriptParam(int index);
unsigned short *modNames[21];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];
scrMemTreePub_t scrMemTreePub;

struct Result
{
	unsigned index;
	int errors, value, param, terminal;
	char message[80];
};
static Result *out;
static unsigned id;

unsigned int Scr_GetConstString(scriptInstance_t inst, unsigned int index)
{
	out->index = index + 100 * inst;
	return id;
}
void Scr_SetErrorMessage(scriptInstance_t inst, const char *error)
{
	std::snprintf(out->message, sizeof(out->message), "%d %s", inst, error);
}
void Scr_ErrorInternal(scriptInstance_t inst)
{
	out->errors += 1 + inst;
}
char *va(const char *format, ...)
{
	static char text[64];
	va_list args;
	va_start(args, format);
	const char *name = va_arg(args, const char *);
	va_end(args);
	std::snprintf(text, sizeof(text), format, name ? name : "(null)");
	return text;
}
extern "C" MS unsigned int ConstString(scriptInstance_t i, unsigned n) { return Scr_GetConstString(i, n); }
extern "C" MS void Message(scriptInstance_t i, const char *s) { Scr_SetErrorMessage(i, s); }
extern "C" MS void Error(scriptInstance_t i) { Scr_ErrorInternal(i); }
extern "C" MS char *Format(const char *fmt, const char *s) { return va(fmt, s); }

extern "C" int CheckDeath(unsigned char *image, const unsigned *rva)
{
	unsigned short names[21];
	for (int i = 0; i < 21; ++i)
	{
		names[i] = i + 1;
		modNames[i] = &names[i];
	}
	memcpy(image + rva[4], modNames, sizeof(modNames));
	char pool[24 * 23] = {};
	strcpy(pool + 24 * 22 + 4, "unknown");
	scrMemTreePub.mt_buffer = pool;
	*reinterpret_cast<char **>(image + rva[5]) = pool;
	auto original = reinterpret_cast<int (MS *)(int)>(image + rva[1]);
	auto &param = *reinterpret_cast<int *>(image + rva[6]);
	auto &terminal = image[rva[7]];
	for (unsigned i = 0; i < 46; ++i)
	{
		id = i % 23 + ((i / 23) << 16);
		Result expected = {}, actual = {};
		out = &expected;
		param = -1;
		terminal = 1;
		expected.value = original(i);
		expected.param = param;
		expected.terminal = terminal;
		out = &actual;
		gScrVarPub[0].error_index = -1;
		gScrVmPub[0].terminal_error = true;
		actual.value = G_MeansOfDeathFromScriptParam(i);
		actual.param = gScrVarPub[0].error_index;
		actual.terminal = gScrVmPub[0].terminal_error;
		if (memcmp(&actual, &expected, sizeof(actual)))
			return 1 + i;
	}
	return 0;
}
