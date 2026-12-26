// client/con_channels.cpp (CoDMPServer_PC: con_channels.obj), the Store build's functions: the console's channels and
// which of them each window shows.
#ifdef T6_STORE
#define T6_SOURCE "client/con_channels.cpp"

#include <stdio.h>
#include <string.h>

#include "game/g_scr_main_store.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

#define CON_MAX_CHANNELS 256
#define MAX_CHANNEL_NAME 32

enum print_msg_dest_t
{
	CON_DEST_CONSOLE = 0,
	CON_DEST_MINICON = 1,
	CON_DEST_ERROR = 2,
	CON_DEST_GAME1 = 3,
	CON_DEST_COUNT = 7,
};

struct PrintChannel
{
	char name[MAX_CHANNEL_NAME];
	bool allowScript;
};

struct PrintChannelGlob
{
	PrintChannel openChannels[CON_MAX_CHANNELS];
	unsigned int filters[CON_DEST_COUNT][CON_MAX_CHANNELS / 32];
};
static_assert(sizeof(PrintChannelGlob) == 0x21E0, "PrintChannelGlob");

extern PrintChannelGlob pcGlob;
extern char con_gameMsgWindowNFilter_Names[4][25];
extern char con_gameMsgWindowNFilter_Descs[4][91];
extern const dvar_t *con_gameMsgWindowNFilter[4];
extern const char *const defaultGameWindowFilters[4];
extern bool con_gameMsgChannelsInited;  // name made up: Con_InitGameMsgChannels' "inited"

const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);
int I_stricmpwild(const char *wild, const char *s);

// 005149D0  client/con_channels.cpp:115 (1401C39B0): opens a channel, if it isn't open yet and there is room for it. A
// name that is found after the first free one is opened there too; one further on is taken for the one at that place.
bool Con_OpenChannel(const char *name, bool allowScript)
{
	bool found = false;
	for (int i = 0; i < CON_MAX_CHANNELS; ++i)
	{
		PrintChannel &channel = pcGlob.openChannels[i];
		if (channel.name[0])
		{
			if (I_strnicmp(channel.name, name, MAX_CHANNEL_NAME))
				continue;
			found = true;
		}
		if (found)
			return true;
		I_strncpyz(channel.name, name, MAX_CHANNEL_NAME);
		channel.allowScript = allowScript;
		return true;
	}
	return false;
}

// 00514EF0  client/con_channels.cpp:362 (1401C3CD0): what a window shows, from the names of the channels in a list with
// spaces or commas between them (a name can have wildcards)
void Con_InitChannelsForDestFromList(print_msg_dest_t dest, const char *channelNames)
{
	unsigned int *filters = pcGlob.filters[dest];
	const unsigned int length = strlen(channelNames);
	for (int channel = 1; channel < CON_MAX_CHANNELS; ++channel)  // Con_FilterShowChannel(dest, "*", false)
	{
		const unsigned int bit = 1u << (channel & 0x1F);
		if (pcGlob.openChannels[channel].name[0] && !I_stricmpwild("*", pcGlob.openChannels[channel].name) &&
			(filters[channel >> 5] & bit))
			filters[channel >> 5] &= ~bit;
	}
	bool inName = false;
	unsigned int nameStart = 0;
	for (unsigned int i = 0; i <= length; ++i)
	{
		const char c = channelNames[i];
		if (c != ' ' && c != ',' && c != '\0')
		{
			if (!inName)
			{
				inName = true;
				nameStart = i;
			}
			continue;
		}
		if (!inName)
			continue;
		char channelName[256];
		const unsigned int count = i - nameStart;
		if (count + 1 > sizeof(channelName))
			Com_Error(ERR_DROP, "Channel name too long in specified list: \"%s\"\n", channelNames);
		memcpy(channelName, &channelNames[nameStart], count);
		channelName[count] = '\0';
		for (int channel = 1; channel < CON_MAX_CHANNELS; ++channel)
		{
			const unsigned int bit = 1u << (channel & 0x1F);
			if (pcGlob.openChannels[channel].name[0] && !I_stricmpwild(channelName, pcGlob.openChannels[channel].name) &&
				!(filters[channel >> 5] & bit))
				filters[channel >> 5] |= bit;
		}
		inName = false;
	}
}

// 005150C0  client/con_channels.cpp:410 (1401C3F10)
void Con_InitGameMsgChannels()
{
	if (con_gameMsgChannelsInited)
		return;
	con_gameMsgChannelsInited = true;
	for (int i = 0; i < 4; ++i)
	{
		sprintf(con_gameMsgWindowNFilter_Names[i], "con_gameMsgWindow%dFilter", i);
		sprintf(con_gameMsgWindowNFilter_Descs[i],
			"Space-separated list of console channels that should be displayed in game message window %d", i);
		con_gameMsgWindowNFilter[i] = _Dvar_RegisterString(con_gameMsgWindowNFilter_Names[i], defaultGameWindowFilters[i],
			DVAR_ARCHIVE | 0x20);
	}
	for (int i = 0; i < 4; ++i)
		Con_InitChannelsForDestFromList((print_msg_dest_t)(CON_DEST_GAME1 + i),
			Store_DvarGetString(con_gameMsgWindowNFilter[i]));
}
#endif
