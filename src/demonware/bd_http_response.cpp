#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"
namespace
{
struct WinHttpResponse
{
	BdReferencable reference;
	unsigned requestId;
	unsigned httpStatus;
	unsigned char error;
	void *download;
	unsigned downloadCapacity;
	const void *upload;
	unsigned uploadSize;
	void *bodyReference;
	void *completionReference;
	bool hasBody;
	unsigned bodySize;
	void **handler;
	unsigned downloaded;
	unsigned uploaded;
	unsigned long long startTick;
	float elapsed;
	unsigned char completionSignaled;
	unsigned signal;
	int status;
	unsigned platform;
};

static_assert(sizeof(WinHttpResponse) == 0x88);
static_assert(__builtin_offsetof(WinHttpResponse, handler) == 0x58);
static_assert(__builtin_offsetof(WinHttpResponse, startTick) == 0x68);
static_assert(__builtin_offsetof(WinHttpResponse, signal) == 0x78);
static_assert(__builtin_offsetof(WinHttpResponse, status) == 0x7c);

struct BdReference
{
	void *vtable;
	BdReferencable *object;
};
}

extern "C" void BdPlatformLog(int, const char *, const char *, const char *, const char *, int, const char *, ...);
extern "C" long long BdPerformanceFrequency();
extern "C" long long BdPerformanceCounter();

extern "C" unsigned long long BdClockMicroseconds()
{
	const auto frequency = BdPerformanceFrequency();
	const auto counter = BdPerformanceCounter();
	const auto nanoseconds = frequency == 10000000 ? counter * 100 :
		(counter / frequency) * 1000000000 + ((counter % frequency) * 1000000000) / frequency;
	return static_cast<unsigned long long>(nanoseconds / 1000);
}

extern "C" float BdElapsedSeconds(unsigned long long start, unsigned long long end)
{
	if (end < start)
		return 0.0f;
	const auto difference = end - start;
	return static_cast<float>(difference) / 1000000.0f;
}

extern "C" float BdStopwatchElapsed(const unsigned long long *start)
{
	return *start ? BdElapsedSeconds(*start, BdClockMicroseconds()) : 0.0f;
}

extern "C" const char *BdHttpErrorName(unsigned char error)
{
	switch (error)
	{
	case 0: return "BD_SUCCESS";
	case 1: return "BD_WRITE_ERROR";
	case 2: return "BD_TIMEOUT";
	case 3: return "BD_ABORTED";
	case 4: return "BD_INIT_ERROR";
	case 5: return "BD_WORKER_ERROR";
	case 6: return "BD_UNKNOWN";
	case 7: return "BD_DNS_LOOKUP_ERROR";
	default: return "ERROR";
	}
}

extern "C" const char *BdHttpStatusName(int status)
{
	switch (status)
	{
	case 0: return "BD_READY";
	case 1: return "BD_PENDING";
	case 2: return "BD_FAILED";
	case 3: return "BD_DONE";
	default: return "ERROR";
	}
}

extern "C" void BdReleaseReference(void *reference)
{
	auto &object = static_cast<BdReference *>(reference)->object;
	if (object)
		object->release();
	object = nullptr;
}

extern "C" void BdCompleteWinHttpRequest(void *request, unsigned result)
{
	auto &response = *static_cast<WinHttpResponse *>(request);
	constexpr char source[] =
		R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdHTTP\bdHTTPResponse\bdHTTPResponseWinHTTP.cpp)";
	constexpr char category[] = "bdHTTPResponseWinHTTP";
	constexpr char function[] = "bdHTTPResponseWinHTTP::finalize";
	if (static_cast<int>(result) < 0 && !response.error)
		response.error = result == 0x80004004u ? 3 : 6; // E_ABORT

	const float elapsed = BdStopwatchElapsed(&response.startTick);
	response.elapsed = elapsed < 0.01f ? 0.01f : elapsed;
	if (!response.error)
	{
		__atomic_exchange_n(&response.status, 3, __ATOMIC_SEQ_CST);
		BdPlatformLog(0, "info/", category, source, function, 349,
		              "HTTP Request[%04X]: Finalized Status[BD_DONE] HTTP Code[%u]", response.requestId, response.httpStatus);
	}
	else
	{
		__atomic_exchange_n(&response.status, 2, __ATOMIC_SEQ_CST);
		if (response.error == 3)
			BdPlatformLog(1, "warn/", category, source, function, 357,
			              "HTTP Request[%04X]: Finalized Status[BD_FAILED] HTTP Code[%u] InternalError[BD_ABORTED] Microsoft Code[%08X]",
			              response.requestId, response.httpStatus, result);
		else
			BdPlatformLog(2, "err/", category, source, function, 362,
			              "HTTP Request[%04X]: Finalized Status[BD_FAILED] HTTP Code[%u] InternalError[%s] Microsoft Code[%08X]",
			              response.requestId, response.httpStatus, BdHttpErrorName(response.error), result);
	}
	if (response.completionReference)
	{
		response.signal = 0;
		response.completionSignaled = 1;
		response.completionReference = nullptr;
	}
	if (response.bodyReference)
	{
		BdReleaseReference(response.bodyReference);
		response.bodyReference = nullptr;
	}
}

extern "C" void BdFree(void *);
extern "C" void BdStopwatchStart(unsigned long long *);
extern "C" void *BdHttpResponseVtable[];
extern "C" unsigned BdHttpNextRequestID;

extern "C" WinHttpResponse *BdConstructHttpResponse(WinHttpResponse *self, unsigned platform)
{
	self->reference.count = 0;
	self->reference.vtable = BdHttpResponseVtable;
	self->requestId = __atomic_fetch_add(&BdHttpNextRequestID, 1u, __ATOMIC_SEQ_CST);
	self->httpStatus = 0;
	self->error = 0;
	self->download = nullptr;
	self->downloadCapacity = 0;
	self->upload = nullptr;
	self->uploadSize = 0;
	self->bodyReference = nullptr;
	self->completionReference = nullptr;
	self->hasBody = false;
	self->bodySize = 0;
	self->handler = nullptr;
	self->downloaded = 0;
	self->uploaded = 0;
	self->startTick = 0;
	self->elapsed = 0;
	self->completionSignaled = 0;
	self->signal = 0;
	self->status = 0;
	self->platform = platform;
	BdStopwatchStart(&self->startTick);
	return self;
}

extern "C" void BdDestroyHttpOwnedObject(void ***owned)
{
	void **object = *owned;
	if (object)
	{
		auto **methods = static_cast<void **>(*object);
		reinterpret_cast<void (*)(void *, unsigned)>(methods[0])(object, 0);
		BdFree(object);
	}
}

extern "C" void BdDestroyHttpResponse(WinHttpResponse *self)
{
	BdDestroyHttpOwnedObject(&self->handler);
	BdDestroyReferencable(&self->reference);
}

extern "C" WinHttpResponse *BdDeleteHttpResponse(WinHttpResponse *self, unsigned flags)
{
	BdDestroyHttpResponse(self);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

#ifndef T6_STORE_SP
namespace
{
float TransferRate(const WinHttpResponse *self, const unsigned &bytes)
{
	float elapsed;
	if (self->status == 1)
		elapsed = BdStopwatchElapsed(&self->startTick);
	else if (self->status == 3)
		elapsed = self->elapsed;
	else
		return 0;
	return elapsed > 0 ? static_cast<float>(bytes) / elapsed : 0;
}
}

extern "C" float BdHttpResponseDownloadRate(const WinHttpResponse *self)
{
	return TransferRate(self, self->downloaded);
}

extern "C" float BdHttpResponseUploadRate(const WinHttpResponse *self)
{
	return TransferRate(self, self->uploaded);
}

extern "C" bool BdHttpResponseFailed(const WinHttpResponse *self)
{
	if (self->status == 3)
		return self->httpStatus < 200 || self->httpStatus > 206;
	return self->status == 2;
}

namespace
{
struct CSHttpWrapper
{
	BdReferencable reference;
	WinHttpResponse *response;
	unsigned state;
	bool aborting;
	unsigned operation;
};
static_assert(sizeof(CSHttpWrapper) == 0x28);
static_assert(__builtin_offsetof(CSHttpWrapper, operation) == 0x20);
}

extern "C" void *BdCSHTTPWrapperVtable[];
extern "C" void *BdCSHTTPWrapperImplVtable[];

extern "C" CSHttpWrapper *BdConstructCSHTTPWrapperImpl(CSHttpWrapper *self)
{
	self->reference.vtable = BdCSHTTPWrapperImplVtable;
	self->reference.count = 0;
	self->response = nullptr;
	self->aborting = false;
	self->operation = 0;
	return self;
}

extern "C" void BdDestroyCSHTTPWrapperImpl(CSHttpWrapper *self)
{
	self->reference.vtable = BdCSHTTPWrapperImplVtable;
	if (self->response)
		self->response->reference.release();
	self->response = nullptr;
	self->reference.vtable = BdCSHTTPWrapperVtable;
	BdDestroyReferencable(&self->reference);
}

extern "C" CSHttpWrapper *BdDeleteCSHTTPWrapperImpl(CSHttpWrapper *self, unsigned flags)
{
	BdDestroyCSHTTPWrapperImpl(self);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" BdReferencable *BdDeleteCSHTTPWrapper(BdReferencable *self, unsigned flags)
{
	self->vtable = BdCSHTTPWrapperVtable;
	BdDestroyReferencable(self);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" bool BdCSHttpAbortInProgress(const CSHttpWrapper *self)
{
	return self->aborting;
}

extern "C" void BdCSHttpAbortOperation(CSHttpWrapper *self)
{
	self->aborting = true;
	auto **methods = self->response->reference.vtable;
	reinterpret_cast<void (*)(WinHttpResponse *)>(methods[2])(self->response);
	self->state = 5;
}

extern "C" WinHttpResponse **BdCSHttpGetResponse(const CSHttpWrapper *self, WinHttpResponse **out)
{
	*out = self->response;
	if (*out)
		++(*out)->reference.count;
	return out;
}

extern "C" unsigned char BdCSHttpGetError(const CSHttpWrapper *self)
{
	return self->response ? self->response->error : 0;
}

extern "C" unsigned BdCSHttpGetLastHTTPError(const CSHttpWrapper *self)
{
	return self->response ? self->response->httpStatus : 0;
}

extern "C" unsigned BdCSHttpGetStatus(CSHttpWrapper *self)
{
	if (self->response)
	{
		if (static_cast<unsigned>(self->response->status) <= 1)
			self->state = 3;
		else
			self->state = BdHttpResponseFailed(self->response) ? 6 : 4;
	}
	return self->state;
}

extern "C" bool BdCSHttpReady(const CSHttpWrapper *self)
{
	return !self->response || self->response->status != 1;
}

extern "C" unsigned BdCSHttpGetTransferProgress(const CSHttpWrapper *self)
{
	if (!self->response)
		return 0;
	return self->operation == 1 ? self->response->uploaded : self->response->downloaded;
}

extern "C" float BdCSHttpGetTransferSpeed(const CSHttpWrapper *self)
{
	if (!self->response)
		return 0;
	return self->operation == 1 ? BdHttpResponseUploadRate(self->response) : BdHttpResponseDownloadRate(self->response);
}

namespace
{
struct HttpHandlers
{
	unsigned char request[0x828];
	void *download;
	void *upload;
	unsigned uploadSize;
	bool chunked;
	unsigned field840;
	void *context;
	unsigned field850;
};
static_assert(__builtin_offsetof(HttpHandlers, context) == 0x848);

struct HttpWorker
{
	unsigned state;
	unsigned field4;
	unsigned platform;
	void *worker;
	unsigned interval;
	unsigned timeout;
	unsigned field20;
	unsigned field24;
	bool running;
};
static_assert(__builtin_offsetof(HttpWorker, running) == 0x28);
constexpr char workerSource[] =
	R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdHTTP\bdHTTPWorker.cpp)";
}

extern "C" bool BdHttpSetDownloadHandler(HttpHandlers *request, void *handler)
{
	if (handler)
		request->download = handler;
	return handler != nullptr;
}

extern "C" bool BdHttpSetUploadHandler(HttpHandlers *request, void *handler, unsigned size,
                                      bool chunked, unsigned field840, void *context, unsigned field850)
{
	if (!handler)
		return false;
	request->upload = handler;
	request->uploadSize = size;
	request->chunked = chunked;
	request->field840 = field840;
	request->context = context;
	request->field850 = field850;
	return true;
}

extern "C" HttpWorker *BdConstructHttpWorkerImpl(HttpWorker *self)
{
	self->state = 0;
	self->platform = 3;
	self->worker = nullptr;
	self->running = false;
	self->interval = 250;
	self->timeout = 20000;
	self->field20 = 1;
	BdPlatformLog(0, "info/", "bdHTTPWorker", workerSource, "bdHTTPWorkerImpl::bdHTTPWorkerImpl",
	              99, "bdHTTPWorker: Worker singleton constructor called.");
	return self;
}

extern "C" void BdDestroyHttpWorkerImpl(HttpWorker *)
{
	BdPlatformLog(0, "info/", "bdHTTPWorker", workerSource, "bdHTTPWorkerImpl::~bdHTTPWorkerImpl",
	              104, "bdHTTPWorker: Worker singleton destructor called.");
}
#endif
#endif
