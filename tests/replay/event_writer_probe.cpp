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

// eventAccumulator::flush: keep the writer and parser live and record the calls at the boundary
// with zlib and the event service. No real service or network is involved.
#include "demonware/bd_event_log_store.h"
#include "zlib/z_stream_store.h"

struct SendResult
{
	char trace[32];
	unsigned inputLength;
	unsigned capacity;
	unsigned category;
	unsigned length;
	unsigned references;
	bool sent;
	char input[64];
	unsigned char payload[8];
};

static SendResult *outcome;
static int failure;
static RemoteTask task;
static bdEventLog service;
static void *vtable[1];

static void trace(char step)
{
	outcome->trace[strlen(outcome->trace)] = step;
}

extern "C" bdEventInfo *BdConstructEventInfo(bdEventInfo *info)
{
	trace('C');
	*info = {};
	return info;
}

extern "C" void BdDestroyEventInfo(bdEventInfo *info)
{
	trace(info->m_isBinary ? 'D' : 'd');
}

void *dwGetTwitchService(int controller)
{
	trace(controller == 2 ? 'S' : '?');
	return failure == 1 ? nullptr : &service;
}

extern "C" bdEventLog *BdLobbyGetEventLog(void *lobby)
{
	trace(lobby == &service ? 'L' : '?');
	return failure == 2 ? nullptr : &service;
}

extern "C" int deflateInit_(z_stream_s *stream)
{
	trace(stream->zalloc || stream->zfree || stream->opaque || stream->data_type ? '?' : 'I');
	outcome->inputLength = stream->avail_in;
	outcome->capacity = stream->avail_out;
	memcpy(outcome->input, stream->next_in, stream->avail_in);
	return failure == 3 ? -2 : 0;
}

extern "C" int deflate(z_stream_s *stream)
{
	trace('Z');
	memcpy(stream->next_out, "abc\0def", 7);
	stream->total_out = failure == 7 ? 0 : 7;
	return failure == 4 ? 0 : failure == 5 ? -2 : 1;
}

extern "C" int deflateEnd(z_stream_s *)
{
	trace('E');
	return failure == 6 ? -3 : 0;
}

extern "C" RemoteTaskRef *BdRecordEventsMixed(bdEventLog *log, RemoteTaskRef *result, const bdEventInfo *events,
                                               unsigned count, void *ids)
{
	trace(log == &service && events->m_isBinary && count == 1 && !ids ? 'R' : '?');
	outcome->category = events->m_category;
	outcome->length = events->m_length;
	memcpy(outcome->payload, events->m_eventDesc, sizeof(outcome->payload));
	result->m_ptr = failure == 8 ? nullptr : &task;
	return result;
}

static void release(BdReferencable *object, unsigned flags)
{
	trace(object == &task.reference && flags == 1 ? 'F' : '?');
}

extern "C" MS void ReleaseHook(BdReferencable *obj, unsigned flags) { release(obj, flags); }
extern "C" MS bdEventInfo *ConstructHook(bdEventInfo *info) { return BdConstructEventInfo(info); }
extern "C" MS void DestroyHook(bdEventInfo *info) { BdDestroyEventInfo(info); }
extern "C" MS void *ServiceHook(int controller) { return dwGetTwitchService(controller); }
extern "C" MS bdEventLog *LogHook(void *lobby) { return BdLobbyGetEventLog(lobby); }
extern "C" MS int InitHook(z_stream_s *stream) { return deflateInit_(stream); }
extern "C" MS int DeflateHook(z_stream_s *stream) { return deflate(stream); }
extern "C" MS int EndHook(z_stream_s *stream) { return deflateEnd(stream); }
extern "C" MS RemoteTaskRef *RecordHook(bdEventLog *log, RemoteTaskRef *result, const bdEventInfo *events,
                                       unsigned count, void *ids)
{
	return BdRecordEventsMixed(log, result, events, count, ids);
}

extern "C" void SendRun(void *fn, eventAccumulator *log, int mode, const dvar_t *disable, SendResult *result)
{
	outcome = result;
	failure = mode;
	g_disablePostMatchEvents = disable;
	vtable[0] = fn ? reinterpret_cast<void *>(ReleaseHook) : reinterpret_cast<void *>(release);
	task.reference = {vtable, mode == 9 ? 3u : 1u};
	outcome->sent = fn ? ((bool (MS *)(eventAccumulator *))fn)(log) : log->flush();
	outcome->references = task.reference.count;
}
