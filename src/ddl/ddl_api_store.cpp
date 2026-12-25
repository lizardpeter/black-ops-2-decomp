// ddl/ddl_api.cpp: the readers and writers the Store builds keep out of line. The server's prints and asserts are gone.
#define T6_SOURCE "ddl/ddl_api.cpp"
#ifdef T6_STORE
#include <stdlib.h>
#include <string.h>

#include "ddl/ddl.h"
#include "ddl/ddl_state.h"
#include "live/live_stats_store.h"
#include "universal/q_shared.h"

int Cmd_Argc();
const char *Cmd_Argv(int argIndex);
float DDL_ReadFixedPointValueInternal(ddlState_t *state, int absoluteOffset, unsigned char *buffer);
int DDL_WriteFixedPointValueInternal(ddlState_t *state, int absoluteOffset, float valueToInsert, unsigned char *buffer);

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

// 00857B80  ddl/ddl_api.cpp:1233 (14051F4E0): the low half first, the high one always 32 bits on
int DDL_WriteInt64ValueInternal(ddlState_t *state, int absoluteOffset, unsigned long long valueToInsert,
                                unsigned char *buffer)
{
	const int size = ElementSize(state) / 2;
	if (DDL_WriteUIntValueIfChanged(buffer, absoluteOffset, size, (unsigned int)valueToInsert) == DDL_INTVALUE_ERROR ||
	    DDL_WriteUIntValueIfChanged(buffer, absoluteOffset + 32, size, (unsigned int)(valueToInsert >> 32)) ==
	        DDL_INTVALUE_ERROR)
	{
		state->returnCode = DDL_RC_BUFFER_IO_ERROR;
		return 0;
	}
	state->returnCode = DDL_RC_SUCCESS;
	return 1;
}

// What one step of a fixed point member is worth: its rangeLimit is how many bits the fraction has
static float FixedPointStep(const ddlState_t *state)
{
	return (float)(1.0 / (double)(1 << (state->member->rangeLimit & 31)));
}

// 00857D10  ddl/ddl_api.cpp:1278 (14051F580)
int DDL_WriteFixedPointValueInternal(ddlState_t *state, int absoluteOffset, float valueToInsert, unsigned char *buffer)
{
	return WriteUIntValue(state, absoluteOffset, (unsigned int)(long long)(valueToInsert / FixedPointStep(state)), buffer);
}

// 00858D00  ddl/ddl_api.cpp:2059 (14051FEC0)
float DDL_ReadFixedPointValueInternal(ddlState_t *state, int absoluteOffset, unsigned char *buffer)
{
	const int size = ElementSize(state);
	if (absoluteOffset < 0 || (unsigned int)(size - 1) > 31)
	{
		state->returnCode = DDL_RC_BUFFER_IO_ERROR;
		return 0.0f;
	}
	state->returnCode = DDL_RC_SUCCESS;
	const unsigned int value = DDL_Buffer_ReadBits(buffer, absoluteOffset, size);
	return FixedPointStep(state) * (float)value;
}

// 00857DE0  ddl/ddl_api.cpp:1292 (14051F600)
// The null at the end is written only when there is room for it: a string that fills the member, or is cut to it, has none.
int DDL_WriteStringValueInternal(ddlState_t *state, int absoluteOffset, const char *valueToInsert, unsigned char *buffer)
{
	unsigned int length = (unsigned int)strlen(valueToInsert);
	const unsigned int maxLength = ElementSize(state) / 8;
	if (maxLength < length)
		length = maxLength;
	else if (length < maxLength)
		++length;
	if (absoluteOffset < 0)
	{
		state->returnCode = DDL_RC_BUFFER_IO_ERROR;
		return 0;
	}
	for (; length; --length)
	{
		DDL_Buffer_WriteBits(buffer, absoluteOffset, 8, (unsigned char)*valueToInsert++);
		absoluteOffset += 8;
	}
	if (buffer)
		buffer[8] |= 1;
	state->returnCode = DDL_RC_SUCCESS;
	return 1;
}

extern char s_ddlStringBuffers[64][65];  // DDL_ReadStringValueInternal's strings
extern int s_ddlStringBufferIndex;
// 008590A0  ddl/ddl_api.cpp:2189 (14051FF50): in one of 64 buffers taken in turn; more than 64 characters are cut
const char *DDL_ReadStringValueInternal(ddlState_t *state, int absoluteOffset, unsigned char *buffer)
{
	const int index = s_ddlStringBufferIndex % 64;
	char *string = s_ddlStringBuffers[index];
	memset(string, 0, 64);
	const int arraySize = state->member->arraySize;
	int length = state->member->size / (arraySize > 1 ? arraySize : 1) / 8;
	if (length > 64)
		length = 64;
	if (absoluteOffset < 0)
	{
		state->returnCode = DDL_RC_BUFFER_IO_ERROR;
	}
	else
	{
		for (int i = 0; i < length; ++i)
		{
			string[i] = (char)DDL_Buffer_ReadBits(buffer, absoluteOffset, 8);
			absoluteOffset += 8;
			if (!string[i])
				break;
		}
		string[length] = 0;
		state->returnCode = DDL_RC_SUCCESS;
	}
	s_ddlStringBufferIndex = index + 1;
	return string;
}

// 00859330  ddl/ddl_api.cpp:2280 (140520070)
// True for every type it knows, whether the value could be read or not (0 then, and the state's return code).
int DDL_ReadValueInternal(ddlState_t *state, int absoluteOffset, ddlValue_t *result, unsigned char *buffer)
{
	if (!state->member)
	{
		state->returnCode = DDL_RC_MEMBER_NULL;
		return 0;
	}
	if (state->member->type == DDL_STRUCT_TYPE || state->member->type == DDL_ENUM_TYPE)
	{
		state->returnCode = DDL_RC_MEMBER_INVALID;
		return 0;
	}
	switch (state->member->type)
	{
	case DDL_BYTE_TYPE:
	case DDL_SHORT_TYPE:
	case DDL_UINT_TYPE:
	case DDL_INT_TYPE:
	case DDL_FLOAT_TYPE:
	{
		const int size = ElementSize(state);
		if (absoluteOffset < 0 || (unsigned int)(size - 1) > 31)
		{
			result->uintValue = 0;
			state->returnCode = DDL_RC_BUFFER_IO_ERROR;
			return 1;
		}
		state->returnCode = DDL_RC_SUCCESS;
		result->uintValue = DDL_Buffer_ReadBits(buffer, absoluteOffset, size);
		if (state->member->type == DDL_INT_TYPE)
		{
			// the sign, from the size of the whole array: right only for a member that isn't one
			const int unused = (32 - state->member->size) & 31;
			result->intValue = result->intValue << unused >> unused;
		}
		return 1;
	}
	case DDL_INT64_TYPE:
	{
		const int size = ElementSize(state) / 2;
		if (absoluteOffset < 0 || (unsigned int)(size - 1) > 31)
		{
			result->uint64Value = 0;
			state->returnCode = DDL_RC_BUFFER_IO_ERROR;
			return 1;
		}
		const unsigned long long high = DDL_Buffer_ReadBits(buffer, absoluteOffset + 32, size);
		result->uint64Value = high << 32 | DDL_Buffer_ReadBits(buffer, absoluteOffset, size);
		state->returnCode = DDL_RC_SUCCESS;
		return 1;
	}
	case DDL_FIXEDPOINT_TYPE:
		result->fixedPointValue = DDL_ReadFixedPointValueInternal(state, absoluteOffset, buffer);
		return 1;
	case DDL_STRING_TYPE:
		result->stringPtr = DDL_ReadStringValueInternal(state, absoluteOffset, buffer);
		return 1;
	default:
		return 0;
	}
}

// 00858380  ddl/ddl_api.cpp (14051F780)
int DDL_SetFloat(ddlState_t *searchState, float value, unsigned char *buffer)
{
	if (!buffer || !DDL_IsStateReadyForIO(searchState))
		return 0;
	unsigned int bits;
	memcpy(&bits, &value, sizeof(bits));
	return WriteUIntValue(searchState, searchState->absoluteOffset, bits, buffer);
}

// 008586F0  ddl/ddl_api.cpp:1709 (14051FBD0), DDL_Buffer_WriteBits inlined: this many bits cleared
int DDL_SetBits(unsigned char *buffer, int bitOffset, int bitSize)
{
	for (int written = 0; written < bitSize;)
	{
		unsigned int size = bitSize - written;
		if (size > 32)
			size = 32;
		DDL_Buffer_WriteBits(buffer, bitOffset, size, 0);
		bitOffset += size;
		written += size;
	}
	return 1;
}

// 00859720  ddl/ddl_api.cpp:687 (14051F160): clears the state's element, or the whole array when it is at none
void DDL_ZeroState(ddlState_t *state, unsigned char *buffer)
{
	const ddlMemberDef_t *member = state->member;
	const int bitOffset = state->absoluteOffset;
	const int bitSize =
	    member->arraySize > 1 && state->arrayIndex != -1 ? member->size / member->arraySize : member->size;
	const int bitEnd = bitOffset + bitSize;
	if (bitSize <= 0)
		return;
	int firstByte = bitOffset / 8;
	if (bitOffset % 8)
	{
		const int toByte = 8 - bitOffset % 8;
		DDL_SetBits(buffer, bitOffset, toByte <= bitSize ? toByte : bitSize);
		++firstByte;
	}
	const int byteCount = bitEnd / 8 - firstByte;
	if (byteCount > 0)
		memset(buffer + 48 + firstByte, 0, byteCount);
	const int lastBits = bitEnd % 8;
	if (lastBits && bitOffset <= bitEnd - lastBits)
		DDL_SetBits(buffer, bitEnd - lastBits, lastBits);
}

// 00856E20  ddl/ddl_api.cpp:253 (14051E550): down the names, or places in arrays, that are the command's arguments
int DDL_GetStateForCmdPath(ddlState_t *state, int startArg, int endArg)
{
	if (!state)
		return 0;
	for (; startArg < endArg; ++startArg)
	{
		const ddlMemberDef_t *member = state->member;
		if (member && member->arraySize >= 2 && member->enumIndex == -1 && state->arrayIndex == -1)
		{
			const int arrayIndex = atoi(Cmd_Argv(startArg));
			state->arrayIndex = arrayIndex;
			state->absoluteOffset += member->size / member->arraySize * arrayIndex;
		}
		else if (!DDL_Lookup_MoveTo(state, Cmd_Argv(startArg), state))
		{
			return 0;
		}
	}
	return 1;
}

// 00857730  ddl/ddl_api.cpp:937 (14051F370)
extern "C" int DDL_MoveTo(const ddlState_t *from, ddlState_t *to, int depth, ...)
{
	to->absoluteOffset = from->absoluteOffset;
	to->arrayIndex = from->arrayIndex;
	to->ddl = from->ddl;
	to->member = from->member;
	__builtin_va_list names;
	__builtin_va_start(names, depth);
	for (int i = 0; i < depth; ++i)
	{
		if (!DDL_Lookup_MoveTo(to, __builtin_va_arg(names, const char *), to))
			return 0;
	}
	__builtin_va_end(names);
	return 1;
}

// 008585C0  ddl/ddl_api.cpp:1654 (14051F830, DDL_WriteValueInternal 00857F10 inlined). A state with no member crashes,
// as the other one's does.
int DDL_SetValue(ddlState_t *searchState, ddlValue_t value, unsigned char *buffer)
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
	case DDL_FLOAT_TYPE:
		return WriteUIntValue(searchState, absoluteOffset, value.uintValue, buffer);
	case DDL_INT_TYPE:
		return DDL_WriteIntValueInternal(searchState, absoluteOffset, value.intValue, buffer);
	case DDL_INT64_TYPE:
		return DDL_WriteInt64ValueInternal(searchState, absoluteOffset, value.uint64Value, buffer);
	case DDL_FIXEDPOINT_TYPE:
		return DDL_WriteFixedPointValueInternal(searchState, absoluteOffset, value.fixedPointValue, buffer);
	case DDL_STRING_TYPE:
		return DDL_WriteStringValueInternal(searchState, absoluteOffset, value.stringPtr, buffer);
	default:
		return 0;
	}
}

extern const dvar_t *tu3_resetStatsOnFailedValidate;
int DDL_ValidateHeader(unsigned char *buffer, int bufferSize, const ddlDef_t *ddl, const char *ddlFileName,
                       const char *unknown);

struct ddlBufferHeader  // name made up: the 48 bytes before a buffer's bits; what is there is big-endian
{
	int checksum;
	unsigned int version;
	unsigned char flags;
	unsigned char unknown9;
	unsigned short headerVersion;
	unsigned short magic;
	unsigned char unknownE[0x30 - 0xE];
};
static_assert(sizeof(ddlBufferHeader) == 0x30, "ddlBufferHeader");

static inline int DDL_GetBufferSize(const ddlDef_t *ddl)
{
	if (!ddl)
		return 0;
	const int bits = ddl->size + 8 * (int)sizeof(ddlBufferHeader);
	return bits % 8 ? bits / 8 + 1 : bits / 8;
}

static inline void DDL_ResetBufferInternal(unsigned char *buffer, int bufferSize, const ddlDef_t *ddl)
{
	if (!buffer || !ddl)
		return;
	memset(buffer, 0, bufferSize);
	ddlBufferHeader *header = reinterpret_cast<ddlBufferHeader *>(buffer);
	header->version = __builtin_bswap32(ddl->version);
	header->checksum = 0;
	header->headerVersion = __builtin_bswap16(2);
	header->magic = __builtin_bswap16(0xBEEF);
	header->flags = 0;
}

static inline void DDL_CheckBufferSize(int bufferSize, const ddlDef_t *ddl)  // name made up
{
	const int required = DDL_GetBufferSize(ddl);
	if (bufferSize < required)
	{
		Com_Error(ERR_DROP,
		          "DDL: Buffer validation error - buffer is not large enough to accommodate this DDL. %d bytes required.\n",
		          required);
	}
}

// 00857140  ddl/ddl_api.cpp:540 (14051EBA0): emptied first, checked for its size after
void DDL_ResetAndAssociateBuffer(unsigned char *buffer, int bufferSize, const ddlDef_t *ddl)
{
	memset(buffer, 0, bufferSize);
	DDL_CheckBufferSize(bufferSize, ddl);
	DDL_ResetBufferInternal(buffer, bufferSize, ddl);
}

// 00859BC0  ddl/ddl_api.cpp:515 (14051EA00): a buffer that isn't of this definition is emptied, where a dvar has it so
int DDL_AssociateBufferNonDestructive(unsigned char *buffer, int bufferSize, const ddlDef_t *ddl, const char *ddlFileName,
                                      const char *unknown)
{
	DDL_CheckBufferSize(bufferSize, ddl);
	const int isValid = DDL_ValidateHeader(buffer, bufferSize, ddl, ddlFileName, unknown);
	if (!isValid && Store_DvarGetBool(tu3_resetStatsOnFailedValidate))
		DDL_ResetBufferInternal(buffer, bufferSize, ddl);
	return isValid;
}
#endif
