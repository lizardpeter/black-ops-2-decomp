// bdLobby/bdContentStreaming/bdContentStreamingBase.cpp
#ifdef T6_STORE
#include "demonware/bd_remote_task.h"

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" RemoteTask *BdConstructRemoteTask(RemoteTask *);
extern "C" const char *BdStreamingStateNames[];

namespace
{
enum StreamingStatus
{
	Ready, PreHttp, Http, PostHttp, Done, Failed
};

struct Streaming
{
	void **vtable;
	unsigned m_operation;
	StreamingStatus m_state;
	unsigned char transferData[0x10a4 - 0x10];
	unsigned short m_httpSite;
	unsigned char beforeDownload[0x10e8 - 0x10a6];
	void *m_downloadHandler;
	void *m_downloadMetaData;
	void *m_downloadData;
	unsigned m_downloadDataSize;
	unsigned m_startByte, m_endByte;
	unsigned char beforeTasks[0x2008 - 0x110c];
	RemoteTask *m_overallTask;
	RemoteTask *m_remoteTask;
	void **m_http;
	unsigned char unknown2020[0x2055 - 0x2020];
	bool m_finalizeOnComplete;

	void httpCall(unsigned slot)
	{
		reinterpret_cast<void (*)(void *)>(m_http[slot])(&m_http);
	}
};
static_assert(__builtin_offsetof(Streaming, m_httpSite) == 0x10a4);
static_assert(__builtin_offsetof(Streaming, m_downloadHandler) == 0x10e8);
static_assert(__builtin_offsetof(Streaming, m_overallTask) == 0x2008);
static_assert(__builtin_offsetof(Streaming, m_finalizeOnComplete) == 0x2055);

bool Complete(StreamingStatus status)
{
	return status == Done || status == Failed;
}
}

extern "C" void BdContentSetState(Streaming *self, StreamingStatus state, unsigned error)
{
	if (state == Done)
	{
		self->m_overallTask->state = 2;
		self->m_overallTask->errorCode = 0;
	}
	else if (state == Failed)
	{
		self->m_overallTask->state = 3;
		if (error)
			self->m_overallTask->errorCode = error;
		else if (self->m_state == PreHttp || self->m_state == PostHttp)
			self->m_overallTask->errorCode = self->m_remoteTask->errorCode;
	}
	if (self->m_finalizeOnComplete && Complete(state) && !Complete(self->m_state))
		self->httpCall(6);
	BdPlatformLog(0, "info/", "lobby/contentStreamingBase",
	              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdContentStreaming\bdContentStreamingBase.cpp)",
	              "bdContentStreamingBase::setState", 602, "state %s -> %s",
	              BdStreamingStateNames[self->m_state], BdStreamingStateNames[state]);
	self->m_state = state;
}

extern "C" RemoteTaskRef *BdContentStart(Streaming *self, RemoteTaskRef *out, unsigned short operation)
{
	self->m_operation = operation;
	self->httpCall(13);
	auto *task = static_cast<RemoteTask *>(BdAllocate(sizeof(RemoteTask)));
	if (task)
		task = BdConstructRemoteTask(task);
	if (self->m_overallTask)
		self->m_overallTask->reference.release();
	self->m_overallTask = task;
	if (task)
		++task->reference.count;
	// B1408: the original also writes through this pointer after allocation failure.
	self->m_overallTask->state = 1;
	BdContentSetState(self, PreHttp, 0);
	out->m_ptr = self->m_overallTask;
	if (out->m_ptr)
		++out->m_ptr->reference.count;
	return out;
}

extern "C" RemoteTaskRef *BdContentStartUpload(Streaming *self, RemoteTaskRef *out)
{
	return BdContentStart(self, out, 101);
}

extern "C" RemoteTaskRef *BdContentStartDownload(Streaming *self, RemoteTaskRef *out)
{
	return BdContentStart(self, out, 102);
}

extern "C" RemoteTaskRef *BdContentStartDelete(Streaming *self, RemoteTaskRef *out)
{
	return BdContentStart(self, out, 103);
}

extern "C" RemoteTaskRef *BdContentStartCopy(Streaming *self, RemoteTaskRef *out)
{
	return BdContentStart(self, out, 104);
}

extern "C" void BdRemoteTaskCancelTask(RemoteTask *);

namespace
{
constexpr auto streamingSource =
	R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdContentStreaming\bdContentStreamingBase.cpp)";

bool ReadyToStart(Streaming *self, const char *method, int line)
{
	auto ready = reinterpret_cast<bool (*)(void *)>(self->m_http[5]);
	if (ready(&self->m_http) && !self->m_operation)
		return true;
	BdPlatformLog(2, "err/", "lobby/contentStreamingBase", streamingSource, method, line,
	              "BD_CONTENTSTREAMING_FAILED_TO_START_HTTP");
	return false;
}
}

extern "C" bool BdContentInitDelete(Streaming *self)
{
	if (!ReadyToStart(self, "bdContentStreamingBase::initDelete", 549))
		return false;
	self->m_httpSite = 0;
	return true;
}

extern "C" bool BdContentInitDownload(Streaming *self, void *data, unsigned size, void *handler,
                                      void *metadata, unsigned first, unsigned last)
{
	if (!ReadyToStart(self, "bdContentStreamingBase::initDownload", 246))
		return false;
	self->m_downloadMetaData = metadata;
	self->m_startByte = first;
	self->m_endByte = last;
	self->m_downloadData = data;
	self->m_downloadDataSize = size;
	self->m_downloadHandler = handler;
	return true;
}

extern "C" void BdContentAbortHTTP(Streaming *self, bool finalize)
{
	if (self->m_overallTask)
	{
		if (self->m_state == Http)
		{
			auto finished = reinterpret_cast<bool (*)(void *)>(self->m_http[10]);
			if (!finished(&self->m_http))
			{
				BdPlatformLog(1, "warn/", "lobby/contentStreamingBase", streamingSource,
				              "bdContentStreamingBase::abortHTTPOperation", 612, "Aborting HTTP operation");
				self->httpCall(9);
			}
		}
		BdRemoteTaskCancelTask(self->m_overallTask);
		if (self->m_remoteTask)
			BdRemoteTaskCancelTask(self->m_remoteTask);
	}
	if (finalize)
		self->httpCall(6);
}
#endif
