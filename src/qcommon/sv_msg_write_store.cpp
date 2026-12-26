// qcommon/sv_msg_write.cpp (CoDMPServer_PC: sv_msg_write.obj), the Store build's functions: which fields of a structure
// go over the network, and the commands' text.
#ifdef T6_STORE
#define T6_SOURCE "qcommon/sv_msg_write.cpp"

#include "demo/demo.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"

enum { DEMO_VERSION = 13, ET_STATE_COUNT = 21 };

T6_STATIC const NetFieldList s_otherNetFieldList[NET_FIELD_TYPE_COUNT] T6_AT("", "s_otherNetFieldList");
T6_STATIC const NetFieldList s_stateFieldLists[ET_STATE_COUNT + 1] T6_AT("", "s_stateFieldLists");
// the fields as the films' versions before this one had them, the newest first
extern const NetFieldList *const store_demoNetFieldLists[DEMO_VERSION];    // name made up
extern const NetFieldList *const store_demoStateFieldLists[DEMO_VERSION];  // name made up

// demo/demo_common.cpp (inlined): how old the film is
static inline int Demo_GetVersionsBehind()  // name made up
{
	if (demo.state == DEMO_STATE_IDLE)
		Com_Error(ERR_DROP, "\x15" "Trying to get version of a demo when the demo system is idle.");
	const int behind = DEMO_VERSION - demo.header.version;
	if (behind < 0)
		Com_Error(ERR_DROP, "EXE_ERR_PROCESS_DEMO_FILE_FAILED");
	return behind;
}

// 006D91C0  qcommon/sv_msg_write.cpp:270 (1403B8B80)
const NetFieldList *MSG_GetNetFieldList(netFieldTypes_t fieldType, bool isDemoSnapshot)
{
	if (isDemoSnapshot)
		return &store_demoNetFieldLists[Demo_GetVersionsBehind()][fieldType];
	return &s_otherNetFieldList[fieldType];
}

// qcommon/sv_msg_write.cpp (1403B8AE0): the types from the events' on share a list
const NetFieldList *MSG_GetStateFieldListForEntityType(int eType, bool isDemoSnapshot)
{
	if (isDemoSnapshot)
	{
		const int behind = Demo_GetVersionsBehind();
		return &store_demoStateFieldLists[behind][eType > ET_STATE_COUNT ? ET_STATE_COUNT : eType];
	}
	return &s_stateFieldLists[eType > ET_STATE_COUNT ? ET_STATE_COUNT : eType];
}

// 006D9220  qcommon/sv_msg_write.cpp:309 (1403B8C10): a command into the ring its texts are kept in, from its start
// again when it doesn't fit before the end. Windows' closing quote becomes a plain one and '%' a '.'.
void MSG_WriteReliableCommandToBuffer(const char *pszCommand, char **pszBuffer, char *allocBufferBase,
	int allocBufferLength, int *allocBufferPos)
{
	int length = 0;
	while (pszCommand[length])
		++length;
	int pos = 0;
	if (*allocBufferPos + length < 0x4000)
		pos = *allocBufferPos;
	*pszBuffer = &allocBufferBase[pos];
	*allocBufferPos = pos + 1 + length;
	char *to = *pszBuffer;
	if (!*pszCommand)
	{
		*to = '\0';
		return;
	}
	int i = 0;
	for (; pszCommand[i]; ++i)
	{
		const char c = pszCommand[i];
		to[i] = c == '\x92' ? '\'' : c == '%' ? '.' : c;
	}
	(*pszBuffer)[i] = '\0';
}
#endif
