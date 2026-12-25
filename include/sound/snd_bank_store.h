// sound/snd_bank.cpp, Store build: a zone's bank of sounds and what the game keeps of all of them, from the server's PDB laid
// out for x64. The banks' members are packed: SndRuntimeAssetBank is 0x92A bytes, so the second one lies at an even address.
#pragma once
#ifdef T6_STORE
struct SndPatch;
struct SndAliasList;

enum SndBankState : int
{
	SND_BANK_STATE_NEW = 0,
	SND_BANK_STATE_STREAM_HEADER = 1,
	SND_BANK_STATE_STREAM_TOC = 2,
	SND_BANK_STATE_LOADED_HEADER = 3,
	SND_BANK_STATE_LOADED_TOC = 4,
	SND_BANK_STATE_LOADED_ASSET_WAIT = 5,
	SND_BANK_STATE_LOADED_ASSETS = 6,
	SND_BANK_STATE_READY_TO_USE = 7,
	SND_BANK_STATE_ERROR = 8,
};

#pragma pack(push, 1)
struct SndRuntimeAssetBank
{
	const char *zone;
	const char *language;
	int fileHandle;
	unsigned char header[0x800];  // SndAssetBankHeader
	unsigned int entryOffset;
	unsigned char linkTimeChecksum[16];
	char filename[256];
	bool indicesLoaded;
	bool indicesAllocated;
};
static_assert(sizeof(SndRuntimeAssetBank) == 0x92A, "SndRuntimeAssetBank (x64)");
#pragma pack(pop)

struct SndBank
{
	const char *name;
	unsigned int aliasCount;
	SndAliasList *alias;
	unsigned char unknown18[0x40 - 0x18];  // aliasIndex .. ducks
	SndRuntimeAssetBank streamAssetBank;
	SndRuntimeAssetBank loadAssetBank;
	unsigned char unknown1294[0x12D0 - 0x1294];  // loadedAssets .. scriptIdLookups
	SndBankState state;
	int streamRequestId;
	bool pendingIo;
	bool ioError;
	bool runtimeAssetLoad;
};
static_assert(sizeof(SndBank) == 0x12E0 && __builtin_offsetof(SndBank, loadAssetBank) == 0x96A, "SndBank (x64)");
static_assert(__builtin_offsetof(SndBank, state) == 0x12D0, "SndBank.state (Store: SND_BankLoadError 140563680)");

struct SndBankGlobals
{
	unsigned char bankEntries[0x5080C];  // SndAssetBankEntry[16487]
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
	unsigned char unknown50970[0x6CCF0 - 0x50970];  // assetLoadQueue, assetLoadActive
	SndBank *sequentialReadInProgress;
	bool bankEntriesInUse;
	// bankHeader ..: not read yet
};
static_assert(__builtin_offsetof(SndBankGlobals, bankCount) == 0x50810 && __builtin_offsetof(SndBankGlobals, patches) == 0x50918 &&
              __builtin_offsetof(SndBankGlobals, loadGate) == 0x50962 && __builtin_offsetof(SndBankGlobals, sequentialReadInProgress) == 0x6CCF0,
              "SndBankGlobals (Store: SNDL_AddBank 140561F90, SND_BankLoadError 140563680)");
extern SndBankGlobals g_sb;
#endif
