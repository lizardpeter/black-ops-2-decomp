// demo/demo_recording.cpp (CoDMPServer_PC: demo_recording.obj), the Store build's function: a film's header.
#ifdef T6_STORE
#define T6_SOURCE "demo/demo_recording.cpp"

#include "demo/demo.h"
#include "qcommon/msg_write_store.h"

void MSG_WriteBit(msg_t *msg, bool value);
void Com_GametypeSettings_Write(msg_t *msg);

// 0091CCF0  demo/demo_recording.cpp:703 (1405F19B0)
void Demo_WriteHeader(msg_t *msg, bool isDemoClip)
{
	MSG_WriteByte(msg, demo.header.version);
	MSG_WriteByte(msg, demo.header.maxClients);
	MSG_WriteLong(msg, demo.header.defaultClient);
	MSG_WriteBit(msg, isDemoClip);
	MSG_WriteBit(msg, demo.header.hasExtraNetworkProfileData);
	MSG_WriteBit(msg, demo.header.isZombie);
	MSG_WriteBit(msg, demo.header.settings.onlinegame);
	MSG_WriteBit(msg, demo.header.settings.xblive_privatematch);
	MSG_WriteBit(msg, demo.header.settings.xblive_wagermatch);
	MSG_WriteBit(msg, demo.header.settings.systemlink);
	MSG_WriteBit(msg, demo.header.settings.isClientConsole);
	MSG_WriteBit(msg, demo.header.settings.isDedicatedServer);
	Com_GametypeSettings_Write(msg);
}
#endif
