// WebM/WebM_capture_pc.cpp's job, enhanced (P0138, B0235; Store MP and ZM; both renderers): the movie capture runs on a
// thread of its own.
//
// The original runs the capture loop as a job, and the loop only ends with the capture: Theater's Render Video holds a
// worker of the job queue for the whole film. A PC with one or two processors has one worker (1404A0990: two for three
// or four processors, two fewer than there are from five, eight at most), so no other job ran again and the game hung
// on the film's first frame; with three or four, half the workers were gone. The job now starts the loop on its own
// thread and gives the worker back. The loop itself, what starts it and what ends it are unchanged: ending the capture
// (14048FD20) raises the stop flag and waits for the loop to clear it.
#define T6_SOURCE "WebM/WebM_capture_pc.cpp"
#ifdef T6_STORE
#include <string.h>
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_pipeline_state_store.h"

int WebM_Capture_Thread(void *unused0, void *unused1);  // 1404B11E0
WINBASEAPI HANDLE WINAPI CreateThread(void *, __SIZE_TYPE__, DWORD(WINAPI *)(void *), void *, DWORD, DWORD *);

static DWORD WINAPI CaptureThread(void *)
{
	WebM_Capture_Thread(nullptr, nullptr);
	return 0;
}

int yuv420_captureCallback(jqBatch *batch)
{
	if (const HANDLE thread = CreateThread(nullptr, 0, CaptureThread, nullptr, 0, nullptr))
		CloseHandle(thread);
	else
		WebM_Capture_Thread(nullptr, nullptr);  // no thread to be had: here, as the original
	const jqWorkerCmd *workerCmd = nullptr;
	memcpy(&workerCmd, &batch->ParamData[0], sizeof(workerCmd));
	if (workerCmd->dataSize > 0xd0u)
		jqFreeBatchData(batch->Input);
	return 0;
}
#endif
