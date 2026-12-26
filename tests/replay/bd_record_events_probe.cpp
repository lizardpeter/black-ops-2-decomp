// Compare both serialization passes, the service/task numbers, result binding and reference release.
#include "demonware/bd_event_log_store.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define MS __attribute__((ms_abi))
struct Outcome
{
	char calls[64];
	char warning[256];
	unsigned returned;
	unsigned task;
	unsigned refs;
};
static_assert(sizeof(Outcome) == 332);
static Outcome *out;
static BdReferencable buffer;
static RemoteTask task;
static unsigned mode, pass, count;
static bdEventInfo events[5];
static int manager, ids;

static void step(char c)
{
	out->calls[strlen(out->calls)] = c;
}

extern "C" void *BdAllocate(size_t n)
{
	step(n == 0x50 ? 'A' : '?');
	return &buffer;
}

extern "C" BdReferencable *BdConstructTaskByteBuffer(void *p, unsigned n, bool types)
{
	step(p == &buffer && !n && types ? 'C' : '?');
	return &buffer;
}

extern "C" bool BdByteBufferWriteUInt32(BdReferencable *b, unsigned n)
{
	step(b == &buffer && n == count ? 'N' : '?');
	return ++pass != mode;
}

extern "C" bool BdByteBufferWrite(BdReferencable *b, const void *data, unsigned n)
{
	step(b == &buffer && !data && n == 64 ? 'P' : '?');
	return mode != 3;
}

extern "C" void BdInitializeTaskBuffer(BdReferencable **b, unsigned char service, unsigned char operation)
{
	step(*b == &buffer && service == 0x43 && operation == 5 ? 'I' : '?');
}

extern "C" int BdStartRemoteTask(void *m, void **result, BdReferencable **b)
{
	step(m == &manager && !*result && *b == &buffer ? 'T' : '?');
	if (mode == 4)
		return 17;
	*result = &task;
	return 0;
}

extern "C" void BdSetRemoteTaskResult(void *t, void *values, unsigned n)
{
	step(values != &ids || n != count ? '?' : t == &task ? 'R' : t == nullptr ? 'r' : '!');
}

static void logError(int level, const char *prefix, const char *context, const char *file, const char *method,
                     int line, const char *message, int error)
{
	step('L');
	snprintf(out->warning, sizeof(out->warning), "%d %s %s %s %s %d %s %d", level, prefix, context, file, method,
	         line, message, line == 236 ? error : 0);
}

extern "C" void BdPlatformLog(int level, const char *prefix, const char *context, const char *file,
                              const char *method, int line, const char *message, ...)
{
	va_list ap;
	va_start(ap, message);
	int error = line == 236 ? va_arg(ap, int) : 0;
	va_end(ap);
	logError(level, prefix, context, file, method, line, message, error);
}

static void release(BdReferencable *b, unsigned flags) { step(b == &buffer && flags == 1 ? 'F' : '?'); }
static void allocate(BdReferencable *b) { step(b == &buffer ? 'B' : '?'); }
static void serialize(const bdEventInfo *event, BdReferencable *b)
{
	step(b == &buffer ? char('a' + (event - events)) : '?');
}

extern "C" MS void *Alloc(size_t n) { return BdAllocate(n); }
extern "C" MS BdReferencable *Construct(void *p, unsigned n, bool types) { return BdConstructTaskByteBuffer(p, n, types); }
extern "C" MS bool WriteCount(BdReferencable *b, unsigned n) { return BdByteBufferWriteUInt32(b, n); }
extern "C" MS bool Pad(BdReferencable *b, const void *d, unsigned n) { return BdByteBufferWrite(b, d, n); }
extern "C" MS void Init(BdReferencable **b, unsigned char s, unsigned char o) { BdInitializeTaskBuffer(b, s, o); }
extern "C" MS int Start(void *m, void **t, BdReferencable **b) { return BdStartRemoteTask(m, t, b); }
extern "C" MS void SetResult(void *t, void *v, unsigned n) { BdSetRemoteTaskResult(t, v, n); }
extern "C" MS void Log(int i, const char *p, const char *c, const char *f, const char *m, int l, const char *s, int e)
{
	logError(i, p, c, f, m, l, s, e);
}
static MS void Release(BdReferencable *b, unsigned f) { release(b, f); }
static MS void Allocate(BdReferencable *b) { allocate(b); }
static MS void Serialize(const bdEventInfo *e, BdReferencable *b) { serialize(e, b); }

extern "C" void RunRecord(void *fn, unsigned n, unsigned failure, unsigned refs, bool bind, Outcome *result)
{
	out = result;
	count = n;
	pass = 0;
	mode = failure;
	void *vt[] = {fn ? (void *)Release : (void *)release, fn ? (void *)Allocate : (void *)allocate};
	buffer = {vt, refs};
	bdEventInfo::Methods methods = {};
	methods.serialize = fn ? reinterpret_cast<decltype(methods.serialize)>(Serialize) : serialize;
	for (auto &e : events)
		e.base.vtable = &methods;

	bdEventLog log = {&manager};
	RemoteTaskRef dest = {&task};
	void *output = bind ? &ids : nullptr;
	using Original = RemoteTaskRef *(MS *)(bdEventLog *, RemoteTaskRef *, bdEventInfo *, unsigned, void *);
	auto *ret = fn ? Original(fn)(&log, &dest, events, n, output) : BdRecordEventsMixed(&log, &dest, events, n, output);
	result->returned = ret == &dest;
	result->task = dest.m_ptr == &task;
	result->refs = buffer.count;
	dest.m_ptr = nullptr;
}
