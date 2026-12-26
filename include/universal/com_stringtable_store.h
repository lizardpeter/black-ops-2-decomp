// universal/com_stringtable.cpp (Store builds): a .csv asset's cells. Layout: the server PDB's at x64 offsets.
#pragma once
#ifdef T6_STORE

struct StringTableCell
{
	const char *string;
	int hash;
};

struct StringTable
{
	const char *name;
	int columnCount;
	int rowCount;
	StringTableCell *values;
	short *cellIndex;
};
static_assert(sizeof(StringTableCell) == 0x10 && sizeof(StringTable) == 0x20, "StringTable");
static_assert(__builtin_offsetof(StringTable, values) == 0x10, "StringTable.values");

void StringTable_GetAsset(const char *filename, const StringTable **tablePtr);
// The server's takes two more columns and values to compare; the Store's callers have none, and it lost them.
int StringTable_LookupRowNumForValue(const StringTable *table, int comparisonColumn, const char *value);
int StringTable_LookupRowNumForValue(const StringTable *table, int comparisonColumn1, const char *value1,
                                     int comparisonColumn2, const char *value2, int comparisonColumn3,
                                     const char *value3);
int StringTable_Find(const StringTable *table, int *results, int maxResults, int comparisonColumn1, const char *value1,
                     int comparisonColumn2, const char *value2);

// 0076C980  universal/com_stringtable_obj.cpp:18 (inlined)
extern "C" int tolower(int c);
static inline int StringTable_HashString(const char *string)
{
	if (!string)
		return 0;
	unsigned int hash = 0x1505;
	for (; *string; ++string)
		hash = hash * 33 + tolower(*string);
	return static_cast<int>(hash);
}

int CellCompare(const void *a, const void *b);
#ifdef T6_REPLAY
#include <stdlib.h>
#else
extern "C" void qsort(void *base, unsigned long long count, unsigned long long size,
                      int(__cdecl *compare)(const void *, const void *));
#endif
extern const StringTable *s_sortTable __asm__("t6s@universal/com_stringtable.cpp@@s_sortTable");
// 0076C480  universal/com_stringtable.cpp:532 (inlined): the cells' order by hash, then column
static inline void StringTable_ResortHashTable(StringTable *table)
{
	s_sortTable = table;
	qsort(table->cellIndex, table->columnCount * table->rowCount, sizeof(short), CellCompare);
	s_sortTable = nullptr;
}

// 0076BC00  universal/com_stringtable.cpp:214 (inlined): "" for a cell that isn't there
static inline const char *StringTable_GetColumnValueForRow(const StringTable *table, int row, int column)
{
	if (table->columnCount <= column || table->rowCount <= row || row < 0 || column < 0)
		return "";
	const char *string = table->values[table->columnCount * row + column].string;
	return string ? string : "";
}

// 0076BD20  universal/com_stringtable.cpp:242 (inlined)
static inline const char *StringTable_Lookup(const StringTable *table, int comparisonColumn, const char *value,
                                             int valueColumn)
{
	if (!table)
		return "";
	return StringTable_GetColumnValueForRow(table, StringTable_LookupRowNumForValue(table, comparisonColumn, value),
	                                        valueColumn);
}

enum CoreStringTable
{
	CORE_TABLE_STATS = 0,
	CORE_TABLE_RANK_ICON = 9,
	CORE_TABLE_SCORE_INFO = 10,
	CORE_TABLE_GAMETYPES = 11,
	CORE_TABLE_COUNT = 17,  // the server's CORE_TABLE_MTX_ITEMS, the last, is 16
};
extern const StringTable *s_coreAssets[CORE_TABLE_COUNT];

// 0076C1E0  universal/com_stringtable.cpp:463 (inlined, with the table's file name): looked up once
static inline const StringTable *StringTable_GetCoreAsset(CoreStringTable id, const char *name)
{
	if (!s_coreAssets[id])
		StringTable_GetAsset(name, &s_coreAssets[id]);
	return s_coreAssets[id];
}
#endif
