// The original and reconstructed canFlush read the same dvars, clock and profile state.
// Return the observed calls with the decision so that a short-circuited check is visible too.
#include "live/live_eventaccumulator_store.h"
#include "live/live_stats_store.h"
#include <string.h>

#define MS __attribute__((ms_abi))

const dvar_t *g_postMatchEvent_ToggleAccumulation;
const dvar_t *g_pmeUploadDelay;
bool s_UTCSynced;
int s_UTCOffset;
extern const char *const s_lastUploadTimeStat = "elitePostMatchRecordLastUploadTime";
ddlState_t s_gamerProfileState;
unsigned char g_gamerProfiles[4][0x7D3];

static int trace, profileMode;
static bool ready;
static unsigned int lastTime;
static unsigned char *profileBase;
static const ddlState_t *root;
static ddlMemberDef_t member;
static ddlDef_t ddl;

bool LiveStorage_StatsReadyToWrite(ControllerIndex_t controller)
{
	trace = 1 + int(controller);
	return ready;
}

extern "C" long long _time64(long long *timer)
{
	trace = 8 * trace + (timer ? 7 : 1);
	return 100000;
}

int DDL_Lookup_MoveTo(const ddlState_t *state, const char *name, ddlState_t *out)
{
	trace = 8 * trace + (state == root && !strcmp(name, s_lastUploadTimeStat) ? 2 : 7);
	if (!profileMode)
		return 0;
	ddl.size = 128;
	member.arraySize = 1;
	member.size = profileMode == 3 ? 33 : 32;
	member.type = profileMode == 4 ? DDL_STRUCT_TYPE : 0;
	*out = {};
	out->ddl = &ddl;
	out->member = profileMode == 2 ? nullptr : &member;
	out->absoluteOffset = profileMode == 5 ? 128 : 12;
	return 1;
}

extern "C" unsigned int DDL_Buffer_ReadBits(unsigned char *buffer, int offset, int size)
{
	int index = (int)(buffer - profileBase) / 0x7D3;
	trace = 8 * trace + (offset == 12 && size == 32 ? index + 3 : 7);
	return lastTime;
}

extern "C" MS int AtoiHook(const char *text) { return atoi(text); }
extern "C" MS bool ReadyHook(ControllerIndex_t controller) { return LiveStorage_StatsReadyToWrite(controller); }
extern "C" MS long long TimeHook(long long *timer) { return _time64(timer); }
extern "C" MS int LookupHook(const ddlState_t *in, const char *name, ddlState_t *out)
{
	return DDL_Lookup_MoveTo(in, name, out);
}
extern "C" MS unsigned int ReadHook(unsigned char *buffer, int offset, int size)
{
	return DDL_Buffer_ReadBits(buffer, offset, size);
}

extern "C" int CheckFlush(void *fn, eventAccumulator *log, const dvar_t *toggle, const dvar_t *delay, bool synced,
                          int delta, bool writable, int mode, unsigned int last, unsigned char *profiles,
                          const ddlState_t *state)
{
	g_postMatchEvent_ToggleAccumulation = toggle;
	g_pmeUploadDelay = delay;
	s_UTCSynced = synced;
	s_UTCOffset = delta;
	ready = writable;
	profileMode = mode;
	lastTime = last;
	profileBase = fn ? profiles : g_gamerProfiles[0];
	root = fn ? state : &s_gamerProfileState;
	trace = 0;
	bool result = fn ? ((bool (MS *)(eventAccumulator *))fn)(log) : log->canFlush();
	return trace * 2 + result;
}
