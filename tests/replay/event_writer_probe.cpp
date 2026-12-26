// Call the original Store MP writer (Windows ABI) and the same code the hybrid build uses.
// Both paths get the same printf helpers. The parser runs unmodified on both sides.
#include "live/live_eventaccumulator_store.h"
#include "universal/dvar.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MS __attribute__((ms_abi))

const dvar_t *g_disablePostMatchEvents;
const dvar_t *g_postMatchEvent_WriteEmptyMatch;

extern "C" MS void *ClearHook(void *out, int byte, size_t size) { return memset(out, byte, size); }
extern "C" MS void *CopyHook(void *out, const void *src, size_t size) { return memcpy(out, src, size); }

extern "C" MS int PrintHook(char *out, int size, const char *format, const char *text)
{
	int len = snprintf(out, size, format, text);
	out[size - 1] = 0;
	return len > size ? -1 : len;
}

int Com_sprintf(char *out, int size, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	int len = PrintHook(out, size, format, va_arg(args, const char *));
	va_end(args);
	return len;
}

extern "C" MS char *PrefixHook(const char *format, const char *text)
{
	static char formatted[256];
	snprintf(formatted, sizeof(formatted), format, text);
	return formatted;
}

char *va(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	char *text = PrefixHook(format, va_arg(args, const char *));
	va_end(args);
	return text;
}

extern "C" MS int AtoiHook(const char *value)
{
	return atoi(value);
}

extern "C" int WriterRun(void *fn, int op, eventAccumulator *log, const dvar_t *disable, char *text, int arg, bool allow)
{
	g_disablePostMatchEvents = disable;
	g_postMatchEvent_WriteEmptyMatch = nullptr;
	jsonWriter &w = log->writer;
	switch (op)
	{
	case 0:
		if (fn)
			((void (MS *)(jsonWriter *))fn)(&w);
		else
			w.beginObject();
		break;
	case 1:
		if (fn)
			((void (MS *)(jsonWriter *, int))fn)(&w, arg);
		else
			w.terminate(arg);
		break;
	case 2:
		return fn ? ((bool (MS *)(jsonWriter *, char *))fn)(&w, text) : w.checkJSON(text);
	case 3:
		return fn ? ((bool (MS *)(eventAccumulator *))fn)(log) : log->validConfig();
	case 4:
		if (fn)
			((void (MS *)(eventAccumulator *, char *, bool, bool))fn)(log, text, arg, allow);
		else
			log->writeCategoryValue(text, arg, allow);
		break;
	case 5:
	case 6:
		if (fn)
			((void (MS *)(eventAccumulator *))fn)(log);
		else if (op == 5)
			log->endMatch();
		else
			log->endCategory();
		break;
	}
	return 0;
}
