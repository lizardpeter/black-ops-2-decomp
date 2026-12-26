// demo/demo_common.cpp, server 00909660:2517. Store folds the information screen, clip clock and stream retry
// logic into the frame, including LiveFileshare_Update's two calls (server 008CFB10).
#ifdef T6_STORE
#include "demo/demo_stream_store.h"
#include "client_mp/party.h"
#include "universal/dvar.h"
#include "win32/win_shared.h"

extern const dvar_t *demo_pause;
extern const dvar_t *demo_downloadStreamRetryWaitTime;
void Demo_ActivateInformationScreen(LocalClientNum_t client, demoInformationScreenTypes type, int time, const char *name);
void Demo_HandleHoldInput(LocalClientNum_t client, int key, bool held);
void Demo_OpenDollyCamMarkerPopUp(LocalClientNum_t client);
void Demo_UpdateLockOnCameraHighlight(LocalClientNum_t client);
void Demo_HighlightReelUpdate(LocalClientNum_t client);
int Demo_GetKeyFrameForJumpBack(LocalClientNum_t client, int time);
void LiveFileshare_DownloadSummary(ControllerIndex_t controller);
void LiveFileshare_UpdateSlots(ControllerIndex_t controller, bool force);
bool LiveFileShare_IsReady(ControllerIndex_t controller, bool checkStatus);
void Demo_DownloadFile(ControllerIndex_t controller, char *name, unsigned long long id, int size, bool user, const char *mode);
void Demo_DownloadNextFileSegment();

static int Elapsed(int then)
{
	return (int)((unsigned int)Sys_Milliseconds() - then);
}

static void Demo_UpdateInformationScreen(LocalClientNum_t client)
{
	demoPlayback *playback = demo.playback;
	if (demo.state != DEMO_STATE_PLAYING || !playback->informationScreenActive || !playback->informationScreenType)
		return;

	const bool extended = (demo.playbackMode & 1) && demo.jumpToStartIssued && !demo.shortIntro;
#ifdef T6_STORE_ZM
	const int delay = extended ? 6000 : 2000;  // 1405D971B, 1405D9722
#else
	const int delay = extended ? 15000 : 5000;
#endif
	const int elapsed = Elapsed(playback->informationScreenActivateTime);
	switch (playback->informationScreenType)
	{
	case DEMO_INFORMATION_SCREEN_FILM_START_SCREEN_FADE_IN:
		if (elapsed >= delay)
		{
			Demo_ActivateInformationScreen(client, DEMO_INFORMATION_SCREEN_FILM_START_SCREEN_FADE_OUT, 2000, "fade_out");
			com_codeTimeScale = 1.0f;
			Demo_SetDefaultClient(client, INVALID_CLIENT_INDEX);
		}
		break;
	case DEMO_INFORMATION_SCREEN_FILM_START_SCREEN_FADE_OUT:
	case DEMO_INFORMATION_SCREEN_TRANSITION:
		if (elapsed >= 2000)
			demo.playback->informationScreenActive = false;
		break;
	case DEMO_INFORMATION_SCREEN_WAITING_FOR_DOWNLOAD:
		if (!demo.playbackInited || demo.shutdownInProgress || !demo.playback->waitingForDownloadData)
		{
			Demo_ActivateInformationScreen(client, DEMO_INFORMATION_SCREEN_WAITING_FOR_DOWNLOAD, 0, "fade_out");
			demo.playback->informationScreenActive = false;
		}
		break;
	default:
		break;
	}
}

static void Demo_UpdateStream()
{
	if (!s_demoFileBuffer.buffer)
		return;
	auto &stream = s_contentServerDownloadFileStream;
	const float progress = Demo_GetStreamedDownloadProgress();
	if ((progress > 0.0f || progress < 0.0f) && !stream.active && !stream.markedForRetry)
	{
		if (stream.currentPhase != DOWNLOAD_STREAMING_STATE_FAILED || stream.retryAttempts)
			return;
		LiveFileShare_IsReady(stream.controllerIndex, false);
	}
	if (!stream.markedForRetry)
		return;
	const int elapsed = Elapsed(stream.downloadFailedTime);
	const unsigned int wait = Dvar_GetInt(demo_downloadStreamRetryWaitTime);
	if (elapsed >= (int)(wait * stream.retryAttempts) && LiveFileShare_IsReady(stream.controllerIndex, false))
	{
		Demo_DownloadNextFileSegment();
		stream.markedForRetry = false;
	}
}

// MP 1405D9F80, ZM 1405D95F0
void Demo_Frame(int msec, int scaledMsec)
{
	if (demo.state == DEMO_STATE_PLAYING)
	{
		const LocalClientNum_t client = primaryLocalClient;
		if (demo.playbackInited)
		{
			demoPlayback *playback = demo.playback;
			const bool advance = demo.header.isDemoClip
				? (!Dvar_GetBool(demo_pause) || playback->overridePause) && (demo.shutdownInProgress || !playback->completed)
				: playback->clipState == DEMO_CLIP_RECORD_CONTINUOUS ||
				  playback->clipState == DEMO_CLIP_RECORD_UNCOMPRESSED_SNAPHOT;
			if (advance)
				playback->clipTime = (int)((unsigned int)playback->clipTime + ((demo.playbackMode & 1) ? scaledMsec : msec));

			Demo_UpdateInformationScreen(client);
			if (demo.playback->holdCmd.active && Elapsed(demo.playback->holdCmd.activatedTime) >= 250)
				Demo_HandleHoldInput(client, demo.playback->holdCmd.key, true);
			if (demo.playback->cancelRepositioning)
			{
				Demo_OpenDollyCamMarkerPopUp(client);
				demo.playback->cancelRepositioning = false;
			}
			Demo_UpdateLockOnCameraHighlight(client);
			Demo_HighlightReelUpdate(client);

			if (demo.playbackInited && !demo.shutdownInProgress && demo.playback->waitingForDownloadData &&
			    demo.playback->clipState != DEMO_CLIP_PREVIEW)
			{
				const auto &stream = s_contentServerDownloadFileStream;
				if (stream.currentPhase == DOWNLOAD_STREAMING_STATE_NONE ||
				    stream.currentPhase == DOWNLOAD_STREAMING_STATE_FULL_FILE ||
				    stream.currentPhase == DOWNLOAD_STREAMING_STATE_FINISHED ||
				    stream.streamBuffer.writer >= (int)((unsigned int)s_demoFileBuffer.readPos + 65536))
					demo.playback->waitingForDownloadData = false;
			}
			if (demo.jumpToStart && !demo.jumpToStartIssued && Demo_GetKeyFrameForJumpBack(client, 0) != -1)
			{
				Cbuf_AddText(client, "demo_jumptostart\n");
				demo.jumpToStartIssued = true;
			}
			ControllerIndex_t controller = Com_LocalClient_GetControllerIndex(client);
			LiveFileshare_DownloadSummary(controller);
			LiveFileshare_UpdateSlots(controller, false);
		}
	}
	else if (g_lobbyData.retryDemoDownload && g_lobbyData.demoFileId &&
	         LiveFileShare_IsReady(s_demoFileShareTaskHandle.fileshareTaskControllerIndex, false))
	{
		g_lobbyData.retryDemoDownload = false;
		s_demoFileShareTaskHandle.isAbortingFileshareTask = false;
		s_demoFileShareTaskHandle.abortResetTime = Sys_Milliseconds();
		Demo_DownloadFile(s_demoFileShareTaskHandle.fileshareTaskControllerIndex, nullptr, g_lobbyData.demoFileId,
		                  g_lobbyData.demoFileSize, g_lobbyData.demoIsUserFile, nullptr);
	}
	Demo_UpdateStream();
}
#endif
