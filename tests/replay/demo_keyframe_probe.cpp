// The original and the reconstruction see the same initialization state and keyframe clock.
#include <stdlib.h>

#include "demo/demo.h"
#include "cgame_mp/cg_local_mp.h"
#include "universal/dvar.h"

demoMain demo;
cg_t *cgArray;
const dvar_t *demo_keyframerate;

static bool enabled;
static int calls;

bool Demo_IsEnabled()
{
	++calls;
	return enabled;
}

extern "C" __attribute__((ms_abi)) bool KeyframeEnabled()
{
	return Demo_IsEnabled();
}

extern "C" __attribute__((ms_abi)) int KeyframeAtoi(const char *value)
{
	return atoi(value);
}

extern "C" int KeyframeRun(char *base, const unsigned int *rva, int flags, int state, int mode, int last,
                           int time, int type, int value, const char *text)
{
	static demoPlayback playback;
	static cg_t cg;
	static snapshot_s next;
	static unsigned char buffer;
	static dvar_t rate;
	demoMain &d = base ? *reinterpret_cast<demoMain *>(base + rva[1]) : demo;
	cg_t *&clients = base ? *reinterpret_cast<cg_t **>(base + rva[2]) : cgArray;
	const dvar_t *&keyframerate = base ? *reinterpret_cast<const dvar_t **>(base + rva[3]) : demo_keyframerate;

	enabled = flags & 1;
	d.playbackInited = flags & 2;
	d.playback = d.playbackInited ? &playback : nullptr;
	playback.keyframeBuf = flags & 4 ? &buffer : nullptr;
	clients = flags & 8 ? &cg : nullptr;
	cg.nextSnap = flags & 16 ? &next : nullptr;
	playback.forceKeyframe = flags & 32;
	d.state = static_cast<demoState>(state);
	d.playbackMode = mode;
	d.lastProcessedTime = last;
	keyframerate = type ? &rate : nullptr;
	rate.type = static_cast<dvarType_t>(type);
	switch (type)
	{
	case DVAR_TYPE_BOOL: rate.current.enabled = value != 0; break;
	case DVAR_TYPE_FLOAT: rate.current.value = value / 10.0f; break;
	case DVAR_TYPE_STRING: rate.current.string = text; break;
	default: rate.current.integer = value; break;
	}

	calls = 0;
	using Original = bool (__attribute__((ms_abi)) *)(LocalClientNum_t, int);
	const bool result = base ? reinterpret_cast<Original>(base + rva[0])(LOCAL_CLIENT_0, time)
	                         : Demo_ShouldGenerateKeyFrameSnapshot(LOCAL_CLIENT_0, time);
	return calls * 2 + result;
}
