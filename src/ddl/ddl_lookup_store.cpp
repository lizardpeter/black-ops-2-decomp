// ddl/ddl_lookup.cpp, ddl/ddl_buffer.cpp (Store builds): names in a DDL definition, by hash, and the bits of a buffer.
#define T6_SOURCE "ddl/ddl_lookup.cpp"
#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "ddl/ddl_state.h"
#include "universal/com_hash_store.h"
#include "universal/q_shared.h"

ddlMemberDef_t *DDL_Lookup_FindMemberDef(const char *memberName, const ddlStructDef_t *structDef);

// name made up: the search inline in the next two: the first place of a hash in the sorted table, -1 if it isn't there
static int FindFirstHash(const ddlHash_t *hashTable, int count, int hash)
{
	int low = 0;
	int high = count - 1;
	while (low <= high)
	{
		const int middle = (low + high) / 2;
		if (hashTable[middle].hash < hash)
			low = middle + 1;
		else if (hashTable[middle].hash > hash || (middle >= 1 && hashTable[middle - 1].hash == hash))
			high = middle - 1;
		else
			return middle;
	}
	return -1;
}

// 0085AE90  ddl/ddl_lookup.cpp:176 (140520D90), DDL_Lookup_FindMemberDefByLName inlined
// Only names that share their hash with another are compared. After the last of the hash the search goes on to the end
// of the table.
ddlMemberDef_t *DDL_Lookup_FindMemberDef(const char *memberName, const ddlStructDef_t *structDef)
{
	char lowercaseName[256];
	I_strncpyz(lowercaseName, memberName, sizeof(lowercaseName));
	int hash = 0x1505;
	for (char *c = lowercaseName; *c; ++c)
	{
		if (*c >= 'A' && *c <= 'Z')
			*c += 'a' - 'A';
		hash = 33 * hash + *c;
	}
	const int count = structDef->memberCount;
	const ddlHash_t *hashTable = structDef->hashTable;
	int i = FindFirstHash(hashTable, count, hash);
	if (i == -1)
		return nullptr;
	if (i + 1 != count && hashTable[i + 1].hash == hash)
	{
		while (I_strcmp(structDef->members[hashTable[i].index].name, lowercaseName))
		{
			if (++i >= count)
				return nullptr;
		}
	}
	return &structDef->members[hashTable[i].index];
}

// ddl/ddl_lookup.cpp (inlined): the place of a name in an enum, -1 if it isn't in it
static int DDL_Lookup_FindEnumIndex(const char *name, const ddlEnumDef_t *enumDef)
{
	const int hash = Com_HashString(name);
	const int count = enumDef->memberCount;
	int i = FindFirstHash(enumDef->hashTable, count, hash);
	if (i == -1)
		return -1;
	if (i + 1 != count && enumDef->hashTable[i + 1].hash == hash)
	{
		while (I_stricmp(enumDef->members[enumDef->hashTable[i].index], name))
		{
			if (++i >= count)
				return -1;
		}
	}
	return enumDef->hashTable[i].index;
}

// 0085B100  ddl/ddl_lookup.cpp:275 (140520FC0)
// One step down: a member of the root or of a structure, or an array's element by number or its enum's name. A number
// below 0 isn't caught.
int DDL_Lookup_MoveTo(const ddlState_t *searchState, const char *name, ddlState_t *resultState)
{
	if (!searchState || !resultState)
		return 0;
	if (!searchState->member)
	{
		resultState->member = DDL_Lookup_FindMemberDef(name, searchState->ddl->structList);
		if (!resultState->member)
			return 0;
		resultState->arrayIndex = -1;
		resultState->absoluteOffset = resultState->member->offset;
		resultState->ddl = searchState->ddl;
		return 1;
	}
	ddlMemberDef_t *member = searchState->member;
	if (member->arraySize > 1 && searchState->arrayIndex == -1)
	{
		int arrayIndex;
		if (member->enumIndex < 0)
		{
			arrayIndex = atoi(name);
			if (arrayIndex >= member->arraySize)
				return 0;
		}
		else
		{
			arrayIndex = DDL_Lookup_FindEnumIndex(name, &searchState->ddl->enumList[member->enumIndex]);
			if (arrayIndex == -1)
				return 0;
		}
		resultState->member = member;
		resultState->absoluteOffset = member->size / member->arraySize * arrayIndex + searchState->absoluteOffset;
		resultState->arrayIndex = arrayIndex;
		resultState->ddl = searchState->ddl;
		return 1;
	}
	if (member->type != DDL_STRUCT_TYPE && member->type != DDL_ENUM_TYPE)
		return 0;
	resultState->member =
	    DDL_Lookup_FindMemberDef(name, &searchState->ddl->structList[member->externalIndex]);
	if (!resultState->member)
		return 0;
	resultState->arrayIndex = -1;
	resultState->absoluteOffset = resultState->member->offset + searchState->absoluteOffset;
	resultState->ddl = searchState->ddl;
	return 1;
}

// 00859DB0  ddl/ddl_buffer.cpp:79 (1405202C0): up to 32 bits, low first, measured from the 48-byte header
extern "C" unsigned int DDL_Buffer_ReadBits(unsigned char *buffer, int offset, int size)
{
	const int bitOffset = offset + 0x180;
	const int bitInByte = bitOffset % 8;
	int byte = bitOffset / 8;
	unsigned int value = 0;
	int bitsRead = 0;
	if (bitInByte)
	{
		bitsRead = size < 8 - bitInByte ? size : 8 - bitInByte;
		size -= bitsRead;
		value = ((unsigned int)buffer[byte] >> (bitInByte & 31)) & ((1u << (bitsRead & 31)) - 1);
		++byte;
	}
	const int lastBits = size % 8;
	// the bits before this byte count here too, which makes no difference: there are fewer than 8
	for (; bitsRead < size - lastBits; bitsRead += 8)
		value |= (unsigned int)buffer[byte++] << (bitsRead & 31);
	if (lastBits)
		value |= (buffer[byte] & ((1u << (lastBits & 31)) - 1)) << (bitsRead & 31);
	return value;
}
#endif
