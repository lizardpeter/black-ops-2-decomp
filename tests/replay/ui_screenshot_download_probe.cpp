#include "universal/q_shared.h"
#include "ui/ui_screenshot_store.h"
#include "ui_command_fixture.h"
#include <cstdlib>
#include <cstring>
#define MS __attribute__((ms_abi))

struct TaskRecord;
void UI_Screenshot_Success(ControllerIndex_t, dwFileShareReadFileTask *);
void UI_Screenshot_Failure(ControllerIndex_t, dwFileShareReadFileTask *);
void UI_ScreenshotDownload(ControllerIndex_t, unsigned long long, unsigned int);
void UI_ScreenshotViewerDownload_f();
void UI_ScreenshotViewerAbortDownload_f();
screenshot_t s_ownScreenshot;

namespace
{
struct Trace
{
	unsigned calls;
	fileShareReadFileInfo request;
};
Trace trace;
unsigned char storage[2];
bool ready, started;
void *success, *failure;
}

extern "C" int MS ToInt(const char *s) { return std::atoi(s); }
extern "C" long long MS ToLong(const char *s) { return std::atoll(s); }
extern "C" void *MS Allocate(int size, int align)
{
	trace.calls = trace.calls * 13 + (size == 1048576 && align == 32 ? 1 : 2);
	return storage;
}
void *Hunk_AllocAlign(int size, int align) { return Allocate(size, align); }
extern "C" bool MS Ready(ControllerIndex_t index, bool flag)
{
	trace.calls = trace.calls * 13 + (index == CONTROLLER_INDEX_0 && !flag ? 3 : 4);
	return ready;
}
bool LiveFileShare_IsReady(ControllerIndex_t index, bool flag) { return Ready(index, flag); }
extern "C" TaskRecord *MS Read(ControllerIndex_t index, fileShareReadFileInfo *info)
{
	trace.calls = trace.calls * 13 + (index == CONTROLLER_INDEX_0 ? 5 : 6);
	trace.calls = trace.calls * 13 + ((void *)info->successCallback == success && (void *)info->failureCallback == failure ? 7 : 8);
	trace.request = *info;
	trace.request.successCallback = trace.request.failureCallback = nullptr;
	return started ? (TaskRecord *)storage : nullptr;
}
TaskRecord *LiveStorage_FileShare_ReadFile(ControllerIndex_t index, fileShareReadFileInfo *info)
{
	return Read(index, info);
}
extern "C" void MS Cancel(ControllerIndex_t index)
{
	trace.calls = trace.calls * 13 + (index == CONTROLLER_INDEX_0 ? 9 : 10);
}
void UI_ScreenshotAbortDownload(ControllerIndex_t index) { Cancel(index); }

extern "C" int CheckDownload(void *fn, screenshot_t *own, void *ok, void *bad, unsigned op, unsigned seed)
{
	unsigned rng = seed;
	auto next = [&](unsigned n) { rng = rng * 1664525u + 1013904223u; return (rng >> 8) % n; };
	const char *ids[] = {"", "0", "-1", "1122334455667", " 001", "1234abc"};
	const char *sizes[] = {"", "0", "128", "-3", "1048575", "1048576", "65536", "7", "12abc"};
	const char *argv[] = {"command", ids[next(6)], sizes[next(9)], "extra"};
	int n = args.nesting = next(8);
	args.argv[n] = argv;
	args.argc[n] = next(5);
	const unsigned size = seed % 2 ? next(1200000) : (unsigned)std::atoi(argv[2]);
	const unsigned long long id = (unsigned long long)next(1 << 24) << 32 | next(1 << 24);
	ready = next(2);
	started = next(2);
	std::memset(own, 0x5a, sizeof(*own));
	own->state = next(7);
	own->buffer = next(2) ? &storage[1] : nullptr;
	std::memcpy(&s_ownScreenshot, own, sizeof(*own));
	success = ok;
	failure = bad;
	std::memset(&trace, 0, sizeof(trace));
	if (op < 2)
		((void (MS *)(ControllerIndex_t, dwFileShareReadFileTask *))fn)(CONTROLLER_INDEX_0, nullptr);
	else if (op == 2)
		((void (MS *)(ControllerIndex_t, unsigned long long, unsigned))fn)(CONTROLLER_INDEX_0, id, size);
	else
		((void (MS *)())fn)();
	const Trace expected = trace;
	std::memset(&trace, 0, sizeof(trace));
	success = (void *)UI_Screenshot_Success;
	failure = (void *)UI_Screenshot_Failure;
	switch (op)
	{
	case 0: UI_Screenshot_Success(CONTROLLER_INDEX_0, nullptr); break;
	case 1: UI_Screenshot_Failure(CONTROLLER_INDEX_0, nullptr); break;
	case 2: UI_ScreenshotDownload(CONTROLLER_INDEX_0, id, size); break;
	case 3: UI_ScreenshotViewerDownload_f(); break;
	case 4: UI_ScreenshotViewerAbortDownload_f(); break;
	}
	return std::memcmp(&expected, &trace, sizeof(trace)) || std::memcmp(&s_ownScreenshot, own, sizeof(*own));
}
