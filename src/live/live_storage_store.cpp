// live/live_storage.cpp (Store builds): the stats buffers, and the tasks that read and write the stats, class sets and
// shared files at the online service. The server's prints and asserts are gone.
#define T6_SOURCE "live/live_storage.cpp"
#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "live/live_storage_store.h"
#include "live/live_user_store.h"
#include "ui/ui.h"
#include "ui/ui_main_store.h"
#include "universal/com_stringtable_store.h"

// the path in the Store's own build
#define LIVE_STORAGE_CPP "d:\\workspace\\outrun\\t6\\pc\\dev\\code\\src\\live\\live_storage.cpp"
#define LiveStorage_GetBuffer(controllerIndex, func, line, location) \
	Store_GetStatsBuffer(controllerIndex, LIVE_STORAGE_CPP, func, line, location)

struct bdTimeStamp
{
	void *vtable;
	unsigned int m_timeStamp;
};
extern bdTimeStamp bdServerTime;
extern bool s_UTCSynced;
extern bool s_resetBadHost;

struct userFileList_t  // name made up: the element type of s_userFileList
{
	bool isListAvailable;
	unsigned long long ownerID;  // dwFileList from here on
	unsigned char unknown10[0x2278 - 0x10];
	unsigned int maxNumResults;
	unsigned int offset;
	const char *fileName;
};
static_assert(sizeof(userFileList_t) == 0x2288, "userFileList_t");
extern userFileList_t s_userFileList[1];

extern const dvar_t *tu8_useClassSets;
extern const dvar_t *statsLocationFatal;
extern const dvar_t *tu7_statsErrorNormal;
extern const dvar_t *tu7_statsErrorBackup;
extern const dvar_t *tu7_statsErrorStable;
extern const dvar_t *tu7_statsErrorOtherPlayer;
extern const dvar_t *tu8_trackStatsAccessError;
extern const dvar_t *maxStatsBackupInterval;
extern const dvar_t *dwFileFetchTryMaxAttempts;
extern const dvar_t *dwFileFetchTryIntervalBase;
extern const dvar_t *dwFileFetchTryIntervalMax;

extern const TaskDefinition task_LiveWriteUserFile;
extern const TaskDefinition task_LiveBackupStats;
extern const TaskDefinition task_LiveBackupCorruptedStats;
extern const TaskDefinition task_LiveGetUserFile;
extern const TaskDefinition task_LiveFileShareGetListing;
extern const TaskDefinition task_LiveFileShareSetSummary;

extern const ddlDef_t *g_classSetsDDL;

enum RecordEventType
{
	DW_EVENT_EMPTY_STATS = 9,
	DW_EVENT_UPLOAD_FAILURE = 10,
};

struct qtime_s
{
	int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
};
void Com_RealTimeFromTime(int time, qtime_s *qtime, bool local);
int Sys_Milliseconds();
void Cmd_ExecuteSingleCommand(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex, itemDef_s *item,
                              const char *text, bool fromRemote);
void dwRecordEventFormat(ControllerIndex_t controllerIndex, RecordEventType type, const char *fmt, ...);
TaskRecord *dwReadFileInternal(ControllerIndex_t controllerIndex, dwFileTask *fileTask, bool isUserFile);
int dwFileShareGetLastHTTPError(ControllerIndex_t controllerIndex, int location);
TaskRecord *dwFileShareSetSummary(ControllerIndex_t controllerIndex, dwFileShareSummaryTask *fsTask);
TaskRecord *dwFileShareGetListing(ControllerIndex_t controllerIndex, dwFileShareListTask *fsTask);
int DDL_AssociateBufferNonDestructive(unsigned char *buffer, int len, const ddlDef_t *ddl, const char *ddlName,
                                      const char *ddlArchiveFileName);
void DDL_ResetAndAssociateBuffer(unsigned char *buffer, int len, const ddlDef_t *ddl);
int LiveTracker_WriteByID(int column, unsigned long long xuid, int value);
// bdRemoteTask's (called, not inlined)
unsigned int bdRemoteTask_getNumResults(const RemoteTask *task);
unsigned int bdRemoteTask_getTotalNumResults(const RemoteTask *task);
extern "C" bool StoreLiveStatsAreFetched(ControllerIndex_t controllerIndex);
extern "C" void StoreLiveStatsReset(ControllerIndex_t controllerIndex, bool resetGuest, int reason);
void LiveStats_CheckPrestigeFiles(ControllerIndex_t controllerIndex);
void LiveStats_CheckUnlockTokens(ControllerIndex_t controllerIndex);
TaskRecord *LiveStorage_WriteDWUserFile(ControllerIndex_t controllerIndex, dwFileOperationInfo *fileInfo);  // the server's has a file ID, which the Store's doesn't read
void LiveStorage_WriteBackupStats(ControllerIndex_t controllerIndex);
TaskRecord *LiveStorage_WriteBackupStatsInternal(ControllerIndex_t controllerIndex, dwFileOperationInfo *fileInfo,
                                                 const TaskDefinition *taskdef);
bool LiveStorage_IsPublicStatsCorrectState(ControllerIndex_t controllerIndex, statsLocation location);
void LiveStorage_RestoreCorrectPublicStatsState(ControllerIndex_t controllerIndex);
void LiveStorage_BackupCorruptedStatsDecompressError(ControllerIndex_t controllerIndex, unsigned char *buffer,
                                                     int bufferSize, const char *fileName);
void LiveStorage_FileShare_LoadBlockSuccessAction(ControllerIndex_t controllerIndex, dwFileShareDescriptorsTask *fsTask);
void LUI_ClosePopup(LocalClientNum_t localClientNum, const char *popupName);
void Live_DoubleXPUpdatGroupMaskForController(ControllerIndex_t controllerIndex, bdKeyValuePair *values, int count);

// 008E4060  live/live_storage.cpp:419 (1405A42E0)
// Really the server's LiveStorage_GetPersStatsBuffer: LiveStorage_GetStatsBufferWithCaller (008E7570) is inlined around
// it, and the name is records/names.tsv's. `create` asks for the warning that the online
// stats are Zombies' (and the player's is a Multiplayer build), which can end the game.
unsigned char *LiveStorage_GetStatsBufferWithCaller(ControllerIndex_t controllerIndex, statsLocation location, bool create)
{
	persistentStats *stats = nullptr;
	switch (location)
	{
	case STATS_LOCATION_NORMAL:
	case STATS_LOCATION_FORCE_NORMAL:
		stats = &controllerNetworkData[controllerIndex].playerStats;
		break;
	case STATS_LOCATION_BACKUP:
		stats = &controllerNetworkData[controllerIndex].playerStatsBackup;
		break;
	case STATS_LOCATION_STABLE:
		stats = &controllerNetworkData[controllerIndex].stableStatsBuffer;
		break;
	case STATS_LOCATION_OTHERPLAYER:
		stats = &s_otherPlayerStats;
		break;
	}
	if (create)
	{
		const bool isZombieStats = stats && (stats->statsBuffer[STATS_FLAGS] & STATS_FLAG_ONLINE_ZOMBIE);
		if (location == STATS_LOCATION_FORCE_NORMAL && isZombieStats && Store_DvarGetBool(statsLocationFatal))
			Com_Error(ERR_DROP, "%s", "Online Zombie Stats found, expecting Online Ranked stats.\n");
	}
	return reinterpret_cast<unsigned char *>(stats);
}

// 008E6D90  live/live_storage.cpp:4857 (1405AB9A0)
bool LiveStorage_FileShare_ReadSummarySuccess(TaskRecord *task)
{
	const dwFileShareSummaryTask *fsTask = static_cast<const dwFileShareSummaryTask *>(task->payload);
	if (fsTask->successCallback)
		fsTask->successCallback(task->controllerIndex, fsTask->fileID);
	return true;
}

// 008E6EB0  live/live_storage.cpp:4918 (1405AB9F0)
bool LiveStorage_FileShare_ReadMetaDataByIDSuccess(TaskRecord *task)
{
	const dwFileShareDescriptorsTask *fsTask = static_cast<const dwFileShareDescriptorsTask *>(task->payload);
	if (fsTask && fsTask->successCallback)
		fsTask->successCallback(task->controllerIndex);
	return true;
}

// 008E5340  live/live_storage.cpp:2292 (1405A7540)
bool LiveStorage_KeyArchiveWriteComplete(TaskRecord *task)
{
	if (!task || !task->payload)
		return true;
	const dwKeyArchiveWriteTask *writeTask = static_cast<const dwKeyArchiveWriteTask *>(task->payload);
	if (writeTask->successCallback)
		writeTask->successCallback(task->controllerIndex);
	return true;
}

// 008E56F0  live/live_storage.cpp:2594 (1405A7A30)
bool LiveStorage_GetServerTimeComplete(TaskRecord *)
{
	const int localTime = (int)_time64(nullptr);
	s_UTCOffset = bdServerTime.m_timeStamp - localTime;
	s_UTCSynced = true;
	return true;
}

// 008E7010  live/live_storage.cpp:4981 (1405ABBF0)
bool LiveStorage_FileShare_RemoveFileSuccess(TaskRecord *task)
{
	if (!task || !task->payload)
		return true;
	const dwFileShareRemoveTask *fsTask = static_cast<const dwFileShareRemoveTask *>(task->payload);
	if (fsTask->successCallback)
		fsTask->successCallback(task->controllerIndex, fsTask->fileSlot);
	return true;
}

// live/live_storage.cpp (1405AC180): uploadStats, LiveStorage_UploadStatsForController (008E8DE0) inlined
void LiveStorage_UploadStatsCmd()
{
	if (Live_IsUserSignedInToDemonware(CONTROLLER_INDEX_0) && LiveStorage_StatsReadyToWrite(CONTROLLER_INDEX_0))
		LiveStorage_WritePlayerStats(CONTROLLER_INDEX_0);
}

// 008E8CB0  live/live_storage.cpp:4297 (1405AA970)
bool LiveStorage_FileShare_SearchSuccess(TaskRecord *task)
{
	const dwFileShareSearchTask *fsTask = static_cast<const dwFileShareSearchTask *>(task->payload);
	*fsTask->resultFileCount = bdRemoteTask_getNumResults(task->nestedTask->remoteTask);
	if (fsTask->startIndex == 0)
		*fsTask->resultTotalFileCount = bdRemoteTask_getTotalNumResults(task->nestedTask->remoteTask);
	if (fsTask->successCallback)
		fsTask->successCallback(task->controllerIndex);
	return true;
}

// 008E8F00  live/live_storage.cpp:5760 (1405ACC40), LiveStats_DoSecurityChecks inlined
bool LiveStorage_GetUserFileListSuccess(TaskRecord *task)
{
	const int numResults = bdRemoteTask_getNumResults(task->nestedTask->remoteTask);
	s_userFileList[task->controllerIndex].isListAvailable = true;
	s_userFileList[task->controllerIndex].maxNumResults = numResults;
	const ControllerIndex_t controllerIndex = task->controllerIndex;
	if (controllerNetworkData[controllerIndex].playerStats.statsFetched)
	{
		LiveStats_CheckPrestigeFiles(controllerIndex);
		LiveStats_CheckUnlockTokens(controllerIndex);
	}
	return true;
}

// 008E42D0  live/live_storage.cpp:659 (1405A4780), the server's LiveStorage_DoWeHaveAllStats
bool LiveStorage_StatsReadyToWrite(ControllerIndex_t controllerIndex)
{
	const playerNetworkData *data = &controllerNetworkData[controllerIndex];
	return data->playerStats.statsFetched && (!Store_DvarGetBool(tu8_useClassSets) || data->classSets.classSetsFetched);
}

// 008E9C80  live/live_storage.cpp:1743 (1405A6780)
taskCompleteResults LiveStorage_StatsBackupFileNotFound(ControllerIndex_t controllerIndex, void *data)
{
	dwFileOperationInfo *fileInfo = static_cast<dwFileOperationInfo *>(data);
	if (!fileInfo->isUserFile)
		return TASK_ERROR;
	fileInfo->retryInfo.lastAttemptTime = 0;
	fileInfo->retryInfo.lastAttemptInterval = 0;
	fileInfo->retryInfo.retryCount = 0;
	if (!LiveStorage_IsPublicStatsCorrectState(controllerIndex, STATS_LOCATION_FORCE_NORMAL))
		LiveStorage_RestoreCorrectPublicStatsState(controllerIndex);
	if (!LiveStorage_GetPersStatsBuffer(controllerIndex, STATS_LOCATION_FORCE_NORMAL, true)->isChecksumValid)
		LiveStorage_GetPersStatsBuffer(controllerIndex, STATS_LOCATION_FORCE_NORMAL, true)->isChecksumValid = true;
	LiveStorage_WriteBackupStats(controllerIndex);
	return TASK_COMPLETE;
}

// 008E9970  live/live_storage.cpp:1469 (1405A5CD0)
void LiveStorage_RestoreCorrectPublicStatsState(ControllerIndex_t controllerIndex)
{
	unsigned char *buffer = LiveStorage_GetBuffer(controllerIndex, "LiveStorage_RestoreCorrectPublicStatsState", 0x5C8,
	                                              STATS_LOCATION_FORCE_NORMAL);
	if (!buffer)
		return;
	buffer[STATS_FLAGS] = (buffer[STATS_FLAGS] & ~STATS_FLAG_ONLINE_ZOMBIE) | STATS_FLAG_ONLINE_RANKED;
	LiveStorage_WritePlayerStats(controllerIndex);
}

// 008E8580  live/live_storage.cpp:3077 (1405A8850), LiveStorage_SetStatsWriteNeeded inlined
bool LiveStorage_WritePlayerStatsFailure(TaskRecord *task)
{
	if (task && LiveStorage_StatsReadyToWrite(task->controllerIndex))
	{
		unsigned char *buffer = LiveStorage_GetBuffer(task->controllerIndex, "LiveStorage_SetStatsWriteNeeded", 0x260,
		                                              STATS_LOCATION_FORCE_NORMAL);
		if (buffer)
			buffer[STATS_FLAGS] |= STATS_FLAG_WRITE_NEEDED;
	}
	return true;
}

// 008E7B90  live/live_storage.cpp:1435 (1405A5C40)
bool LiveStorage_IsPublicStatsCorrectState(ControllerIndex_t controllerIndex, statsLocation location)
{
	const unsigned char *buffer =
	    LiveStorage_GetBuffer(controllerIndex, "LiveStorage_IsPublicStatsCorrectState", 0x5AC, location);
	return buffer && (buffer[STATS_FLAGS] & STATS_FLAG_ONLINE_RANKED) && !(buffer[STATS_FLAGS] & STATS_FLAG_ONLINE_ZOMBIE);
}

// 008E8D00  live/live_storage.cpp:5142 (1405AC0E0)
bool LiveStorage_FileShare_ReadTopRatedSuccess(TaskRecord *task)
{
	const dwFileShareGetTopRatedTask *fsTask = static_cast<const dwFileShareGetTopRatedTask *>(task->payload);
	*fsTask->outNumFiles = bdRemoteTask_getNumResults(task->nestedTask->remoteTask);
	*fsTask->outTotalNumFiles = bdRemoteTask_getTotalNumResults(task->nestedTask->remoteTask);
	for (int i = 0; i < *fsTask->outNumFiles; ++i)
		fsTask->outFileIDs[i].m_fileID = fsTask->statsInfo[i].fileID;
	if (fsTask->successCallback)
		fsTask->successCallback(task->controllerIndex);
	return true;
}

// 008E8BD0  live/live_storage.cpp:4109 (1405AA420)
// The files the service had no answer for are marked by no ID; the ones that were in the cache come first again.
bool LiveStorage_FileShare_LoadBlockSuccess(TaskRecord *task)
{
	dwFileShareDescriptorsTask *fsTask = static_cast<dwFileShareDescriptorsTask *>(task->payload);
	unsigned int numResults = bdRemoteTask_getNumResults(task->nestedTask->remoteTask);
	if (fsTask->cacheLoadedFileCount + numResults < fsTask->numFiles)
	{
		while (numResults < fsTask->numFiles - fsTask->cacheLoadedFileCount)
			fsTask->descriptors[numResults++].m_fileID = 0;
		numResults = fsTask->numFiles - fsTask->cacheLoadedFileCount;
	}
	fsTask->descriptors -= fsTask->cacheLoadedFileCount;
	*fsTask->descriptorCount = fsTask->cacheLoadedFileCount + numResults;
	LiveStorage_FileShare_LoadBlockSuccessAction(task->controllerIndex, fsTask);
	return true;
}

// 008E45A0  live/live_storage.cpp:894 (1405A4D00)
TaskRecord *LiveStorage_SetupNestedTask(const TaskDefinition *taskdef, ControllerIndex_t controllerIndex,
                                        TaskRecord *nestedTask, void *payload)
{
	if (!Live_Base_IsConnectedInline(controllerIndex) || !Live_IsUserSignedInToDemonware(controllerIndex) || !nestedTask)
		return nullptr;
	TaskRecord *task = TaskManager2_CreateTask(taskdef, controllerIndex, nestedTask, 0);
	TaskManager2_StartTask(task);
	if (payload)
		task->payload = payload;
	return task;
}

// 008E46D0  live/live_storage.cpp:957 (inlined): the wait doubles from try to try
static void LiveStorage_UpdateFileTryData(fileRetryInfo *retryInfo)
{
	retryInfo->lastAttemptTime = Sys_Milliseconds();
	if (retryInfo->lastAttemptInterval == 0)
		retryInfo->lastAttemptInterval = 1000 * Store_DvarGetInt(dwFileFetchTryIntervalBase);
	else
		retryInfo->lastAttemptInterval *= 2;
	const int maxInterval = 1000 * Store_DvarGetInt(dwFileFetchTryIntervalMax);
	if (maxInterval < retryInfo->lastAttemptInterval)
		retryInfo->lastAttemptInterval = maxInterval;
	++retryInfo->retryCount;
}

// 008E4750  live/live_storage.cpp:981 (1405A4DB0)
bool LiveStorage_TryFile(fileRetryInfo *retryInfo)
{
	if (retryInfo->retryCount > Store_DvarGetInt(dwFileFetchTryMaxAttempts))
		return false;
	if (Sys_Milliseconds() < retryInfo->lastAttemptInterval + retryInfo->lastAttemptTime)
		return false;
	LiveStorage_UpdateFileTryData(retryInfo);
	return true;
}

// 008E48B0  live/live_storage.cpp:1060 (1405A4FA0)
bool LiveStorage_WriteUserFileFailure(TaskRecord *task)
{
	if (task && task->payload)
	{
		const dwFileOperationInfo *fileInfo = static_cast<const dwFileOperationInfo *>(task->payload);
		UI_CloseMenu(Com_ControllerIndex_GetLocalClientNum(task->controllerIndex), "popup_uploadingfile");
		dwRecordEventFormat(task->controllerIndex, DW_EVENT_UPLOAD_FAILURE, "WRITE FAIL:%s", fileInfo->fileTask.m_filename);
	}
	return true;
}

// 008E5D70  live/live_storage.cpp:3154 (1405A8AF0)
TaskRecord *LiveStorage_WriteBackupStatsInternal(ControllerIndex_t controllerIndex, dwFileOperationInfo *fileInfo,
                                                 const TaskDefinition *taskdef)
{
	if (Store_DvarGetInt(maxStatsBackupInterval) < 1)
	{
		fileInfo->writeCompleted = true;
		return nullptr;
	}
	if (!LiveStorage_TryFile(&fileInfo->retryInfo))
		return nullptr;
	fileInfo->isUserFile = true;
	TaskRecord *task = LiveStorage_WriteDWUserFile(controllerIndex, fileInfo);
	return LiveStorage_SetupNestedTask(taskdef, controllerIndex, task, fileInfo);
}

// 008E76A0  live/live_storage.cpp:608 (1405A4630)
int LiveStorage_ValidateWithDDL(ControllerIndex_t controllerIndex, statsLocation location)
{
	unsigned char *buffer = LiveStorage_GetBuffer(controllerIndex, "LiveStorage_ValidateWithDDL", 0x26D, location);
	if (!buffer || !DDL_AssociateBufferNonDestructive(buffer, PLAYER_STATS_BUFFER_SIZE, store_playerStatsSchema,
	                                                  "ddl_mp/stats.ddl", "ddl_mp/stats_archive.ddl"))
		return 0;
	LiveStorage_GetPersStatsBuffer(controllerIndex, location, true)->statsValidatedWithDDL = true;
	return 1;
}

// 008E5200  live/live_storage.cpp:1772 (1405A6800)
taskCompleteResults LiveStorage_PlayerStatsFileNotFound(ControllerIndex_t controllerIndex, void *data)
{
	dwFileOperationInfo *fileInfo = static_cast<dwFileOperationInfo *>(data);
	const LocalClientNum_t localClientNum = primaryLocalClient;
	controllerNetworkData[controllerIndex].playerStats.statsFetched = true;
	LiveStorage_GetPersStatsBuffer(controllerIndex, STATS_LOCATION_FORCE_NORMAL, true)->statsValidatedWithDDL = false;
	LUI_ClosePopup(localClientNum, "popup_gettingdata");
	UI_CloseMenu(localClientNum, "popup_connectingtodw");
	if (!fileInfo->isUserFile)
		return TASK_ERROR;
	fileInfo->retryInfo.lastAttemptTime = 0;
	fileInfo->retryInfo.lastAttemptInterval = 0;
	fileInfo->retryInfo.retryCount = 0;
	StoreLiveStatsReset(controllerIndex, false, 0);
	return TASK_COMPLETE;
}

// 008E4CB0  live/live_storage.cpp:1332 (1405A58F0)
TaskRecord *LiveStorage_ReadDWFile(ControllerIndex_t controllerIndex, dwFileOperationInfo *fileInfo)
{
	if (!LiveStorage_TryFile(&fileInfo->retryInfo))
		return nullptr;
	fileInfo->fileTask.m_buffer = fileInfo->fileBuffer;
	fileInfo->fileTask.m_bufferSize = fileInfo->bufferSize;
	fileInfo->fetchCompleted = false;
	if (fileInfo->menuDef && *fileInfo->menuDef)
		UI_OpenMenu(Com_ControllerIndex_GetLocalClientNum(controllerIndex), fileInfo->menuDef);
	TaskRecord *task = dwReadFileInternal(controllerIndex, &fileInfo->fileTask, fileInfo->isUserFile);
	return LiveStorage_SetupNestedTask(&task_LiveGetUserFile, controllerIndex, task, fileInfo);
}

// 008E4650  live/live_storage.cpp:927 (inlined)
static void LiveStorage_ResetFileInfo(dwFileOperationInfo *fileInfo)
{
	fileInfo->retryInfo.lastAttemptTime = 0;
	fileInfo->retryInfo.lastAttemptInterval = 0;
	fileInfo->retryInfo.retryCount = 0;
	fileInfo->taskType = 0;
	fileInfo->bufferSize = 0;
	fileInfo->decompressedSize = 0;
	fileInfo->writeCompleted = false;
	fileInfo->isCompressedFile = false;
	fileInfo->fileBuffer = nullptr;
	fileInfo->fileNotFoundFunction = nullptr;
	fileInfo->fileOperationSucessFunction = nullptr;
	fileInfo->alreadyUploaded = nullptr;
	fileInfo->fileTask.m_buffer = nullptr;
	fileInfo->fileTask.m_bufferSize = 0;
	fileInfo->fileTask.m_fileData.m_fileData = nullptr;
	fileInfo->fileTask.m_fileData.m_fileSize = 0;
	fileInfo->fileTask.m_fileID = 0;
	fileInfo->fileTask.m_fileInfo.m_ownerID = 0;
	fileInfo->fileTask.m_fileInfo.m_fileSize = 0;
}

// 008E5E50  live/live_storage.cpp:3236 (1405A8DD0): keeps the file that couldn't be read, under another name
void LiveStorage_BackupCorruptedStatsDecompressError(ControllerIndex_t controllerIndex, unsigned char *buffer,
                                                     int bufferSize, const char *fileName)
{
	if (!buffer || !bufferSize)
		return;
	enum { TRACKER_STATS_DECOMPRESS_ERROR = 0x61 };
	LiveTracker_WriteByID(TRACKER_STATS_DECOMPRESS_ERROR, s_winUserData[controllerIndex].xuid, 1);
	dwFileOperationInfo *fileInfo = &controllerNetworkData[controllerIndex].fileOps->corruptedStatsBackupFileInfo;
	LiveStorage_ResetFileInfo(fileInfo);
	fileInfo->fileBuffer = buffer;
	fileInfo->bufferSize = bufferSize;
	fileInfo->fileTask.m_filename = fileName;
	fileInfo->isCompressedFile = false;
	LiveStorage_WriteBackupStatsInternal(controllerIndex, fileInfo, &task_LiveBackupCorruptedStats);
}

// 008E4BD0  live/live_storage.cpp:1152 (inlined)
static bool LiveStorage_GetUserFileFailure(TaskRecord *task)
{
	enum { BD_NO_FILE = 1000 };
	dwFileOperationInfo *fileInfo = static_cast<dwFileOperationInfo *>(task->payload);
	if (!fileInfo)
		return true;
	if (fileInfo->menuDef && *fileInfo->menuDef)
		LUI_ClosePopup(Com_ControllerIndex_GetLocalClientNum(task->controllerIndex), fileInfo->menuDef);
	if (fileInfo->fileTask.m_error == BD_NO_FILE)
	{
		fileInfo->fetchCompleted = true;
		if (fileInfo->fileNotFoundFunction)
			fileInfo->fileNotFoundFunction(task->controllerIndex, fileInfo);
	}
	return true;
}

// 008E7820  live/live_storage.cpp:1187 (1405A5430)
void LiveStorage_GetUserFileDecompressError(TaskRecord *task)
{
	if (!task || !task->payload)
		return;
	dwFileOperationInfo *fileInfo = static_cast<dwFileOperationInfo *>(task->payload);
	LiveStorage_BackupCorruptedStatsDecompressError(task->controllerIndex,
	                                                static_cast<unsigned char *>(fileInfo->fileTask.m_buffer),
	                                                fileInfo->fileTask.m_fileSize, "badmpdatazlib011813");
	if (fileInfo->fileTask.m_buffer)
		memset(fileInfo->fileTask.m_buffer, 0, fileInfo->fileTask.m_bufferSize);
	LiveStorage_GetUserFileFailure(task);
	if (fileInfo->fileNotFoundFunction)
		fileInfo->fileNotFoundFunction(task->controllerIndex, fileInfo);
}

// 008E7C30  live/live_storage.cpp:1546 (1405A6080)
void LiveStorage_ResetClassSets(ControllerIndex_t controllerIndex)
{
	if (!Store_DvarGetBool(tu8_useClassSets))
		return;
	classSets_t *classSets = &controllerNetworkData[controllerIndex].classSets;
	DDL_ResetAndAssociateBuffer(classSets->classSetsBuffer, CLASS_SETS_BUFFER_SIZE, g_classSetsDDL);
	Cmd_ExecuteSingleCommand(Com_ControllerIndex_GetLocalClientNum(controllerIndex), controllerIndex, nullptr,
	                         "exec mp/reset_public_class_sets.cfg", false);
	Cmd_ExecuteSingleCommand(Com_ControllerIndex_GetLocalClientNum(controllerIndex), controllerIndex, nullptr,
	                         "exec mp/reset_other_class_sets.cfg", false);
	classSets->classSetsFetched = true;
	classSets->classSetsWriteNeeded = true;
}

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

// 008E61F0  live/live_storage.cpp:3883 (1405A99D0)
TaskRecord *LiveStorage_FileShare_ReadListing(ControllerIndex_t controllerIndex, fileshareListingInfo_t *info)
{
	if (TaskManager2_TaskIsInProgressForController(&task_LiveFileShareGetListing, controllerIndex))
		return nullptr;
	dwFileShareListTask *fsTask = &controllerNetworkData[controllerIndex].fileOps->fileShareListTask;
	fsTask->ownerIDs = info->xuids;
	fsTask->maxNumResults = (unsigned short)info->maxDescriptors;
	fsTask->numOwners = info->numXuids;
	fsTask->category = (unsigned short)info->category;
	fsTask->descriptors = info->descriptors;
	fsTask->numDescriptors = info->numDescriptors;
	fsTask->totalDescriptors = info->totalDescriptors;
	fsTask->offset = info->offset;
	fsTask->isUserFile = info->isUserFile;
	fsTask->fileName = info->fileName;
	fsTask->successCallback = info->successCallback;
	fsTask->failureCallback = info->failureCallback;
	TaskRecord *task = dwFileShareGetListing(controllerIndex, fsTask);
	return LiveStorage_SetupNestedTask(&task_LiveFileShareGetListing, controllerIndex, task, fsTask);
}

struct fileShareWriteSummaryInfo
{
	unsigned long long fileID;
	int location;
	const void *summaryData;
	unsigned int summaryDataSize;
	const void *metaData;
	unsigned int metaDataSize;
	unsigned int numTags;
	bdTag *tags;
	void (*successCallback)(ControllerIndex_t controllerIndex, unsigned long long fileID);
	void (*failureCallback)(ControllerIndex_t controllerIndex);
};
static_assert(sizeof(fileShareWriteSummaryInfo) == 0x48, "fileShareWriteSummaryInfo");

// 0076B760  universal/com_shared.cpp:223 (inlined)
static void Com_RealTime(qtime_s *qtime, bool local) { Com_RealTimeFromTime((int)_time64(nullptr), qtime, local); }

// 008E6A00  live/live_storage.cpp:4689 (1405AB750)
// The Store's takes no showSuccess: it is always called without. The time is still asked for, for a print that's gone.
TaskRecord *LiveStorage_FileShare_WriteSummary(ControllerIndex_t controllerIndex, fileShareWriteSummaryInfo *info)
{
	if (TaskManager2_TaskIsInProgressForController(&task_LiveFileShareSetSummary, controllerIndex))
		return nullptr;
	dwFileShareSummaryTask *fsTask = &controllerNetworkData[controllerIndex].fileOps->fileShareSummaryTask;
	fsTask->location = info->location;
	fsTask->fileID = info->fileID;
	fsTask->metaData = info->metaData;
	fsTask->metaDataSize = info->metaDataSize;
	fsTask->numTags = info->numTags;
	fsTask->summaryData = info->summaryData;
	fsTask->summaryDataSize = info->summaryDataSize;
	fsTask->tags = info->tags;
	fsTask->successCallback = info->successCallback;
	fsTask->failureCallback = info->failureCallback;
	fsTask->showSuccess = false;
	qtime_s systemTime;
	Com_RealTime(&systemTime, true);
	TaskRecord *task = dwFileShareSetSummary(controllerIndex, fsTask);
	return LiveStorage_SetupNestedTask(&task_LiveFileShareSetSummary, controllerIndex, task, fsTask);
}

// 008E6670  live/live_storage.cpp:4452 (inlined)
static bool LiveStorage_FileShare_ReadFileFailure(TaskRecord *task)
{
	dwFileShareReadFileTask *fsTask = static_cast<dwFileShareReadFileTask *>(task->payload);
	if (fsTask->failureCallback)
		fsTask->failureCallback(task->controllerIndex, fsTask);
	if (fsTask->menuDef && *fsTask->menuDef)
		UI_CloseMenu(Com_ControllerIndex_GetLocalClientNum(task->controllerIndex), fsTask->menuDef);
	return true;
}

// 008E66E0  live/live_storage.cpp:4474 (1405AAE70)
// A file that was to be kept in the cache too (cacheBuffer) but came with no size counts as a failure.
bool LiveStorage_FileShare_ReadFileSuccess(TaskRecord *task)
{
	dwFileShareReadFileTask *fsTask = static_cast<dwFileShareReadFileTask *>(task->payload);
	const int httpCode = dwFileShareGetLastHTTPError(task->controllerIndex, fsTask->location);
	if ((httpCode != 0 && (httpCode < 200 || httpCode > 299)) || (fsTask->downloadHandler && !fsTask->bytesDownloaded))
		return LiveStorage_FileShare_ReadFileFailure(task);
	if (fsTask->successCallback)
		fsTask->successCallback(task->controllerIndex, fsTask);
	if (fsTask->menuDef && *fsTask->menuDef)
		UI_CloseMenu(Com_ControllerIndex_GetLocalClientNum(task->controllerIndex), fsTask->menuDef);
	return true;
}

// 008E6880  live/live_storage.cpp:4604 (inlined)
static bool LiveStorage_FileShare_WriteFileFailure(TaskRecord *task)
{
	const dwFileShareWriteFileTask *fsTask = static_cast<const dwFileShareWriteFileTask *>(task->payload);
	if (fsTask->menuDef && *fsTask->menuDef)
		UI_CloseMenu(Com_ControllerIndex_GetLocalClientNum(task->controllerIndex), fsTask->menuDef);
	if (fsTask->failureCallback)
		fsTask->failureCallback(task->controllerIndex);
	return true;
}

// 008E68E0  live/live_storage.cpp:4625 (1405AB470)
bool LiveStorage_FileShare_WriteFileSuccess(TaskRecord *task)
{
	const dwFileShareWriteFileTask *fsTask = static_cast<const dwFileShareWriteFileTask *>(task->payload);
	const int httpCode = dwFileShareGetLastHTTPError(task->controllerIndex, fsTask->location);
	if (httpCode != 0 && (httpCode < 200 || httpCode > 299))
		return LiveStorage_FileShare_WriteFileFailure(task);
	if (fsTask->menuDef && *fsTask->menuDef)
		UI_CloseMenu(Com_ControllerIndex_GetLocalClientNum(task->controllerIndex), fsTask->menuDef);
	if (fsTask->successCallback)
		fsTask->successCallback(task->controllerIndex, fsTask->outFileID.m_fileID);
	return true;
}

unsigned int LUI_ChecksumContinue(const char *data, int length, unsigned int crc);
class bdTitleUtilities
{
public:
	RemoteTaskRef getServerTime(bdTimeStamp *result);
};
bdTitleUtilities *bdLobbyService_getTitleUtilities(void *service);  // name made up
extern bdTimeStamp bdServerTime;
extern fileRetryInfo s_UTCRetryInfo;
extern const TaskDefinition task_LiveGetServerTime;

void LUI_ControllerEvent(ControllerIndex_t controllerIndex, const char *name);  // name made up: tells the menus' scripts
void UI_OpenToastPopup(int contextIndex, LocalClientNum_t localClientNum, const char *title, const char *description);

// 008E7D00  live/live_storage.cpp:1564 (1405A6200): the class sets' file is there; a damaged one is started anew
void LiveStorage_ReadClassSetsSuccessful(ControllerIndex_t controllerIndex, void *data)
{
	classSets_t *classSets = &controllerNetworkData[controllerIndex].classSets;
	unsigned char *buffer = classSets->classSetsBuffer;
	unsigned int savedChecksum;
	memcpy(&savedChecksum, buffer, sizeof(savedChecksum));
	const unsigned int checksum = LUI_ChecksumContinue(  // DDL_SetUpdatedChecksum, inlined
	    reinterpret_cast<const char *>(buffer) + 4, static_cast<const dwFileOperationInfo *>(data)->decompressedSize - 4, 0);
	memcpy(buffer, &checksum, sizeof(checksum));
	if (savedChecksum == checksum)
	{
		if (DDL_AssociateBufferNonDestructive(buffer, CLASS_SETS_BUFFER_SIZE, g_classSetsDDL, "ddl_mp/class_sets.ddl",
		                                      nullptr))
		{
			LUI_ControllerEvent(controllerIndex, "class_sets_downloaded");
			classSets->classSetsFetched = true;
			return;
		}
		if (g_classSetsDDL)
			DDL_ResetAndAssociateBuffer(buffer, CLASS_SETS_BUFFER_SIZE, g_classSetsDDL);
	}
	LiveStorage_ResetClassSets(controllerIndex);
	LUI_ControllerEvent(controllerIndex, "class_sets_downloaded");
}

// 008E80A0  live/live_storage.cpp:2515 (1405A77F0)
TaskRecord *LiveStorage_SyncTime(ControllerIndex_t controllerIndex)
{
	if (!LiveStorage_TryFile(&s_UTCRetryInfo))
		return nullptr;
	void *lobby = dwGetTwitchService(controllerIndex);
	bdTitleUtilities *utilities = lobby ? bdLobbyService_getTitleUtilities(lobby) : nullptr;
	if (!utilities)
		return nullptr;
	RemoteTask *remoteTask = utilities->getServerTime(&bdServerTime).m_ptr;
	if (!remoteTask)
		return nullptr;
	TaskRecord *task = TaskManager2_CreateTask(&task_LiveGetServerTime, controllerIndex, nullptr, 0);
	TaskRecord_SetRemoteTask(task, remoteTask);
	TaskManager2_StartTask(task);
	return task;
}

// 008E6BC0  live/live_storage.cpp:4751 (1405AB8B0). The Store looks for the client's record before the first one when
// the controller has no client.
bool LiveStorage_FileShare_WriteSummarySuccess(TaskRecord *task)
{
	qtime_s systemTime;
	Com_RealTimeFromTime((int)_time64(nullptr), &systemTime, true);  // for a print, which is gone
	const dwFileShareSummaryTask *fsTask = static_cast<const dwFileShareSummaryTask *>(task->payload);
	if (fsTask->showSuccess)
	{
		const char *description = UI_SafeTranslateString("MENU_FILESHARE_UPDATED_CAPS");
		LocalClientNum_t localClientNum = INVALID_LOCAL_CLIENT;
		for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)  // Com_ControllerIndex_GetLocalClientNum, inlined
		{
			if (clientGameStates[i].controllerIndex == task->controllerIndex)
			{
				localClientNum = clientGameStates[i].localClientNum;
				break;
			}
		}
		// Com_LocalClient_GetUIContextIndex, inlined
		const ClientGameState *state = clientGameStates + localClientNum;
		UI_OpenToastPopup(state->localClientNum == localClientNum ? state->uiContextIndex : -1, localClientNum, "",
		                  description);
	}
	if (fsTask->successCallback)
		fsTask->successCallback(task->controllerIndex, fsTask->fileID);
	return true;
}

// live/live_storage_pub.cpp: the day's fastfile of settings, which comes in parts
struct FFOTDInfo
{
	char filename[64];
	unsigned int totalSize;
	unsigned int timestamp;
	int chunkCount;
	int chunksDownloaded;
	int bytesDownloaded;
	bool downloadComplete;
};
static_assert(sizeof(FFOTDInfo) == 0x58, "FFOTDInfo");
enum { MAX_FFOTD_SIZE = 0x20000 };
extern FFOTDInfo s_ffotdInfo;
extern dwFileOperationInfo s_ffotdChunkInfo;
extern unsigned char s_ffotdBuffer[MAX_FFOTD_SIZE];
extern char s_ffotdBaseName[];  // name made up
extern const TaskDefinition task_LiveFetchFFOTD;
extern "C" int _snprintf(char *buffer, size_t count, const char *format, ...);
TaskRecord *LiveStorage_ReadDWFile(ControllerIndex_t controllerIndex, dwFileOperationInfo *fileInfo);
void LiveStorage_FetchFFOTDChunkSuccessful(ControllerIndex_t controllerIndex, void *data);
taskCompleteResults LiveStorage_PublisherStorageFetchFFOTDNotFound(ControllerIndex_t controllerIndex, void *data);

// 008EBAD0  live/live_storage_pub.cpp:1042 (1405AFEC0): after the parts that are here already
TaskRecord *LiveStorage_FetchFFOTDChunk(ControllerIndex_t controllerIndex, int part)
{
	if (!part)
		memset(&s_ffotdInfo, 0, sizeof(s_ffotdInfo));
	else
	{
		s_ffotdChunkInfo.retryInfo.lastAttemptTime = 0;
		s_ffotdChunkInfo.retryInfo.retryCount = 0;
	}
	_snprintf(s_ffotdInfo.filename, sizeof(s_ffotdInfo.filename), "%s.%02d", s_ffotdBaseName, part);
	s_ffotdChunkInfo.fileBuffer = s_ffotdBuffer + s_ffotdInfo.bytesDownloaded;
	s_ffotdChunkInfo.bufferSize = MAX_FFOTD_SIZE - s_ffotdInfo.bytesDownloaded;
	s_ffotdChunkInfo.isUserFile = false;
	s_ffotdChunkInfo.isCompressedFile = false;
	s_ffotdChunkInfo.fileTask.m_filename = s_ffotdInfo.filename;
	s_ffotdChunkInfo.fileTask.m_optional = false;
	s_ffotdChunkInfo.fileOperationSucessFunction = LiveStorage_FetchFFOTDChunkSuccessful;
	s_ffotdChunkInfo.fileNotFoundFunction = LiveStorage_PublisherStorageFetchFFOTDNotFound;
	TaskRecord *task = LiveStorage_ReadDWFile(controllerIndex, &s_ffotdChunkInfo);
	return task ? LiveStorage_SetupNestedTask(&task_LiveFetchFFOTD, controllerIndex, task, &s_ffotdChunkInfo) : nullptr;
}

extern bool s_completedFFOTD;
void LiveCounter_Init();  // name made up (140579AF0): reads mp/globalcounters.csv
extern "C" int store_uiRefresh_versionPatch;  // s_ffotdVersion

// 008EB7A0  live/live_storage_pub.cpp:938 (1405AFD00): the game goes on without it
taskCompleteResults LiveStorage_PublisherStorageFetchFFOTDNotFound(ControllerIndex_t, void *)
{
	store_uiRefresh_versionPatch = -1;
	s_completedFFOTD = true;
	memset(&s_ffotdInfo, 0, sizeof(s_ffotdInfo));
	s_ffotdInfo.downloadComplete = true;
	LiveCounter_Init();
	return TASK_ERROR;
}

extern dwFileOperationInfo fileops[];

// 008EC810  live/live_storage_win.cpp:291 (1405B02E0): the index isn't checked
void SV_FreeFileOp()
{
	dwFileOperationInfo *fileInfo = &fileops[atoi(Cmd_Argv(1))];
	LiveStorage_ResetFileInfo(fileInfo);
}
#endif
