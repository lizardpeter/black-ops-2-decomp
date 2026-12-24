// universal/com_tasks.cpp: tasks that wait for an answer of the online service (Store builds). Layouts: the server
// PDB's, at the offsets the Store's code reads (LiveStorage_SetupNestedTask 1405A4D00, TaskManager2_ProcessTasks).
#pragma once
#ifdef T6_STORE

#include "demonware/bd_remote_task.h"
#include "qcommon/qcommon.h"

struct TaskRecord;

enum TaskState
{
	TASK_STATE_INVALID = 0,
	TASK_STATE_INIT = 1,
	TASK_STATE_INPROGRESS = 2,
	TASK_STATE_INCALLBACK = 3,
	TASK_STATE_CHILDCOMPLETE = 4,
	TASK_STATE_CHILDFAILED = 5,
	TASK_STATE_COMPLETED = 6,
	TASK_STATE_FAILED = 7,
	TASK_STATE_CANCELLED = 8,
};

struct TaskDefinition
{
	unsigned long long category;
	const char *name;
	int payloadSize;
	bool (*completed_callback)(TaskRecord *task);
	bool (*failure_callback)(TaskRecord *task);
	int (*localTask)(TaskRecord *task);  // LocalTaskState
};
static_assert(sizeof(TaskDefinition) == 0x30, "TaskDefinition");

struct TaskRecord
{
	TaskRecord *next;
	const TaskDefinition *definition;
	TaskState state;
	ControllerIndex_t controllerIndex;
	unsigned char unknown18[0x38 - 0x18];  // lastPoll .. timeIn, and 8 bytes the server's hasn't
	RemoteTask *remoteTask;
	TaskRecord *nestedTask;
	void *payload;
	bool isChildTask;
	bool cancelImmediately;
	bool skipAllCallbacksAfterComplete;
};
static_assert(__builtin_offsetof(TaskRecord, controllerIndex) == 0x14, "TaskRecord.controllerIndex");
static_assert(__builtin_offsetof(TaskRecord, remoteTask) == 0x38, "TaskRecord.remoteTask");
static_assert(__builtin_offsetof(TaskRecord, payload) == 0x48, "TaskRecord.payload");
static_assert(__builtin_offsetof(TaskRecord, cancelImmediately) == 0x51, "TaskRecord.cancelImmediately");

extern TaskRecord *s_activeTasks;  // name made up: the list of tasks that were started

TaskRecord *TaskManager2_CreateTask(const TaskDefinition *definition, ControllerIndex_t controllerIndex,
                                    TaskRecord *nestedTask, int timeout);

// bdReference<bdRemoteTask>::operator= on a task's remoteTask (inlined)
static inline void TaskRecord_SetRemoteTask(TaskRecord *task, RemoteTask *remoteTask)  // name made up
{
	if (task->remoteTask)
		task->remoteTask->reference.release();
	task->remoteTask = remoteTask;
	if (remoteTask)
		++remoteTask->reference.count;
}

// 0076F110  universal/com_tasks.cpp:1214 (inlined)
static inline void TaskManager2_StartTask(TaskRecord *task)
{
	if (!task)
		return;
	task->state = TASK_STATE_INPROGRESS;
	task->next = s_activeTasks;
	s_activeTasks = task;
}

// 0076EC10  universal/com_tasks.cpp:1482 (inlined, with TaskManager2_TaskGetInProgressForController)
static inline bool TaskManager2_TaskIsInProgressForController(const TaskDefinition *definition,
                                                              ControllerIndex_t controllerIndex)
{
	for (const TaskRecord *task = s_activeTasks; task; task = task->next)
	{
		if ((task->state == TASK_STATE_INPROGRESS || task->state == TASK_STATE_CHILDCOMPLETE ||
		     task->state == TASK_STATE_CHILDFAILED) &&
		    !task->cancelImmediately && task->definition == definition && task->controllerIndex == controllerIndex)
			return true;
	}
	return false;
}

// universal/com_tasks.cpp (inlined): one of any controller's
static inline bool TaskManager2_TaskIsInProgress(const TaskDefinition *definition)
{
	for (const TaskRecord *task = s_activeTasks; task; task = task->next)
	{
		if ((task->state == TASK_STATE_INPROGRESS || task->state == TASK_STATE_CHILDCOMPLETE ||
		     task->state == TASK_STATE_CHILDFAILED) &&
		    !task->cancelImmediately && task->definition == definition)
			return true;
	}
	return false;
}
#endif
