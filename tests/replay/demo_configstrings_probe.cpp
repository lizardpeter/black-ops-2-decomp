// Run both writers against the original CCS table search, Exp-Golomb encoders and big string writer.
// Dvar enumeration records the bit mask and order, substituting a test value for the system info.
#include <string.h>
#include "client/client.h"
#include "client/cl_parse.h"
#include "universal/com_stringtable_store.h"
#include "universal/dvar.h"

#define MS __attribute__((ms_abi))
clientStatic_t cls;
const void *configStringTable;
int g_dvarCount;
dvar_t *s_sortedDvars[4];
char info2[0x5000];

struct Result
{
	msg_t msg;
	int sortCount, dvarCount, bits[4], ordinals[4];
	char info[64];
	unsigned char bytes[65536];
};
static Result *out;
static char *image;
static const unsigned int *addr;
static char *info;
static const char *systemInfo;
static dvar_t dvars[4];

void Demo_WriteConfigStrings(LocalClientNum_t localClientNum, msg_t *msg);

void MSG_WriteExpGolomb0(msg_t *msg, unsigned int value)
{
	using F = void (MS *)(msg_t *, unsigned int);
	reinterpret_cast<F>(image + addr[6])(msg, value);
}

void MSG_WriteSignedExpGolomb0(msg_t *msg, int value)
{
	using F = void (MS *)(msg_t *, int);
	reinterpret_cast<F>(image + addr[7])(msg, value);
}

void MSG_WriteBigString(msg_t *msg, const char *s)
{
	using F = void (MS *)(msg_t *, const char *);
	reinterpret_cast<F>(image + addr[8])(msg, s);
}

int CCS_FindConfigStringRow(const char *value, int previousRow)
{
	using F = int (MS *)(const char *, int);
	return reinterpret_cast<F>(image + addr[9])(value, previousRow);
}

void Dvar_Sort() { ++out->sortCount; }

void Dvar_InfoStringSingle_Big(const dvar_t *dvar, void *userData)
{
	int i = out->dvarCount++;
	out->bits[i] = *static_cast<int *>(userData);
	out->ordinals[i] = dvar - dvars;
	if (dvar == dvars + 2)
		strcpy(info, systemInfo);
}

extern "C" void MS ConfigSort() { Dvar_Sort(); }
extern "C" void MS ConfigSingle(const dvar_t *dvar, void *data) { Dvar_InfoStringSingle_Big(dvar, data); }
extern "C" void *MS ConfigCopy(void *dest, const void *src, size_t n) { return memcpy(dest, src, n); }
extern "C" int MS ConfigLower(int c) { return tolower(c); }

extern "C" int ConfigSize() { return sizeof(Result); }
extern "C" void ConfigRun(char *base, const unsigned int *rvas, bool original, int flags, int capacity, int bit,
                          Result *result)
{
	image = base;
	addr = rvas;
	out = result;
	memset(out, 0, sizeof(*out));
	memset(out->bytes, 0xA5, sizeof(out->bytes));
	msg_t &msg = out->msg;
	msg.data = out->bytes;
	msg.bit = bit;
	msg.cursize = bit != 0;
	msg.maxsize = capacity;

	const char *rows[] = {"zero", "one", "two", "three", "four", nullptr, "six", "seven", "two", "nine"};
	StringTableCell cells[20];
	short index[20];
	StringTable table = {"test", (flags & 1) ? 2 : 1, 10, cells, index};
	for (int i = 0; i < table.columnCount * table.rowCount; ++i)
	{
		const char *s = i % table.columnCount ? "other" : rows[i / table.columnCount];
		cells[i] = {s, StringTable_HashString(s)};
		int j = i;
		for (; j && cells[index[j - 1]].hash > cells[i].hash; --j)
			index[j] = index[j - 1];
		index[j] = i;
	}
	if (flags & 2)
		table.columnCount = 0;
	configStringTable = flags & 4 ? nullptr : &table;
	*reinterpret_cast<const void **>(image + addr[2]) = configStringTable;

	info = original ? image + addr[3] : info2;
	memset(info, 'X', 64);
	systemInfo = flags & 8 ? "two" : "\\mapname\\test";
	g_dvarCount = (flags >> 4) % 5;
	*reinterpret_cast<int *>(image + addr[4]) = g_dvarCount;
	for (int i = 0; i < g_dvarCount; ++i)
	{
		s_sortedDvars[i] = dvars + ((i + 1) % 4);
		reinterpret_cast<dvar_t **>(image + addr[5])[i] = s_sortedDvars[i];
	}

	gameState_t &state = (original ? reinterpret_cast<clientStatic_t *>(image + addr[1])->gameState : cls.gameState);
	memset(state.stringOffsets, 0, sizeof(state.stringOffsets));
	state.stringData[0] = 0;
	int next = 1;
	auto set = [&](int i, const char *value) {
		state.stringOffsets[i] = next;
		strcpy(state.stringData + next, value);
		next += strlen(value) + 1;
	};
	set(1, "ignored");
	if (flags & 16)
	{
		set(0, "one");
		set(2, "three");
		set(3, "four");
		set(4, "literal%");
		set(5, "six");
		set(6, "six");
	}
	if (flags & 32)
	{
		set(12, "zero");
		set(13, "THREE");
		set(14, "other");
		set(15, "seven");
		set(16, "two");
	}
	if (flags & 64)
		for (int i = 18; i < 2803; i += 11)
			set(i, i % 2 ? "literal" : "nine");
	if (flags & 128)
	{
		set(2803, "one");
		set(2804, "two");
	}

	if (original)
	{
		using F = void (MS *)(LocalClientNum_t, msg_t *);
		reinterpret_cast<F>(image + addr[0])(LOCAL_CLIENT_0, &msg);
	}
	else
		Demo_WriteConfigStrings(LOCAL_CLIENT_0, &msg);
	memcpy(out->info, info, sizeof(out->info));
	msg.data = nullptr;
}
