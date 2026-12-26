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

struct ddlHash_t  // sorted by the hash
{
	int hash;
	int index;
};

struct ddlStructDef_t
{
	const char *name;
	int size;
	int memberCount;
	ddlMemberDef_t *members;
	ddlHash_t *hashTable;
};
static_assert(sizeof(ddlStructDef_t) == 0x20, "ddlStructDef_t");

struct ddlEnumDef_t
{
	const char *name;
	int memberCount;
	const char **members;
	ddlHash_t *hashTable;
};
static_assert(sizeof(ddlEnumDef_t) == 0x20, "ddlEnumDef_t");

struct ddlDef_t
{
	int version;
	int size;  // in bits
	ddlStructDef_t *structList;
	int structCount;
	ddlEnumDef_t *enumList;
	int enumCount;
	ddlDef_t *next;  // another version
};
static_assert(sizeof(ddlDef_t) == 0x30, "ddlDef_t");
static_assert(__builtin_offsetof(ddlDef_t, next) == 0x28, "ddlDef_t.next");

struct ddlRoot_t
{
	const char *name;
	ddlDef_t *ddlDef;
};
static_assert(__builtin_offsetof(ddlRoot_t, ddlDef) == 8, "ddlRoot_t.ddlDef");

struct ddlBufferHeader_t
{
	unsigned int checksum;
	int version;
	unsigned char flags;
	unsigned short codeVersion;
	unsigned short magicMarker;
	char reservedBuffer[31];
};
static_assert(sizeof(ddlBufferHeader_t) == 48, "ddlBufferHeader_t");
static_assert(__builtin_offsetof(ddlBufferHeader_t, version) == 4, "ddlBufferHeader_t.version");
static_assert(__builtin_offsetof(ddlBufferHeader_t, flags) == 8, "ddlBufferHeader_t.flags");
static_assert(__builtin_offsetof(ddlBufferHeader_t, codeVersion) == 10, "ddlBufferHeader_t.codeVersion");
static_assert(__builtin_offsetof(ddlBufferHeader_t, magicMarker) == 12, "ddlBufferHeader_t.magicMarker");

union ddlValue_t
{
	int intValue;
	unsigned int uintValue;
	unsigned long long uint64Value;
	float fixedPointValue;
	const char *stringPtr;
};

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
int DDL_SetFloat(ddlState_t *searchState, float value, unsigned char *buffer);
int DDL_SetValue(ddlState_t *searchState, const char *value, unsigned char *buffer);
int DDL_SetValue(ddlState_t *searchState, ddlValue_t value, unsigned char *buffer);
int DDL_ReadValueInternal(ddlState_t *state, int absoluteOffset, ddlValue_t *result, unsigned char *buffer);
unsigned long long DDL_ReadInt64ValueInternal(ddlState_t *state, int absoluteOffset, unsigned char *buffer);
const char *DDL_ReadStringValueInternal(ddlState_t *state, int absoluteOffset, unsigned char *buffer);
int DDL_WriteIntValueInternal(ddlState_t *state, int absoluteOffset, int valueToInsert, unsigned char *buffer);
int DDL_WriteInt64ValueInternal(ddlState_t *state, int absoluteOffset, unsigned long long valueToInsert,
                                unsigned char *buffer);
int DDL_WriteStringValueInternal(ddlState_t *state, int absoluteOffset, const char *valueToInsert,
                                 unsigned char *buffer);
int DDL_GetStateForCmdPath(ddlState_t *state, int startArg, int endArg);
// ddl_lookup.cpp: one step of DDL_MoveTo
int DDL_Lookup_MoveTo(const ddlState_t *searchState, const char *name, ddlState_t *resultState);
ddlDef_t *DDL_LoadAssetWithVersion(const char *name, int version);
int DDL_FixBufferVersion(unsigned char *buffer, const ddlDef_t *ddl, const char *name, unsigned char *backup, int len);
int DDL_ValidateHeader(unsigned char *buffer, int len, const ddlDef_t *ddl, const char *name, const char *archive);
int DDL_AssociateBufferNonDestructive(unsigned char *buffer, int len, const ddlDef_t *ddl, const char *name,
                                      const char *archive);
int DDL_AssociateBuffer(unsigned char *buffer, int len, const ddlDef_t *ddl, const char *name, const char *archive);
void DDL_ResetAndAssociateBuffer(unsigned char *buffer, int len, const ddlDef_t *ddl);
int DDL_AreStateValuesSame(ddlState_t *stateA, unsigned char *bufferA, ddlState_t *stateB, unsigned char *bufferB);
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

// 00859480  ddl/ddl_api.cpp:2330 (inlined): the value as its member's type has it
static inline int DDL_GetValue(ddlState_t *searchState, ddlValue_t *result, unsigned char *buffer)
{
	if (!buffer || !DDL_IsStateReadyForIO(searchState))
		return 0;
	return DDL_ReadValueInternal(searchState, searchState->absoluteOffset, result, buffer);
}

// 00858AF0  ddl/ddl_api.cpp:1983 (inlined)
static inline unsigned long long DDL_GetInt64(ddlState_t *searchState, unsigned char *buffer)
{
	if (!buffer || !DDL_IsStateReadyForIO(searchState))
		return 0;
	return DDL_ReadInt64ValueInternal(searchState, searchState->absoluteOffset, buffer);
}

// 00859200  ddl/ddl_api.cpp:2261 (inlined)
static inline const char *DDL_GetString(ddlState_t *searchState, unsigned char *buffer)
{
	if (!buffer || !DDL_IsStateReadyForIO(searchState))
		return "";
	return DDL_ReadStringValueInternal(searchState, searchState->absoluteOffset, buffer);
}

// 008582F0  ddl/ddl_api.cpp:1530 (inlined)
static inline int DDL_SetInt64(ddlState_t *searchState, unsigned long long value, unsigned char *buffer)
{
	if (!buffer || !DDL_IsStateReadyForIO(searchState))
		return 0;
	return DDL_WriteInt64ValueInternal(searchState, searchState->absoluteOffset, value, buffer);
}

// 00858540  ddl/ddl_api.cpp:1637 (inlined)
static inline int DDL_SetString(ddlState_t *searchState, const char *value, unsigned char *buffer)
{
	if (!buffer || !DDL_IsStateReadyForIO(searchState))
		return 0;
	return DDL_WriteStringValueInternal(searchState, searchState->absoluteOffset, value, buffer);
}

// 008581F0  ddl/ddl_api.cpp:1491 (inlined). name made up: the server's DDL_SetInt, which cuts the value to the
// member's size. The Store's out-of-line DDL_SetInt (14051F6D0) doesn't: it is the server's DDL_SetUInt.
static inline int DDL_SetIntMasked(ddlState_t *searchState, int value, unsigned char *buffer)
{
	if (!buffer || !DDL_IsStateReadyForIO(searchState))
		return 0;
	return DDL_WriteIntValueInternal(searchState, searchState->absoluteOffset, value, buffer);
}

// 00857710  ddl/ddl_state.cpp:19 (inlined): to the start of a definition
static inline void DDL_Reset(ddlState_t *state, const ddlDef_t *ddl)
{
	state->member = nullptr;
	state->absoluteOffset = 0;
	state->arrayIndex = -1;
	state->ddl = ddl;
}
#endif
