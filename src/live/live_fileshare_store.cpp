// live/live_fileshare.cpp (Store builds): the player's shared files' list, with its votes and views. The server's prints
// and asserts are gone.
#define T6_SOURCE "live/live_fileshare.cpp"
#ifdef T6_STORE

#include <stdlib.h>

#include "live/live_fileshare_store.h"
#include "ui/ui.h"
#include "universal/com_stringtable_store.h"
#include "universal/com_tasks_store.h"

char *va(const char *format, ...);
unsigned int bdRemoteTask_getNumResults(const RemoteTask *task);

struct bdTag
{
	void *vtable;
	unsigned long long m_priTag;
	unsigned long long m_secTag;
};
static_assert(sizeof(bdTag) == 0x18, "bdTag");
enum { FILESHARE_TAG_GAMETYPE = 1, FILESHARE_TAG_MAP = 2, FILESHARE_TAG_CATEGORY = 3, FILESHARE_MAX_TAGS = 60 };
enum { FILESHARE_CATEGORY_EMBLEM = 8 };

bool LiveStorage_FileShare_IsReady(ControllerIndex_t controllerIndex, bool allowRead);
// 008CDD40  live/live_fileshare.cpp:172 (14057C6B0)
bool LiveFileShare_IsReady(ControllerIndex_t controllerIndex, bool allowRead)
{
	const bool views = TaskManager2_TaskIsInProgress(&task_liveFileshareGetViewStats);
	const bool votes = TaskManager2_TaskIsInProgress(&task_liveFileshareGetVoteStats);
	return !views && !votes && LiveStorage_FileShare_IsReady(controllerIndex, allowRead);
}

// 008CDD90  live/live_fileshare.cpp:179 (14057C760): 0 for one that isn't known
int LiveFileShare_GetIndexFromGameType(const char *gameType, const char *)
{
	const StringTable *gameTypesTable;
	StringTable_GetAsset("mp/gametypesTable.csv", &gameTypesTable);
	const char *type = va("%d", 0);
	const char *index = "";
	if (gameTypesTable)
		index = StringTable_GetColumnValueForRow(
		    gameTypesTable, StringTable_LookupRowNumForValue(gameTypesTable, 0, type, 1, gameType, -1, nullptr), 5);
	return atoi(index);
}

// 008CDEA0  live/live_fileshare.cpp:214 (14057C810): a file has to be an emblem, or of a map and a game type
bool LiveFileshare_TagSanityCheck(bdTag *tags, int numTags)
{
	bool isValidMapFound = false;
	bool isValidGameTypeFound = false;
	bool isEmblem = false;
	if ((unsigned int)numTags > FILESHARE_MAX_TAGS)
		return false;
	const StringTable *gameTypesTable;
	StringTable_GetAsset("mp/gametypesTable.csv", &gameTypesTable);
	for (int i = 0; i < numTags; ++i)
	{
		if (tags[i].m_priTag == FILESHARE_TAG_CATEGORY && tags[i].m_secTag == FILESHARE_CATEGORY_EMBLEM)
			isEmblem = true;
		if (tags[i].m_priTag == FILESHARE_TAG_MAP && tags[i].m_secTag < (unsigned long long)sharedUiInfo.mapCount)
			isValidMapFound = true;
		else if (tags[i].m_priTag == FILESHARE_TAG_GAMETYPE && gameTypesTable &&
		         tags[i].m_secTag < (unsigned long long)gameTypesTable->rowCount)
			isValidGameTypeFound = true;
		else
			continue;
		if (isValidMapFound && isValidGameTypeFound)
			break;
	}
	return isEmblem || (isValidMapFound && isValidGameTypeFound);
}

// 008CF150  live/live_fileshare.cpp:856 (14057E460): the votes come 100 files at a time, 200 at most
bool LiveFileshare_GetVoteStatsSuccess(TaskRecord *task)
{
	if (task && task->nestedTask && task->nestedTask->remoteTask)
		s_fileshareData->stats[FSH_STATS_VOTES].count += bdRemoteTask_getNumResults(task->nestedTask->remoteTask);
	if (!s_fileshareData->voteOffset && s_fileshareData->numManagedDescriptors > FILESHARE_STATS_PER_FETCH)
		LiveFileshare_GetVoteStats(task->controllerIndex, FILESHARE_STATS_PER_FETCH);
	else
		s_fileshareData->state = FILESHARE_STATE_VOTES_FETCHED;
	return true;
}

// 008CE5C0  live/live_fileshare.cpp:968 (inlined)
static inline void LiveFileshare_GetViewStats(ControllerIndex_t controllerIndex, int offset)
{
#ifdef T6_STORE_ZM
	const unsigned int lbIDs[4] = {0xEE6CAED4, 0xEE6CAED5, 0xEE6CAED6, 0xEE6CAED3};
#else
	const unsigned int lbIDs[4] = {0xEE6CAEA2, 0xEE6CAEA3, 0xEE6CAEA5, 0xEE6CAEA1};
#endif
	s_fileShareRowColumnCount = 0;
	s_fileshareData->viewOffset = offset;
	LiveFileshare_GetStats(controllerIndex, FSH_STATS_VIEWS, offset, lbIDs, 4, &task_liveFileshareGetViewStats,
	                       FILESHARE_STATE_VIEWS_FETCHED);
}

// 008CF1D0  live/live_fileshare.cpp:882 (14057E500)
bool LiveFileshare_GetViewStatsSuccess(TaskRecord *task)
{
	if (task && task->nestedTask && task->nestedTask->remoteTask)
		s_fileshareData->stats[FSH_STATS_VIEWS].count += bdRemoteTask_getNumResults(task->nestedTask->remoteTask);
	if (!s_fileshareData->viewOffset && s_fileshareData->numManagedDescriptors > FILESHARE_STATS_PER_FETCH)
		LiveFileshare_GetViewStats(task->controllerIndex, FILESHARE_STATS_PER_FETCH);
	else
		s_fileshareData->state = FILESHARE_STATE_VIEWS_FETCHED;
	return true;
}

// 008CE300 and 008CE330 (14057E4E0 and 14057E5C0). B0460: failures advance exactly as a completed page does.
bool LiveFileshare_GetVoteStatsFailure(TaskRecord *)
{
	s_fileshareData->state = FILESHARE_STATE_VOTES_FETCHED;
	return true;
}

bool LiveFileshare_GetViewStatsFailure(TaskRecord *)
{
	s_fileshareData->state = FILESHARE_STATE_VIEWS_FETCHED;
	return true;
}

// 008CE360 (14057E5E0). The Store build folds numLbIDs to four for both callers.
void LiveFileshare_GetStats(ControllerIndex_t controllerIndex, int type, int offset, const unsigned int *lbIDs,
                            int, const TaskDefinition *definition, fileshareState_e doneState)
{
	unsigned long long inputEntities[FILESHARE_STATS_PER_FETCH];
	unsigned int count = 0;
	for (int i = offset; i < s_fileshareData->numManagedDescriptors && i < offset + FILESHARE_STATS_PER_FETCH; ++i)
		if (i < 200)
			inputEntities[count++] = s_fileshareData->byType[i]->m_fileID;

	fileshareStats_t &stats = s_fileshareData->stats[type];
	if (!offset)
		stats.count = 0;
	if (count)
	{
		TaskRecord *read = dwReadStatsForUsersFromLbs(controllerIndex, lbIDs, 4, inputEntities, count,
		                                              &stats.ustatsInfoPtr[offset]);
		if (read)
		{
			TaskManager2_StartTask(TaskManager2_CreateTask(definition, controllerIndex, read, 0));
			s_fileshareData->state = FILESHARE_STATE_WORKING;  // B0461: even a null parent leaves it working
			return;
		}
	}
	s_fileshareData->state = doneState;
}

// 008CE670 (14057E740)
void LiveFileshare_GetVoteStats(ControllerIndex_t controllerIndex, int offset)
{
#ifdef T6_STORE_ZM
	const unsigned int lbIDs[4] = {0xEE6B2834, 0xEE6B2835, 0xEE6B2836, 0xEE6B2833};
#else
	const unsigned int lbIDs[4] = {0xEE6B2802, 0xEE6B2803, 0xEE6B2805, 0xEE6B2801};
#endif
	s_fileShareRowColumnCount = 2;
	s_fileshareData->voteOffset = offset;
	LiveFileshare_GetStats(controllerIndex, FSH_STATS_VOTES, offset, lbIDs, 4, &task_liveFileshareGetVoteStats,
	                       FILESHARE_STATE_VOTES_FETCHED);
}

// 008CE720 (14057E7B0)
void LiveFileshare_GetSlotDataSuccess(ControllerIndex_t controllerIndex)
{
	if (!s_fileshareData || s_fileshareData->isDirty)
		return;
	if (!s_fileshareData->fetchOffset && s_fileshareData->totalDescriptors > FILESHARE_STATS_PER_FETCH)
	{
		LiveFileshare_GetSlotData(controllerIndex, FILESHARE_STATS_PER_FETCH);
		return;
	}
	s_fileshareData->numDescriptors = s_fileshareData->totalDescriptors;
	LiveFileshare_Sort(controllerIndex);
	s_fileshareData->state = FILESHARE_STATE_SLOTS_FETCHED;
}

// 008CE7B0 (14057E810)
void LiveFileshare_GetSlotDataFailure(ControllerIndex_t)
{
	if (s_fileshareData)
		s_fileshareData->state = FILESHARE_STATE_FAILURE;
}

// 008CE7E0 (14057E830)
void LiveFileshare_GetSlotData(ControllerIndex_t controllerIndex, int offset)
{
	if (offset > FILESHARE_STATS_PER_FETCH)
		offset = FILESHARE_STATS_PER_FETCH;
	s_fileshareData->fetchOffset = offset;
	fileshareListingInfo_t info;
	info.xuids[0] = s_fileshareData->xuid;
	info.numXuids = 1;
	info.category = 0;
	info.offset = (unsigned short)offset;
	info.descriptors = &s_fileshareData->descriptors[offset];
	info.numDescriptors = &s_fileshareData->numDescriptors;
	info.totalDescriptors = &s_fileshareData->totalDescriptors;
	info.maxDescriptors = FILESHARE_STATS_PER_FETCH;
	info.isUserFile = true;
	info.fileName = nullptr;
	info.successCallback = LiveFileshare_GetSlotDataSuccess;
	info.failureCallback = LiveFileshare_GetSlotDataFailure;
	s_fileshareData->state = LiveStorage_FileShare_ReadListing(controllerIndex, &info) ? FILESHARE_STATE_WORKING
	                                                                                : FILESHARE_STATE_FAILURE;
}

struct fileshareCopy_t  // the file that is being copied to one of the player's slots
{
	bdFileMetaData descriptor;
	int numDescriptors;
	int location;  // fileShareLocation
	int slot;
};
extern fileshareCopy_t s_fileshareCopy;
enum { FILESHARE_LOCATION_USERSTORAGE = 2, FILESHARE_LOCATION_POOLEDSTORAGE = 3 };

extern "C" long long _atoi64(const char *string);
int Cmd_Argc();
const char *Cmd_Argv(int argIndex);
void bdFileID_construct(bdFileID *fileID);  // names made up: bdFileID's constructor and destructor as functions
void bdFileID_destroy(bdFileID *fileID);
void LiveStorage_FileShare_LoadPage(ControllerIndex_t controllerIndex, int numFiles, const bdFileID *files, int location,
                                    bdFileMetaData *descriptors, int *numDescriptors, bool unknown7,
                                    void (*successCallback)(ControllerIndex_t controllerIndex),
                                    void (*failureCallback)(ControllerIndex_t controllerIndex));
void LiveFileshare_Copy_DownloadDescriptorSuccess(ControllerIndex_t controllerIndex);
void LiveFileshare_Copy_DownloadDescriptorFailure(ControllerIndex_t controllerIndex);  // name made up

// 008CFB80  live/live_fileshare.cpp:2311 (1405814E0), with LiveFileshare_CopyFile (008CFA90): the file's ID, whether it
// is in the pool, and the slot
void LiveFileshare_CopyFileCmd()
{
	if (Cmd_Argc() != 4)
		return;
	const unsigned long long fileID = _atoi64(Cmd_Argv(1));
	const bool isPooled = atoi(Cmd_Argv(2)) == 1;
	const int slot = atoi(Cmd_Argv(3));
	bdFileID file;
	bdFileID_construct(&file);
	file.m_fileID = fileID;
	s_fileshareCopy.numDescriptors = 0;
	s_fileshareCopy.descriptor.m_fileID = 0;
	s_fileshareCopy.location = isPooled ? FILESHARE_LOCATION_POOLEDSTORAGE : FILESHARE_LOCATION_USERSTORAGE;
	s_fileshareCopy.slot = slot;
	LiveStorage_FileShare_LoadPage(CONTROLLER_INDEX_0, 1, &file, s_fileshareCopy.location, &s_fileshareCopy.descriptor,
	                               &s_fileshareCopy.numDescriptors, true, LiveFileshare_Copy_DownloadDescriptorSuccess,
	                               LiveFileshare_Copy_DownloadDescriptorFailure);
	bdFileID_destroy(&file);
}

bool LiveFileshare_Copy_UpdateDescriptorUser(ControllerIndex_t controllerIndex);
bool LiveFileshare_Copy_UpdateDescriptorPooled(ControllerIndex_t controllerIndex);
void LUI_FileshareCopyFailed(ControllerIndex_t controllerIndex);  // name made up (140396200)

// 008CFA60  live/live_fileshare.cpp:1396 (14057F2A0)
void LiveFileshare_Copy_DownloadDescriptorSuccess(ControllerIndex_t controllerIndex)
{
	if (s_fileshareCopy.numDescriptors > 0 && s_fileshareCopy.descriptor.m_fileID)
	{
		const bool started = s_fileshareCopy.location == FILESHARE_LOCATION_USERSTORAGE
		    ? LiveFileshare_Copy_UpdateDescriptorUser(controllerIndex)
		    : LiveFileshare_Copy_UpdateDescriptorPooled(controllerIndex);
		if (started)
			return;
	}
	LUI_FileshareCopyFailed(controllerIndex);
}
#endif
