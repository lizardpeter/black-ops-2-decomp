// demo/demo_recording.cpp (CoDMPServer_PC: demo_recording.obj)
#define T6_SOURCE "demo/demo_recording.cpp"
#ifdef T6_STORE
#include <stdlib.h>

#include "demo/demo.h"
#include "demo/demo_bits.h"
#include "server/server.h"

const char *Com_Parse(const char **data);
void MSG_WriteString(msg_t *msg, const char *s);

namespace
{
// 0091CE20  demo/demo_recording.cpp:737. Inlined at 1405F1BCB. The Store uses a jump table for the first
// character and a bit test for the two adjacent ranges of configstrings separated by 0x155.
bool Demo_ShouldFilterServerCommand(ClientNum_t clientNum, const char *cmd)
{
	const int state = demo.playerSessionState[clientNum];
	const bool spectator = state == 2 || state == 3 || demo.snapshot.ps[clientNum].pm_type >= 10;
	switch (*Com_Parse(&cmd))
	{
	case '#':
	case '@':
	case 'M':
	case 'N':
	case '_':
	case 'e':
	case 'f':
	case 'm':
	case 'n':
		return true;
	case 'V':
		return false;
	case '2':
	{
		const int key = atoi(Com_Parse(&cmd));
		if (!spectator)
			return key == 14 || key == 0x424 || key == 0x425;
		return !(key == 12 || (key >= 0x143 && key <= 0x154) || (key >= 0x156 && key <= 0x167) ||
		         (key >= 0x436 && key <= 0x635) || (key >= 0x6FA && key <= 0x7F9) ||
		         (key >= 0xA41 && key <= 0xA80));
	}
	default:
		return spectator;
	}
}
}

// 1405F1AE0  demo/demo_recording.cpp:815. Keep the first active client's entire list, including duplicates.
// For later clients a case-insensitive match joins the first such command's audience (B0806). As in
// Demo_WritePlayerStates the Store always advances the recording cursor (B0805).
void Demo_WriteServerCommands(msg_t *msg, bool liveStreamNoDelta)
{
	(void)liveStreamNoDelta;
	unsigned int cmdMask[18 * 128][2] = {};
	int cmdClient[18 * 128];
	int cmdNumber[18 * 128];
	int numCmds = 0;
	bool recordedFirstSetOfCmds = false;
	for (int i = 0; i < demo.header.maxClients; ++i)
	{
		const client_t *client = &svs.clients[i];
		if (client->header.state != 5)
			continue;
		for (int cmd = demo.lastReliableCommandRecorded[i] + 1; cmd <= client->reliableSequence; ++cmd)
		{
			const char *text = client->reliableCommandInfo[cmd & 127].cmd;
			if (Demo_ShouldFilterServerCommand((ClientNum_t)i, text))
				continue;
			int j = numCmds;
			if (recordedFirstSetOfCmds)
			{
				for (j = 0; j < numCmds; ++j)
				{
					const client_t *other = &svs.clients[cmdClient[j]];
					if (!I_stricmp(text, other->reliableCommandInfo[cmdNumber[j] & 127].cmd))
						break;
				}
			}
			if (j == numCmds)
			{
				cmdClient[j] = i;
				cmdNumber[j] = cmd;
				++numCmds;
			}
			cmdMask[j][i >> 5] |= 1u << (i & 31);
		}
		demo.lastReliableCommandRecorded[i] = client->reliableSequence;
		recordedFirstSetOfCmds = true;
	}
	for (int i = 0; i < numCmds; ++i)
	{
		const client_t *client = &svs.clients[cmdClient[i]];
		MSG_WriteByteInline(msg, 10);
		MSG_WriteLongInline(msg, (int)cmdMask[i][0]);
		MSG_WriteString(msg, client->reliableCommandInfo[cmdNumber[i] & 127].cmd);
	}
}

// 1405F2050  demo/demo_recording.cpp:918. The only remaining caller (1405F4EC0) supplies a zero command
// sequence and clears liveStreamNoDelta. Both constants have been propagated into the Store implementation.
void Demo_WriteSnapshotStartData(msg_t *msg, int msgSequence, int cmdSequence, int serverTime, int physicsTime,
                                 int lastFrame, int snapFlags, bool liveStreamNoDelta)
{
	(void)cmdSequence;
	(void)liveStreamNoDelta;
	MSG_WriteBitsInline(msg, 3, 2);
	msg->lastEntityRef = -1;
	MSG_WriteLongInline(msg, msgSequence);
	MSG_WriteLongInline(msg, 0);
	Demo_WriteServerCommands(msg, false);
	MSG_WriteByteInline(msg, 12);  // svc_snapshot
	MSG_WriteLongInline(msg, serverTime);
	MSG_WriteLongInline(msg, physicsTime);
	MSG_WriteByteInline(msg, lastFrame);
	MSG_WriteByteInline(msg, snapFlags);
}
#endif
