// Replay the recording command list and snapshot prefix using each executable's text parser and MSG_WriteString.
#include <stdlib.h>

#include "demo/demo.h"
#include "server/server.h"
// com_stringtable_store.h declares the Windows qsort with a different size_t from the host.
#define qsort WindowsQsort
#include "universal/q_parse_store.h"
#undef qsort

#define MS __attribute__((ms_abi))
demoMain demo;
serverStatic_t svs;
void Demo_WriteServerCommands(msg_t *msg, bool liveStreamNoDelta);
void Demo_WriteSnapshotStartData(msg_t *msg, int msgSequence, int cmdSequence, int serverTime, int physicsTime,
                                 int lastFrame, int snapFlags, bool liveStreamNoDelta);

namespace
{
unsigned char *image;
const unsigned int *rvas;
ParseThreadInfo threadInfo;
client_t connections[18];
}

extern "C" MS ParseThreadInfo *CommandParser() { return &threadInfo; }
extern "C" MS void *CommandCopy(void *dst, const void *src, size_t length) { return memcpy(dst, src, length); }
extern "C" MS void *CommandFill(void *dst, int c, size_t length) { return memset(dst, c, length); }
extern "C" MS int CommandAtoi(const char *s) { return atoi(s); }
extern "C" MS const char *CommandFind(const char *s, int c) { return strchr(s, c); }

const char *Com_Parse(const char **data)
{
	using Parse = const char *(MS *)(const char **);
	return ((Parse)(image + rvas[4]))(data);
}

int I_stricmp(const char *a, const char *b)
{
	using Compare = int (MS *)(const char *, const char *);
	return ((Compare)(image + rvas[5]))(a, b);
}

void MSG_WriteString(msg_t *msg, const char *s)
{
	using Write = void (MS *)(msg_t *, const char *);
	((Write)(image + rvas[6]))(msg, s);
}

int BigLong(int value)
{
	using Convert = int (MS *)(int);
	return ((Convert)(image + rvas[7]))(value);
}

struct ClientInput
{
	int state;
	int session;
	int pm;
	int first;
	int count;
};

struct Result
{
	unsigned char data[8192];
	int cursor[18];
	msg_t msg;
};

extern "C" unsigned int CommandSize() { return sizeof(Result); }

extern "C" void CommandRun(unsigned char *base, const unsigned int *addresses, bool original, int flags, int maxsize,
                           int count, const ClientInput *clients, char **commands, Result *out)
{
	image = base;
	rvas = addresses;
	memset(out, 0, sizeof(*out));
	memset(&threadInfo, 0, sizeof(threadInfo));
	threadInfo.parseInfo[0].spaceDelimited = true;
	demoMain *state = original ? (demoMain *)(base + rvas[2]) : &demo;
	serverStatic_t *server = original ? (serverStatic_t *)(base + rvas[3]) : &svs;
	server->clients = connections;
	state->header.maxClients = count;
	for (int i = 0; i < 18; ++i)
	{
		state->lastReliableCommandRecorded[i] = -1;
		if (i >= count)
			continue;
		const ClientInput &in = clients[i];
		client_t &cl = connections[i];
		cl.header.state = in.state;
		state->playerSessionState[i] = in.session;
		state->snapshot.ps[i].pm_type = in.pm;
		state->lastReliableCommandRecorded[i] = in.first - 1;
		cl.reliableSequence = in.first + in.count - 1;
		for (int j = 0; j < in.count; ++j)
			cl.reliableCommandInfo[(in.first + j) & 127].cmd = *commands++;
	}

	msg_t &msg = out->msg;
	msg.data = out->data;
	msg.maxsize = maxsize;
	msg.lastEntityRef = 11;
	if (flags & 4)
	{
		msg.bit = 7;
		msg.cursize = 1;
		out->data[0] = 0x55;
	}
	if (flags & 1)
	{
		using Write = void (MS *)(msg_t *, int, int, int, int, int, int, bool);
		if (original)
			((Write)(base + rvas[1]))(&msg, 173, 37, 11000, 10996, 13, 0xA0, flags & 2);
		else
			Demo_WriteSnapshotStartData(&msg, 173, 37, 11000, 10996, 13, 0xA0, flags & 2);
	}
	else
	{
		using Write = void (MS *)(msg_t *, bool);
		if (original)
			((Write)(base + rvas[0]))(&msg, flags & 2);
		else
			Demo_WriteServerCommands(&msg, flags & 2);
	}
	msg.data = nullptr;
	memcpy(out->cursor, state->lastReliableCommandRecorded, sizeof(out->cursor));
}
