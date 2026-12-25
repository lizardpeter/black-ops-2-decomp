// live/live_twitter.cpp (Store builds): the player's Twitter account, and searches
#define T6_SOURCE "live/live_twitter.cpp"
#ifdef T6_STORE

#include <string.h>

#include "universal/com_tasks_store.h"

struct twitterUser_t  // name made up
{
	unsigned long long xuid;
	void *accountVtable;
	unsigned long long accountID;
	char accountName[0x80];
	bool registered;  // these two: the server has status, retryCount and nextRetryTime
	unsigned char unknown99[7];
	int status;
	int unknownA4;
};
static_assert(sizeof(twitterUser_t) == 0xA8, "twitterUser_t");
extern twitterUser_t s_twitter[1];

struct dwTwitterSearchTask
{
	char searchString[129];
	unsigned int page;
	void *results;  // bdTwitterSearchResult
	int maxResults;
	int *numResults;
	int *totalResults;
	int resultType;
	void (*successCallback)(ControllerIndex_t controllerIndex);
	void (*failureCallback)(ControllerIndex_t controllerIndex);
};
static_assert(sizeof(dwTwitterSearchTask) == 0xC0, "dwTwitterSearchTask");

unsigned int bdRemoteTask_getNumResults(const RemoteTask *task);
unsigned int bdRemoteTask_getTotalNumResults(const RemoteTask *task);
void LUI_TwitterUnlinkComplete(ControllerIndex_t controllerIndex, bool error);  // name made up, after its event

// 008ED420  live/live_twitter.cpp:160 (inlined)
static inline void LiveTwitter_ClearAccount(ControllerIndex_t controllerIndex)
{
	twitterUser_t *user = &s_twitter[controllerIndex];
	user->xuid = 0;
	memset(&user->registered, 0, 8);
	user->status = 0;
	user->accountID = 0;
	memset(user->accountName, 0, sizeof(user->accountName));
}

// 008ED670  live/live_twitter.cpp:312 (1405B19F0)
bool LiveTwitter_UnregisterAccountSuccess(TaskRecord *task)
{
	if (!task)
		return false;
	LiveTwitter_ClearAccount(task->controllerIndex);
	LUI_TwitterUnlinkComplete(task->controllerIndex, false);
	return true;
}

// 008EDA00  live/live_twitter.cpp:493 (1405B1EE0)
bool LiveTwitter_SearchSuccess(TaskRecord *task)
{
	if (!task || !task->payload || !task->nestedTask || !task->nestedTask->remoteTask)
		return false;
	const dwTwitterSearchTask *searchTask = static_cast<const dwTwitterSearchTask *>(task->payload);
	*searchTask->numResults = bdRemoteTask_getNumResults(task->nestedTask->remoteTask);
	*searchTask->totalResults = bdRemoteTask_getTotalNumResults(task->nestedTask->remoteTask);
	if (*searchTask->numResults > searchTask->maxResults)
		*searchTask->numResults = searchTask->maxResults;
	if (searchTask->successCallback)
		searchTask->successCallback(task->controllerIndex);
	return true;
}
#endif
