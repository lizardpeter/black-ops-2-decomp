// client_mp/cl_cgame_mp.cpp (CoDMPServer_PC: cl_cgame_mp.obj)
//
// The client's side of the cgame interface. So far the view angle clamp.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\client_mp\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "cl_cgame_mp.cpp"
#define T6_SOURCE "client_mp/cl_cgame_mp.cpp"

#include "t6_assert.h"
#include "client/client.h"

// 004F1250  client_mp/cl_cgame_mp.cpp:1266 (inlined in the Store build)
// Clamps one view angle into [min, max] (the original's fsel form: a NaN angle stays NaN).
void CL_ClampViewAngle(LocalClientNum_t localClientNum, int angle, float min, float max)
{
	clientActive_t *cl;
	assert_at(1269, min <= max);
	bcassert_at(1270, angle, ARRAY_COUNT(cl->viewangles));
	cl = CL_GetLocalClientGlobals(localClientNum);
	float value = cl->viewangles[angle];
	float clamped = value - max >= 0.0f ? max : value;
	cl->viewangles[angle] = min - value >= 0.0f ? min : clamped;
}

// 004EFCA0  client_mp/cl_cgame_mp.cpp:170 (14019A6E0; inlined in CG_DrawDisconnect 1400DA680)
// A copy of one command of the 128-command ring; 0 when it has been overwritten. B0001: the ring holds the last 128
// client frames, however long they took.
int CL_GetUserCmd(LocalClientNum_t localClientNum, int cmdNumber, usercmd_s *ucmd)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	if (cmdNumber > cl->cmdNumber)
		Com_Error(ERR_DROP, "\x15" "CL_GetUserCmd: %i >= %i", cmdNumber, cl->cmdNumber);
	if (cmdNumber <= cl->cmdNumber - 128)
		return 0;
	*ucmd = cl->cmds[cmdNumber & 0x7F];
	return 1;
}

// 004EFDC0  client_mp/cl_cgame_mp.cpp:227 (inlined in the Store build)
int CL_GetCurrentCmdNumber(LocalClientNum_t localClientNum)
{
	return CL_GetLocalClientGlobals(localClientNum)->cmdNumber;
}

// 004F2790  client_mp/cl_cgame_mp.cpp:2491 (inlined in the Store build)
bool CL_IsServerRestarting(LocalClientNum_t localClientNum)
{
	return CL_GetLocalClientConnection(localClientNum)->isServerRestarting;
}

#ifdef T6_STORE
extern const vec4_t g_color_table[8];
extern vec4_t color_allies;
extern vec4_t color_axis;

// 004F26B0  client_mp/cl_cgame_mp.cpp:2451 (14019E3B0)
// The color of a ^ code: '0' to '7' the table's, '8' and '9' the teams'; anything else is 7, so nothing gets the white.
void CL_LookupColor(unsigned char c, vec4_t &color)
{
	const unsigned char index = (unsigned char)(c - '0') < 10 ? c - '0' : 7;  // ColorIndex, inlined
	if (index < 8)
		color = g_color_table[index];
	else if (c == '8')
		color = color_allies;
	else if (c == '9')
		color = color_axis;
	else
		color.v[0] = color.v[1] = color.v[2] = color.v[3] = 1.0f;
}
#endif
