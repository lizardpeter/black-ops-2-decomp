// verify_cscr_stringlist.py. Catch both table lookups and the final release of an id.
#include "clientscript/cscr_internal_store.h"

#include <cctype>
#include <cstdio>
#include <cstring>

#define MS __attribute__((ms_abi))

scrMemTreePub_t scrMemTreePub;
unsigned int SL_FindLowercaseString(const char *str);
void Scr_SetStringFromCharString(unsigned short *to, const char *from);

struct Result
{
	unsigned int id, len, user, count, releaseId, releaseLength, releaseOffset, releaseOrder;
	unsigned int oldData, newData;
	char text[8192];
};

static Result *out;
alignas(8) static char pool[24 * 48];

unsigned int SL_GetStringOfSize(const char *str, unsigned int user, unsigned int len)
{
	++out->count;
	out->len = len;
	out->user = user;
	if (len <= sizeof(out->text))
		std::memcpy(out->text, str, len);
	return 40;
}

unsigned int SL_FindStringOfSize(const char *str, unsigned int len)
{
	return SL_GetStringOfSize(str, ~0u, len);
}

void SL_FreeString(unsigned int id, RefString *str, unsigned int len)
{
	out->releaseOrder = ++out->count;
	out->releaseId = id;
	out->releaseOffset = (char *)str - pool;
	out->releaseLength = len;
}

extern "C" MS unsigned int GetHook(const char *str, unsigned int user, unsigned int len)
{
	return SL_GetStringOfSize(str, user, len);
}
extern "C" MS unsigned int FindHook(const char *str, unsigned int len)
{
	return SL_FindStringOfSize(str, len);
}
extern "C" MS void FreeHook(unsigned int id, RefString *str, unsigned int len)
{
	SL_FreeString(id, str, len);
}
extern "C" MS int LowerHook(int c) { return std::tolower(c); }
extern "C" MS int PrintHook(char *dst, const char *fmt, double x, double y, double z)
{
	return std::sprintf(dst, fmt, x, y, z);
}

extern "C" void StringRun(void *fn, void *tree, int op, int value, const char *text, const float *vector,
                          unsigned short old, unsigned short refs, int length, Result *result)
{
	out = result;
	(tree ? (scrMemTreePub_t *)tree : &scrMemTreePub)->mt_buffer = pool;
	std::memset(pool, 't', sizeof(pool));
	auto &prev = *(RefString *)(pool + 24 * 2);
	auto &next = *(RefString *)(pool + 24 * 40);
	prev.u.s.refCount = refs;
	prev.u.s.byteLen = (unsigned char)(length + 1);
	pool[24 * 2 + 4 + length] = 0;
	next.u.s.refCount = 7;
	switch (op)
	{
	case 0:
		out->id = fn ? ((unsigned int(MS *)(const char *))fn)(text) : SL_FindLowercaseString(text);
		break;
	case 1:
		if (fn)
			((void(MS *)(unsigned short *, unsigned int))fn)(&old, value);
		else
			Scr_SetString(&old, value);
		out->id = old;
		break;
	case 2:
		if (fn)
			((void(MS *)(unsigned short *, const char *))fn)(&old, text);
		else
			Scr_SetStringFromCharString(&old, text);
		out->id = old;
		break;
	case 3:
		out->id = fn ? ((unsigned int(MS *)(int))fn)(value) : SL_GetStringForInt(value);
		break;
	case 4:
		out->id = fn ? ((unsigned int(MS *)(const float *))fn)(vector) : SL_GetStringForVector(vector);
		break;
	}
	out->oldData = prev.u.data;
	out->newData = next.u.data;
}
