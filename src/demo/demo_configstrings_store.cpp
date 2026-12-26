// demo/demo_playback.cpp (CoDMPServer_PC: demo_playback.obj)
#ifdef T6_STORE
#include "client/client.h"
#include "client/cl_parse.h"
#include "demo/demo_bits.h"
#include "t6_static.h"
#include "universal/com_stringtable_store.h"
#include "universal/dvar.h"

void MSG_WriteExpGolomb0(msg_t *msg, unsigned int value);
void MSG_WriteSignedExpGolomb0(msg_t *msg, int value);
void MSG_WriteBigString(msg_t *msg, const char *s);
int CCS_FindConfigStringRow(const char *value, int previousRow);
void Dvar_InfoStringSingle_Big(const dvar_t *dvar, void *userData);

#define T6_SOURCE "qcommon/dvar_cmds.cpp"
T6_STATIC char info2[0x5000] T6_AT("", "info2");
#undef T6_SOURCE

// 006C43B0  qcommon/dvar_cmds.cpp (inlined)
static char *Dvar_InfoString_Big(int bit)
{
	info2[0] = 0;
	Dvar_Sort();
	for (int i = 0; i < g_dvarCount; ++i)
		Dvar_InfoStringSingle_Big(s_sortedDvars[i], &bit);
	return info2;
}

static void WriteConfigRun(msg_t *msg, int &count, bool empty)
{
	if (!count)
		return;
	// An empty run starts with 01, a run of successive table rows with 000.
	MSG_WriteBitInline(msg, false);
	MSG_WriteBitInline(msg, empty);
	if (!empty)
		MSG_WriteBitInline(msg, false);
	MSG_WriteExpGolomb0(msg, count - 1);
	count = 0;
}

// 00911240  demo/demo_playback.cpp:2866
void Demo_WriteConfigStrings(LocalClientNum_t localClientNum, msg_t *msg)
{
	MSG_WriteByteInline(msg, 2);  // svc_configstring
	int previousRow = 0;
	int emptyCount = 0;
	int sequentialCount = 0;
	for (int i = 0; i < 2805; ++i)  // B0835: one fewer config string than the server
	{
		const char *value = i == 1 ? Dvar_InfoString_Big(8) : CL_GetConfigString(i);
		if (!*value)
		{
			WriteConfigRun(msg, sequentialCount, false);
			++emptyCount;
			continue;
		}

		WriteConfigRun(msg, emptyCount, true);
		const StringTable *table = static_cast<const StringTable *>(configStringTable);
		const char *next = table ? StringTable_GetColumnValueForRow(table, previousRow + 1, 0) : "";
		if (I_strcmp(value, next) == 0)
		{
			++sequentialCount;
			++previousRow;
			continue;
		}

		WriteConfigRun(msg, sequentialCount, false);
		const int row = CCS_FindConfigStringRow(value, previousRow);
		if (row < 0)
		{
			MSG_WriteBitInline(msg, false);
			MSG_WriteBitInline(msg, false);
			MSG_WriteBitInline(msg, true);
			MSG_WriteBigString(msg, value);
		}
		else
		{
			MSG_WriteBitInline(msg, true);
			MSG_WriteSignedExpGolomb0(msg, row - previousRow);
			previousRow = row;
		}
	}
	WriteConfigRun(msg, emptyCount, true);
	WriteConfigRun(msg, sequentialCount, false);
}
#endif
