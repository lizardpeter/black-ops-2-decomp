// live/live_fileshare.cpp and live/live_storage.cpp, Store builds.
#pragma once
#ifdef T6_STORE
#include "live/live_storage_store.h"

struct bdStatsInfoEx;

struct fileshareListingInfo_t
{
	unsigned long long xuids[100];
	int numXuids;
	int category;
	unsigned short offset;
	bdFileMetaData *descriptors;
	int *numDescriptors;
	int *totalDescriptors;
	int maxDescriptors;
	bool isUserFile;
	const char *fileName;
	void (*successCallback)(ControllerIndex_t controllerIndex);
	void (*failureCallback)(ControllerIndex_t controllerIndex);
};
static_assert(sizeof(fileshareListingInfo_t) == 0x368, "fileshareListingInfo_t");

enum fileshareState_e
{
	FILESHARE_STATE_WORKING = 1,
	FILESHARE_STATE_SLOTS_FETCHED = 2,
	FILESHARE_STATE_VIEWS_FETCHED = 3,
	FILESHARE_STATE_VOTES_FETCHED = 4,
	FILESHARE_STATE_FAILURE = 5,
};
enum { FILESHARE_STATS_PER_FETCH = 100, FSH_STATS_VIEWS = 0, FSH_STATS_VOTES = 1 };

struct fileshareStats_t
{
	unsigned char unknown0[0x30700];  // ustats, ustatsInfo
	bdStatsInfoEx *ustatsInfoPtr[800];
	int count;
	int padding;
};
static_assert(sizeof(fileshareStats_t) == 0x32008, "fileshareStats_t");

struct fileshareData_t  // only what is used here is named
{
	bool isDirty;
	unsigned long long xuid;
	int groupRow;
	fileshareState_e state;
	int retryCount;
	int nextFetchTime;
	ControllerIndex_t controller;
	bdFileMetaData descriptors[200];
	int numDescriptors;
	int fetchOffset;
	int totalDescriptors;
	int numManagedDescriptors;
	fileshareStats_t stats[2];
	int viewOffset;
	int voteOffset;
	bdFileMetaData *byTime[200];
	bdFileMetaData *byType[200];
};
static_assert(__builtin_offsetof(fileshareData_t, viewOffset) == 0xE2F88, "fileshareData_t.viewOffset");
static_assert(__builtin_offsetof(fileshareData_t, descriptors) == 0x28 &&
                  __builtin_offsetof(fileshareData_t, numDescriptors) == 0x7EF68 &&
                  __builtin_offsetof(fileshareData_t, stats) == 0x7EF78 &&
                  __builtin_offsetof(fileshareStats_t, ustatsInfoPtr) == 0x30700 &&
                  __builtin_offsetof(fileshareData_t, byType) == 0xE35D0, "Store file share lists");
extern fileshareData_t *s_fileshareData;

extern const TaskDefinition task_liveFileshareGetViewStats;
extern const TaskDefinition task_liveFileshareGetVoteStats;

void LiveFileshare_GetVoteStats(ControllerIndex_t controllerIndex, int offset);
void LiveFileshare_GetStats(ControllerIndex_t controllerIndex, int type, int offset, const unsigned int *lbIDs,
                            int numLbIDs, const TaskDefinition *definition, fileshareState_e doneState);
extern int s_fileShareRowColumnCount;  // LeaderboardFileShareRow::setColumnCount's

TaskRecord *LiveStorage_FileShare_ReadListing(ControllerIndex_t controllerIndex, fileshareListingInfo_t *info);
TaskRecord *dwReadStatsForUsersFromLbs(ControllerIndex_t controllerIndex, const unsigned int *lbIDs, unsigned int numLBs,
                                       const unsigned long long *ids, unsigned int count, bdStatsInfoEx **results);
void LiveFileshare_Sort(ControllerIndex_t controllerIndex);
void LiveFileshare_GetSlotData(ControllerIndex_t controllerIndex, int offset);
void LiveFileshare_GetSlotDataSuccess(ControllerIndex_t controllerIndex);
void LiveFileshare_GetSlotDataFailure(ControllerIndex_t controllerIndex);
bool LiveFileshare_GetViewStatsFailure(TaskRecord *task);
bool LiveFileshare_GetVoteStatsFailure(TaskRecord *task);
bool LiveFileshare_GetViewStatsSuccess(TaskRecord *task);
#endif
