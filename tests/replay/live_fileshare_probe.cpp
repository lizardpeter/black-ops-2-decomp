// Compare file-share pagination and task submission with the original's, using the same descriptor and task addresses.
#include "live/live_fileshare_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
#ifdef T6_STORE_ZM
constexpr int DATA = 0x426D9E8, ACTIVE = 0x300B5D0, COLUMNS = 0xFA355C, VIEWS = 0x910DC0, VOTES = 0x910DF0;
constexpr int SUCCESS = 0x57F960, FAILURE = 0x57F9C0;
#else
constexpr int DATA = 0x426F968, ACTIVE = 0x300D550, COLUMNS = 0xFA54DC, VIEWS = 0x912DC0, VOTES = 0x912DF0;
constexpr int SUCCESS = 0x57E7B0, FAILURE = 0x57E810;
#endif

fileshareData_t *s_fileshareData;
TaskRecord *s_activeTasks;
int s_fileShareRowColumnCount;
const TaskDefinition task_liveFileshareGetViewStats = {}, task_liveFileshareGetVoteStats = {};

static fileshareData_t data;
static TaskRecord parent, child, previous;
static unsigned char *image;
static unsigned flags;

struct Result
{
	unsigned int boards[4], boardCount, numIDs;
	unsigned long long ids[100], xuid;
	void *dest;
	int controller, definition, timeout, readController, sorted, callbacks, listOffset, max, state;
	int views, votes, descriptors, fetchOffset, viewOffset, voteOffset, columns;
	bool ok, started, linked, nested, listed, valid;
};
static Result result;

TaskRecord *dwReadStatsForUsersFromLbs(ControllerIndex_t controller, const unsigned int *boards, unsigned int n,
                                       const unsigned long long *ids, unsigned int count, bdStatsInfoEx **dest)
{
	result.readController = controller;
	result.boardCount = n;
	result.numIDs = count;
	result.dest = dest;
	std::memcpy(result.boards, boards, sizeof(result.boards));
	std::memcpy(result.ids, ids, count * sizeof(*ids));
	return flags & 1 ? &child : nullptr;
}
TaskRecord *TaskManager2_CreateTask(const TaskDefinition *def, ControllerIndex_t controller, TaskRecord *task, int timeout)
{
	result.controller = controller;
	result.nested = task == &child;
	result.timeout = timeout;
	if (def == &task_liveFileshareGetViewStats || (const void *)def == image + VIEWS)
		result.definition = 1;
	if (def == &task_liveFileshareGetVoteStats || (const void *)def == image + VOTES)
		result.definition = 2;
	return flags & 2 ? &parent : nullptr;
}

void LiveFileshare_Sort(ControllerIndex_t controller) { result.sorted = 1 + controller; }

TaskRecord *LiveStorage_FileShare_ReadListing(ControllerIndex_t controller, fileshareListingInfo_t *info)
{
	result.listed = true;
	result.controller = controller;
	result.xuid = info->xuids[0];
	result.valid = info->numXuids == 1 && !info->category && info->isUserFile && !info->fileName &&
	               info->numDescriptors == &data.numDescriptors && info->totalDescriptors == &data.totalDescriptors;
	result.listOffset = info->offset;
	result.dest = info->descriptors;
	result.max = info->maxDescriptors;
	if (info->successCallback == LiveFileshare_GetSlotDataSuccess || (void *)info->successCallback == image + SUCCESS)
		++result.callbacks;
	if (info->failureCallback == LiveFileshare_GetSlotDataFailure || (void *)info->failureCallback == image + FAILURE)
		result.callbacks += 2;
	return flags & 1 ? &child : nullptr;
}
unsigned int bdRemoteTask_getNumResults(const RemoteTask *task) { return task->numResults; }

extern "C" MS TaskRecord *Read(ControllerIndex_t c, const unsigned int *b, unsigned int n,
                                const unsigned long long *ids, unsigned int count, bdStatsInfoEx **dest)
{
	return dwReadStatsForUsersFromLbs(c, b, n, ids, count, dest);
}
extern "C" MS TaskRecord *Create(const TaskDefinition *d, ControllerIndex_t c, TaskRecord *t, int timeout)
{
	return TaskManager2_CreateTask(d, c, t, timeout);
}
extern "C" MS TaskRecord *Listing(ControllerIndex_t c, fileshareListingInfo_t *i)
{
	return LiveStorage_FileShare_ReadListing(c, i);
}
extern "C" MS void Sort(ControllerIndex_t c) { LiveFileshare_Sort(c); }

extern "C" int FileShareRun(unsigned char *base, void *original, int op, unsigned seed)
{
	image = base;
	const auto c = (ControllerIndex_t)(seed % 4);
	const int offsets[] = {0, 100, 99, 1, 125, 0, 100, 0};
	int offset = offsets[seed / 4 % 8];
	flags = seed % 4;
	int type = seed / 32 % 2;
	const unsigned int boards[] = {seed, seed + 3, seed + 5, seed + 11};
	const int totals[] = {0, 1, 99, 100, 101, 198, 199, 200, 201};
	const int total = totals[seed / 64 % 9];
	for (int i = 0; i < 200; ++i)
	{
		data.byType[i] = &data.descriptors[199 - i];
		data.descriptors[i].m_fileID = ((unsigned long long)seed << 40) + i;
	}
	Result expected;
	for (int pass = 0; pass < 2; ++pass)
	{
		const bool exe = !pass;
		std::memset(&result, 0, sizeof(result));
		data.state = FILESHARE_STATE_WORKING;
		data.isDirty = seed % 7 == 1;
		data.numDescriptors = 7;
		data.totalDescriptors = data.numManagedDescriptors = total;
		data.fetchOffset = data.viewOffset = offset;
		data.voteOffset = 7;
		data.xuid = 0x1234567800000000ULL + seed;
		data.stats[0].count = 51;
		data.stats[1].count = 78;
		parent = {};
		child = {};
		RemoteTask remote = {};
		remote.numResults = seed % 101;
		child.remoteTask = &remote;
		TaskRecord task = {};
		task.controllerIndex = c;
		task.nestedTask = &child;
		s_fileshareData = (op == 4 || op == 5) && seed % 11 == 0 ? nullptr : &data;
		s_activeTasks = &previous;
		s_fileShareRowColumnCount = 17;
		if (exe)
		{
			*(fileshareData_t **)(image + DATA) = s_fileshareData;
			*(TaskRecord **)(image + ACTIVE) = s_activeTasks;
			*(int *)(image + COLUMNS) = s_fileShareRowColumnCount;
		}
		switch (op)
		{
		case 0:
			if (exe)
				((void(MS *)(ControllerIndex_t, int, int, const unsigned int *, int, const TaskDefinition *, fileshareState_e))original)
				    (c, type, offset, boards, 4, &task_liveFileshareGetViewStats, FILESHARE_STATE_VIEWS_FETCHED);
			else
				LiveFileshare_GetStats(c, type, offset, boards, 4, &task_liveFileshareGetViewStats, FILESHARE_STATE_VIEWS_FETCHED);
			break;
		case 1:
		case 6:
			if (exe)
				((void(MS *)(ControllerIndex_t, int))original)(c, offset);
			else
				(op == 1 ? LiveFileshare_GetVoteStats : LiveFileshare_GetSlotData)(c, offset);
			break;
		case 4:
		case 5:
			if (exe)
				((void(MS *)(ControllerIndex_t))original)(c);
			else
				(op == 4 ? LiveFileshare_GetSlotDataSuccess : LiveFileshare_GetSlotDataFailure)(c);
			break;
		default:
			result.ok = exe ? ((bool(MS *)(TaskRecord *))original)(&task)
			                : (op == 2 ? LiveFileshare_GetVoteStatsFailure : op == 3 ? LiveFileshare_GetViewStatsFailure
			                                                                         : LiveFileshare_GetViewStatsSuccess)(&task);
		}
		result.state = data.state;
		result.views = data.stats[0].count;
		result.votes = data.stats[1].count;
		result.descriptors = data.numDescriptors;
		result.fetchOffset = data.fetchOffset;
		result.viewOffset = data.viewOffset;
		result.voteOffset = data.voteOffset;
		result.columns = exe ? *(int *)(image + COLUMNS) : s_fileShareRowColumnCount;
		result.started = parent.state == TASK_STATE_INPROGRESS;
		result.linked = (exe ? *(TaskRecord **)(image + ACTIVE) : s_activeTasks) == &parent && parent.next == &previous;
		if (exe)
			std::memcpy(&expected, &result, sizeof(result));
		else
			for (unsigned i = 0; i < sizeof(result); ++i)
				if (((unsigned char *)&expected)[i] != ((unsigned char *)&result)[i])
					return i + 1;
	}
	return 0;
}
