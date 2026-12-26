#include <stdio.h>
#include <string.h>

#define MS __attribute__((ms_abi))

extern "C" bool BdBytePackerAppendEncodedUInt16(unsigned char *, unsigned, unsigned, unsigned *, unsigned short);
extern "C" bool BdBytePackerRemoveEncodedUInt16(const unsigned char *, unsigned, unsigned, unsigned *, unsigned short *);
extern "C" bool BdBytePackerRewindBytes(const unsigned char *, unsigned, unsigned, unsigned *, unsigned);
extern "C" bool BdBytePackerSkipBytes(const unsigned char *, unsigned, unsigned, unsigned *, unsigned);

struct Result
{
	unsigned next;
	unsigned short value;
	bool ok;
	unsigned char bytes[8];
	char log[240];
};
static Result *trace;

extern "C" void BdPlatformLog(int level, const char *prefix, const char *category, const char *file,
                              const char *method, int line, const char *message, ...)
{
	snprintf(trace->log, sizeof(trace->log), "%d %s %s %s %s %d %s", level, prefix, category, file, method, line, message);
}

extern "C" MS void Warning(int level, const char *prefix, const char *category, const char *file,
                           const char *method, int line, const char *message)
{
	BdPlatformLog(level, prefix, category, file, method, line, message);
}

template <typename... Args>
static bool run(void *fn, bool (*ours)(Args...), Args... args)
{
	return fn ? reinterpret_cast<bool(MS *)(Args...)>(fn)(args...) : ours(args...);
}

static void test(void *fn, unsigned op, unsigned size, unsigned offset, unsigned n, bool nullable, Result &r)
{
	memset(&r, 0, sizeof(r));
	trace = &r;
	r.next = 0xABCDEF12;
	r.value = 0xAABB;
	memset(r.bytes, 0xCC, sizeof(r.bytes));
	unsigned char *out = nullable ? nullptr : r.bytes;
	const unsigned char *in = out;
	switch (op)
	{
	case 0:
		r.ok = run(fn, BdBytePackerAppendEncodedUInt16, out, size, offset, &r.next, (unsigned short)n);
		break;
	case 1:
		r.bytes[2] = n >> 8;
		r.bytes[3] = n;
		r.ok = run(fn, BdBytePackerRemoveEncodedUInt16, in, size, offset, &r.next, &r.value);
		break;
	case 2:
		r.ok = run(fn, BdBytePackerRewindBytes, in, size, offset, &r.next, n);
		break;
	case 3:
		r.ok = run(fn, BdBytePackerSkipBytes, in, size, offset, &r.next, n);
		break;
	}
}

extern "C" int Compare(void *fn, unsigned op, unsigned size, unsigned offset, unsigned n, int nullable)
{
	Result original, ours;
	test(fn, op, size, offset, n, nullable, original);
	test(nullptr, op, size, offset, n, nullable, ours);
	return memcmp(&original, &ours, sizeof(ours));
}
