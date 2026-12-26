// Jump selection and side effects, including whether the default client switch precedes the pause test.
#include "demo/demo.h"
#include "client/client.h"
#include "universal/dvar.h"

#define MS __attribute__((ms_abi))
demoMain demo;
int cl_maxLocalClients;
clientActive_t *clients;
const dvar_t *demo_client;
float com_codeTimeScale;
static clientActive_t cl;
static demoPlayback playback;
static dvar_t selected;
static bool paused;

int Demo_GetKeyFrameForJumpBack(LocalClientNum_t localClientNum, int newServerTime);
int Demo_GetKeyFrameForJumpForward(LocalClientNum_t localClientNum, int currentTime);

struct Result
{
	int index;
	int order;
	int local;
	int reverse;
	int target;
	int force;
};
static Result *out;

bool Demo_IsPaused()
{
	out->order = out->order * 10 + 1;
	return paused;
}

bool Demo_SwitchPlayerInternal(LocalClientNum_t local, bool reverse, int target, bool force)
{
	out->order = out->order * 10 + 2;
	out->local = local;
	out->reverse = reverse;
	out->target = target;
	out->force = force;
	const bool changed = selected.current.integer != target;
	selected.current.integer = target;
	return changed;
}

extern "C" bool MS SeekPause() { return Demo_IsPaused(); }
extern "C" bool MS SeekSwitch(LocalClientNum_t local, bool reverse, int target, bool force)
{
	return Demo_SwitchPlayerInternal(local, reverse, target, force);
}

extern "C" void SeekRun(char *base, const unsigned int *rva, int forward, int flags, int current,
                        int serverTime, int clipTime, int target, float scale, int connect, int disconnect,
                        const int *times, Result *result)
{
	out = result;
	*out = {};
	demoMain &d = base ? *reinterpret_cast<demoMain *>(base + rva[2]) : demo;
	cl_maxLocalClients = 1;
	clients = &cl;
	cl.snap.serverTime = serverTime;
	selected.type = DVAR_TYPE_INT;
	selected.current.integer = flags & 1 ? 4 : 7;
	demo_client = &selected;
	com_codeTimeScale = scale;
	if (base)
	{
		*reinterpret_cast<int *>(base + rva[3]) = cl_maxLocalClients;
		*reinterpret_cast<clientActive_t **>(base + rva[4]) = clients;
		*reinterpret_cast<const dvar_t **>(base + rva[5]) = demo_client;
		*reinterpret_cast<float *>(base + rva[6]) = scale;
	}
	paused = flags & 2;
	d.state = flags & 4 ? DEMO_STATE_PLAYING : DEMO_STATE_IDLE;
	d.header.isDemoClip = flags & 8;
	d.header.defaultClient = static_cast<ClientNum_t>(4);
	d.playback = &playback;
	d.playbackInited = flags & 16;
	playback.clipTime = clipTime;
	playback.keyframeIndex = current;
	for (int i = 0; i < 250; ++i)
		playback.keyFrame[i].keyframeSnapshotTime = times[i];

	// Wrong player, earlier and later sessions, the requested interval, and a second match.
	d.footer.numConnectedPlayers = (flags >> 5) % 6;
	const int begins[] = {0, 0, serverTime + 1, connect, 0};
	const int ends[] = {50000, serverTime - 1, 50000, disconnect, 50000};
	for (int i = 0; i < 5; ++i)
	{
		auto &player = d.footer.connectedPlayers[i];
		player.clientNum = static_cast<ClientNum_t>(i ? selected.current.integer : 0);
		player.connectTime = begins[i];
		player.disconnectTime = ends[i];
	}
	if (base)
	{
		using Original = int (MS *)(LocalClientNum_t, int);
		out->index = reinterpret_cast<Original>(base + rva[forward])(LOCAL_CLIENT_0, target);
	}
	else
		out->index = forward ? Demo_GetKeyFrameForJumpForward(LOCAL_CLIENT_0, target)
		                     : Demo_GetKeyFrameForJumpBack(LOCAL_CLIENT_0, target);
}
