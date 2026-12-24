// live/live_fileshare.cpp (Store builds): the player's shared files' list, with its votes and views. The server's prints
// and asserts are gone.
#define T6_SOURCE "live/live_fileshare.cpp"
#ifdef T6_STORE

#include <stdlib.h>

#include "live/live_storage_store.h"
#include "ui/ui.h"
#include "universal/com_stringtable_store.h"
#include "universal/com_tasks_store.h"

char *va(const char *format, ...);
unsigned int bdRemoteTask_getNumResults(const RemoteTask *task);

enum fileshareState_e
{
	FILESHARE_STATE_VIEWS_FETCHED = 3,
	FILESHARE_STATE_VOTES_FETCHED = 4,
};
enum { FILESHARE_STATS_PER_FETCH = 100, FSH_STATS_VIEWS = 0, FSH_STATS_VOTES = 1 };

struct fileshareStats_t
{
	unsigned char unknown0[0x32000];  // ustats, ustatsInfo, ustatsInfoPtr
	int count;
	int padding;
};
static_assert(sizeof(fileshareStats_t) == 0x32008, "fileshareStats_t");

struct fileshareData_t  // only what is used here is named
{
	unsigned char unknown0[0x14];
	fileshareState_e state;
	unsigned char unknown18[0x7EF74 - 0x18];
	int numManagedDescriptors;
	fileshareStats_t stats[2];
	int viewOffset;
	int voteOffset;
};
static_assert(__builtin_offsetof(fileshareData_t, viewOffset) == 0xE2F88, "fileshareData_t.viewOffset");
extern fileshareData_t *s_fileshareData;

extern const TaskDefinition task_liveFileshareGetViewStats;
extern const TaskDefinition task_liveFileshareGetVoteStats;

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
void LiveFileshare_GetVoteStats(ControllerIndex_t controllerIndex, int offset);
void LiveFileshare_GetStats(ControllerIndex_t controllerIndex, int type, int offset, const unsigned int *lbIDs,
                            int numLbIDs, const TaskDefinition *definition, fileshareState_e doneState);
extern int s_fileShareRowColumnCount;  // LeaderboardFileShareRow::setColumnCount's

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
	const unsigned int lbIDs[4] = {0xEE6CAEA2, 0xEE6CAEA3, 0xEE6CAEA5, 0xEE6CAEA1};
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
#endif
