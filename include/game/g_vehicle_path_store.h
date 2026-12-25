// game/g_vehicle_path.cpp, Store build: the nodes vehicles' paths go by.
#pragma once
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "game/script_fields_store.h"
#include "game_mp/g_spawn_mp_store.h"

enum
{
	MAX_VEHICLE_NODES = 2000,
	CLASS_NUM_VEHICLENODE = 3,  // scr_entref_t.classnum of one
	PT_SPLINE = 1,              // vehicle_pathpos_t.path_type (path_type_e)

	// vehicle_node_t.flags; descriptive
	VNF_PATH_NODE = 0x2,        // a node of a path found, not of a spline
	VNF_ROTATED = 0x10000,
	VNF_HAS_SPEED = 0x20000,
	VNF_HAS_LOOKAHEAD = 0x40000,
	VNF_HAS_RADIUS = 0x80000,
	VNF_DISABLED = 0x100000,
	VNF_HAS_TENSION = 0x200000,
};

struct vehicle_node_t
{
	unsigned short name;  // script strings
	unsigned short target;
	unsigned short target2;
	unsigned short script_linkname;
	unsigned short script_noteworthy;
	short index;
	int flags;
	float speed;
	float lookAhead;
	vec3_t origin;
	vec3_t angles;
	float radius;
	float tension;
	struct
	{
		short nextIdx;
		short prevIdx;
		float length;
		vec3_t dir;
		float t;
	} splineNode;
};
static_assert(sizeof(vehicle_node_t) == 0x50 && __builtin_offsetof(vehicle_node_t, splineNode) == 0x38, "vehicle_node_t");
extern vehicle_node_t s_nodes[MAX_VEHICLE_NODES];
extern short s_numNodes;

struct vn_field_t
{
	const char *name;
	unsigned int constId;
	int ofs;
	int size;
	int type;  // fieldtype_t
	bool writable;
};
static_assert(sizeof(vn_field_t) == 0x20, "vn_field_t");
extern vn_field_t vn_fields[];

void G_VehSetUpPathPos(vehicle_pathpos_t *vpp, short nodeIdx);
int Scr_GetOffset(scriptInstance_t inst, unsigned int classnum, const char *name);

// 00661520  game/g_vehicle_path.cpp:3940 (inlined): the node argument `index` is, -1 after the error
inline short GScr_GetVehicleNodeIndex(unsigned int index)
{
	scr_entref_t entref = Scr_GetEntityRef(SCRIPTINSTANCE_SERVER, index);
	if (entref.classnum == CLASS_NUM_VEHICLENODE)
		return static_cast<short>(entref.entnum);
	Scr_ParamError(SCRIPTINSTANCE_SERVER, index, "Not a vehicle node");
	return -1;
}
#endif
