// sound/snd_bank.cpp, Store build: the banks of sounds the zones bring. Each comment gives the server's address and line and
// the Store MP's address.
#ifdef T6_STORE
#include "sound/snd_bank_store.h"

#include <string.h>

#include "gfx_d3d/r_dx.h"
#include "qcommon/qcommon.h"
#include "sound/snd_public_async_store.h"
#include "universal/q_shared.h"

void Stream_CloseFile(int fileHandle);
void SND_PatchApply(SndPatch *patch);

extern CRITICAL_SECTION store_sndBankCritSect;  // name made up: CRITSECT_SOUND_BANK

enum { NO_FILE = -1 };  // SndRuntimeAssetBank.fileHandle; descriptive

// 008B6180  sound/snd_bank.cpp:812 (140561F90): the patches already here are put on again, for the bank's sounds
void SNDL_AddBank(SndBank *bank)
{
	g_sb.loadGate = true;
	EnterCriticalSection(&store_sndBankCritSect);
	if (!g_sb.bankCount)
		memset(g_sb.banks, 0, sizeof(g_sb.banks));
	g_sb.banks[g_sb.bankCount] = bank;
	for (SndPatch *patch : g_sb.patches)
	{
		if (patch)
			SND_PatchApply(patch);
	}
	LeaveCriticalSection(&store_sndBankCritSect);
	++g_sb.bankCount;
}

// 008B5D60  sound/snd_bank.cpp:2047 (140563680; SND_BankLoadedNotify inlined)
void SND_BankLoadError(SndBank *bank)
{
	bank->state = SND_BANK_STATE_ERROR;
	if (g_sb.sequentialReadInProgress == bank)
		g_sb.sequentialReadInProgress = nullptr;
	if (bank->streamAssetBank.fileHandle != NO_FILE)
		Stream_CloseFile(bank->streamAssetBank.fileHandle);
	if (bank->loadAssetBank.fileHandle != NO_FILE)
		Stream_CloseFile(bank->loadAssetBank.fileHandle);
	bank->loadAssetBank.fileHandle = NO_FILE;
	bank->streamAssetBank.fileHandle = NO_FILE;
	if (SndNotify *cmd = SND_GetNewNotify())
	{
		cmd->type = SND_NOTIFY_BANK_FREE;
		SND_NotifyPush(cmd);
	}
	Com_Error(ERR_DROP, "ERROR: sound bank failed to load %s. You have a build problem.\n", bank->name);
}
#endif
