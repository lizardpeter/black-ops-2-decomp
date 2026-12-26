// bgame/bg_clientfields.cpp (Store builds): the networked fields scripts register.
#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "bgame/bg_animation_store.h"
#include "bgame/bg_clientfields_store.h"
#include "clientscript/cscr_internal_store.h"
#include "qcommon/qcommon.h"
#include "universal/q_shared.h"

// 0040DE40  bgame/bg_clientfields.cpp:13 (1400B1380)
int BG_GetFieldOffset(const NetField *pFields, int numFields, const char *pName)
{
	for (int i = 0; i < numFields; ++i)
	{
		if (!I_stricmp(pFields[i].name, pName))
			return pFields[i].offset;
	}
	Com_Error(ERR_DROP, "Netfield %s not found during BG_InitClientFields.", pName);
	return 0;
}

// 0040E410  bgame/bg_clientfields.cpp:122 (1400B1B40)
void BG_ShutdownClientFields()
{
	if (!bgs->clientFields)
		return;
	for (const auto &set : bgs->clientFields->clientFieldSets)
	{
		for (int i = 0; i < set.numFields; ++i)
			SL_RemoveRefToString(set.pFields[i]->nameHash);
	}
	memset(bgs->clientFields, 0, sizeof(*bgs->clientFields));
}

extern "C" bgs_t level_bgs;

// 0040E4F0  bgame/bg_clientfields.cpp:154 (1400B1D30). The server and client use different allplayers sets.
int BG_GetClientFieldSetFromSetName(const char *setName)
{
	if (!I_stricmp(setName, "world"))
		return 0;
	if (!I_stricmp(setName, "actor"))
		return 1;
	if (!I_stricmp(setName, "vehicle"))
		return 2;
	if (!I_stricmp(setName, "allplayers"))
		return bgs == &level_bgs ? 4 : 3;
	if (!I_stricmp(setName, "toplayer"))
		return 5;
	if (!I_stricmp(setName, "scriptmover"))
		return 6;
	if (!I_stricmp(setName, "helicopter"))
		return 7;
	if (!I_stricmp(setName, "plane"))
		return 8;
	if (!I_stricmp(setName, "turret"))
		return 9;
	if (!I_stricmp(setName, "missile"))
		return 10;
	if (!I_stricmp(setName, "zbarrier"))
		return 11;
	return -1;
}

// 0040E630  bgame/bg_clientfields.cpp:207 (1400B22E0)
const char *BG_GetClientFieldSetName(int system)
{
	switch (system)
	{
	case 0: return "world";
	case 1: return "actor";
	case 2: return "vehicle";
	case 3:
	case 4: return "allplayers";
	case 5: return "toplayer";
	case 6: return "scriptmover";
	case 7: return "helicopter";
	case 8: return "plane";
	case 9: return "turret";
	case 10: return "missile";
	case 11: return "zbarrier";
	default: return "unknown";
	}
}

// 1400B24C0 (name made up): before the sort, drop the registrations marked at 1400B2FBF.
// Keep the surviving fields in order. Only pointers below numFields are live.
void BG_RemoveDiscardedClientFields()
{
	for (auto &set : bgs->clientFields->clientFieldSets)
	{
		for (int i = 0; i < set.numFields; ++i)
		{
			clientField_s *field = set.pFields[i];
			if (!field->discardOnFinalize)
				continue;
			SL_RemoveRefToString(field->nameHash);
			memset(field, 0, sizeof(*field));
			for (int j = i + 1; j < set.numFields; ++j)
				set.pFields[j - 1] = set.pFields[j];
			--set.numFields;
			--i;
		}
	}
}

// 0040ED30  bgame/bg_clientfields.cpp:416 (1400B2650)
unsigned int BG_GetClientFieldVersion(const char *setName, const char *fieldName)
{
	int system = BG_GetClientFieldSetFromSetName(setName);
	if (system == -1)
		return 0;
	const clientFieldSet_s &set = bgs->clientFields->clientFieldSets[system];
	// B1421: unlike BG_GetClientField, this retains the script string reference even on a miss.
	unsigned short nameHash = static_cast<unsigned short>(SL_GetString(fieldName));
	for (int i = 0; i < set.numFields; ++i)
	{
		if (set.pFields[i]->nameHash == nameHash)
			return set.pFields[i]->version;
	}
	return 0;
}

// 0040E4B0  bgame/bg_clientfields.cpp:140 (1400B1CE0)
int BG_SortClientFields(const void *arg0, const void *arg1)
{
	const auto *a = *static_cast<clientField_s *const *>(arg0);
	const auto *b = *static_cast<clientField_s *const *>(arg1);
	return I_stricmp(SL_ConvertToString(a->nameHash), SL_ConvertToString(b->nameHash));
}

// Com_BlockChecksumKey32 on the server; this shared routine is already named for another Store caller.
unsigned int LUI_ChecksumContinue(const char *data, int length, unsigned int checksum);

// 0040EB50  bgame/bg_clientfields.cpp:388 (1400B2390)
unsigned int BG_BuildHashFromClientFieldSystem(bgsClientFields_s *system)
{
	unsigned int hash = 0;
	for (const auto &set : system->clientFieldSets)
	{
		for (int i = 0; i < set.numFields; ++i)
		{
			const auto *field = set.pFields[i];
			Com_IsDedicatedServer();  // the server checks for a byte swap here, Store keeps only the call
			const unsigned int numBits = field->numBits;
			const unsigned int type = field->fieldType;
			const char *name = SL_ConvertToString(field->nameHash);
			hash = LUI_ChecksumContinue(name, static_cast<int>(strlen(name)), hash);
			hash = LUI_ChecksumContinue(reinterpret_cast<const char *>(&numBits), sizeof(numBits), hash);
			hash = LUI_ChecksumContinue(reinterpret_cast<const char *>(&type), sizeof(type), hash);
			if (field->fieldType == 1)
			{
				const float min = field->floatMin;
				const float max = field->floatMax;
				Com_IsDedicatedServer();
				hash = LUI_ChecksumContinue(reinterpret_cast<const char *>(&min), sizeof(min), hash);
				hash = LUI_ChecksumContinue(reinterpret_cast<const char *>(&max), sizeof(max), hash);
			}
			// B1000: the type is hashed again, not the offset.
			hash = LUI_ChecksumContinue(reinterpret_cast<const char *>(&type), sizeof(type), hash);
		}
	}
	return hash;
}

// 0040EDB0  bgame/bg_clientfields.cpp:438 (inlined in Store). Pack each field into the first word with room.
static void BG_AllocateBitSpaceToFields()
{
	for (int system = 0; system < 12; ++system)
	{
		auto &set = bgs->clientFields->clientFieldSets[system];
		for (int i = 0; i < set.numFields; ++i)
		{
			auto *field = set.pFields[i];
			int slot = 0;
			while (set.pNetFields[slot].bitsUsed + field->numBits > 32)
			{
				if (++slot >= set.numNetFields)
				{
					Com_Error(ERR_DROP, "Trying to assign %i bits for netfield %s but Client Field Set %s is out of space.",
					          field->numBits, SL_ConvertToString(field->nameHash), BG_GetClientFieldSetName(system));
				}
			}
			auto &net = set.pNetFields[slot];
			field->bitOffset = static_cast<unsigned char>(net.bitsUsed);
			field->fieldOffset = net.netFieldOffset;
			unsigned int mask = 0;
			for (unsigned int bit = 0; bit < field->numBits; ++bit)
				mask |= 1u << (bit & 31);
			field->accessMask = mask << (field->bitOffset & 31);
			net.bitsUsed += field->numBits;
		}
	}
}

// 0040EED0  bgame/bg_clientfields.cpp:486 (1400B2720)
void BG_FinalizeClientFieldRegistration()
{
	if (bgs->clientFields->bRegistrationFinished == 1)
	{
		Com_Error(ERR_DROP, "Re-finalization of clientfield registration not allowed.");
		return;
	}
	bgs->clientFields->bRegistrationFinished = 1;
	BG_RemoveDiscardedClientFields();
	for (auto &set : bgs->clientFields->clientFieldSets)
		qsort(set.pFields, set.numFields, sizeof(set.pFields[0]), BG_SortClientFields);
	BG_AllocateBitSpaceToFields();
	bgs->clientFields->fieldHash = BG_BuildHashFromClientFieldSystem(bgs->clientFields);
	if (bgs->clientFieldAPI.CompareHashToGameState)
		bgs->clientFieldAPI.CompareHashToGameState(bgs->clientFields->fieldHash);
}

// 0040EF70  bgame/bg_clientfields.cpp:508 (1400B2A50). The Store drops the server's bErrorIfNotFound argument.
clientField_s *BG_GetClientField(int system, const char *pFieldName)
{
	unsigned short nameHash = static_cast<unsigned short>(SL_GetString(pFieldName));
	SL_RemoveRefToString(nameHash);

	const clientFieldSet_s &set = bgs->clientFields->clientFieldSets[system];
	for (int i = 0; i < set.numFields; ++i)
	{
		if (set.pFields[i]->nameHash == nameHash)
			return set.pFields[i];
	}
	return nullptr;
}

// 0040F5C0  bgame/bg_clientfields.cpp:832 (1400B3030): the bits of all ones are the most it can be
float BG_GetClientFieldFloatVal(int system, const char *pFieldName, void *pData)
{
	const clientField_s *field = BG_GetClientField(system, pFieldName);
	const unsigned int val =
	    (*(unsigned int *)((char *)pData + field->fieldOffset) & field->accessMask) >> (field->bitOffset & 31);
	field = BG_GetClientField(system, pFieldName);
	return (field->floatMax - field->floatMin) / (float)((1 << (field->numBits & 31)) - 1) * (float)val +
	       field->floatMin;
}
#endif
