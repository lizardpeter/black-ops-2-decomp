// ddl/ddl_api.cpp: the readers and writers the Store builds keep out of line. The server's prints and asserts are gone.
#define T6_SOURCE "ddl/ddl_api.cpp"
#ifdef T6_STORE
#include <stdlib.h>
#include <string.h>

#include "ddl/ddl.h"
#include "ddl/ddl_state.h"
#include "universal/q_shared.h"

int DDL_WriteIntValueInternal(ddlState_t *state, int absoluteOffset, int valueToInsert, unsigned char *buffer);
unsigned long long DDL_ReadInt64ValueInternal(ddlState_t *state, int absoluteOffset, unsigned char *buffer);
int DDL_WriteInt64ValueInternal(ddlState_t *state, int absoluteOffset, unsigned long long valueToInsert,
                                unsigned char *buffer);
int DDL_WriteFixedPointValueInternal(ddlState_t *state, int absoluteOffset, float valueToInsert, unsigned char *buffer);
int DDL_WriteStringValueInternal(ddlState_t *state, int absoluteOffset, const char *valueToInsert, unsigned char *buffer);
int DDL_SetValue(ddlState_t *searchState, const char *value, unsigned char *buffer);

// The size in bits of one of the member's elements
static int ElementSize(const ddlState_t *state)
{
	return state->member->size / state->member->arraySize;
}

// 00857A10  ddl/ddl_api.cpp:1204 (DDL_WriteUIntValueInternal), inlined
static int WriteUIntValue(ddlState_t *state, int absoluteOffset, unsigned int value, unsigned char *buffer)
{
	if (DDL_WriteUIntValueIfChanged(buffer, absoluteOffset, ElementSize(state), value) == DDL_INTVALUE_ERROR)
	{
		state->returnCode = DDL_RC_BUFFER_IO_ERROR;
		return 0;
	}
	state->returnCode = DDL_RC_SUCCESS;
	return 1;
}

// 00857900  ddl/ddl_api.cpp:1145 (14051F3F0): sets the buffer's changed flag when it writes. The buffer is read before
// it is tested.
ddlIntValueChanged_e DDL_WriteUIntValueIfChanged(unsigned char *buffer, int offset, int size, unsigned int valueToInsert)
{
	if (offset < 0 || (unsigned int)(size - 1) > 31)
		return DDL_INTVALUE_ERROR;
	if (DDL_Buffer_ReadBits(buffer, offset, size) == valueToInsert)
		return DDL_INTVALUE_SAME;
	DDL_Buffer_WriteBits(buffer, offset, size, valueToInsert);
	if (buffer)
		buffer[8] |= 1;
	return DDL_INTVALUE_CHANGED;
}

// 00857AD0  ddl/ddl_api.cpp:1222 (14051F470)
int DDL_WriteIntValueInternal(ddlState_t *state, int absoluteOffset, int valueToInsert, unsigned char *buffer)
{
	const unsigned int mask = (unsigned int)(1LL << (ElementSize(state) & 63)) - 1;
	return WriteUIntValue(state, absoluteOffset, mask & (unsigned int)valueToInsert, buffer);
}

// 008581F0  ddl/ddl_api.cpp:1491 (14051F6D0). The value isn't cut to the member's size here, so a negative one in a
// narrow member always counts as a change.
extern "C" int DDL_SetInt(ddlState_t *searchState, int value, unsigned char *buffer)
{
	if (!buffer || !DDL_IsStateReadyForIO(searchState))
		return 0;
	return WriteUIntValue(searchState, searchState->absoluteOffset, (unsigned int)value, buffer);
}

// 00858660  ddl/ddl_api.cpp:1686 (14051FA20, DDL_WriteValueInternal inlined): the value as text, by the member's type.
// A state with no member crashes: it is used before DDL_IsStateReadyForIO tests it.
int DDL_SetValue(ddlState_t *searchState, const char *value, unsigned char *buffer)
{
	if (searchState->member->arraySize > 1 && searchState->arrayIndex == -1)
		return 0;
	if (!buffer || !DDL_IsStateReadyForIO(searchState))
		return 0;
	const int absoluteOffset = searchState->absoluteOffset;
	switch (searchState->member->type)
	{
	case DDL_BYTE_TYPE:
	case DDL_SHORT_TYPE:
	case DDL_UINT_TYPE:
		return WriteUIntValue(searchState, absoluteOffset, I_atoui(value), buffer);
	case DDL_INT_TYPE:
		return WriteUIntValue(searchState, absoluteOffset, (unsigned int)atoi(value), buffer);
	case DDL_INT64_TYPE:
		return DDL_WriteInt64ValueInternal(searchState, absoluteOffset, (unsigned long long)_atoi64(value), buffer);
	case DDL_FLOAT_TYPE:
	{
		const float number = (float)atof(value);
		unsigned int bits;
		memcpy(&bits, &number, sizeof(bits));
		return WriteUIntValue(searchState, absoluteOffset, bits, buffer);
	}
	case DDL_FIXEDPOINT_TYPE:
		return DDL_WriteFixedPointValueInternal(searchState, absoluteOffset, (float)atof(value), buffer);
	case DDL_STRING_TYPE:
		return DDL_WriteStringValueInternal(searchState, absoluteOffset, value, buffer);
	default:
		return 0;
	}
}

// 00858A00  ddl/ddl_api.cpp:1952 (14051FD70): the low half first, the high one always 32 bits on
unsigned long long DDL_ReadInt64ValueInternal(ddlState_t *state, int absoluteOffset, unsigned char *buffer)
{
	const int size = ElementSize(state) / 2;
	if (absoluteOffset < 0 || (unsigned int)(size - 1) > 31)
	{
		state->returnCode = DDL_RC_BUFFER_IO_ERROR;
		return 0;
	}
	const unsigned long long low = DDL_Buffer_ReadBits(buffer, absoluteOffset, size);
	const unsigned long long high = DDL_Buffer_ReadBits(buffer, absoluteOffset + 32, size);
	state->returnCode = DDL_RC_SUCCESS;
	return high << 32 | low;
}
#endif
