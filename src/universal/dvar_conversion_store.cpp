// universal/dvar.cpp: parsing and setting values in the Store build.
#define T6_SOURCE "universal/dvar.cpp"
#ifdef T6_STORE
#include "universal/dvar.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

extern "C" int sscanf(const char *buffer, const char *format, ...);
extern "C" __int64 _atoi64(const char *string);

// 00771C50  universal/dvar.cpp:275 (14046A3E0)
bool Dvar_IsValidName(const char *dvarName)
{
	if (!dvarName)
		return false;
	// B0417: even the empty string passes.
	for (; *dvarName; ++dvarName)
		if (!isalnum(*dvarName) && *dvarName != '_')
			return false;
	return true;
}

// 007727E0  universal/dvar.cpp:531 (14046A890)
int Dvar_StringToEnum(const DvarLimits *domain, const char *string)
{
	const auto &values = domain->enumeration;
	for (int i = 0; i < values.stringCount; ++i)
		if (!I_stricmp(string, values.strings[i]))
			return i;

	// B0418: empty text means zero, and the decimal index wraps at 32 bits.
	unsigned int index = 0;
	for (const char *p = string; *p; ++p)
	{
		if (*p < '0' || *p > '9')
			return -1337;
		index = index * 10 + (*p - '0');
	}
	if ((int)index >= 0 && (int)index < values.stringCount)
		return (int)index;

	// Only an out-of-range decimal index gets a prefix search.
	const int length = (int)strlen(string);
	for (int i = 0; i < values.stringCount; ++i)
		if (!I_strnicmp(string, values.strings[i], length))
			return i;
	return -1337;
}

// 00772A50  universal/dvar.cpp:579 (14046ABD0)
DvarValue Dvar_StringToValue(dvarType_t type, DvarLimits domain, const char *string)
{
	DvarValue value;
	switch (type)
	{
	case DVAR_TYPE_BOOL:
		value.enabled = atoi(string) != 0;
		break;
	case DVAR_TYPE_INT:
		value.integer = atoi(string);
		break;
	case DVAR_TYPE_INT64:
		value.integer64 = _atoi64(string);
		break;
	case DVAR_TYPE_FLOAT:
		value.value = (float)atof(string);
		break;
	case DVAR_TYPE_FLOAT_2:
		value.vector[0] = value.vector[1] = 0.0f;
		sscanf(string, "%g %g", &value.vector[0], &value.vector[1]);
		break;
	case DVAR_TYPE_FLOAT_3:
	case DVAR_TYPE_LINEAR_COLOR_RGB:
	case DVAR_TYPE_COLOR_XYZ:
		value.vector[0] = value.vector[1] = value.vector[2] = 0.0f;
		sscanf(string, *string == '(' ? "( %g, %g, %g )" : "%g %g %g", &value.vector[0], &value.vector[1],
		       &value.vector[2]);
		break;
	case DVAR_TYPE_FLOAT_4:
		value.vector[0] = value.vector[1] = value.vector[2] = value.vector[3] = 0.0f;
		sscanf(string, "%g %g %g %g", &value.vector[0], &value.vector[1], &value.vector[2], &value.vector[3]);
		break;
	case DVAR_TYPE_ENUM:
		value.integer = Dvar_StringToEnum(&domain, string);
		break;
	case DVAR_TYPE_STRING:
		value.string = string;
		break;
	case DVAR_TYPE_COLOR:
		Dvar_StringToColor(string, value.color);
		break;
	default:
		value.integer = 0;
		break;
	}
	return value;
}

// 00778390  universal/dvar.cpp:3246 (14046D040)
void Dvar_SetVec2(const dvar_t *dvar, float x, float y)
{
	if (!dvar || !dvar->name)
		return;
	DvarValue newValue;
	char string[64];
	if (dvar->type == DVAR_TYPE_FLOAT_2)
	{
		newValue.vector[0] = x;
		newValue.vector[1] = y;
	}
	else
	{
		Com_sprintf(string, sizeof(string), "%g %g", (double)x, (double)y);
		newValue.string = string;
	}
	Dvar_SetVariant(const_cast<dvar_t *>(dvar), newValue, DVAR_SOURCE_INTERNAL);
}

// 007784A0  universal/dvar.cpp:3310 (14046D180)
void Dvar_SetString(const dvar_t *dvar, const char *value)
{
	if (!dvar || !dvar->name)
		return;
	DvarValue newValue;
	char string[1024];  // B0419
	if (dvar->type == DVAR_TYPE_STRING)
	{
		I_strncpyz(string, value, sizeof(string));
		newValue.string = string;
	}
	else
	{
		newValue.integer = Dvar_StringToEnum(&dvar->domain, value);
	}
	Dvar_SetVariant(const_cast<dvar_t *>(dvar), newValue, DVAR_SOURCE_INTERNAL);
}

// 00778500  universal/dvar.cpp:3328 (14046D230). All callers pass an alpha of 1, folded into the function.
void Dvar_SetColor(const dvar_t *dvar, float r, float g, float b)
{
	if (!dvar || !dvar->name)
		return;
	DvarValue newValue;
	char string[128];
	if (dvar->type == DVAR_TYPE_COLOR)
	{
		const float rgb[] = {r, g, b};
		for (int i = 0; i < 3; ++i)
		{
			float component = rgb[i] < 1.0f ? rgb[i] : 1.0f;
			if (!(component > 0.0f))
				component = 0.0f;
			newValue.color[i] = (unsigned char)(int)(component * 255.0f + 0.5f);
		}
		newValue.color[3] = 255;
	}
	else
	{
		Com_sprintf(string, sizeof(string), "%g %g %g %g", (double)r, (double)g, (double)b, 1.0);
		newValue.string = string;
	}
	Dvar_SetVariant(const_cast<dvar_t *>(dvar), newValue, DVAR_SOURCE_INTERNAL);
}

// 00778550  universal/dvar.cpp:3334 (14046D3E0)
void Dvar_SetFromStringFromSource(const dvar_t *dvar, const char *string, DvarSetSource source)
{
	if (!dvar || !dvar->name)
		return;
	char buffer[1024];  // B0419
	I_strncpyz(buffer, string, sizeof(buffer));
	DvarValue value = Dvar_StringToValue(dvar->type, dvar->domain, buffer);
	if (dvar->type == DVAR_TYPE_ENUM && value.integer == -1337)
		value = dvar->reset;
	Dvar_SetVariant(const_cast<dvar_t *>(dvar), value, source);
}
#endif
