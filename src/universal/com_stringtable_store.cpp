// universal/com_stringtable.cpp, Store build: .csv assets, looked up by the hash of a cell's text, and the script
// commands that read them. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "universal/com_stringtable.cpp"
#ifdef T6_STORE
#include "universal/com_stringtable_store.h"

#include "database/db_registry.h"
#include "clientscript/cscr_stringlist.h"
#include "game/g_script_args_store.h"
#include "t6_static.h"
#include "universal/q_shared.h"

#include <string.h>

enum
{
	CORE_TABLE_COUNT = 17,  // the server's CORE_TABLE_MTX_ITEMS, the last, is 16
	STRINGTABLE_CACHE_SIZE = 16,
};

// Store: the server's counts hits too
struct stringTableCacheEntry_t
{
	int nameHash;
	char fileName[256];
	const StringTable *asset;
};
struct stringTableCache_t
{
	stringTableCacheEntry_t cacheEntries[STRINGTABLE_CACHE_SIZE];
	stringTableCacheEntry_t *cacheEntryList[STRINGTABLE_CACHE_SIZE];  // the last one used first
};
static_assert(sizeof(stringTableCacheEntry_t) == 0x110 && __builtin_offsetof(stringTableCacheEntry_t, asset) == 0x108 &&
              __builtin_offsetof(stringTableCache_t, cacheEntryList) == 0x1100, "stringTableCache_t");

T6_STATIC stringTableCache_t s_stringTableCacheData T6_AT("", "s_stringTableCacheData");
T6_STATIC int s_coreAssetNameHashes[CORE_TABLE_COUNT] T6_AT("", "s_coresStringtableAssets");  // the server's have a hit count
T6_STATIC bool isTableInitialised T6_AT("StringTable_FindCoreAssetIndex", "isTableInitialised");
extern const char *s_coreAssetNames[CORE_TABLE_COUNT];
extern const StringTable *s_coreAssets[CORE_TABLE_COUNT];

// 0076C390  universal/com_stringtable.cpp:507 (140466E20)
int CellCompare(const void *a, const void *b)
{
	const int cellA = *static_cast<const short *>(a);
	const int cellB = *static_cast<const short *>(b);
	const int hashA = s_sortTable->values[cellA].hash;
	const int hashB = s_sortTable->values[cellB].hash;
	if (hashA != hashB)
		return hashA < hashB ? -1 : 1;
	return cellA % s_sortTable->columnCount - cellB % s_sortTable->columnCount;
}

// 0076B860  universal/com_stringtable.cpp:16 (140466400): the first cell, in the order by hash, whose hash isn't below
// `hash`; the number of cells when there is none
int StringTable_FirstHashIndex(const StringTable *table, int hash)
{
	int low = 0;
	int high = table->rowCount * table->columnCount;
	while (low < high)
	{
		const int middle = (low + high) / 2;
		if (table->values[table->cellIndex[middle]].hash < hash)
			low = middle + 1;
		else
			high = middle;
	}
	return low;
}

// 0076B9A0  universal/com_stringtable.cpp:112 (140466470)
int StringTable_LookupRowNumForValue(const StringTable *table, int comparisonColumn, const char *value)
{
	if (!table->columnCount || comparisonColumn >= table->columnCount)
		return -1;
	const int hash = StringTable_HashString(value);
	const int cells = table->rowCount * table->columnCount;
	const int first = StringTable_FirstHashIndex(table, hash);
	if (first < 0)
		return -1;
	for (int i = first; i < cells; ++i)
	{
		const int cell = table->cellIndex[i];
		if (table->values[cell].hash != hash)
			break;
		if (cell % table->columnCount == comparisonColumn && table->values[cell].string &&
		    !I_stricmp(value, table->values[cell].string))
			return cell / table->columnCount;
	}
	return -1;
}

// name made up: a cell that holds `value`
static bool StringTable_CellIs(const StringTable *table, int cell, int hash, const char *value)
{
	return table->values[cell].hash == hash && table->values[cell].string &&
	       !I_stricmp(value, table->values[cell].string);
}

// 0076BA60  universal/com_stringtable.cpp:155 (140466590): the row with all three values; the second and third may be
// nullptr for any
int StringTable_LookupRowNumForValue(const StringTable *table, int comparisonColumn1, const char *value1,
                                     int comparisonColumn2, const char *value2, int comparisonColumn3,
                                     const char *value3)
{
	if (!table->columnCount || comparisonColumn1 >= table->columnCount || comparisonColumn2 >= table->columnCount ||
	    comparisonColumn3 >= table->columnCount)
		return -1;
	const int hash1 = StringTable_HashString(value1);
	const int hash2 = StringTable_HashString(value2);
	const int hash3 = StringTable_HashString(value3);
	const int cells = table->rowCount * table->columnCount;
	const int first = StringTable_FirstHashIndex(table, hash1);
	if (first < 0)
		return -1;
	for (int i = first; i < cells; ++i)
	{
		const int cell = table->cellIndex[i];
		if (table->values[cell].hash != hash1)
			break;
		if (cell % table->columnCount != comparisonColumn1)
			continue;
		const int row = cell / table->columnCount;
		const int rowCell = table->columnCount * row;
		if (table->values[cell].string && !I_stricmp(value1, table->values[cell].string) &&
		    (!value2 || StringTable_CellIs(table, rowCell + comparisonColumn2, hash2, value2)) &&
		    (!value3 || StringTable_CellIs(table, rowCell + comparisonColumn3, hash3, value3)))
			return row;
	}
	return -1;
}

// 0076BDA0  universal/com_stringtable.cpp:260 (1404667F0): every row with both values, `maxResults` at most
int StringTable_Find(const StringTable *table, int *results, int maxResults, int comparisonColumn1, const char *value1,
                     int comparisonColumn2, const char *value2)
{
	if (!table->columnCount || comparisonColumn1 >= table->columnCount || comparisonColumn2 >= table->columnCount)
		return 0;
	const int hash1 = StringTable_HashString(value1);
	const int hash2 = StringTable_HashString(value2);
	int found = 0;
	for (int row = 0; row < table->rowCount; ++row)
	{
		const int rowCell = table->columnCount * row;
		if (StringTable_CellIs(table, rowCell + comparisonColumn1, hash1, value1) &&
		    (!value2 || StringTable_CellIs(table, rowCell + comparisonColumn2, hash2, value2)))
		{
			if (found == maxResults)
				return maxResults;
			results[found++] = row;
		}
	}
	return found;
}

// 0076BFA0  universal/com_stringtable.cpp:348 (1404669C0), StringTable_GetAsset_FastFile inlined in
// StringTable_GetAsset: the last 16 tables asked for are kept, under their names in lower case
void StringTable_GetAsset(const char *filename, const StringTable **tablePtr)
{
	if (static_cast<unsigned int>(strlen(filename)) > 256)
	{
		*tablePtr = static_cast<const StringTable *>(DB_FindXAssetHeader(ASSET_TYPE_STRINGTABLE, filename, true, -1).data);
		return;
	}
	char filenameLwr[256];
	I_strncpyz(filenameLwr, filename, sizeof(filenameLwr));
	I_strlwr(filenameLwr);
	unsigned int hash = 0x1505;
	for (const char *c = filenameLwr; *c; ++c)
		hash = hash * 33 + *c;

	stringTableCacheEntry_t **list = s_stringTableCacheData.cacheEntryList;
	stringTableCacheEntry_t *entry = nullptr;
	int i;
	for (i = 0; i < STRINGTABLE_CACHE_SIZE; ++i)
	{
		entry = list[i];
		if (!entry)
		{
			entry = &s_stringTableCacheData.cacheEntries[i];
			break;
		}
		if (entry->nameHash == static_cast<int>(hash) && entry->asset && entry->asset->name &&
		    !strcmp(filenameLwr, entry->asset->name))
		{
			const StringTable *table = entry->asset;
			if (i)
				memmove(&list[1], &list[0], i * sizeof(list[0]));
			list[0] = entry;
			*tablePtr = table;
			return;
		}
	}
	if (i >= STRINGTABLE_CACHE_SIZE - 1)
		i = STRINGTABLE_CACHE_SIZE - 1;  // the one not used for longest goes
	if (i)
		memmove(&list[1], &list[0], i * sizeof(list[0]));
	list[0] = entry;
	const StringTable *table =
		static_cast<const StringTable *>(DB_FindXAssetHeader(ASSET_TYPE_STRINGTABLE, filename, true, -1).data);
	I_strncpyz(entry->fileName, filenameLwr, sizeof(entry->fileName));
	entry->nameHash = static_cast<int>(hash);
	entry->asset = table;
	*tablePtr = table;
}

// 0076C270  universal/com_stringtable.cpp:480 (140466C70): CORE_TABLE_COUNT when it isn't one
int StringTable_FindCoreAssetIndex(const char *stringTableName)
{
	if (!isTableInitialised)
	{
		isTableInitialised = true;
		for (int i = 0; i < CORE_TABLE_COUNT; ++i)
			s_coreAssetNameHashes[i] = StringTable_HashString(s_coreAssetNames[i]);
	}
	const int hash = StringTable_HashString(stringTableName);
	int i;
	for (i = 0; i < CORE_TABLE_COUNT; ++i)
	{
		if (s_coreAssetNameHashes[i] == hash && !I_stricmp(s_coreAssetNames[i], stringTableName))
			break;
	}
	return i;
}

// 0076C550  universal/com_stringtable.cpp:553 (140466E70), StringTable_GetCoreAsset inlined. A number isn't checked: one
// that is no table's reads outside s_coreAssets.
bool Scr_GetAssetFromScriptParam(scriptInstance_t inst, const StringTable **tablePtr)
{
	const int type = Scr_GetType(inst, 0);
	if (type == VAR_INTEGER)
	{
		const int id = Scr_GetInt(inst, 0);
		if (!s_coreAssets[id])
			StringTable_GetAsset(s_coreAssetNames[id], &s_coreAssets[id]);
		*tablePtr = s_coreAssets[id];
		return true;
	}
	if (type == VAR_STRING)
	{
		StringTable_GetAsset(Scr_GetString(inst, 0), tablePtr);
		return true;
	}
	VariableValue *value = IncInParam(inst);
	value->type = VAR_STRING;
	gScrVmPub[inst].top->u.stringValue = SL_GetStringOfSize("", 0, 1);  // Scr_AddString(inst, ""), inlined
	return false;
}

// 0076C5D0  universal/com_stringtable.cpp:576 (140466FE0)
void Scr_TableLookupFindCoreAsset(scriptInstance_t inst)
{
	const int index = StringTable_FindCoreAssetIndex(Scr_GetString(inst, 0));
	if (index >= CORE_TABLE_COUNT)
		Scr_AddUndefined(inst);
	else
		Scr_AddInt(inst, index);
}

// 0076C640  universal/com_stringtable.cpp:604 (140467070)
void Scr_TableLookupRowNum(scriptInstance_t inst)
{
	const StringTable *table;
	if (!Scr_GetAssetFromScriptParam(inst, &table))
		return;
	const int comparisonColumn = Scr_GetInt(inst, 1);
	const char *value = Scr_GetString(inst, 2);
	Scr_AddInt(inst, StringTable_LookupRowNumForValue(table, comparisonColumn, value));
}

// 0076C6C0  universal/com_stringtable.cpp:632 (1404670F0)
void Scr_TableLookupColumnForRow(scriptInstance_t inst)
{
	const StringTable *table;
	if (!Scr_GetAssetFromScriptParam(inst, &table))
		return;
	const int row = Scr_GetInt(inst, 1);
	const int column = Scr_GetInt(inst, 2);
	Scr_AddString(inst, StringTable_GetColumnValueForRow(table, row, column));
}

// 0076BCB0, 0076BD20  universal/com_stringtable.cpp:237, :242 (inlined): by two or three values
static const char *StringTable_Lookup(const StringTable *table, int comparisonColumn1, const char *value1,
                                      int comparisonColumn2, const char *value2, int comparisonColumn3,
                                      const char *value3, int valueColumn)
{
	if (!table)
		return "";
	const int row = StringTable_LookupRowNumForValue(table, comparisonColumn1, value1, comparisonColumn2, value2,
	                                                 comparisonColumn3, value3);
	return StringTable_GetColumnValueForRow(table, row, valueColumn);
}

// 0076C760  universal/com_stringtable.cpp:661 (140467170)
void Scr_TableLookup(scriptInstance_t inst)
{
	const StringTable *table;
	if (!Scr_GetAssetFromScriptParam(inst, &table))
		return;
	const int comparisonColumn1 = Scr_GetInt(inst, 1);
	const char *value1 = Scr_GetString(inst, 2);
	const int params = Scr_GetNumParam(inst);
	if (params == 4)
	{
		const int valueColumn = Scr_GetInt(inst, 3);
		Scr_AddString(inst, StringTable_Lookup(table, comparisonColumn1, value1, valueColumn));
	}
	else if (params == 6)
	{
		const int comparisonColumn2 = Scr_GetInt(inst, 3);
		const char *value2 = Scr_GetString(inst, 4);
		const int valueColumn = Scr_GetInt(inst, 5);
		Scr_AddString(inst, StringTable_Lookup(table, comparisonColumn1, value1, comparisonColumn2, value2, -1, nullptr,
		                                       valueColumn));
	}
	else if (params == 8)
	{
		const int comparisonColumn2 = Scr_GetInt(inst, 3);
		const char *value2 = Scr_GetString(inst, 4);
		const int comparisonColumn3 = Scr_GetInt(inst, 5);
		const char *value3 = Scr_GetString(inst, 6);
		const int valueColumn = Scr_GetInt(inst, 7);
		Scr_AddString(inst, StringTable_Lookup(table, comparisonColumn1, value1, comparisonColumn2, value2,
		                                       comparisonColumn3, value3, valueColumn));
	}
	else
	{
		Scr_Error(inst, va("Incorrect number of arguments (%d) passed to TableLookup!\n", params));
		Scr_AddString(inst, "");
	}
}

// 0076C8F0  universal/com_stringtable.cpp:731 (140467420)
void Scr_TableLookupIString(scriptInstance_t inst)
{
	const StringTable *table;
	if (!Scr_GetAssetFromScriptParam(inst, &table))
		return;
	const int comparisonColumn = Scr_GetInt(inst, 1);
	const char *value = Scr_GetString(inst, 2);
	const int valueColumn = Scr_GetInt(inst, 3);
	Scr_AddIString(inst, StringTable_Lookup(table, comparisonColumn, value, valueColumn));
}
#endif
