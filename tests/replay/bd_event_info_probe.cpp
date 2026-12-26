// Exercise the original and reconstructed object lifecycle, callbacks and event serialization.
// Normalize vtable addresses to tags, and compare the object bytes (including gaps) and call order.
#include "demonware/bd_event_log_store.h"
#include <string.h>

#define MS __attribute__((ms_abi))
extern "C"
{
TaskResult::Methods BdTaskResultVtable;
bdEventInfo::Methods BdEventInfoVtable;
TaskResult *BdConstructTaskResult(TaskResult *);
void BdDestroyTaskResult(TaskResult *);
bdEventLog *BdConstructEventLog(bdEventLog *, void *);
bdEventInfo *BdDeleteEventInfo(bdEventInfo *, unsigned);
unsigned BdEventInfoSizeOf(const bdEventInfo *);
bool BdEventInfoDeserialize(bdEventInfo *, BdReferencable **);
void BdEventInfoSerialize(const bdEventInfo *, BdReferencable *);
}

struct Result
{
	unsigned ret;
	unsigned calls;
	unsigned category;
	unsigned length;
	unsigned refs;
	unsigned released;
	unsigned binary;
	unsigned char object[32];
	unsigned char payload[24];
};

static_assert(sizeof(Result) == 84);
static Result *r;
static int failed;
static bool binary;
static ByteBuffer message;
static unsigned char payload[24];
static bdEventInfo info;

static bool record(const void *argument, unsigned id)
{
	r->calls = 10 * r->calls + (argument == &message ? id : 9);
	return failed != int(id);
}

extern "C" void BdFree(void *object) { r->calls = object == &info ? 1 : 9; }
static void release(BdReferencable *object, unsigned flags)
{
	record(object, flags == 1 ? 5 : 9);
}

extern "C" bool BdByteBufferReadUInt32(ByteBuffer *buffer, unsigned *value)
{
	if (!record(buffer, 1))
		return false;
	*value = 9001;
	return true;
}

extern "C" bool BdByteBufferReadBool(ByteBuffer *buffer, bool *value)
{
	if (!record(buffer, 2))
		return false;
	*value = binary;
	return true;
}

extern "C" bool BdByteBufferReadBlob(ByteBuffer *buffer, unsigned char *out, unsigned *length)
{
	r->length = *length;
	if (!record(buffer, 3))
		return false;
	memcpy(out, "a\0b", 3);
	*length = 3;
	return true;
}

extern "C" bool BdByteBufferReadString(ByteBuffer *buffer, char *out, unsigned length)
{
	r->length = length;
	if (!record(buffer, 4))
		return false;
	memcpy(out, "ok", 3);
	return true;
}

extern "C" bool BdByteBufferWriteUInt32(BdReferencable *buffer, unsigned value)
{
	r->category = value;
	return record(buffer, 1);
}

extern "C" bool BdByteBufferWriteBool(BdReferencable *buffer, bool value)
{
	r->binary = value;
	return record(buffer, 2);
}

extern "C" bool BdByteBufferWriteBlob(BdReferencable *buffer, const void *data, unsigned length)
{
	r->length = length;
	return record(buffer, data == payload ? 3 : 9);
}

extern "C" bool BdByteBufferWriteString(BdReferencable *buffer, const char *text, unsigned length)
{
	r->length = length;
	return record(buffer, text == reinterpret_cast<char *>(payload) ? 4 : 9);
}

extern "C" MS void FreeHook(void *obj) { BdFree(obj); }
extern "C" MS void ReleaseHook(BdReferencable *obj, unsigned flags) { release(obj, flags); }
extern "C" MS bool ReadInt(ByteBuffer *b, unsigned *v) { return BdByteBufferReadUInt32(b, v); }
extern "C" MS bool ReadFlag(ByteBuffer *b, bool *v) { return BdByteBufferReadBool(b, v); }
extern "C" MS bool ReadBlob(ByteBuffer *b, unsigned char *v, unsigned *n) { return BdByteBufferReadBlob(b, v, n); }
extern "C" MS bool ReadString(ByteBuffer *b, char *v, unsigned n) { return BdByteBufferReadString(b, v, n); }
extern "C" MS bool WriteInt(BdReferencable *b, unsigned v) { return BdByteBufferWriteUInt32(b, v); }
extern "C" MS bool WriteFlag(BdReferencable *b, bool v) { return BdByteBufferWriteBool(b, v); }
extern "C" MS bool WriteBlob(BdReferencable *b, const void *v, unsigned n) { return BdByteBufferWriteBlob(b, v, n); }
extern "C" MS bool WriteString(BdReferencable *b, const char *v, unsigned n) { return BdByteBufferWriteString(b, v, n); }

extern "C" void Probe(void *fn, int op, TaskResult::Methods *baseTable, TaskResult::Methods *eventTable,
                      unsigned seed, Result *result)
{
	r = result;
	failed = seed % 5;
	binary = seed & 8;
	memset(&info, 0xDA, sizeof(info));
	memset(payload, 0x32, sizeof(payload));
	info.m_isBinary = seed & 16;
	info.m_length = sizeof(payload);
	info.m_category = 0xABCD0000 + seed;
	info.m_eventDesc = payload;
	info.base.vtable = fn ? eventTable : &BdEventInfoVtable;
	void *vtable[] = {fn ? reinterpret_cast<void *>(ReleaseHook) : reinterpret_cast<void *>(release)};
	message.reference = {vtable, 1 + (seed & 1)};
	BdReferencable *ref = &message.reference;
	switch (op)
	{
	case 0:
		info.base.vtable = nullptr;
		r->ret = (fn ? ((TaskResult *(MS *)(TaskResult *))fn)(&info.base) : BdConstructTaskResult(&info.base)) == &info.base;
		break;
	case 1:
		if (fn) ((void (MS *)(TaskResult *))fn)(&info.base);
		else BdDestroyTaskResult(&info.base);
		break;
	case 2:
	{
		bdEventLog log = {};
		void *manager = seed & 1 ? &message : nullptr;
		bdEventLog *ret = fn ? ((bdEventLog *(MS *)(bdEventLog *, void *))fn)(&log, manager) :
		                       BdConstructEventLog(&log, manager);
		r->ret = (ret == &log) + 2 * (log.m_remoteTaskManager == manager);
		break;
	}
	case 3:
		info.base.vtable = nullptr;
		r->ret = (fn ? ((bdEventInfo *(MS *)(bdEventInfo *))fn)(&info) : BdConstructEventInfo(&info)) == &info;
		break;
	case 4:
		if (fn) ((void (MS *)(bdEventInfo *))fn)(&info);
		else BdDestroyEventInfo(&info);
		break;
	case 5:
		r->ret = (fn ? ((bdEventInfo *(MS *)(bdEventInfo *, unsigned))fn)(&info, seed) :
		               BdDeleteEventInfo(&info, seed)) == &info;
		break;
	case 6:
		r->ret = fn ? ((unsigned (MS *)(const bdEventInfo *))fn)(&info) : BdEventInfoSizeOf(&info);
		break;
	case 7:
		r->ret = fn ? ((bool (MS *)(bdEventInfo *, BdReferencable **))fn)(&info, &ref) :
		              BdEventInfoDeserialize(&info, &ref);
		break;
	case 8:
		if (fn) ((void (MS *)(const bdEventInfo *, BdReferencable *))fn)(&info, ref);
		else BdEventInfoSerialize(&info, ref);
		break;
	}
	r->refs = message.reference.count;
	r->released = ref == nullptr;
	unsigned tag = info.base.vtable == (fn ? baseTable : &BdTaskResultVtable) ? 1 :
	               info.base.vtable == (fn ? eventTable : &BdEventInfoVtable) ? 2 : 0;
	memcpy(r->object, &info, sizeof(info));
	memset(r->object, 0, 8);
	r->object[0] = tag;
	memcpy(r->payload, payload, sizeof(payload));
}
