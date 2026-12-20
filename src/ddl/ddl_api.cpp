// ddl/ddl_api.cpp: the DDL stats API. DDL_SetRawBytes is the per-field writer the Store inlines into
// LiveStats_SetStatChangedInternal (its field loop plus the buffer[8] |= 1 dirty flag).
#define T6_ASSERT_FILE "c:\\t6\\code\\src\\ddl\\ddl_api.cpp"
#define T6_SOURCE "ddl/ddl_api.cpp"

#include "ddl/ddl.h"
#include "qcommon/qcommon.h"

// 00857990  ddl/ddl_api.cpp:1168  (inlined into LiveStats_SetStatChangedInternal in the Store)
// Writes `size` bytes of `valueToInsert` into the DDL buffer at bit offset `offset * 8`, one byte at a time, then
// marks the buffer dirty (buffer[8] |= 1).
int DDL_SetRawBytes(unsigned char *buffer, int offset, int size, const char *valueToInsert)
{
	int bitOffset = offset * 8;
	if (bitOffset < 0)
	{
		Com_PrintError(0x20, "DDL: Negative offset %d.\n", offset);
		return 0;
	}
	for (; size != 0; --size)
	{
		const unsigned char b = (unsigned char)*valueToInsert++;
		DDL_Buffer_WriteBits(buffer, bitOffset, 8, b);
		bitOffset += 8;
	}
	if (buffer == nullptr)
	{
		Com_PrintError(0x20, "DDL: Null buffer for user flag ops\n");
		return 1;
	}
	buffer[8] |= 1;
	return 1;
}
