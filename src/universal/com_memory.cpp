// universal/com_memory.cpp (CoDMPServer_PC: com_memory.obj)
//
// String copies kept in the script string table. So far the Store's CopyString, which the Store build inlines into
// each caller (Dvar_RegisterNew, Dvar_Reregister).
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\universal\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "com_memory.cpp"
#define T6_SOURCE "universal/com_memory.cpp"

#include "universal/com_memory.h"

#include <string.h>

#include "clientscript/cscr_memorytree.h"
#include "clientscript/cscr_stringlist.h"
#include "t6_assert.h"

#ifdef T6_STORE
// 007699B0  universal/com_memory.cpp:1949 (inlined in the Store build)
// The string's script string, as its text in the string table (SL_ConvertToString inlined: id 0 is no string). The
// Store revision has no null check (the server asserts; B0048) and no memory type.
const char *CopyString(const char *in)
{
	const unsigned int stringValue = SL_GetStringOfSize(in, 0, (unsigned int)strlen(in) + 1);
	return stringValue ? scrMemTreePub.mt_buffer + 4 + stringValue * 24 : nullptr;
}
#endif
