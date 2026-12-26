// clientscript/cscr_stringlist.cpp, Store build: the script string table and collision chains.
#define T6_SOURCE "clientscript/cscr_stringlist.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"
#include "clientscript/cscr_stringtable_store.h"

// 00835D80  clientscript/cscr_stringlist.cpp:221 (Store MP 14050A930, ZM 14050BAC0)
unsigned int GetHashCode(const char *str, unsigned int len)
{
	unsigned int hash = 0;
	if (len < 256)
	{
		for (unsigned int i = 0; i < len; ++i)
			hash = hash * 31 + str[i];
	}
	else
		hash = len >> 2;  // bugs.tsv B0470: long strings use only the length
	return hash % 0xBFFF + 1;
}

// 00838060  clientscript/cscr_stringlist.cpp:303 (Store MP 14050A9A0, ZM 14050BB30)
void SL_Shutdown()
{
	gScrStringGlob.inited = false;  // no server leak check (bugs.tsv B0471)
}

namespace
{
unsigned int Next(const HashEntry &entry)
{
	return entry.status_next & HASH_NEXT_MASK;
}
void Link(HashEntry &entry, unsigned int next)
{
	entry.status_next = (entry.status_next & HASH_STAT_MASK) | next;
}
RefString *GetRefString(unsigned int id)
{
	return (RefString *)(scrMemTreePub.mt_buffer + 24 * id);
}

// A chain is circular. On a hit move the entry right after the bucket head, then swap their
// string ids so that the bucket itself names the most recently found string.
unsigned int FindInBucket(unsigned int hash, const char *str, unsigned int len)
{
	HashEntry *table = gScrStringGlob.hashTable;
	HashEntry &head = table[hash];
	if ((head.status_next & HASH_STAT_MASK) != HASH_STAT_HEAD)
		return 0;
	unsigned int prev = hash, index = hash;
	do
	{
		HashEntry &entry = table[index];
		RefString *ref = GetRefString(entry.u.str);
		if (ref->u.s.byteLen == (unsigned char)len && !memcmp(ref->str, str, len))
		{
			if (index != hash)
			{
				Link(table[prev], Next(entry));
				Link(entry, Next(head));
				Link(head, index);
				const unsigned int id = entry.u.str;
				entry.u.str = head.u.str;
				head.u.str = id;
			}
			return head.u.str;
		}
		prev = index;
		index = Next(entry);
	} while (index != hash);
	return 0;
}

// A new string either takes its own free slot, or makes room there by moving an existing
// string into the first free slot. Return the newly allocated memory-tree id.
unsigned int NewString(unsigned int hash, const char *str, unsigned int user, unsigned int len)
{
	HashEntry *table = gScrStringGlob.hashTable;
	HashEntry &head = table[hash];
	const unsigned int status = head.status_next & HASH_STAT_MASK;
	unsigned int id;
	if (status == HASH_STAT_FREE)
	{
		id = (unsigned short)MT_AllocIndex(len + 4);
		Link(table[head.u.prev], Next(head));
		table[Next(head)].u.prev = head.u.prev;
		head.status_next = HASH_STAT_HEAD | hash;
	}
	else
	{
		unsigned int prev = Next(head);
		if (status != HASH_STAT_HEAD)
			while (Next(table[prev]) != hash)
				prev = Next(table[prev]);
		const unsigned int freeIndex = table[0].status_next;
		if (!freeIndex)
		{
			Scr_DumpScriptVariables(SCRIPTINSTANCE_SERVER);
			Com_Error(ERR_DROP, "\x15" "exceeded maximum number of script strings\n");
		}
		id = (unsigned short)MT_AllocIndex(len + 4);
		HashEntry &moved = table[freeIndex];
		table[0].status_next = Next(moved);
		table[Next(moved)].u.prev = 0;
		moved.status_next = HASH_STAT_MOVABLE | Next(head);
		moved.u.str = head.u.str;
		if (status == HASH_STAT_HEAD)
			Link(head, freeIndex);
		else
		{
			Link(table[prev], freeIndex);
			head.status_next = HASH_STAT_HEAD | hash;
		}
	}
	head.u.str = id;
	RefString *ref = GetRefString(id);
	memcpy(ref->str, str, len);
	ref->u.s.user = (unsigned char)user;
	ref->u.s.refCount = 1;
	ref->u.s.byteLen = (unsigned char)len;
	return id;
}
}  // namespace

// 00835F20  clientscript/cscr_stringlist.cpp:315 (Store MP 14050A9B0, ZM 14050BB40)
unsigned int SL_FindStringOfSize(const char *str, unsigned int len)
{
	const unsigned int hash = GetHashCode(str, len);
	Sys_EnterCriticalSection(CRITSECT_SCRIPT_STRING);
	const unsigned int id = FindInBucket(hash, str, len);
	Sys_LeaveCriticalSection(CRITSECT_SCRIPT_STRING);
	return id;
}

// 008368F0  clientscript/cscr_stringlist.cpp:485 (Store MP 14050ABE0, ZM 14050BD70)
unsigned int SL_GetStringOfSize(const char *str, unsigned int user, unsigned int len)
{
	const unsigned int hash = GetHashCode(str, len);
	Sys_EnterCriticalSection(CRITSECT_SCRIPT_STRING);
	unsigned int id = FindInBucket(hash, str, len);
	if (id)
	{
		RefString *ref = GetRefString(id);
		// A zero user always takes a reference. A named user takes one the first time only.
		if (!(ref->u.s.user & user))
		{
			__atomic_fetch_or(&ref->u.data, (int)(user << 16), __ATOMIC_SEQ_CST);
			__atomic_fetch_add(&ref->u.data, 1, __ATOMIC_SEQ_CST);
		}
	}
	else
		id = NewString(hash, str, user, len);
	Sys_LeaveCriticalSection(CRITSECT_SCRIPT_STRING);
	return id;
}

// 00837420  clientscript/cscr_stringlist.cpp:816 (Store MP 14050B120, ZM 14050C2B0)
void SL_FreeString(unsigned int stringValue, RefString *refStr, unsigned int len)
{
	const unsigned int hash = GetHashCode(refStr->str, len);
	Sys_EnterCriticalSection(CRITSECT_SCRIPT_STRING);
	if (!refStr->u.s.refCount)
	{
		HashEntry *table = gScrStringGlob.hashTable;
		HashEntry &head = table[hash];
		MT_FreeIndex(stringValue, len + 4);
		unsigned int index = Next(head);
		if (head.u.str == stringValue)
		{
			if (index != hash)
			{
				// The shutdown scan must examine this bucket again after promoting its successor.
				gScrStringGlob.nextFreeEntry = &head;
				head.status_next = HASH_STAT_HEAD | Next(table[index]);
				head.u.str = table[index].u.str;
			}
		}
		else
		{
			unsigned int prev = hash;
			while (table[index].u.str != stringValue)
			{
				prev = index;
				index = Next(table[index]);
			}
			Link(table[prev], Next(table[index]));
		}
		table[index].status_next = table[0].status_next;
		table[index].u.prev = 0;
		table[table[0].status_next].u.prev = index;
		table[0].status_next = index;
	}
	Sys_LeaveCriticalSection(CRITSECT_SCRIPT_STRING);
}
#endif
