// Test case-sensitive reuse, insertion in the first hole and the full table.
#include "game/g_script_args_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
server_t sv;
scrMemTreePub_t scrMemTreePub;
int G_GetHintStringIndex(int *index, const char *string);
static int written;
static const char *value;

void I_strncpyz(char *dest, const char *src, int size)
{
	std::strncpy(dest, src, size - 1);
	dest[size - 1] = 0;
}

void SV_SetConfigstring(int index, const char *text)
{
	written = index;
	value = text;
}

extern "C" MS void SetHint(int index, const char *text)
{
	SV_SetConfigstring(index, text);
}

extern "C" int CheckHints(unsigned char *entry, server_t *original, scrMemTreePub_t *tree)
{
	char pool[1200] = {};
	scrMemTreePub.mt_buffer = tree->mt_buffer = pool;
	strcpy(pool + 24 + 4, "USE");
	strcpy(pool + 48 + 4, "use");
	memset(pool + 96 + 4, 'a', 1025);
	char truncated[1024];
	memset(truncated, 'a', 1023);
	truncated[1023] = 0;
	const char *queries[] = {"use", "USE", "Use", "", truncated, pool + 96 + 4};
	auto lookup = reinterpret_cast<int (MS *)(int *, const char *)>(entry);
	for (int hole = 0; hole <= 96; ++hole)
	{
		for (int i = 0; i < 96; ++i)
		{
			unsigned short id = i == hole ? (hole & 1 ? 3 : 0) : i == 95 ? 2 : i == 70 ? 4 : 1;
			sv.configstrings[0x188 + i] = original->configstrings[0x188 + i] = id;
		}
		for (auto query : queries)
		{
			int index = -2, actualIndex = -2;
			written = -1;
			value = nullptr;
			int expected = lookup(&index, query);
			int expectedWrite = written;
			const char *expectedValue = value;
			written = -1;
			value = nullptr;
			if (G_GetHintStringIndex(&actualIndex, query) != expected || index != actualIndex ||
			    written != expectedWrite || value != expectedValue)
				return hole + 1;
		}
	}
	return 0;
}
