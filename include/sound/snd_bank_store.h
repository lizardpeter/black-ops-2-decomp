// sound/snd_bank.cpp, Store x64. Fields from the server PDB, offsets from the Store accesses.
#pragma once
#ifdef T6_STORE
struct SndPatch;
struct SndAlias
{
	const char *name;
	unsigned int id;
	const char *subtitle;
	const char *secondaryname;
	unsigned int assetId;
	const char *assetFileName;
	unsigned int flags0;
	char unknown[0x5C - 0x34];
	unsigned short distMin;
	unsigned short distMax;
	char unknown2[0x68 - 0x60];
	short fadeIn;
	short fadeOut;
	short dopplerScale;
	unsigned char minPriorityThreshold;
	unsigned char maxPriorityThreshold;
	unsigned char probability;
	unsigned char occlusionLevel;
	unsigned char minPriority;
	unsigned char maxPriority;
	unsigned char pan;
	unsigned char limitCount;
	unsigned char entityLimitCount;
	unsigned char duckGroup;
};
struct SndAliasList
{
	const char *name;
	unsigned int id;
	SndAlias *head;
	int count;
	int sequence;
};
struct SndIndexEntry
{
	unsigned short value;
	unsigned short next;
};
struct SndRadverb
{
	char name[32];
	unsigned int id;
	char unknown[0x64 - 0x24];
};
struct SndDuck
{
	char name[32];
	unsigned int id;
	char unknown[0x58 - 0x24];
};
struct SndAssetBankEntry
{
	unsigned int id;
	unsigned int size;
	unsigned int offset;
	unsigned int frameCount;
	unsigned char frameRateIndex;
	unsigned char channelCount;
	unsigned char looping;
	unsigned char format;
};
struct SndAssetBankHeader
{
	unsigned int magic;
	unsigned int version;
	unsigned int entrySize;
	unsigned int checksumSize;
	unsigned int dependencySize;
	unsigned int entryCount;
	unsigned int dependencyCount;
	unsigned int pad32;
	long long fileSize;
	long long entryOffset;
	long long checksumOffset;
	unsigned char checksumChecksum[16];
	char dependencies[512];
	char padding[1464];
};
#pragma pack(push, 2)
struct SndRuntimeAssetBank
{
	const char *zone;
	const char *language;
	int fileHandle;
	SndAssetBankHeader header;
	unsigned int entryOffset;
	unsigned char linkTimeChecksum[16];
	char filename[256];
	bool indicesLoaded;
	bool indicesAllocated;
};
#pragma pack(pop)
// Packed to four in the Store build: loadedAssets.entries at SndBank + 0x12AC,
// data at +0x12B8 (140561AD9 and 140561B35).
#pragma pack(push, 4)
struct SndLoadedAssets
{
	const char *zone;
	const char *language;
	unsigned int loadedCount;
	unsigned int entryCount;
	SndAssetBankEntry *entries;
	unsigned int dataSize;
	char *data;
};
#pragma pack(pop)
struct SndDialogScriptIdLookup;
enum SndBankState : int
{
	SND_BANK_STATE_NEW,
	SND_BANK_STATE_STREAM_HEADER,
	SND_BANK_STATE_STREAM_TOC,
	SND_BANK_STATE_LOADED_HEADER,
	SND_BANK_STATE_LOADED_TOC,
	SND_BANK_STATE_LOADED_ASSET_WAIT,
	SND_BANK_STATE_LOADED_ASSETS,
	SND_BANK_STATE_READY_TO_USE,
	SND_BANK_STATE_ERROR
};
struct SndBank
{
	const char *name;
	unsigned int aliasCount;
	SndAliasList *alias;
	SndIndexEntry *aliasIndex;
	unsigned int radverbCount;
	SndRadverb *radverbs;
	unsigned int duckCount;
	SndDuck *ducks;
	SndRuntimeAssetBank streamAssetBank;
	SndRuntimeAssetBank loadAssetBank;
	SndLoadedAssets loadedAssets;
	unsigned int scriptIdLookupCount;
	SndDialogScriptIdLookup *scriptIdLookups;
	SndBankState state;
	int streamRequestId;
	bool pendingIo;
	bool ioError;
	bool runtimeAssetLoad;
};
struct SndAliasLookupNode
{
	unsigned int id;
	SndAliasList *list;
};
struct SndAliasLookupCache
{
	SndAliasLookupNode cache[1024];
};
enum SndLoadState : int
{
	SND_LOAD_UNUSED,
	SND_LOAD_FINISHED,
	SND_LOAD_PENDING,
	SND_LOAD_READY
};
struct SndAssetToLoad
{
	int bankFileId;
	int fileOffset;
	int size;
	void *destination;
	unsigned int memoryOffset;
	SndLoadState state;
	unsigned int assetId;
	SndBank *bank;
	int streamRequestId;
	unsigned int loadId;
};
enum stream_priority : int
{
	STREAM_PRIO_LOW,
	STREAM_PRIO_NORMAL,
	STREAM_PRIO_HIGH
};
enum stream_status : int
{
	STREAM_STATUS_INVALID,
	STREAM_STATUS_QUEUED,
	STREAM_STATUS_INPROGRESS,
	STREAM_STATUS_CANCELLED,
	STREAM_STATUS_DEVICE_REMOVED,
	STREAM_STATUS_READFAILED,
	STREAM_STATUS_EOF,
	STREAM_STATUS_FINISHED,
	STREAM_STATUS_USER1,
	STREAM_STATUS_COUNT
};
struct SndBankGlobals
{
	SndAssetBankEntry bankEntries[16487];
	unsigned int bankEntryMagic;
	unsigned int bankCount;
	unsigned int patchCount;
	SndBank *banks[32];
	SndPatch *patches[8];
	void *blockingEvent;
	bool blockingEventInit;
	bool blockingSuccess;
	bool loadGate;
	unsigned int assetLoadIndex;
	unsigned int assetLoadId;
	SndAssetToLoad assetLoadQueue[2048];
	SndAssetToLoad assetLoadActive[16];
	SndBank *sequentialReadInProgress;
	bool bankEntriesInUse;
	char unknown[0x6CD00 - 0x6CCF9];
	SndAssetBankHeader bankHeader;
	SndAliasLookupCache aliasCache;
	unsigned int missingAliasCache[1024];
	unsigned int aliasCacheHit;
	unsigned int aliasCacheMiss;
	unsigned int aliasCacheCollision;
};
static_assert(__builtin_offsetof(SndAlias, fadeIn) == 0x68 && __builtin_offsetof(SndAlias, fadeOut) == 0x6A, "SndAlias fades");
static_assert(__builtin_offsetof(SndAlias, distMin) == 0x5C && __builtin_offsetof(SndAlias, distMax) == 0x5E,
              "SndAlias distances");
static_assert(sizeof(SndAlias) == 0x78 && __builtin_offsetof(SndAlias, assetId) == 0x20 &&
              __builtin_offsetof(SndAlias, flags0) == 0x30 && __builtin_offsetof(SndAlias, minPriorityThreshold) == 0x6E &&
              __builtin_offsetof(SndAlias, maxPriorityThreshold) == 0x6F &&
              __builtin_offsetof(SndAlias, minPriority) == 0x72 && __builtin_offsetof(SndAlias, maxPriority) == 0x73, "SndAlias");
static_assert(sizeof(SndAliasList) == 0x20 && __builtin_offsetof(SndAliasList, id) == 8 &&
              __builtin_offsetof(SndAliasList, head) == 0x10 && __builtin_offsetof(SndAliasList, count) == 0x18, "SndAliasList");
static_assert(sizeof(SndIndexEntry) == 4 && __builtin_offsetof(SndIndexEntry, next) == 2, "SndIndexEntry");
static_assert(sizeof(SndRadverb) == 0x64 && __builtin_offsetof(SndRadverb, id) == 0x20, "SndRadverb");
static_assert(sizeof(SndDuck) == 0x58 && __builtin_offsetof(SndDuck, id) == 0x20, "SndDuck");
static_assert(sizeof(SndAssetBankEntry) == 0x14 && __builtin_offsetof(SndAssetBankEntry, offset) == 8 &&
              __builtin_offsetof(SndAssetBankEntry, frameCount) == 0xC &&
              __builtin_offsetof(SndAssetBankEntry, frameRateIndex) == 0x10, "SndAssetBankEntry");
static_assert(sizeof(SndAssetBankHeader) == 0x800 && __builtin_offsetof(SndAssetBankHeader, entryCount) == 0x14,
              "SndAssetBankHeader");
static_assert(sizeof(SndRuntimeAssetBank) == 0x92A && __builtin_offsetof(SndRuntimeAssetBank, fileHandle) == 0x10 &&
              __builtin_offsetof(SndRuntimeAssetBank, header) == 0x14 &&
              __builtin_offsetof(SndRuntimeAssetBank, entryOffset) == 0x814 &&
              __builtin_offsetof(SndRuntimeAssetBank, indicesLoaded) == 0x928, "SndRuntimeAssetBank");
static_assert(sizeof(SndLoadedAssets) == 0x2C && __builtin_offsetof(SndLoadedAssets, entryCount) == 0x14 &&
              __builtin_offsetof(SndLoadedAssets, entries) == 0x18 && __builtin_offsetof(SndLoadedAssets, data) == 0x24,
              "SndLoadedAssets");
static_assert(sizeof(SndBank) == 0x12E0 && __builtin_offsetof(SndBank, streamAssetBank) == 0x40 &&
              __builtin_offsetof(SndBank, loadAssetBank) == 0x96A && __builtin_offsetof(SndBank, loadedAssets) == 0x1294,
              "SndBank assets");
static_assert(__builtin_offsetof(SndBank, aliasCount) == 8 && __builtin_offsetof(SndBank, alias) == 0x10 &&
              __builtin_offsetof(SndBank, aliasIndex) == 0x18 && __builtin_offsetof(SndBank, radverbCount) == 0x20 &&
              __builtin_offsetof(SndBank, radverbs) == 0x28 && __builtin_offsetof(SndBank, duckCount) == 0x30 &&
              __builtin_offsetof(SndBank, ducks) == 0x38 && __builtin_offsetof(SndBank, state) == 0x12D0, "SndBank");
static_assert(sizeof(SndAliasLookupNode) == 16 && __builtin_offsetof(SndAliasLookupNode, list) == 8, "SndAliasLookupNode");
static_assert(__builtin_offsetof(SndAssetBankHeader, fileSize) == 0x20 &&
              __builtin_offsetof(SndAssetBankHeader, entryOffset) == 0x28 &&
              __builtin_offsetof(SndAssetBankHeader, entrySize) == 8, "SndAssetBankHeader layout");
static_assert(__builtin_offsetof(SndRuntimeAssetBank, indicesAllocated) == 0x929 &&
              __builtin_offsetof(SndBank, streamRequestId) == 0x12D4, "SndBank TOC read");
static_assert(__builtin_offsetof(SndRuntimeAssetBank, filename) == 0x828, "SndRuntimeAssetBank file");
static_assert(__builtin_offsetof(SndBank, pendingIo) == 0x12D8 && __builtin_offsetof(SndBank, ioError) == 0x12D9,
              "SndBank I/O");
static_assert(sizeof(SndAssetToLoad) == 0x38 && __builtin_offsetof(SndAssetToLoad, bankFileId) == 0 &&
              __builtin_offsetof(SndAssetToLoad, fileOffset) == 4 && __builtin_offsetof(SndAssetToLoad, state) == 0x1C,
              "SndAssetToLoad");
static_assert(__builtin_offsetof(SndBankGlobals, assetLoadIndex) == 0x50964 &&
              __builtin_offsetof(SndBankGlobals, assetLoadQueue) == 0x50970 &&
              __builtin_offsetof(SndBankGlobals, assetLoadActive) == 0x6C970 &&
              __builtin_offsetof(SndBankGlobals, sequentialReadInProgress) == 0x6CCF0 &&
              __builtin_offsetof(SndBankGlobals, bankHeader) == 0x6CD00, "SndBankGlobals loading");
static_assert(__builtin_offsetof(SndBankGlobals, bankCount) == 0x50810 &&
              __builtin_offsetof(SndBankGlobals, banks) == 0x50818 &&
              __builtin_offsetof(SndBankGlobals, patches) == 0x50918 &&
              __builtin_offsetof(SndBankGlobals, loadGate) == 0x50962 &&
              __builtin_offsetof(SndBankGlobals, aliasCache) == 0x6D500 &&
              __builtin_offsetof(SndBankGlobals, missingAliasCache) == 0x71500 &&
              __builtin_offsetof(SndBankGlobals, aliasCacheHit) == 0x72500 &&
              __builtin_offsetof(SndBankGlobals, aliasCacheMiss) == 0x72504 &&
              __builtin_offsetof(SndBankGlobals, aliasCacheCollision) == 0x72508, "SndBankGlobals");
// Stream_Easy_FileSize inlined in SND_HeaderCheck. Only this field of the Store stream handles is read here.
struct stream_fh
{
	char unknown[0x128];
	long long fileSize;
};
static_assert(sizeof(stream_fh) == 0x130 && __builtin_offsetof(stream_fh, fileSize) == 0x128, "stream_fh");
static_assert(__builtin_offsetof(SndAssetBankHeader, version) == 4 &&
              __builtin_offsetof(SndAssetBankHeader, checksumOffset) == 0x30 &&
              __builtin_offsetof(SndAssetBankHeader, checksumChecksum) == 0x38, "SndAssetBankHeader checksum");
static_assert(__builtin_offsetof(SndRuntimeAssetBank, language) == 8 &&
              __builtin_offsetof(SndRuntimeAssetBank, linkTimeChecksum) == 0x818, "SndRuntimeAssetBank checksum");
extern stream_fh s_fileIDs[64];
extern char store_sndBankDirectory[256];  // name made up: directory tried before the install path
static_assert(__builtin_offsetof(SndAssetToLoad, size) == 8 && __builtin_offsetof(SndAssetToLoad, destination) == 0x10 &&
              __builtin_offsetof(SndAssetToLoad, memoryOffset) == 0x18 &&
              __builtin_offsetof(SndAssetToLoad, assetId) == 0x20 && __builtin_offsetof(SndAssetToLoad, bank) == 0x28 &&
              __builtin_offsetof(SndAssetToLoad, streamRequestId) == 0x30 &&
              __builtin_offsetof(SndAssetToLoad, loadId) == 0x34, "SndAssetToLoad fields");
static_assert(__builtin_offsetof(SndLoadedAssets, loadedCount) == 0x10 && __builtin_offsetof(SndLoadedAssets, dataSize) == 0x20 &&
              __builtin_offsetof(SndBankGlobals, assetLoadId) == 0x50968, "SndLoadedAssets counters");
extern SndBankGlobals g_sb;
extern bool g_snd_bankUpdateStatus;  // name made up: the server's g_snd.bankUpdateStatus
void SND_EnqueueLoadedAssets(SndBank *bank);
bool SND_HasLoadingBanks();
int SND_EntryCompare(const void *a, const void *b);
int SND_CompareAssetLoads(const void *a, const void *b);
SndAssetToLoad *SND_FindNextAssetToLoad();
void SND_LoadAssetCallback(int id, stream_status status, unsigned int bytes, void *user);
void SND_BankReadCallback(int id, stream_status status, unsigned int bytes, void *user);
int SND_AllocateEntries(const char *filename, int count);
bool SND_StartHeaderRead(bool streamed, SndRuntimeAssetBank *assets, SndBank *bank);
bool SND_HeaderCheck(SndBank *bank, SndRuntimeAssetBank *assets);
bool SND_StartTocRead(SndBank *bank, SndRuntimeAssetBank *assets);
void SND_BankLoadError(SndBank *bank);
bool SND_TocCheck(SndBank *bank, SndRuntimeAssetBank *assets);
unsigned int SND_AssetBankGetFrameRate(const SndAssetBankEntry *entry);
bool SND_AssetBankFindEntry(unsigned int id, SndAssetBankEntry **entry, int *fileHandle, bool streamed);
int SND_GetPlaybackTime(const char *name);
void SNDL_AddBank(SndBank *bank);
unsigned int SND_AliasCount();
SndAliasList *SND_BankAliasLookup(unsigned int id);
SndAliasList *SND_BankAliasLookupCache(unsigned int id);
unsigned int SND_FindAliasId(const char *name);
SndAliasList *SND_FindAlias(const char *name);
const SndDuck *SND_GetDuckById(unsigned int id);
const SndRadverb *SND_GetRadverb(unsigned int id);
void *SND_FindRowRadverb(unsigned int id);
#endif
