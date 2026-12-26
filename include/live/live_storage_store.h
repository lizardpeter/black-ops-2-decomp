// live/live_storage.cpp: the stats, class sets and files kept with the online service (Store builds). Layouts: the
// server PDB's, checked against the offsets the Store's code uses.
#pragma once
#ifdef T6_STORE

#include "ddl/ddl_state.h"
#include "live/live_stats_store.h"
#include "universal/com_tasks_store.h"

enum { PLAYER_STATS_BUFFER_SIZE = 0xC400, CLASS_SETS_BUFFER_SIZE = 0x3800 };

struct persistentStats
{
	unsigned char statsBuffer[PLAYER_STATS_BUFFER_SIZE];
	bool isChecksumValid;
	bool statsWriteNeeded;
	bool statsValidatedWithDDL;
	bool statsFetched;
	bool disableUpload;
};
static_assert(sizeof(persistentStats) == 0xC405, "persistentStats");

struct classSets_t
{
	unsigned char classSetsBuffer[CLASS_SETS_BUFFER_SIZE];  // the server's are 0x2C00
	bool classSetsFetched;
	bool classSetsWriteNeeded;
};
static_assert(sizeof(classSets_t) == 0x3802, "classSets_t");

// A stats buffer's first bytes, as DDL_ResetAndAssociateBuffer writes them; the DDL's bits start 48 bytes in
enum
{
	STATS_FLAGS = 8,  // the byte with the flags below
	STATS_FLAG_WRITE_NEEDED = 1,
	STATS_FLAG_ONLINE_RANKED = 2,
	STATS_FLAG_ONLINE_ZOMBIE = 8,
};

struct fileRetryInfo
{
	int lastAttemptTime;
	int lastAttemptInterval;
	int retryCount;
};

struct bdFileData
{
	void *vtable;
	void *m_fileData;
	unsigned int m_fileSize;
};

struct bdFileInfo
{
	void *vtable;
	unsigned long long m_fileID;
	unsigned int m_createTime;
	unsigned int m_modifedTime;
	int m_visibility;
	unsigned long long m_ownerID;
	char m_fileName[128];
	unsigned int m_fileSize;
};
static_assert(sizeof(bdFileInfo) == 0xB0, "bdFileInfo");

struct dwFileTask
{
	const char *m_filename;
	bdFileData m_fileData;
	int m_error;                     // bdLobbyErrorCode
	unsigned long long m_fileID;
	unsigned int m_fileSize;
	unsigned int m_bufferSize;
	bdFileInfo m_fileInfo;
	void *m_buffer;
	bool m_optional;
};
static_assert(sizeof(dwFileTask) == 0xF8, "dwFileTask");
static_assert(__builtin_offsetof(dwFileTask, m_error) == 0x20, "dwFileTask.m_error");
static_assert(__builtin_offsetof(dwFileTask, m_buffer) == 0xE8, "dwFileTask.m_buffer");

enum taskCompleteResults
{
	TASK_NOTCOMPLETE = 0,
	TASK_COMPLETE = 1,
	TASK_ERROR = 2,
};

struct dwFileOperationInfo
{
	dwFileTask fileTask;
	fileRetryInfo retryInfo;
	int taskType;
	bool fetchCompleted;
	bool writeCompleted;
	bool isUserFile;
	bool isCompressedFile;
	const char *menuDef;  // the menu to show while it lasts
	unsigned char *fileBuffer;
	int bufferSize;
	int decompressedSize;
	void (*fileOperationSucessFunction)(ControllerIndex_t controllerIndex, void *data);
	taskCompleteResults (*fileNotFoundFunction)(ControllerIndex_t controllerIndex, void *data);
	bool *alreadyUploaded;
	unsigned char *parityBits;
	void *userData;
};
static_assert(sizeof(dwFileOperationInfo) == 0x150, "dwFileOperationInfo");
static_assert(__builtin_offsetof(dwFileOperationInfo, retryInfo) == 0xF8, "dwFileOperationInfo.retryInfo");
static_assert(__builtin_offsetof(dwFileOperationInfo, isUserFile) == 0x10A, "dwFileOperationInfo.isUserFile");
static_assert(__builtin_offsetof(dwFileOperationInfo, fileNotFoundFunction) == 0x130, "dwFileOperationInfo");

struct bdKeyValuePair
{
	void *vtable;
	unsigned short index;
	long long value;
};
static_assert(sizeof(bdKeyValuePair) == 0x18, "bdKeyValuePair");

struct dwKeyArchiveReadTask
{
	unsigned long long entityID;
	bool isDedicated;
	int location;  // fileShareLocation
	bdKeyValuePair values[20];
	int *outRatings;
	int count;
	unsigned short category;
	void (*successCallback)(ControllerIndex_t controllerIndex);
	void (*failureCallback)(ControllerIndex_t controllerIndex);
};
static_assert(sizeof(dwKeyArchiveReadTask) == 0x210, "dwKeyArchiveReadTask");

struct dwKeyArchiveWriteTask
{
	unsigned long long entityID;
	bool isTeam;
	bdKeyValuePair *values;
	int count;
	void (*successCallback)(ControllerIndex_t controllerIndex);
	void (*failureCallback)(ControllerIndex_t controllerIndex);
};
static_assert(sizeof(dwKeyArchiveWriteTask) == 0x30, "dwKeyArchiveWriteTask");

struct bdFileID
{
	void *vtable;
	unsigned long long m_fileID;
};

struct bdTag;
struct bdFileMetaData  // only what is used here is named
{
	void *vtable;
	unsigned long long m_fileID;
	unsigned char unknown10[0xA28 - 0x10];
};

struct bdVoteRankStatsInfo  // only what is used here is named
{
	unsigned char unknown0[0x10];
	unsigned long long fileID;
	unsigned char unknown18[0xD0 - 0x18];
};
static_assert(sizeof(bdVoteRankStatsInfo) == 0xD0, "bdVoteRankStatsInfo");

struct dwFileShareListTask
{
	const unsigned long long *ownerIDs;
	unsigned int numOwners;
	unsigned short offset;
	unsigned short category;
	unsigned short maxNumResults;
	bdFileMetaData *descriptors;
	int *numDescriptors;
	int *totalDescriptors;
	bool isUserFile;
	const char *fileName;
	void (*successCallback)(ControllerIndex_t controllerIndex);
	void (*failureCallback)(ControllerIndex_t controllerIndex);
};
static_assert(sizeof(dwFileShareListTask) == 0x50, "dwFileShareListTask");

struct dwFileShareSearchTask
{
	int location;
	unsigned int startIndex;
	unsigned int maxNumResults;
	unsigned int numTags;
	unsigned int sortOrder;
	bool orderNewestFirst;
	bdTag *tags;
	int *resultFileCount;
	bdFileID *resultFileIDs;
	int *resultRatingCount;
	bdVoteRankStatsInfo *resultRatings;
	int *resultTotalFileCount;
	void (*successCallback)(ControllerIndex_t controllerIndex);
	void (*failureCallback)(ControllerIndex_t controllerIndex);
};
static_assert(sizeof(dwFileShareSearchTask) == 0x58, "dwFileShareSearchTask");

struct dwFileShareDescriptorsTask
{
	int location;
	unsigned int numFiles;
	bdFileID *fileIDs;
	int cacheLoadedFileCount;
	bdFileMetaData *descriptors;
	int *descriptorCount;
	bool getFirstSummary;
	bool getLastSummary;
	void (*successCallback)(ControllerIndex_t controllerIndex);
	void (*failureCallback)(ControllerIndex_t controllerIndex);
};
static_assert(sizeof(dwFileShareDescriptorsTask) == 0x40, "dwFileShareDescriptorsTask");

struct dwFileShareReadFileTask
{
	int location;
	unsigned long long fileID;
	unsigned int fileSize;
	bdFileMetaData descriptor;
	const char *menuDef;
	void *buffer;
	void *cacheBuffer;
	unsigned int bufferSize;
	unsigned int bytesDownloaded;
	void *downloadHandler;  // bdDownloadInterceptor
	bool loadedFromCache;
	unsigned int startByte;
	unsigned int endByte;
	void (*dataCallback)(void *data, unsigned int, unsigned int, unsigned int);
	void (*successCallback)(ControllerIndex_t controllerIndex, dwFileShareReadFileTask *task);
	void (*failureCallback)(ControllerIndex_t controllerIndex, dwFileShareReadFileTask *task);
};
static_assert(sizeof(dwFileShareReadFileTask) == 0xA90, "dwFileShareReadFileTask");
static_assert(__builtin_offsetof(dwFileShareReadFileTask, menuDef) == 0xA40, "dwFileShareReadFileTask.menuDef");

struct dwFileShareWriteFileTask
{
	int location;
	unsigned short fileSlot;
	const char *menuDef;
	void *fileData;
	void *uploadHandler;  // bdUploadInterceptor
	unsigned int fileSize;
	const char *fileName;
	unsigned short category;
	const void *thumbData;
	unsigned int thumbDataSize;
	unsigned int numTags;
	bdTag *tags;
	bdFileID outFileID;
	void (*progressCallback)(ControllerIndex_t controllerIndex, unsigned int *, unsigned int *);
	unsigned int (*dataCallback)(void *data, unsigned int, unsigned int);
	void (*successCallback)(ControllerIndex_t controllerIndex, unsigned long long fileID);
	void (*failureCallback)(ControllerIndex_t controllerIndex);
};
static_assert(sizeof(dwFileShareWriteFileTask) == 0x80, "dwFileShareWriteFileTask");

struct dwFileShareRemoveTask
{
	unsigned int fileSlot;
	void (*successCallback)(ControllerIndex_t controllerIndex, int fileSlot);
	void (*failureCallback)(ControllerIndex_t controllerIndex);
};
static_assert(sizeof(dwFileShareRemoveTask) == 0x18, "dwFileShareRemoveTask");

struct dwFileShareSummaryTask
{
	unsigned long long fileID;
	const void *summaryData;
	unsigned int summaryDataSize;
	const void *metaData;
	unsigned int metaDataSize;
	unsigned int numTags;
	bdTag *tags;
	int location;
	bool showSuccess;
	void (*successCallback)(ControllerIndex_t controllerIndex, unsigned long long fileID);  // the server's has no ID
	void (*failureCallback)(ControllerIndex_t controllerIndex);
};
static_assert(sizeof(dwFileShareSummaryTask) == 0x48, "dwFileShareSummaryTask");

struct dwFileShareGetTopRatedTask
{
	unsigned long long startRank;
	int maxFiles;
	unsigned int leaderboardID;
	bdVoteRankStatsInfo statsInfo[10];
	int *outNumFiles;
	int *outTotalNumFiles;
	bdFileID *outFileIDs;
	void (*successCallback)(ControllerIndex_t controllerIndex);
	void (*failureCallback)(ControllerIndex_t controllerIndex);
};
static_assert(sizeof(dwFileShareGetTopRatedTask) == 0x858, "dwFileShareGetTopRatedTask");

struct playerFileOperations
{
	dwFileOperationInfo statsBackupFileInfo;
	dwFileOperationInfo readDWEmailFileInfo;
	dwFileOperationInfo saveDWEmailFileInfo;
	dwFileOperationInfo codtvMenuFileInfo;
	dwFileOperationInfo clanMOTDInfo;
	dwFileOperationInfo corruptedStatsBackupFileInfo;
	dwFileOperationInfo fetchMetPlayerListFileInfo;
	dwFileOperationInfo saveMetPlayerListFileInfo;
	dwFileOperationInfo getOtherPlayerStatsFileInfo;
	dwFileOperationInfo getPlayerStatsFileInfo;
	dwFileOperationInfo saveStatsFileInfo;
	dwFileOperationInfo contractsFileInfo;
	dwFileOperationInfo demoFileInfo;
	dwFileOperationInfo whitelistFileInfo;
	dwKeyArchiveReadTask keyArchiveReadTask;
	dwKeyArchiveWriteTask keyArchiveWriteTask;
	dwFileOperationInfo getClassSetsFileInfo;
	unsigned char unknown15F0[0x28];  // the server's saveClassSetsFileInfo is 0x28 bytes earlier than the Store's
	dwFileOperationInfo saveClassSetsFileInfo;
	dwFileShareListTask fileShareListTask;
	dwFileShareSearchTask fileShareSearchTask;
	dwFileShareDescriptorsTask fileShareDescriptorsTask;
	dwFileShareReadFileTask fileShareReadFileTask;
	dwFileShareWriteFileTask fileShareWriteFileTask;
	unsigned char fileShareTagTask[0x20];        // dwFileShareTagTask
	unsigned char fileShareTransferTask[0x150];  // dwFileShareTransferTask
	dwFileShareRemoveTask fileShareRemoveTask;
	dwFileShareSummaryTask fileShareSummaryTask;
	dwFileShareGetTopRatedTask fileShareGetTopRatedTask;
};
static_assert(__builtin_offsetof(playerFileOperations, corruptedStatsBackupFileInfo) == 0x690, "playerFileOperations");
static_assert(__builtin_offsetof(playerFileOperations, fileShareListTask) == 0x1768, "playerFileOperations");
static_assert(__builtin_offsetof(playerFileOperations, fileShareSummaryTask) == 0x24E8, "playerFileOperations");

struct playerNetworkData
{
	persistentStats playerStats;
	persistentStats playerStatsBackup;
	persistentStats stableStatsBuffer;
	classSets_t classSets;
	bool fileShareFetched;
	playerFileOperations *fileOps;
	unsigned char DWEmailAddress[200];
};
static_assert(__builtin_offsetof(playerNetworkData, classSets) == 0x24C0F, "playerNetworkData.classSets");
static_assert(__builtin_offsetof(playerNetworkData, fileOps) == 0x28418, "playerNetworkData.fileOps");
static_assert(sizeof(playerNetworkData) == 0x284E8, "playerNetworkData");

extern playerNetworkData controllerNetworkData[1];
extern persistentStats s_otherPlayerStats;

// 008E45A0  live/live_storage.cpp:894 (1405A4D00)
TaskRecord *LiveStorage_SetupNestedTask(const TaskDefinition *taskdef, ControllerIndex_t controllerIndex,
                                        TaskRecord *nestedTask, void *payload);
void LiveStorage_WritePlayerStats(ControllerIndex_t controllerIndex);
bool LiveStorage_TryFile(fileRetryInfo *retryInfo);

// 008E4060  live/live_storage.cpp:419: LiveStorage_GetStatsBufferWithCaller as the Store has it (1405A42E0), for more
// than the buffer
static inline persistentStats *LiveStorage_GetPersStatsBuffer(ControllerIndex_t controllerIndex, statsLocation location,
                                                              bool create)
{
	return reinterpret_cast<persistentStats *>(LiveStorage_GetStatsBufferWithCaller(controllerIndex, location, create));
}

// What LiveStorage_FileShare_WriteSummary uploads (demo/demo_contentserver.cpp makes them)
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
TaskRecord *LiveStorage_FileShare_WriteSummary(ControllerIndex_t controllerIndex, fileShareWriteSummaryInfo *info);
#endif
