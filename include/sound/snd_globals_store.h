#pragma once
#ifdef T6_STORE
#include <stddef.h>

// CoDMPServer_PC types.h. Only the identifiers are read by the Store preset lookups.
struct SndMaster
{
	char name[32];
	unsigned int id;
	unsigned char unknown24[0xF0 - 0x24];
};
struct SndSidechainDuck
{
	char name[32];
	unsigned int id;
	float g, f, q, ta, tr, tf;
};
struct SndFutz
{
	char name[32];
	unsigned int id;
	unsigned char unknown24[0x64 - 0x24];
};
static_assert(sizeof(SndMaster) == 0xF0 && offsetof(SndMaster, id) == 0x20);
static_assert(sizeof(SndSidechainDuck) == 0x3C && offsetof(SndSidechainDuck, id) == 0x20);
static_assert(sizeof(SndFutz) == 0x64 && offsetof(SndFutz, id) == 0x20);

struct SndContext
{
	unsigned int type;
	unsigned int values[8];
};
static_assert(sizeof(SndContext) == 0x24 && offsetof(SndContext, values) == 4);

struct SndDriverGlobals
{
	unsigned char unknown00[0x48];
	unsigned int contextCount;
	SndContext *contexts;
	unsigned int masterCount;
	SndMaster *masters;
	unsigned int voiceDuckCount;
	SndSidechainDuck *voiceDucks;
	unsigned int futzCount;
	SndFutz *futzes;
};
static_assert(offsetof(SndDriverGlobals, contextCount) == 0x48 && offsetof(SndDriverGlobals, contexts) == 0x50);
static_assert(offsetof(SndDriverGlobals, masterCount) == 0x58 && offsetof(SndDriverGlobals, masters) == 0x60);
static_assert(offsetof(SndDriverGlobals, voiceDuckCount) == 0x68 && offsetof(SndDriverGlobals, voiceDucks) == 0x70);
static_assert(offsetof(SndDriverGlobals, futzCount) == 0x78 && offsetof(SndDriverGlobals, futzes) == 0x80);

extern "C" SndDriverGlobals *g_snd_global_constants;  // name made up for SndLocal::global_constants
extern unsigned int g_snd_defaultHash;
const SndMaster *SND_GetMaster(unsigned int id);
const SndSidechainDuck *SND_GetVoiceDuck(unsigned int id);
const SndFutz *SND_GetFutz(unsigned int id);
#endif
