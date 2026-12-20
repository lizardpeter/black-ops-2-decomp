#define T6_SOURCE "DynEntity/DynEntity_gamestate.cpp"

#ifdef T6_STORE
#include <math.h>
#include <string.h>

#include "client/cl_parse.h"

// DynEntity/DynEntity_client.cpp: the physics-object constructor and the store's inline velocity writes below are
// matched to the server's Phys_ObjSetVelocity / Phys_ObjSetAngularVelocity; only the pointer return is needed here.
extern "C" void *DynEntCl_CreatePhysObj(DynEntityDef *def, DynEntityClient *client, DynEntityPose *pose);

static float DynEntReadFloat32(msg_t &msg)
{
	union
	{
		int i;
		float f;
	} v;
	v.i = MSG_ReadBits(&msg, 0x20);
	return v.f;
}

// The Store's inlined Vec4Normalize at 0x140233180: (w*w + z*z) + (x*x + y*y) order, no change for a zero length.
static void DynEntNormalizeQuat(float q[4])
{
	const float len = sqrtf((q[3] * q[3] + q[2] * q[2]) + (q[0] * q[0] + q[1] * q[1]));
	if (len != 0.0f)
	{
		const float inv = 1.0f / len;
		q[0] *= inv;
		q[1] *= inv;
		q[2] *= inv;
		q[3] *= inv;
	}
}

// DynEntity/DynEntity_gamestate.cpp, enhanced: DynEnt_ReadGameState bounds-checks the id against the map's two
// DynEntity arrays before computing a pose/client/def pointer (P0066/B0147). A malformed entry drops the rest of the
// list (msg->overflowed = 1), matching the destructive-list policy; every in-range record is decoded and written
// exactly as the faithful function.
void DynEnt_ReadGameState(msg_t &msg, LocalClientNum_t localClientNum)
{
	int rawId = MSG_ReadShort(&msg);
	while ((short)rawId != -1)
	{
		const float originX = DynEntReadFloat32(msg);
		const float originY = DynEntReadFloat32(msg);
		const float originZ = DynEntReadFloat32(msg);
		float quat[4];
		for (int i = 0; i < 4; ++i)
			quat[i] = (float)(MSG_ReadByte(&msg) - 0x80) * 0.0078125f;
		DynEntNormalizeQuat(quat);
		const int inPhysics = MSG_ReadBit(&msg);
		float tvel[3] = {0.0f, 0.0f, 0.0f};
		float avel[3] = {0.0f, 0.0f, 0.0f};
		if (inPhysics != 0)
		{
			tvel[0] = DynEntReadFloat32(msg);
			tvel[1] = DynEntReadFloat32(msg);
			tvel[2] = DynEntReadFloat32(msg);
			avel[0] = DynEntReadFloat32(msg);
			avel[1] = DynEntReadFloat32(msg);
			avel[2] = DynEntReadFloat32(msg);
		}
		const unsigned short absId = (unsigned short)rawId;
		const unsigned short originalCount = cm.originalDynEntCount;
		const int drawType = absId < (unsigned int)(originalCount + 0x100) ? 0 : 1;
		const unsigned short index = drawType == 0 ? absId : (unsigned short)(absId - originalCount - 0x100);
		if (index >= cm.dynEntCount[drawType])
		{
			msg.overflowed = 1;
			return;
		}
		if (localClientNum == LOCAL_CLIENT_0)
		{
			DynEntityDef *def = cm.dynEntDefList[drawType] + index;
			DynEntityClient *client = cm.dynEntClientList[drawType] + index;
			DynEntityPose *pose = cm.dynEntPoseList[drawType] + index;
			pose->origin[0] = originX;
			pose->origin[1] = originY;
			pose->origin[2] = originZ;
			pose->quat[0] = quat[0];
			pose->quat[1] = quat[1];
			pose->quat[2] = quat[2];
			pose->quat[3] = quat[3];
			if (inPhysics != 0)
			{
				if (client->physObjId == nullptr)
				{
					client->physObjId = DynEntCl_CreatePhysObj(def, client, pose);
					if (client->physObjId == nullptr)
						goto next_entity;
				}
				unsigned char *rigid = *(unsigned char **)client->physObjId;
				memcpy(rigid + 0x90, &tvel[0], 4);
				memcpy(rigid + 0x94, &tvel[1], 4);
				memcpy(rigid + 0x98, &tvel[2], 4);
				memcpy(rigid + 0xa0, &avel[2], 4);
				memcpy(rigid + 0xa4, &avel[0], 4);
				memcpy(rigid + 0xa8, &avel[1], 4);
			}
		}
	next_entity:
		rawId = MSG_ReadShort(&msg);
	}
}
#endif
