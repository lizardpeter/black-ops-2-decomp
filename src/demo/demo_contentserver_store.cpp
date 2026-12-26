// demo/demo_contentserver.cpp (CoDMPServer_PC: demo_contentserver.obj), the Store build's functions: films, clips and
// screenshots on the file share.
#ifdef T6_STORE
#define T6_SOURCE "demo/demo_contentserver.cpp"

#include "demo/demo.h"
#include "live/live_storage_store.h"
#include "t6_static.h"
#include "ui/ui_emblem.h"

enum RecordEventType
{
	DW_EVENT_SCREENSHOT = 2,
	DW_EVENT_THEATER_CLIP_UPLOADED = 44,
};

T6_STATIC fileshareUploadInfo_t s_contentServerUploadInformation T6_AT("", "s_contentServerUploadInformation");
extern const dvar_t *demo_enableClipRecordEvent;
void dwRecordEventFormat(ControllerIndex_t controllerIndex, RecordEventType type, const char *format, ...);
void Demo_SaveScreenshotSummarySuccess(ControllerIndex_t controllerIndex, unsigned long long fileID);
void Demo_SaveScreenshotFailure(ControllerIndex_t controllerIndex);
void Demo_UploadClipSummarySuccess(ControllerIndex_t controllerIndex, unsigned long long fileID);
void Demo_UploadClipFailure(ControllerIndex_t controllerIndex);

enum { FILESHARE_LOCATION_USERSTORAGE = 2 };

// The summary of a file that was uploaded: its thumbnail and what was said about it.
static inline fileShareWriteSummaryInfo Demo_SummaryInfo(unsigned long long fileID, const unsigned char *thumbnail,
	int thumbnailSize)  // name made up: written out at each use
{
	fileShareWriteSummaryInfo info = {};
	info.fileID = fileID;
	info.location = FILESHARE_LOCATION_USERSTORAGE;
	info.summaryData = thumbnail;
	info.summaryDataSize = thumbnailSize;
	info.metaData = s_contentServerUploadInformation.metaData;
	info.metaDataSize = sizeof(s_contentServerUploadInformation.metaData);
	info.tags = s_contentServerUploadInformation.tags;
	info.numTags = s_contentServerUploadInformation.numTags;
	return info;
}

// 0090DB80  demo/demo_contentserver.cpp:1401 (1405DC910)
void Demo_SaveScreenshotSuccessful(ControllerIndex_t controllerIndex, unsigned long long fileID)
{
	fileShareWriteSummaryInfo summaryInfo = Demo_SummaryInfo(fileID, demo.playback->thumbnailImageBuf,
		demo.playback->thumbnailImageSize);
	summaryInfo.successCallback = Demo_SaveScreenshotSummarySuccess;
	summaryInfo.failureCallback = Demo_SaveScreenshotFailure;
	LiveStorage_FileShare_WriteSummary(controllerIndex, &summaryInfo);
	dwRecordEventFormat(controllerIndex, DW_EVENT_SCREENSHOT, "JPG{id:%lld location:%d}", fileID,
		FILESHARE_LOCATION_USERSTORAGE);
}

// 0090DE40  demo/demo_contentserver.cpp:1549 (1405DCE50)
void Demo_UploadClipSuccess(ControllerIndex_t controllerIndex, unsigned long long fileID)
{
	const clipSegment &segment = demo.playback->segments[0];
	fileShareWriteSummaryInfo summaryInfo = Demo_SummaryInfo(fileID, segment.thumbnailImageBuf,
		segment.thumbnailImageSize);
	summaryInfo.successCallback = Demo_UploadClipSummarySuccess;
	summaryInfo.failureCallback = Demo_UploadClipFailure;
	LiveStorage_FileShare_WriteSummary(controllerIndex, &summaryInfo);
	if (Store_DvarGetBool(demo_enableClipRecordEvent))
		dwRecordEventFormat(controllerIndex, DW_EVENT_THEATER_CLIP_UPLOADED, "CLIP{id:%lld,loc:%d,hl:%d}", fileID,
			FILESHARE_LOCATION_USERSTORAGE, demo.state == DEMO_STATE_PLAYING ? (demo.playbackMode >> 1 & 1) : 0);
}
#endif
