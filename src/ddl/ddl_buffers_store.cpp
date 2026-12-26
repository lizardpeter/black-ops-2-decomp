// ddl/ddl_api.cpp: versioned stats buffers in the Store builds.
#define T6_SOURCE "ddl/ddl_api.cpp"
#ifdef T6_STORE
#include <string.h>

#include "database/db_registry.h"
#include "ddl/ddl.h"
#include "ddl/ddl_state.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"
#include "universal/mem_largelocal.h"
#include "win32/win_shared.h"

extern const dvar_t *tu3_resetStatsOnFailedValidate;
void DDL_Converter_TraverseStruct(const ddlStructDef_t *def, const ddlState_t *oldState, const ddlState_t *newState,
                                  unsigned char *oldBuffer, unsigned char *newBuffer);

// 00857080  ddl/ddl_api.cpp:396 (14051E680). Zero asks for the newest definition.
ddlDef_t *DDL_LoadAssetWithVersion(const char *name, int version)
{
	const auto *root = static_cast<ddlRoot_t *>(DB_FindXAssetHeader(ASSET_TYPE_DDL, name, true, -1).data);
	if (!root)
		return nullptr;
	ddlDef_t *latest = nullptr;
	for (ddlDef_t *def = root->ddlDef; def; def = def->next)
	{
		if (version && def->version == version)
			return def;
		if (!latest || def->version > latest->version)
			latest = def;
	}
	return version ? nullptr : latest;
}

// 00856F60  ddl/ddl_api.cpp:303 (inlined). The header is big endian and the buffer needn't be aligned.
static void DDL_ResetBufferInternal(unsigned char *buffer, int len, const ddlDef_t *ddl)
{
	if (buffer && ddl)
	{
		memset(buffer, 0, len);
		ddlBufferHeader_t header = {};
		header.version = __builtin_bswap32(ddl->version);
		header.codeVersion = __builtin_bswap16(2);
		header.magicMarker = __builtin_bswap16(0xBEEF);
		memcpy(buffer, &header, __builtin_offsetof(ddlBufferHeader_t, flags) + sizeof(header.flags));
		memcpy(buffer + __builtin_offsetof(ddlBufferHeader_t, codeVersion), &header.codeVersion, sizeof(header.codeVersion));
		memcpy(buffer + __builtin_offsetof(ddlBufferHeader_t, magicMarker), &header.magicMarker, sizeof(header.magicMarker));
	}
}

// The Store inlines DDL_GetBufferSize (00857020) and the check in both entry points.
static void CheckBufferSize(int len, const ddlDef_t *ddl)
{
	const int bits = ddl ? ddl->size + (int)sizeof(ddlBufferHeader_t) * 8 : 0;
	const int required = bits / 8 + (bits % 8 != 0);
	if (len < required)
		Com_Error(ERR_DROP, "DDL: Buffer validation error - buffer is not large enough to accommodate this DDL. %d bytes required.\n",
		          required);
}

// 00857140  ddl/ddl_api.cpp:540 (14051EBA0). The first clear precedes the size check, even with no definition.
void DDL_ResetAndAssociateBuffer(unsigned char *buffer, int len, const ddlDef_t *ddl)
{
	memset(buffer, 0, len);
	CheckBufferSize(len, ddl);
	DDL_ResetBufferInternal(buffer, len, ddl);
}

// 008599F0  ddl/ddl_api.cpp:458 (14051E6F0), DDL_Converter_Versions inlined.
int DDL_FixBufferVersion(unsigned char *buffer, const ddlDef_t *ddl, const char *name, unsigned char *backup, int len)
{
	ddlBufferHeader_t header;
	memcpy(&header, buffer, sizeof(header));
	ddlDef_t *old = DDL_LoadAssetWithVersion(name, __builtin_bswap32(header.version));
	if (!old)
		return 0;
	DDL_ResetAndAssociateBuffer(backup, len, ddl);
	ddlState_t oldState, newState;
	DDL_Reset(&oldState, old);
	DDL_Reset(&newState, ddl);
	Sys_Milliseconds();
	DDL_Converter_TraverseStruct(old->structList, &oldState, &newState, buffer, backup);
	const unsigned char flags = buffer[__builtin_offsetof(ddlBufferHeader_t, flags)];
	if (backup)
		backup[__builtin_offsetof(ddlBufferHeader_t, flags)] = flags;
	memcpy(buffer, backup, len);
	return 1;
}

// 00859A80  ddl/ddl_api.cpp:475 (14051E810). The magic marker isn't checked (B0421).
int DDL_ValidateHeader(unsigned char *buffer, int len, const ddlDef_t *ddl, const char *name, const char *archive)
{
	ddlBufferHeader_t header;
	memcpy(&header, buffer, sizeof(header));
	const int version = __builtin_bswap32(header.version);
	if (__builtin_bswap16(header.codeVersion) != 2 || !version)
		return 0;
	if (version == ddl->version)
		return 1;
	LargeLocal backup(len);
	auto *temp = static_cast<unsigned char *>(backup.GetBuf());
	return (name && *name && DDL_FixBufferVersion(buffer, ddl, name, temp, len)) ||
	       (archive && *archive && DDL_FixBufferVersion(buffer, ddl, archive, temp, len));
}

// 00859BC0  ddl/ddl_api.cpp:515 (14051EA00). Despite the name, a dvar can force a reset (B0422).
int DDL_AssociateBufferNonDestructive(unsigned char *buffer, int len, const ddlDef_t *ddl, const char *name,
                                      const char *archive)
{
	CheckBufferSize(len, ddl);
	const int valid = DDL_ValidateHeader(buffer, len, ddl, name, archive);
	if (!valid && Dvar_GetBool(tu3_resetStatsOnFailedValidate))
		DDL_ResetBufferInternal(buffer, len, ddl);
	return valid;
}

// 00859C60  ddl/ddl_api.cpp:529 (14051EB10)
int DDL_AssociateBuffer(unsigned char *buffer, int len, const ddlDef_t *ddl, const char *name, const char *archive)
{
	const int valid = DDL_AssociateBufferNonDestructive(buffer, len, ddl, name, archive);
	if (!valid)
		DDL_ResetBufferInternal(buffer, len, ddl);
	return valid;
}

// 008571C0  ddl/ddl_api.cpp:567 (14051EC60). Copy forwards, even within one buffer, in chunks of at most 32 bits.
int DDL_BitwiseCopy(ddlState_t *fromState, ddlState_t *toState, unsigned char *fromBuffer, unsigned char *toBuffer)
{
	const ddlMemberDef_t *from = fromState->member, *to = toState->member;
	if (from->type != to->type || from->size / from->arraySize != to->size / to->arraySize)
		return 0;
	int bits = from->size / from->arraySize;
	if (from->arraySize > 1 && fromState->arrayIndex == -1 && to->arraySize > 1 && toState->arrayIndex == -1)
	{
		if (from->arraySize != to->arraySize)
			return 0;
		bits = from->size;
	}
	for (int i = 0; i < bits; i += 32)
	{
		const int count = bits - i < 32 ? bits - i : 32;
		const unsigned int value = DDL_Buffer_ReadBits(fromBuffer, fromState->absoluteOffset + i, count);
		DDL_Buffer_WriteBits(toBuffer, toState->absoluteOffset + i, count, value);
	}
	return 1;
}

// 00857400  ddl/ddl_api.cpp:785 (14051F240). Only stateA determines the extent compared (B0423).
int DDL_AreStateValuesSame(ddlState_t *stateA, unsigned char *bufferA, ddlState_t *stateB, unsigned char *bufferB)
{
	if (stateA->ddl != stateB->ddl)
		return 0;
	const ddlMemberDef_t *a = stateA->member, *b = stateB->member;
	if (a->type != b->type || a->size / a->arraySize != b->size / b->arraySize ||
	    a->externalIndex != b->externalIndex || stateA->absoluteOffset < 0 || stateB->absoluteOffset < 0)
		return 0;
	const int bits = stateA->arrayIndex == -1 ? a->size : a->size / a->arraySize;
	for (int i = 0; i < bits; i += 32)
	{
		const int count = bits - i < 32 ? bits - i : 32;
		if (DDL_Buffer_ReadBits(bufferB, stateB->absoluteOffset + i, count) !=
		    DDL_Buffer_ReadBits(bufferA, stateA->absoluteOffset + i, count))
			return 0;
	}
	return 1;
}
#endif
