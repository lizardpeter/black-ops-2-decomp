// game/g_vehicle_path.cpp, Store build: the nodes of the vehicles' paths. Each comment gives the server's address and the
// Store MP's.
#define T6_SOURCE "game/g_vehicle_path.cpp"
#ifdef T6_STORE
#include "game/g_vehicle_path_store.h"
#include "clientscript/cscr_internal_store.h"
#include "universal/com_math.h"

#include <stdlib.h>
#include <string.h>

extern "C" int sscanf(const char *buffer, const char *format, ...);
extern const vec3_t s_invalidAngles;
extern const dvar_t *g_connectpaths;
extern short g_liveUpdateTrackNodeIdx;
void Scr_SetStringLiveUpdateSafe(unsigned short *to, const char *from);
void Scr_SetStructField(scriptInstance_t inst, unsigned int structId, unsigned int index);
void VP_ParseField(const char *key, const char *value, vehicle_node_t *node, bool setScriptVariable);
void G_VehInitPathPos(vehicle_pathpos_t *vpp);
int G_VehUpdatePathPos(vehicle_pathpos_t *vpp);

// fieldtype_t, as vn_fields has them
enum
{
	F_INT = 0,
	F_SHORT = 1,
	F_BYTE = 2,
	F_FLOAT = 3,
	F_STRING = 5,
	F_VECTOR = 6,
	F_VECTORHACK = 15,
};

// clientscript/cscr_variable.cpp's Scr_FindField (inlined): a field the scripts' field files name, 0 for none. The buffer
// has each one's name, its number and its type, and an empty name after the last.
static unsigned int Scr_FindField(scriptInstance_t inst, const char *name, int *type)
{
	for (const char *pos = gScrVarPub[inst].fieldBuffer; *pos;)
	{
		const char *rest = pos + strlen(pos) + 1;
		if (!I_stricmp(name, pos))
		{
			*type = rest[2];
			return *reinterpret_cast<const unsigned short *>(rest);
		}
		pos = rest + 3;
	}
	return 0;
}

// 0065CB00  game/g_vehicle_path.cpp:260 (inlined)
static void VP_SetScriptVariable(const char *key, const char *value, vehicle_node_t *node)
{
	int type;
	unsigned int index = Scr_FindField(SCRIPTINSTANCE_SERVER, key, &type);
	if (!index)
		return;
	if (type == VAR_STRING)
	{
		Scr_AddString(SCRIPTINSTANCE_SERVER, value);
	}
	else if (type == VAR_FLOAT)
	{
		float number = static_cast<float>(atof(value));
		VariableValue *top = IncInParam(SCRIPTINSTANCE_SERVER);
		top->type = VAR_FLOAT;
		top->u.floatValue = number;
	}
	else if (type == VAR_INTEGER)
	{
		int number = atoi(value);
		VariableValue *top = IncInParam(SCRIPTINSTANCE_SERVER);
		top->type = VAR_INTEGER;
		top->u.intValue = number;
	}
	else
	{
		return;
	}
	Scr_SetStructField(SCRIPTINSTANCE_SERVER, Scr_GetEntityId(SCRIPTINSTANCE_SERVER, node->index, CLASS_NUM_VEHICLENODE,
	                                                          Com_LocalClients_GetPrimary()), index);
}

// name made up: one key of 0065CBB0 VP_ParseFields, game/g_vehicle_path.cpp:370 (140320F30)
void VP_ParseField(const char *key, const char *value, vehicle_node_t *node, bool setScriptVariable)
{
	for (const vn_field_t *field = vn_fields; field->name; ++field)
	{
		if (I_stricmp(field->name, key))
			continue;
		unsigned char *out = reinterpret_cast<unsigned char *>(node) + field->ofs;
		vec3_t vec;
		switch (field->type)
		{
		case F_INT:
			*reinterpret_cast<int *>(out) = atoi(value);
			return;
		case F_SHORT:
			*reinterpret_cast<short *>(out) = static_cast<short>(atoi(value));
			return;
		case F_BYTE:
			*out = static_cast<unsigned char>(atoi(value));
			return;
		case F_FLOAT:
			*reinterpret_cast<float *>(out) = static_cast<float>(atof(value));
			return;
		case F_STRING:
			Scr_SetStringLiveUpdateSafe(reinterpret_cast<unsigned short *>(out), value);
			return;
		case F_VECTOR:
			vec.x = vec.y = vec.z = 0.0f;
			sscanf(value, "%f %f %f", &vec.x, &vec.y, &vec.z);
			*reinterpret_cast<vec3_t *>(out) = vec;
			return;
		case F_VECTORHACK:
			vec.x = vec.y = vec.z = 0.0f;
			sscanf(value, "%f %f %f", &vec.x, &vec.y, &vec.z);
			*reinterpret_cast<float *>(out) = AngleNormalize360(vec.y);
			return;
		default:
			return;
		}
	}
	if (setScriptVariable)
		VP_SetScriptVariable(key, value, node);
}

// 0065CE80  game/g_vehicle_path.cpp:435 (inlined)
static void VP_InitNode(vehicle_node_t *node, short nodeIdx)
{
	node->index = nodeIdx;
	node->name = 0;
	node->target = 0;
	node->target2 = 0;
	node->script_linkname = 0;
	node->script_noteworthy = 0;
	node->flags = 0;
	node->speed = -1.0f;
	node->lookAhead = -1.0f;
	node->radius = -1.0f;
	node->tension = -1.0f;
	node->origin.x = node->origin.y = node->origin.z = 0.0f;
	node->splineNode.dir.x = node->splineNode.dir.y = node->splineNode.dir.z = 0.0f;
	node->angles = s_invalidAngles;
	node->splineNode.nextIdx = -1;
	node->splineNode.prevIdx = -1;
	node->splineNode.length = 0.0f;
	node->splineNode.t = 0.0f;
}

// 00661330  game/g_vehicle_path.cpp:3701 (1403259B0)
void SP_info_vehicle_node(const SpawnVar &spawnVar, int rotated, int radiantLiveUpdate)
{
	if (s_numNodes >= MAX_VEHICLE_NODES)
		Com_Error(ERR_DROP, "\x15Hit max vehicle path node count [%d]\n", MAX_VEHICLE_NODES);
	vehicle_node_t *node = &s_nodes[s_numNodes];
	VP_InitNode(node, s_numNodes);
	++s_numNodes;
	bool setScriptVariable = Dvar_GetInt(g_connectpaths) == 0;
	for (int i = 0; i < spawnVar.numSpawnVars; ++i)
		VP_ParseField(spawnVar.spawnVars[i][0], spawnVar.spawnVars[i][1], node, setScriptVariable);
	if (rotated)
		node->flags |= VNF_ROTATED;
	if (!node->name && !radiantLiveUpdate && !(node->flags & VNF_PATH_NODE))
	{
		Com_Error(ERR_DROP, "\x15Vehicle spline path node( %f, %f, %f ) found with no name\n", node->origin.x,
		          node->origin.y, node->origin.z);
	}
	if (node->speed >= 0.0f)
	{
		node->flags |= VNF_HAS_SPEED;
		node->speed *= 17.6f;  // from miles an hour
	}
	if (!(node->lookAhead < 0.0f))
		node->flags |= VNF_HAS_LOOKAHEAD;
	if (!(node->radius < 0.0f))
		node->flags |= VNF_HAS_RADIUS;
	if (!(node->tension < 0.0f))
		node->flags |= VNF_HAS_TENSION;
}

static unsigned short NodeString(const vehicle_node_t *node, const vn_field_t &field)  // name made up
{
	return *reinterpret_cast<const unsigned short *>(reinterpret_cast<const unsigned char *>(node) + field.ofs);
}
static void AddVehicleNode(const vehicle_node_t *node)  // name made up: Scr_AddEntityNum of one, inlined
{
	Scr_AddObject(SCRIPTINSTANCE_SERVER, Scr_GetEntityId(SCRIPTINSTANCE_SERVER, node->index, CLASS_NUM_VEHICLENODE,
	                                                     Com_LocalClients_GetPrimary()));
}

// 006616B0  game/g_vehicle_path.cpp:4030 (140325FC0): the one node whose key is the name
void GScr_GetVehicleNode()
{
	unsigned int name = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	const char *key = Scr_GetString(SCRIPTINSTANCE_SERVER, 1);
	int offset = Scr_GetOffset(SCRIPTINSTANCE_SERVER, CLASS_NUM_VEHICLENODE, key);
	if (offset < 0)
		return;
	if (vn_fields[offset].type != F_STRING)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "key is not internally a string");
	const vehicle_node_t *found = nullptr;
	for (short i = 0; i < s_numNodes; ++i)
	{
		unsigned int value = NodeString(&s_nodes[i], vn_fields[offset]);
		if (!value || value != name)
			continue;
		if (found)
			SCR_ERROR("GetVehicleNode used with more than one node");
		found = &s_nodes[i];
	}
	if (found)
		AddVehicleNode(found);
}

// 006617B0  game/g_vehicle_path.cpp:4092 (140326120): every node whose key is the name
void GScr_GetVehicleNodeArray()
{
	unsigned int name = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	const char *key = Scr_GetString(SCRIPTINSTANCE_SERVER, 1);
	int offset = Scr_GetOffset(SCRIPTINSTANCE_SERVER, CLASS_NUM_VEHICLENODE, key);
	if (offset < 0)
		return;
	if (vn_fields[offset].type != F_STRING)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "key is not internally a string");
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	for (int i = 0; i < s_numNodes; ++i)
	{
		unsigned int value = NodeString(&s_nodes[i], vn_fields[offset]);
		if (value && value == name)
		{
			AddVehicleNode(&s_nodes[i]);
			Scr_AddArray(SCRIPTINSTANCE_SERVER);
		}
	}
}

// 006618A0  game/g_vehicle_path.cpp:4148 (140326240)
void GScr_GetAllVehicleNodes()
{
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	for (short i = 0; i < s_numNodes; ++i)
	{
		AddVehicleNode(&s_nodes[i]);
		Scr_AddArray(SCRIPTINSTANCE_SERVER);
	}
}

// 006618F0  game/g_vehicle_path.cpp:4175 (1403262C0): the seconds a vehicle takes from one node to another, or to the
// path's end, by driving it there in the server's frames
void GScr_GetTimeFromVehicleNodeToNode()
{
	vehicle_pathpos_t pathPos;
	pathPos.customPath = nullptr;
	pathPos.aiPath = nullptr;
	int frames = 0;
	short start = GScr_GetVehicleNodeIndex(0);
	short end = Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1 ? GScr_GetVehicleNodeIndex(1) : -1;
	G_VehInitPathPos(&pathPos);
	G_VehSetUpPathPos(&pathPos, start);
	while (++frames, pathPos.nodeIdx != end)
	{
		G_VehUpdatePathPos(&pathPos);
		if (pathPos.endOfPath || frames > 100000)
			break;
	}
	VariableValue *top = IncInParam(SCRIPTINSTANCE_SERVER);
	top->type = VAR_FLOAT;
	top->u.floatValue = static_cast<float>(frames) * 0.05f;
}

// 006619C0  game/g_vehicle_path.cpp:4246 (140326430)
void GScr_SetVehicleNodeEnabled()
{
	short nodeIdx = GScr_GetVehicleNodeIndex(0);
	int enabled = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (nodeIdx < 0 || nodeIdx >= s_numNodes)
		SCR_ERROR("Invalid vehicle node passed into SetVehicleNodeEnabled");
	if (!(s_nodes[nodeIdx].flags & VNF_PATH_NODE))
		SCR_ERROR("SetVehicleNodeEnabled must be called on a vehicle path node with the path node flag enabled");
	if (enabled)
		s_nodes[nodeIdx].flags &= ~VNF_DISABLED;
	else
		s_nodes[nodeIdx].flags |= VNF_DISABLED;
}

// 00663C20  game/g_vehicle_path.cpp:4283 (140326530): the server also draws the track
void GScr_CreateTrack()
{
	g_liveUpdateTrackNodeIdx = GScr_GetVehicleNodeIndex(0);
}
#endif
