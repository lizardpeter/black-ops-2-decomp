// clientscript/cscr_stringlist.cpp, Store build: lowercase ids, filenames and string users.
#define T6_SOURCE "clientscript/cscr_stringlist.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"
#include "clientscript/cscr_stringtable_store.h"

#include <ctype.h>

// 008370B0  clientscript/cscr_stringlist.cpp:691 (Store MP 14050AF10, ZM 14050C0A0)
unsigned int SL_GetLowercaseStringOfSize(const char *str, unsigned int user, unsigned int len)
{
	char lowercase[8192];
	if (len > sizeof(lowercase))
		Com_Error(ERR_DROP, "max string length exceeded: \"%s\"", str);
	for (unsigned int i = 0; i < len; ++i)
		lowercase[i] = (char)tolower(str[i]);
	return SL_GetStringOfSize(lowercase, user, len);
}

// 00838080  clientscript/cscr_stringlist.cpp:722 (Store MP 14050AFD0, ZM 14050C160)
// The Store specialization has neither a user nor a type argument.
unsigned int SL_ConvertToLowercase(unsigned int stringValue)
{
	RefString *ref = (RefString *)(scrMemTreePub.mt_buffer + 24 * stringValue);
	unsigned int len = (unsigned char)(ref->u.s.byteLen - 1);
	while (ref->str[len])
		len += 256;
	if (++len > 8192)
		return stringValue;  // bugs.tsv B0472
	const unsigned int lower = SL_GetLowercaseStringOfSize(SL_ConvertToString(stringValue), 0, len);
	SL_RemoveRefToString(stringValue);
	return lower;
}

// 00837990  clientscript/cscr_stringlist.cpp:982 (Store MP 14050B230, ZM 14050C3C0)
void Scr_SetStringLiveUpdateSafe(unsigned short *to, const char *value)
{
	char pfValue[128];
	if (*to)
	{
		const char *old = SL_ConvertToString(*to);
		if (old && !I_stricmp(old, value))
			return;
		if ((old[0] == 'p' && old[1] == 'f') || (old[0] == 'm' && old[1] == 'e'))
		{
			if (const char *separator = I_stristr(old, "_"))
			{
				// Preserve everything through the first underscore (bugs.tsv B0473).
				const int size = (int)(separator - old) + 2;
				I_strncpyz(pfValue, old, size);
				I_strncpyz(pfValue + size - 1, value, 128 - size);
				if (!I_stricmp(old, pfValue))
					return;
				value = pfValue;
			}
		}
		RefString *ref = (RefString *)(scrMemTreePub.mt_buffer + 24 * *to);
		if (!(ref->u.s.user & 4))
			SL_RemoveRefToString(*to);
	}
	*to = (unsigned short)SL_GetString(value);
}

// 00837D00  clientscript/cscr_stringlist.cpp:1076 (Store MP 14050B7E0, ZM 14050C970)
void SL_ShutdownSystem(unsigned int user)
{
	Sys_EnterCriticalSection(CRITSECT_SCRIPT_STRING);
	for (unsigned int i = 1; i < 0xC000; ++i)
	{
		while (gScrStringGlob.hashTable[i].status_next & HASH_STAT_MASK)
		{
			const unsigned int id = gScrStringGlob.hashTable[i].u.str;
			RefString *ref = (RefString *)(scrMemTreePub.mt_buffer + 24 * id);
			if (!(ref->u.s.user & user))
				break;
			gScrStringGlob.nextFreeEntry = nullptr;
			ref->u.s.user &= (unsigned char)~user;
			SL_RemoveRefToString(id);
			if (!gScrStringGlob.nextFreeEntry)
				break;
		}
	}
	Sys_LeaveCriticalSection(CRITSECT_SCRIPT_STRING);
}

// 00837FA0  clientscript/cscr_stringlist.cpp:1196 (Store MP 14050B910, ZM 14050CAA0)
// SL_CreateCanonicalFilename inlined: discard control characters and leading or repeated separators.
unsigned int Scr_CreateCanonicalFilename(const char *filename)
{
	char canonical[1024];
	char *out = canonical;
	int remaining = sizeof(canonical);
	unsigned int c;
	do
	{
		do
			c = *filename++;
		while (c == '/' || c == '\\');
		while (c >= ' ')
		{
			*out++ = (char)tolower((int)c);
			if (!--remaining)
				Com_Error(ERR_DROP, "\x15" "Filename '%s' exceeds maximum length of %d", filename, remaining);  // B0474
			if (c == '/')
				break;
			c = *filename++;
			if (c == '\\')
				c = '/';
		}
	} while (c);
	*out = 0;
	return SL_GetString(canonical);
}
#endif
