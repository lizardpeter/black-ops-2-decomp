// universal/q_shared.cpp, enhanced: the info-string handlers with their network-reachable overflows fixed.
//
// These functions parse info strings (userinfo, server info, party/lobby key-value blobs) that can originate from a
// remote peer, so their fixed-size buffers are reachable from the network. In the Store build asserts compile out
// (T6_NO_ASSERTS), so the original's assert-only guards do nothing and the writes run unchecked. The bodies below are
// src/universal/q_shared.cpp's, byte for byte, with only the bounds corrected:
//
// - P0027 / B0004: Info_SetValueForKey and Info_SetValueForKey_Big reject the append at ">=" the buffer size, not
//   ">" it. The original lets the combined string reach exactly the buffer size, so its terminator lands one byte
//   past a MAX_INFO_STRING / BIG_INFO_STRING buffer. (Quake III, the shared ancestor, rejects at ">=".)
// - P0027 / B0005: Info_RemoveKey_Big copies each key into an 8 KB stack buffer while the info string may be up to
//   BIG_INFO_STRING (20480) characters, with no length check. A key longer than the buffer overruns the stack. The
//   copy is bounded to the buffer here; an over-long key can't match any real key, so the excess is skipped safely.
//
// Info_RemoveKey (the small variant) and Info_SetValueForKey keep the same behaviour for every valid input; only the
// out-of-range case changes. No gate on T6_STORE: the fix is correct in every build (where asserts are compiled in,
// they still fire first, exactly as before).
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\universal\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "q_shared.cpp"
#define T6_SOURCE "universal/q_shared.cpp"

#include "universal/q_shared.h"

#include <stdio.h>
#include <string.h>

#include "qcommon/qcommon.h"
#include "t6_assert.h"

// 0078ECD0  universal/q_shared.cpp:1717
// Info_RemoveKey for strings up to BIG_INFO_STRING, through a key buffer of only BIG_INFO_KEY.
// Enhanced (P0027, B0005): the key copy is bounded to the buffer instead of running unchecked.
void Info_RemoveKey_Big(char *s, const char *key)
{
	char pkey[BIG_INFO_KEY];

	if (strlen(s) >= BIG_INFO_STRING)
		Com_Error(ERR_DROP, "\x15" "Info_RemoveKey_Big: oversize infostring");
	if (strchr(key, '\\'))
		return;
	for (;;)
	{
		char *start = s;
		if (*s == '\\')
			++s;
		char *o = pkey;
		char *end = pkey + BIG_INFO_KEY - 1;  // P0027/B0005: keep room for the terminator
		while (*s != '\\')
		{
			if (!*s)
				return;
			if (o < end)
				*o++ = *s++;
			else
				++s;  // key longer than the buffer: skip the overrun instead of writing past pkey
		}
		*o = 0;
		++s;
		while (*s != '\\' && *s)  // the value (only skipped, as in the original)
			++s;

		if (!strcmp(key, pkey))
		{
			strcpy(start, s);
			return;
		}
		if (!*s)
			return;
	}
}

// 0078EE20  universal/q_shared.cpp:1799
// Sets key (removing any old value) with '\\', ';' and '"' dropped from the value. An empty value only removes it.
// Enhanced (P0027, B0004): the length check rejects at ">=" so s plus its terminator stays within MAX_INFO_STRING.
void Info_SetValueForKey(char *s, const char *key, const char *value)
{
	char newi[MAX_INFO_STRING];
	char cleanValue[MAX_INFO_STRING];

	assert_at(1807, value);
	if (strlen(s) >= MAX_INFO_STRING)
	{
		assertfail_at(1811, "Info_SetValueForKey: oversize infostring");
		Com_Printf(10, "\x15" "Info_SetValueForKey: oversize infostring");
		return;
	}

	int j = 0;
	for (int i = 0; i < MAX_INFO_STRING - 1; ++i)
	{
		if (!value[i])
			break;
		if (value[i] != '\\' && value[i] != ';' && value[i] != '"')
		{
			assert_at(1824, j < 1024);
			cleanValue[j++] = value[i];
		}
	}
	assert_at(1829, j < 1024);
	cleanValue[j] = 0;

	if (strchr(key, '\\'))
	{
		assertfail_at(1834, va("Can't use keys with a \\\nkey: '%s'\nvalue: '%s'", key, value));
		Com_Printf(10, "\x15" "Can't use keys with a \\\nkey: '%s'\nvalue: '%s'", key, value);
		return;
	}
	if (strchr(key, ';'))
	{
		assertfail_at(1841, va("Can't use keys with a semicolon\nkey: '%s'\nvalue: '%s'", key, value));
		Com_Printf(10, "\x15" "Can't use keys with a semicolon\nkey: '%s'\nvalue: '%s'", key, value);
		return;
	}
	if (strchr(key, '"'))
	{
		assertfail_at(1848, va("Can't use keys with a \"\nkey: '%s'\nvalue: '%s'", key, value));
		Com_Printf(10, "\x15" "Can't use keys with a \"\nkey: '%s'\nvalue: '%s'", key, value);
		return;
	}

	Info_RemoveKey(s, key);
	if (!cleanValue[0])
		return;
	if (Com_sprintf(newi, sizeof(newi), "\\%s\\%s", key, cleanValue) <= 0)
	{
		assertfail_at(1861, "Info buffer length exceeded, not including key/value pair in response\n");
		Com_Printf(10, "\x15" "Info buffer length exceeded, not including key/value pair in response\n");
		return;
	}
	if (strlen(newi) + strlen(s) >= MAX_INFO_STRING)  // P0027/B0004: was '>', one byte too lenient
	{
		assertfail_at(1868, va("Info string length exceeded\nkey: '%s'\nvalue: '%s'\nInfo string:\n%s\n", key,
		                       value, s));
		Com_Printf(10, "\x15" "Info string length exceeded\nkey: '%s'\nvalue: '%s'\nInfo string:\n%s\n", key, value,
		           s);
		return;
	}
	strcat(s, newi);
}

// 0078F1E0  universal/q_shared.cpp:1885
// Info_SetValueForKey for BIG_INFO_STRING, printing instead of asserting.
// Enhanced (P0027, B0004): the length check rejects at ">=", as above.
void Info_SetValueForKey_Big(char *s, const char *key, const char *value)
{
	char newi[BIG_INFO_STRING];
	char cleanValue[BIG_INFO_STRING];

	assert_at(1893, value);
	if (strlen(s) >= BIG_INFO_STRING)
	{
		Com_Printf(10, "\x15" "Info_SetValueForKey: oversize infostring");
		return;
	}

	int j = 0;
	for (int i = 0; i < BIG_INFO_STRING - 1; ++i)
	{
		if (!value[i])
			break;
		if (value[i] != '\\' && value[i] != ';' && value[i] != '"')
		{
			assert_at(1909, j < 20480);
			cleanValue[j++] = value[i];
		}
	}
	assert_at(1914, j < 20480);
	cleanValue[j] = 0;

	if (strchr(key, '\\'))
	{
		Com_Printf(10, "\x15" "Can't use keys with a \\\nkey: '%s'\nvalue: '%s'", key, value);
		return;
	}
	if (strchr(key, ';'))
	{
		Com_Printf(10, "\x15" "Can't use keys with a semicolon\nkey: '%s'\nvalue: '%s'", key, value);
		return;
	}
	if (strchr(key, '"'))
	{
		Com_Printf(10, "\x15" "Can't use keys with a \"\nkey: '%s'\nvalue: '%s'", key, value);
		return;
	}

	Info_RemoveKey_Big(s, key);
	if (!cleanValue[0])
		return;
	if (Com_sprintf(newi, sizeof(newi), "\\%s\\%s", key, cleanValue) <= 0)
	{
		Com_Printf(10, "\x15" "Info buffer length exceeded, not including key/value pair in response\n");
		return;
	}
	if (strlen(newi) + strlen(s) >= BIG_INFO_STRING)  // P0027/B0004: was '>', one byte too lenient
	{
		Com_Printf(10, "\x15" "Big info string length exceeded\nkey: '%s'\nvalue: '%s'\nInfo string:\n%s\n", key,
		           value, s);
		return;
	}
	strcat(s, newi);
}
