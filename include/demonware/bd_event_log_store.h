// DemonWare's event log, Store. bdEventInfo is a bdTaskResult followed by the payload description.
#pragma once
#include "demonware/bd_remote_task.h"

struct bdEventInfo
{
	struct Methods : TaskResult::Methods
	{
		void (*serialize)(const bdEventInfo *, BdReferencable *);
	};
	TaskResult base;
	bool m_isBinary;
	unsigned m_category;
	unsigned m_length;
	unsigned char *m_eventDesc;
};
static_assert(sizeof(bdEventInfo::Methods) == 0x20);
static_assert(sizeof(bdEventInfo) == 0x20);
static_assert(__builtin_offsetof(bdEventInfo, m_isBinary) == 8);
static_assert(__builtin_offsetof(bdEventInfo, m_category) == 0xC);
static_assert(__builtin_offsetof(bdEventInfo, m_length) == 0x10);
static_assert(__builtin_offsetof(bdEventInfo, m_eventDesc) == 0x18);

struct bdEventLog
{
	void *m_remoteTaskManager;
};

extern "C" bdEventInfo *BdConstructEventInfo(bdEventInfo *info);
extern "C" void BdDestroyEventInfo(bdEventInfo *info);
extern "C" bdEventLog *BdLobbyGetEventLog(void *service);
extern "C" RemoteTaskRef *BdRecordEventsMixed(bdEventLog *log, RemoteTaskRef *result, const bdEventInfo *events,
                                               unsigned count, void *ids);
