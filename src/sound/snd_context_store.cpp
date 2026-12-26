// sound/snd_public_async.cpp, Store.
#ifdef T6_STORE
#include "sound/snd_public_async_store.h"
#include "sound/snd_bank_store.h"
#include "sound/snd_globals_store.h"
#include "qcommon/qcommon.h"

extern "C" int g_snd_magic;

// 008BC750, inlined in SND_SetContext. The server and no-sound paths skip the type lookup.
static int SND_FindContextIndex(unsigned int type)
{
#ifndef T6_STORE_SP
	if (Com_IsDedicatedServer())
		return 0;
#endif
	if (win_noSound)
		return 0;
	const SndDriverGlobals *globals = g_snd_global_constants;
	if (globals && globals->contexts)
	{
		for (unsigned int i = 0; i < globals->contextCount; ++i)
			if (globals->contexts[i].type == type)
				return static_cast<int>(i);
	}
	return -1;
}

// 008BC7C0, inlined. B0761: unlike the first lookup, this assumes the driver and its context table exist.
static bool SND_IsValidContext(unsigned int type, unsigned int value)
{
	const SndDriverGlobals *globals = g_snd_global_constants;
	for (unsigned int i = 0; i < globals->contextCount; ++i)
	{
		const SndContext &context = globals->contexts[i];
		if (context.type == type)
			for (unsigned int candidate : context.values)
				if (candidate == value)
					return true;
	}
	return false;
}

// 008C1C60:1170 / 14056CF80 / 14056E2E0 / 1404F7200
void SND_SetContext(const char *type, const char *value)
{
	if (g_snd_init && g_snd_magic != 0x23459876)
		Com_Error(ERR_DROP, "The sound globals have been overwritten %x\n", g_snd_magic);
	if (!g_snd_init || SND_FindContextIndex(SND_FindAliasId(type)) < 0)
		return;
	if (SND_FindAliasId(value))
	{
		const unsigned int valueId = SND_FindAliasId(value);
		if (!SND_IsValidContext(SND_FindAliasId(type), valueId))
			return;
	}
	if (SndCommand *cmd = SND_GetNewCommand())
	{
		cmd->type = SND_COMMAND_SET_CONTEXT;
		cmd->context.set_context.type = SND_FindAliasId(type);
		cmd->context.set_context.value = SND_FindAliasId(value);
		SND_CommandPush(cmd);
	}
}
#endif
