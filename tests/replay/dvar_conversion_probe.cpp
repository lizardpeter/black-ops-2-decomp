// Native replay of Store dvar conversions. Observe only the active member of each DvarValue.
#include "universal/dvar.h"

#include <cstdarg>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

#define MS __attribute__((ms_abi))

bool Dvar_IsValidName(const char *);
int Dvar_StringToEnum(const DvarLimits *, const char *);
DvarValue Dvar_StringToValue(dvarType_t, DvarLimits, const char *);
void Dvar_SetString(const dvar_t *, const char *);
void Dvar_SetFromStringFromSource(const dvar_t *, const char *, DvarSetSource);
void Dvar_SetVec2(const dvar_t *, float, float);
void Dvar_SetColor(const dvar_t *, float, float, float);

extern "C" long long _atoi64(const char *s) { return std::atoll(s); }
int I_stricmp(const char *a, const char *b) { return strcasecmp(a, b); }
int I_strnicmp(const char *a, const char *b, int n) { return strncasecmp(a, b, n); }
void I_strncpyz(char *dest, const char *src, int n) { std::snprintf(dest, n, "%s", src ? src : ""); }

namespace
{
struct Capture
{
	int result, calls, source, size;
	char value[1025];
};
Capture *out;
dvar_t target;

void Record(dvarType_t type, DvarValue v)
{
	static const int lengths[] = {4, 1, 4, 8, 12, 16, 4, 4, 0, 4, 8, 12, 12};
	if (type == DVAR_TYPE_STRING)
		std::snprintf(out->value, sizeof(out->value), "%s", v.string);
	else
		std::memcpy(out->value, &v, lengths[type]);
}
}  // namespace

void Dvar_SetVariant(dvar_t *d, DvarValue v, DvarSetSource source)
{
	++out->calls;
	out->result = d == &target;
	out->source = source;
	Record(d->type, v);
}

int Com_sprintf(char *dest, int size, const char *fmt, ...)
{
	out->size = size;
	va_list args;
	va_start(args, fmt);
	int n = std::vsnprintf(dest, size, fmt, args);
	va_end(args);
	return n;
}

extern "C" {
int MS HookAlnum(int c) { return isalnum(c); }
int MS HookInt(const char *s) { return std::atoi(s); }
long long MS HookInt64(const char *s) { return _atoi64(s); }
double MS HookFloat(const char *s) { return std::atof(s); }

void MS HookSet(dvar_t *d, const DvarValue *v, DvarSetSource source) { Dvar_SetVariant(d, *v, source); }

int MS HookPrint(char *dest, int size, const char *fmt, ...)
{
	__builtin_ms_va_list args;
	__builtin_ms_va_start(args, fmt);
	double values[4] = {};
	for (int i = 0; i < (size == 64 ? 2 : 4); ++i)
		values[i] = __builtin_va_arg(args, double);
	__builtin_ms_va_end(args);
	return Com_sprintf(dest, size, fmt, values[0], values[1], values[2], values[3]);
}

int MS HookScan(const char *s, const char *fmt, ...)
{
	__builtin_ms_va_list args;
	__builtin_ms_va_start(args, fmt);
	float *values[4] = {};
	int count = 0;
	for (const char *p = fmt; *p; ++p)
		if (*p == '%')
			values[count++] = __builtin_va_arg(args, float *);
	__builtin_ms_va_end(args);
	return std::sscanf(s, fmt, values[0], values[1], values[2], values[3]);
}

unsigned ConversionSize() { return sizeof(Capture); }

void ConversionRun(std::uintptr_t fn, int op, dvarType_t type, int state, const char *s, int count,
                   DvarSetSource source, float x, float y, float z, Capture *capture)
{
	out = capture;
	std::memset(out, 0, sizeof(*out));
	static const char *items[] = {"low", "HIGH", "1", "123Hz", "123fps", "high"};
	target = {};
	target.name = state == 1 ? nullptr : state == 2 ? "" : "test";
	target.type = type;
	target.domain.enumeration = {count, items};
	target.reset.integer = 3;
	const dvar_t *d = state ? &target : nullptr;
	switch (op)
	{
	case 0:
		out->result = fn ? ((bool (MS *)(const char *))fn)(s) : Dvar_IsValidName(s);
		break;
	case 1:
		out->result = fn ? ((int (MS *)(const DvarLimits *, const char *))fn)(&target.domain, s)
		                 : Dvar_StringToEnum(&target.domain, s);
		break;
	case 2:
	{
		using Convert = DvarValue (MS *)(dvarType_t, DvarLimits, const char *);
		DvarValue v = fn ? ((Convert)fn)(type, target.domain, s) : Dvar_StringToValue(type, target.domain, s);
		Record(type, v);
		if (type == DVAR_TYPE_STRING)
			out->result = v.string == s;
		break;
	}
	case 3:
		if (fn) ((void (MS *)(const dvar_t *, const char *))fn)(d, s);
		else Dvar_SetString(d, s);
		break;
	case 4:
		if (fn) ((void (MS *)(const dvar_t *, const char *, DvarSetSource))fn)(d, s, source);
		else Dvar_SetFromStringFromSource(d, s, source);
		break;
	case 5:
		if (fn) ((void (MS *)(const dvar_t *, float, float))fn)(d, x, y);
		else Dvar_SetVec2(d, x, y);
		break;
	case 6:
		if (fn) ((void (MS *)(const dvar_t *, float, float, float))fn)(d, x, y, z);
		else Dvar_SetColor(d, x, y, z);
		break;
	}
}
}
