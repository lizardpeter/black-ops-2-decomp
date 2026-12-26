// clientscript/cscr_stringlist.cpp, Store build: string ids held by scripts.
#define T6_SOURCE "clientscript/cscr_stringlist.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"

#include <ctype.h>
#include <stdio.h>

unsigned int SL_FindStringOfSize(const char *str, unsigned int len);

// 008362E0  clientscript/cscr_stringlist.cpp:409 (Store MP 14050AB10, ZM 14050BCA0)
unsigned int SL_FindLowercaseString(const char *str)
{
	char lowercase[8192];
	int len = (int)strlen(str) + 1;
	if (len > (int)sizeof(lowercase))  // bugs.tsv B0464
		return 0;
	for (int i = 0; i < len; ++i)
		lowercase[i] = (char)tolower(str[i]);
	return SL_FindStringOfSize(lowercase, len);
}

// 00837AD0  clientscript/cscr_stringlist.cpp:1022 (Store MP 14050B540, ZM 14050C6D0)
void Scr_SetString(unsigned short *to, unsigned int from)
{
	if (from)
		SL_AddRefToString(from);
	if (*to)
		SL_RemoveRefToString(*to);
	*to = (unsigned short)from;
}

// 00837B00  clientscript/cscr_stringlist.cpp:1032 (Store MP 14050B5F0, ZM 14050C780)
void Scr_SetStringFromCharString(unsigned short *to, const char *from)
{
	if (*to)
		SL_RemoveRefToString(*to);
	*to = (unsigned short)SL_GetString(from);
}

// 00837C10  clientscript/cscr_stringlist.cpp:1058 (Store MP 14050B6A0, ZM 14050C830)
unsigned int SL_GetStringForInt(int value)
{
	char text[128];
	char *p = text;
	unsigned int magnitude = value < 0 ? 0u - (unsigned int)value : (unsigned int)value;
	do
	{
		*p++ = (char)('0' + magnitude % 10);
		magnitude /= 10;
	} while (magnitude);
	if (value < 0)
		*p++ = '-';
	*p = 0;
	for (char *q = text; q < --p; ++q)
	{
		char c = *q;
		*q = *p;
		*p = c;
	}
	return SL_GetString(text);
}

// 00837C70  clientscript/cscr_stringlist.cpp:1067 (Store MP 14050B760, ZM 14050C8F0)
unsigned int SL_GetStringForVector(const float *value)
{
	char text[128];
	sprintf(text, "(%g, %g, %g)", (double)value[0], (double)value[1], (double)value[2]);
	return SL_GetString(text);
}
#endif
