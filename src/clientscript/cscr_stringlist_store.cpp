// clientscript/cscr_stringlist.cpp, Store build: the script strings, each kept once and counted, found by a hash. The hash
// table's entries are the lists too: a used entry is the first of its hash's ring or one moved out of the way, and the free
// ones are a ring from entry 0. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "clientscript/cscr_stringlist.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"
#include "qcommon/qcommon.h"
#include "universal/win_common.h"

extern "C" int tolower(int c);
extern "C" int sprintf(char *buffer, const char *format, ...);
extern "C" int memcmp(const void *a, const void *b, size_t size);

enum
{
	STRINGLIST_SIZE = 0xC000,
	MAX_LOWERCASE_STRING = 0x2000,  // name made up
	HASH_NEXT_MASK = 0xFFFF,        // HashEntry.status_next
	HASH_STAT_MASK = 0x30000,       // what is above the next entry's number
	HASH_STAT_FREE = 0,
	HASH_STAT_MOVABLE = 0x10000,    // another hash's string is in it
	HASH_STAT_HEAD = 0x20000,       // the first of its own hash's
};
struct HashEntry
{
	unsigned int status_next;
	union
	{
		unsigned int prev;  // of a free one
		unsigned int str;
	} u;
};
struct scrStringGlob_t
{
	HashEntry *hashTable;  // STRINGLIST_SIZE of them; the server has them here
	bool inited;
	HashEntry *nextFreeEntry;
};
static_assert(__builtin_offsetof(scrStringGlob_t, nextFreeEntry) == 0x10, "scrStringGlob_t (Store)");
extern scrStringGlob_t gScrStringGlob;

unsigned int GetHashCode(const char *str, unsigned int len);
unsigned int SL_FindStringOfSize(const char *str, unsigned int len);
unsigned int SL_FindLowercaseString(const char *str);
unsigned int SL_GetLowercaseStringOfSize(const char *str, unsigned int user, unsigned int len);
void SL_ShutdownSystem(unsigned int user);

// 00835B50  clientscript/scr_stringlist.h:151 (inlined)
static RefString *GetRefString(unsigned int stringValue)
{
	return reinterpret_cast<RefString *>(scrMemTreePub.mt_buffer + 24 * stringValue);
}

// name made up: whether the entry's string is this text
static bool EntryIs(const HashEntry *entry, const char *str, unsigned int len)
{
	RefString *refStr = GetRefString(entry->u.str);
	return refStr->u.s.byteLen == static_cast<unsigned char>(len) && !memcmp(refStr->str, str, len);
}

static void SetNext(HashEntry *entry, unsigned int next)  // name made up
{
	entry->status_next = (entry->status_next & HASH_STAT_MASK) | next;
}

// name made up: a string found again goes to its ring's first entry, which most lookups then find at once
static void MoveToHead(unsigned int prev, HashEntry *entry, HashEntry *newEntry, unsigned int newIndex)
{
	SetNext(&gScrStringGlob.hashTable[prev], newEntry->status_next & HASH_NEXT_MASK);
	SetNext(newEntry, entry->status_next & HASH_NEXT_MASK);
	SetNext(entry, newIndex);
	unsigned int stringValue = newEntry->u.str;
	newEntry->u.str = entry->u.str;
	entry->u.str = stringValue;
}

// 00835D80  clientscript/cscr_stringlist.cpp:221 (14050A930)
unsigned int GetHashCode(const char *str, unsigned int len)
{
	if (len >= 0x100)
		return (len >> 2) % (STRINGLIST_SIZE - 1) + 1;
	unsigned int hash = 0;
	for (; len; --len)
		hash = *str++ + 31 * hash;
	return hash % (STRINGLIST_SIZE - 1) + 1;
}

// 00835F20  clientscript/cscr_stringlist.cpp:315 (14050A9B0): 0 for one that isn't kept
unsigned int SL_FindStringOfSize(const char *str, unsigned int len)
{
	unsigned int hash = GetHashCode(str, len);
	Sys_EnterCriticalSection(CRITSECT_SCRIPT_STRING);
	HashEntry *hashTable = gScrStringGlob.hashTable;
	HashEntry *entry = &hashTable[hash];
	unsigned int stringValue = 0;
	if ((entry->status_next & HASH_STAT_MASK) == HASH_STAT_HEAD)
	{
		if (EntryIs(entry, str, len))
		{
			stringValue = entry->u.str;
		}
		else
		{
			unsigned int prev = hash;
			unsigned int newIndex = entry->status_next & HASH_NEXT_MASK;
			for (HashEntry *newEntry = &hashTable[newIndex]; newEntry != entry; newEntry = &hashTable[newIndex])
			{
				if (EntryIs(newEntry, str, len))
				{
					MoveToHead(prev, entry, newEntry, newIndex);
					stringValue = entry->u.str;
					break;
				}
				prev = newIndex;
				newIndex = newEntry->status_next & HASH_NEXT_MASK;
			}
		}
	}
	Sys_LeaveCriticalSection(CRITSECT_SCRIPT_STRING);
	return stringValue;
}

// 008362E0  clientscript/cscr_stringlist.cpp:409 (14050AB10): 0 for a longer one than the buffer too
unsigned int SL_FindLowercaseString(const char *str)
{
	int len = static_cast<int>(strlen(str)) + 1;
	if (len > MAX_LOWERCASE_STRING)
		return 0;
	char lowercase[MAX_LOWERCASE_STRING];
	for (int i = 0; i < len; ++i)
		lowercase[i] = static_cast<char>(tolower(str[i]));
	return SL_FindStringOfSize(lowercase, len);
}

// 008370B0  clientscript/cscr_stringlist.cpp:691 (14050AF10)
unsigned int SL_GetLowercaseStringOfSize(const char *str, unsigned int user, unsigned int len)
{
	char newStr[MAX_LOWERCASE_STRING];
	if (len > sizeof(newStr))
		Com_Error(ERR_DROP, "max string length exceeded: \"%s\"", str);
	for (unsigned int i = 0; i < len; ++i)
		newStr[i] = static_cast<char>(tolower(str[i]));
	return SL_GetStringOfSize(newStr, user, len);
}

// name made up: the first free entry, or the end of the level
static unsigned int TakeFreeEntry()
{
	unsigned int newIndex = gScrStringGlob.hashTable[0].status_next;
	if (!newIndex)
	{
		Scr_DumpScriptVariables(SCRIPTINSTANCE_SERVER);
		Com_Error(ERR_DROP, "\x15" "exceeded maximum number of script strings\n");
	}
	return newIndex;
}
static void UnlinkFreeEntry(unsigned int newIndex)  // name made up
{
	unsigned int next = gScrStringGlob.hashTable[newIndex].status_next & HASH_NEXT_MASK;
	gScrStringGlob.hashTable[0].status_next = next;
	gScrStringGlob.hashTable[next].u.prev = 0;
}

// 008368F0  clientscript/cscr_stringlist.cpp:485 (14050ABE0): the string's number, a new one's when it isn't kept yet
unsigned int SL_GetStringOfSize(const char *str, unsigned int user, unsigned int len)
{
	unsigned int hash = GetHashCode(str, len);
	Sys_EnterCriticalSection(CRITSECT_SCRIPT_STRING);
	HashEntry *hashTable = gScrStringGlob.hashTable;
	HashEntry *entry = &hashTable[hash];
	unsigned int stringValue;
	if ((entry->status_next & HASH_STAT_MASK) == HASH_STAT_HEAD)
	{
		if (EntryIs(entry, str, len))
		{
			SL_AddUserInternal(GetRefString(entry->u.str), user);
			stringValue = entry->u.str;
			Sys_LeaveCriticalSection(CRITSECT_SCRIPT_STRING);
			return stringValue;
		}
		unsigned int prev = hash;
		unsigned int newIndex = entry->status_next & HASH_NEXT_MASK;
		for (HashEntry *newEntry = &hashTable[newIndex]; newEntry != entry; newEntry = &hashTable[newIndex])
		{
			if (EntryIs(newEntry, str, len))
			{
				RefString *refStr = GetRefString(newEntry->u.str);
				MoveToHead(prev, entry, newEntry, newIndex);
				stringValue = entry->u.str;
				SL_AddUserInternal(refStr, user);
				Sys_LeaveCriticalSection(CRITSECT_SCRIPT_STRING);
				return stringValue;
			}
			prev = newIndex;
			newIndex = newEntry->status_next & HASH_NEXT_MASK;
		}
		// the first string moves to a free entry, and the new one is the first
		newIndex = TakeFreeEntry();
		stringValue = MT_AllocIndex(len + 4);
		UnlinkFreeEntry(newIndex);
		HashEntry *newEntry = &gScrStringGlob.hashTable[newIndex];
		newEntry->status_next = HASH_STAT_MOVABLE | (entry->status_next & HASH_NEXT_MASK);
		SetNext(entry, newIndex & HASH_NEXT_MASK);
		newEntry->u.str = entry->u.str;
	}
	else
	{
		if ((entry->status_next & HASH_STAT_MASK) == HASH_STAT_FREE)
		{
			stringValue = MT_AllocIndex(len + 4);
			unsigned int prev = entry->u.prev;
			unsigned int next = entry->status_next & HASH_NEXT_MASK;
			SetNext(&gScrStringGlob.hashTable[prev], next);
			gScrStringGlob.hashTable[next].u.prev = prev;
		}
		else
		{
			// another hash's string is in this entry: it moves to a free one
			unsigned int next = entry->status_next & HASH_NEXT_MASK;
			unsigned int prev = next;
			while ((gScrStringGlob.hashTable[prev].status_next & HASH_NEXT_MASK) != hash)
				prev = gScrStringGlob.hashTable[prev].status_next & HASH_NEXT_MASK;
			unsigned int newIndex = TakeFreeEntry();
			stringValue = MT_AllocIndex(len + 4);
			UnlinkFreeEntry(newIndex);
			HashEntry *newEntry = &gScrStringGlob.hashTable[newIndex];
			SetNext(&gScrStringGlob.hashTable[prev], newIndex);
			newEntry->status_next = HASH_STAT_MOVABLE | next;
			newEntry->u.str = entry->u.str;
		}
		entry->status_next = HASH_STAT_HEAD | hash;
	}
	stringValue = static_cast<unsigned short>(stringValue);
	entry->u.str = stringValue;
	RefString *refStr = GetRefString(stringValue);
	memcpy(refStr->str, str, len);
	refStr->u.s.user = static_cast<unsigned char>(user);
	refStr->u.s.refCount = 1;
	refStr->u.s.byteLen = static_cast<unsigned char>(len);
	Sys_LeaveCriticalSection(CRITSECT_SCRIPT_STRING);
	return stringValue;
}

// 00837420  clientscript/cscr_stringlist.cpp:816 (14050B120): nothing when someone took the string again meanwhile
void SL_FreeString(unsigned int stringValue, RefString *refStr, unsigned int len)
{
	unsigned int index = GetHashCode(refStr->str, len);
	Sys_EnterCriticalSection(CRITSECT_SCRIPT_STRING);
	if (refStr->u.s.refCount)
	{
		Sys_LeaveCriticalSection(CRITSECT_SCRIPT_STRING);
		return;
	}
	HashEntry *entry = &gScrStringGlob.hashTable[index];
	MT_FreeIndex(stringValue, static_cast<int>(len + 4));
	HashEntry *hashTable = gScrStringGlob.hashTable;
	unsigned int newIndex = entry->status_next & HASH_NEXT_MASK;
	HashEntry *newEntry = &hashTable[newIndex];
	if (entry->u.str == stringValue)
	{
		if (newEntry == entry)
		{
			newIndex = index;
		}
		else
		{
			entry->status_next = HASH_STAT_HEAD | (newEntry->status_next & HASH_NEXT_MASK);
			entry->u.str = newEntry->u.str;
			gScrStringGlob.nextFreeEntry = entry;
		}
	}
	else
	{
		unsigned int prev = index;
		while (newEntry->u.str != stringValue)
		{
			prev = newIndex;
			newIndex = newEntry->status_next & HASH_NEXT_MASK;
			newEntry = &hashTable[newIndex];
		}
		SetNext(&hashTable[prev], newEntry->status_next & HASH_NEXT_MASK);
	}
	unsigned int newNext = hashTable[0].status_next;
	newEntry->status_next = newNext;
	newEntry->u.prev = 0;
	hashTable[newNext].u.prev = newIndex;
	hashTable[0].status_next = newIndex;
	Sys_LeaveCriticalSection(CRITSECT_SCRIPT_STRING);
}

// 00837AD0  clientscript/cscr_stringlist.cpp:1022 (14050B540)
void Scr_SetString(unsigned short *to, unsigned int from)
{
	if (from)
		SL_AddRefToString(from);
	if (*to)
		SL_RemoveRefToString(*to);
	*to = static_cast<unsigned short>(from);
}

// 00837C10  clientscript/cscr_stringlist.cpp:1058 (14050B6A0, with itoa inlined)
unsigned int SL_GetStringForInt(int i)
{
	char tempString[132];
	char *end = tempString;
	unsigned int number = i < 0 ? 0u - static_cast<unsigned int>(i) : static_cast<unsigned int>(i);
	do
	{
		*end++ = static_cast<char>(number % 10 + '0');
		number /= 10;
	} while (number);
	if (i < 0)
		*end++ = '-';
	*end = '\0';
	for (char *left = tempString, *right = end - 1; left < right; ++left, --right)
	{
		char c = *right;
		*right = *left;
		*left = c;
	}
	return SL_GetString(tempString);
}

// 00837C70  clientscript/cscr_stringlist.cpp:1067 (14050B760)
unsigned int SL_GetStringForVector(const float *v)
{
	char tempString[132];
	sprintf(tempString, "(%g, %g, %g)", v[0], v[1], v[2]);
	return SL_GetString(tempString);
}

// 00837D00  clientscript/cscr_stringlist.cpp:1076 (14050B7E0): gives up what a user holds. A string freed out of its ring's
// first entry puts another there, which is looked at too.
void SL_ShutdownSystem(unsigned int user)
{
	Sys_EnterCriticalSection(CRITSECT_SCRIPT_STRING);
	for (int i = 1; i < STRINGLIST_SIZE; ++i)
	{
		do
		{
			HashEntry *entry = &gScrStringGlob.hashTable[i];
			if ((entry->status_next & HASH_STAT_MASK) == HASH_STAT_FREE)
				break;
			RefString *refStr = GetRefString(entry->u.str);
			if (!(refStr->u.s.user & user))
				break;
			gScrStringGlob.nextFreeEntry = nullptr;
			refStr->u.s.user &= ~user;
			SL_RemoveRefToString(entry->u.str);
		} while (gScrStringGlob.nextFreeEntry);
	}
	Sys_LeaveCriticalSection(CRITSECT_SCRIPT_STRING);
}
#endif
