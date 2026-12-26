// ui/ui_main.cpp: Store localized text and menu substitutions.
#define T6_SOURCE "ui/ui_main.cpp"
#ifdef T6_STORE
#include "t6_static.h"
#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "qcommon/qcommon.h"
#include "ui/ui.h"
#include "ui/ui_conversions_store.h"
#include <ctype.h>
#include <string.h>

extern const dvar_t *loc_warnings;
extern const dvar_t *loc_warningsAsErrors;
const char *SE_GetString_FastFile(const char *reference);
void UI_FilterStringForButtonAnimation(char *str, unsigned int strMaxSize);

// 007112B0  ui/ui_main.cpp:2584 (1403FF450)
const char *UI_SafeTranslateString(const char *reference)
{
	T6_STATIC char errorString[1024] T6_AT("UI_SafeTranslateString", "errorString");
	if (*reference == '\x15')
		++reference;
	else
	{
		// SEH_StringEd_GetString's fast path is inlined here.
		if (!reference[0] || !reference[1] || reference[0] == '^')
			return reference;
		if (const char *translated = SE_GetString_FastFile(reference))
			return translated;
	}
	if (!Dvar_GetBool(loc_warnings))
	{
		// B1336: no length check on the copy into the shared error buffer.
		strcpy(errorString, reference);
		return errorString;
	}
	if (Dvar_GetBool(loc_warningsAsErrors))
		Com_Error(ERR_LOCALIZATION, "Could not translate string \"%s\"", reference);
	strcpy(errorString, "^1UNLOCALIZED(^7");
	I_strncat(errorString, sizeof(errorString), reference);
	I_strncat(errorString, sizeof(errorString), "^1)^7");
	return errorString;
}

// 007114F0  ui/ui_main.cpp:2774 (1403FF7F0)
void UI_ReplaceConversions(const char *sourceString, ConversionArguments *arguments, char *outputString,
                           int outputStringSize)
{
	if (!outputString)
		return;
	// B1334: a negative size becomes a huge clear. Zero reaches I_strncpyz's write at -1.
	memset(outputString, 0, outputStringSize);
	if (!sourceString)
		return;
	if (!strstr(sourceString, "&&"))
	{
		I_strncpyz(outputString, sourceString, outputStringSize);
		return;
	}
	if (!arguments || arguments->argCount > 9)
		return;
	const int length = (int)strlen(sourceString);
	if (length <= 0)
		return;
	int out = 0;
	for (int i = 0; i < length && out < outputStringSize;)
	{
		if (!strncmp(sourceString + i, "&&", 2) && isdigit(sourceString[i + 2]))
		{
			const int arg = sourceString[i + 2] - '1';
			if (arg < 0 || arg >= arguments->argCount || arg >= 9 || !arguments->args[arg])
				return;
			const int count = (int)strlen(arguments->args[arg]);
			for (int j = 0; j < count && out < outputStringSize; ++j)
				outputString[out++] = arguments->args[arg][j];
			i += 3;
		}
		else
			outputString[out++] = sourceString[i++];
	}
	// B1335: when the last byte was filled the string has no terminator.
	UI_FilterStringForButtonAnimation(outputString, outputStringSize);
}
#endif
