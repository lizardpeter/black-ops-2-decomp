// ddl/ddl_api.cpp, ddl/ddl_state.cpp: a position in a DDL schema and the value read or written there. The Store
// builds inline DDL_GetUInt and DDL_SetUInt at every use. Layouts: the server PDB's, at the x64 offsets the Store's
// inlined copies read (BG_UnlockablesGetGunXPFromBuffer 140639860: member +8, ddl +0x10; size +8, type +0x10,
// arraySize +0x24 of the member; size +4 of the definition).
#pragma once
#ifdef T6_STORE

enum ddlPrimitiveTypes_e
{
	DDL_BYTE_TYPE = 0,
	DDL_SHORT_TYPE = 1,
	DDL_UINT_TYPE = 2,
	DDL_INT_TYPE = 3,
	DDL_INT64_TYPE = 4,
	DDL_FLOAT_TYPE = 5,
	DDL_FIXEDPOINT_TYPE = 6,
	DDL_STRING_TYPE = 7,
	DDL_STRUCT_TYPE = 8,
	DDL_ENUM_TYPE = 9,
};

enum ddlReturnCodes_e
{
	DDL_RC_SUCCESS = 0,
	DDL_RC_BUFFER_IO_ERROR = -2,
	DDL_RC_MEMBER_NULL = -4,
	DDL_RC_MEMBER_INVALID = -5,
	DDL_RC_OFFSET_INVALID = -6,
};

enum ddlIntValueChanged_e
{
	DDL_INTVALUE_ERROR = -1,
	DDL_INTVALUE_SAME = 0,
	DDL_INTVALUE_CHANGED = 1,
};

struct ddlMemberDef_t
{
	const char *name;
	int size;  // in bits, of all the elements
	int offset;
	int type;  // ddlPrimitiveTypes_e
	int externalIndex;
	unsigned int rangeLimit;
	unsigned int serverDelta;
	unsigned int clientDelta;
	int arraySize;
	int enumIndex;
	int permission;
};
static_assert(sizeof(ddlMemberDef_t) == 0x30, "ddlMemberDef_t");
static_assert(__builtin_offsetof(ddlMemberDef_t, type) == 0x10, "ddlMemberDef_t.type");
static_assert(__builtin_offsetof(ddlMemberDef_t, arraySize) == 0x24, "ddlMemberDef_t.arraySize");

struct ddlDef_t
{
	int version;
	int size;  // in bits
	// structList .. next: not read here
};
static_assert(__builtin_offsetof(ddlDef_t, size) == 4, "ddlDef_t.size");

struct ddlState_t
{
	int absoluteOffset;  // in bits
	int arrayIndex;
	ddlMemberDef_t *member;
	const ddlDef_t *ddl;
	ddlReturnCodes_e returnCode;
};
static_assert(sizeof(ddlState_t) == 0x20, "ddlState_t");
static_assert(__builtin_offsetof(ddlState_t, member) == 8, "ddlState_t.member");
static_assert(__builtin_offsetof(ddlState_t, ddl) == 0x10, "ddlState_t.ddl");
static_assert(__builtin_offsetof(ddlState_t, returnCode) == 0x18, "ddlState_t.returnCode");

// ddl_state.cpp: moves `to` from `from` down `depth` names (members, or array elements by index); 0 if one is missing.
extern "C" int DDL_MoveTo(const ddlState_t *from, ddlState_t *to, int depth, ...);
extern "C" int DDL_SetInt(ddlState_t *searchState, int value, unsigned char *buffer);
int DDL_BitwiseCopy(ddlState_t *fromState, ddlState_t *toState, unsigned char *fromBuffer, unsigned char *toBuffer);
ddlIntValueChanged_e DDL_WriteUIntValueIfChanged(unsigned char *buffer, int offset, int size, unsigned int value);
extern "C" unsigned int DDL_Buffer_ReadBits(unsigned char *buffer, int offset, int size);

// 00856D80  ddl/ddl_api.cpp:224 (inlined)
static inline int DDL_IsStateReadyForIO(ddlState_t *state)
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
	if (state->ddl->size <= state->absoluteOffset)
	{
		state->returnCode = DDL_RC_OFFSET_INVALID;
		return 0;
	}
	return 1;
}

// 00858850  ddl/ddl_api.cpp:1856 (14051FC80, and inlined at most uses): the value at searchState, 0 when it can't be read
inline unsigned int DDL_GetUInt(ddlState_t *searchState, unsigned char *buffer)
{
	if (!buffer || !DDL_IsStateReadyForIO(searchState))
		return 0;
	const int size = searchState->member->size / searchState->member->arraySize;
	if (searchState->absoluteOffset < 0 || (unsigned int)(size - 1) > 31)
	{
		searchState->returnCode = DDL_RC_BUFFER_IO_ERROR;
		return 0;
	}
	searchState->returnCode = DDL_RC_SUCCESS;
	return DDL_Buffer_ReadBits(buffer, searchState->absoluteOffset, size);
}

// 00858270  ddl/ddl_api.cpp:1504 (inlined)
static inline int DDL_SetUInt(ddlState_t *searchState, unsigned int value, unsigned char *buffer)
{
	if (!buffer || !DDL_IsStateReadyForIO(searchState))
		return 0;
	const int size = searchState->member->size / searchState->member->arraySize;
	if (DDL_WriteUIntValueIfChanged(buffer, searchState->absoluteOffset, size, value) == DDL_INTVALUE_ERROR)
	{
		searchState->returnCode = DDL_RC_BUFFER_IO_ERROR;
		return 0;
	}
	searchState->returnCode = DDL_RC_SUCCESS;
	return 1;
}
#endif
