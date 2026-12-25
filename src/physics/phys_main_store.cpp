// physics/phys_main.cpp, Store build: the game's side of the physics library. Each comment gives the server's address and
// the Store MP's.
#define T6_SOURCE "physics/phys_main.cpp"
#ifdef T6_STORE
#include "physics/phys_objects_store.h"
#include "qcommon/threads.h"
#include "universal/com_workercmds.h"
#include "universal/win_common.h"

struct jqWorkerCmd
{
	jqModule *module;
	unsigned int dataSize;
};
extern jqWorkerCmd nuge_physicsWorkerCmd;
void jqFlush(jqBatchGroup *GroupID, unsigned long long batchCount);

// 007EAC20  physics/phys_main.cpp:64 (1404D7580): any thread but the main one helps with the physics' jobs until the update
// is done
void Phys_EnterPhysicsCriticalSection()
{
	if (!Sys_IsMainThread())
	{
		while (!Sys_TryEnterCriticalSection(CRITSECT_PHYSICS_UPDATE))
			jqFlush(&nuge_physicsWorkerCmd.module->Group, 0);  // IW_task_manager_flush
	}
	Sys_EnterCriticalSection(CRITSECT_PHYSICS);
}

// 007EAC60  physics/phys_main.cpp:83 (1404D7610)
void Phys_LeavePhysicsCriticalSection()
{
	Sys_LeaveCriticalSection(CRITSECT_PHYSICS);
	if (!Sys_IsMainThread())
		Sys_LeaveCriticalSection(CRITSECT_PHYSICS_UPDATE);
}
#endif
