#pragma once
#include "demo/demo.h"
#include "t6_static.h"

// Store demo_contentserver.cpp. In the x64 layout the file info starts at 0x50 and fileSize is unsigned.
// The stream writer and phase are also known individually in demo_party_store.cpp.
struct downloadStreamingInformation_t
{
	ControllerIndex_t controllerIndex;
	struct
	{
		unsigned char *buffer;
		int bufferSize;
		volatile int writer;
		unsigned char unknown10[0x38];
	} streamBuffer;
	struct
	{
		unsigned long long fileID;
		unsigned int fileSize;
		unsigned char unknownC[0x44];
	} fileInfo;
	int currentPhase;
	bool markedForRetry;
	int downloadFailedTime;
	int retryAttempts;
	char demoMode[32];
	bool readyForPlayback;
	bool active;
};
static_assert(__builtin_offsetof(downloadStreamingInformation_t, streamBuffer.writer) == 0x14, "writer");
static_assert(__builtin_offsetof(downloadStreamingInformation_t, fileInfo.fileSize) == 0x58, "fileSize");
static_assert(__builtin_offsetof(downloadStreamingInformation_t, currentPhase) == 0xA0, "currentPhase");
static_assert(__builtin_offsetof(downloadStreamingInformation_t, markedForRetry) == 0xA4, "markedForRetry");
static_assert(__builtin_offsetof(downloadStreamingInformation_t, retryAttempts) == 0xAC, "retryAttempts");
static_assert(__builtin_offsetof(downloadStreamingInformation_t, active) == 0xD1, "active");

enum downloadStreamingState
{
	DOWNLOAD_STREAMING_STATE_NONE,
	DOWNLOAD_STREAMING_STATE_FULL_FILE,
	DOWNLOAD_STREAMING_STATE_HEADER_BLOCK,
	DOWNLOAD_STREAMING_STATE_FOOTER_BLOCK,
	DOWNLOAD_STREAMING_STATE_DATA_BLOCK,
	DOWNLOAD_STREAMING_STATE_FINISHED,
	DOWNLOAD_STREAMING_STATE_FAILED,
};

struct demoFileShareTaskHandler
{
	bool isAbortingFileshareTask;
	ControllerIndex_t fileshareTaskControllerIndex;
	int abortResetTime;
};
static_assert(sizeof(demoFileShareTaskHandler) == 12, "demoFileShareTaskHandler");

#define T6_SOURCE "demo/demo_party.cpp"
T6_STATIC demoFileShareTaskHandler s_demoFileShareTaskHandle T6_AT("", "s_demoFileShareTaskHandle");
#undef T6_SOURCE
#define T6_SOURCE "demo/demo_playback.cpp"
T6_STATIC demoFileBuffer_t s_demoFileBuffer T6_AT("", "s_demoFileBuffer");
#undef T6_SOURCE
extern downloadStreamingInformation_t s_contentServerDownloadFileStream;
#define T6_SOURCE "qcommon/common.cpp"
T6_STATIC float com_codeTimeScale T6_AT("", "com_codeTimeScale");
#undef T6_SOURCE

inline float Demo_GetStreamedDownloadProgress()
{
	const auto &stream = s_contentServerDownloadFileStream;
	if (stream.currentPhase == DOWNLOAD_STREAMING_STATE_FINISHED)
		return 100.0f;
	if (stream.currentPhase == DOWNLOAD_STREAMING_STATE_NONE)
		return 0.0f;
	// B0876: subtract the footer as unsigned even for a file of exactly one block.
	const float progress = (float)stream.streamBuffer.writer / (float)(stream.fileInfo.fileSize - 65536u) * 100.0f;
	return stream.currentPhase == DOWNLOAD_STREAMING_STATE_FAILED ? -progress : progress;
}
