// physics/ and the physics library (tl/physics): rigid bodies, what the game keeps of each and the constraints vehicles
// put on theirs (CoDMPServer_PC's types), Store x64 layout; only the parts reconstructed code uses.
#pragma once
#ifdef T6_STORE
#include "physics/phys_gjkcc_store.h"

class rigid_body
{
public:
	phys_vec3 m_last_position;
	phys_vec3 m_moved_vec;
	float m_smallest_lambda;
	unsigned char unknown24[0x30 - 0x24];
	phys_mat44 m_mat;
	phys_vec3 m_inv_inertia;
	phys_vec3 m_gravity_acc_vec;
	phys_vec3 m_t_vel;
	phys_vec3 m_a_vel;
	phys_vec3 m_last_t_vel;
	phys_vec3 m_last_a_vel;
	phys_vec3 m_force_sum;
	phys_vec3 m_torque_sum;
	float m_inv_mass;
	float m_max_avel;
	float m_max_delta_t;
	unsigned int m_flags;
	unsigned int m_tick;
	void *m_node;
	int m_constraint_count;
	int m_contact_count;
	int m_stable_min_contact_count;
	float m_stable_energy_time;
	float m_largest_vel_sq;
	float m_t_drag_coef;
	float m_a_drag_coef;
	void *m_userdata;
	unsigned char m_partition_node[0x1B0 - 0x138];
};
static_assert(sizeof(rigid_body) == 0x1B0 && __builtin_offsetof(rigid_body, m_contact_count) == 0x114, "rigid_body");
static_assert(__builtin_offsetof(rigid_body, m_flags) == 0xFC && __builtin_offsetof(rigid_body, m_t_drag_coef) == 0x124, "rigid_body");

// A body the game moves itself
class user_rigid_body : public rigid_body
{
public:
	const phys_mat44 *m_dictator;
	unsigned char unknown1B8[8];
	phys_mat44 m_dictator_mat;

	void set(const phys_mat44 *dictator);
};
static_assert(sizeof(user_rigid_body) == 0x200, "user_rigid_body");

// What finds the pairs of bodies that may touch
struct broad_phase_base
{
	enum
	{
		FLAG_INFO = 1,   // one shape's (descriptive; the server asserts is_bpi() and is_bpg())
		FLAG_GROUP = 2,  // several shapes'
	};
	phys_vec3 m_trace_aabb_min_whace;
	phys_vec3 m_trace_aabb_max_whace;
	phys_vec3 m_trace_translation;
	unsigned int m_flags;
	broad_phase_base *m_list_bpb_next;
	broad_phase_base *m_list_bpb_cluster_next;
	void *m_sap_node;
	void *m_user_data;
	unsigned int m_env_collision_flags;
	unsigned int m_my_collision_type_flags;
};
static_assert(sizeof(broad_phase_base) == 0x60 && __builtin_offsetof(broad_phase_base, m_env_collision_flags) == 0x58, "broad_phase_base");
struct broad_phase_group : broad_phase_base
{
	broad_phase_base *m_list_bpi_head;
	// ..: not read yet
};
static_assert(sizeof(broad_phase_group) == 0x70, "broad_phase_group");  // m_list_bpi_head is at 0x60

struct NitrousVehicle;
// What the game keeps for a body
struct PhysObjUserData
{
	rigid_body *body;
	NitrousVehicle *vehicle;
	void *m_gjk_geom_list[2];
	PhysObjUserData *m_next_link;
	phys_mat44 cg2rb;
	phys_mat44 m2w;
	broad_phase_base *m_bpb;
	vec3_t tvel;
	vec3_t avel;
	float friction;
	float bounce;
	int id;
	int underwater;
	int buoyancy;
	int timeBuoyant;
	int timeRipple;
	unsigned short trDuration;
	unsigned short refcount;
	float m_time_since_last_event;
	float m_time_since_last_reeval;
	int m_flags;
	unsigned char unknownFC[0x160 - 0xFC];  // mass .. hitinfo
};
static_assert(sizeof(PhysObjUserData) == 0x160 && __builtin_offsetof(PhysObjUserData, m_bpb) == 0xB0, "PhysObjUserData");
static_assert(__builtin_offsetof(PhysObjUserData, underwater) == 0xDC && __builtin_offsetof(PhysObjUserData, m_flags) == 0xF8, "PhysObjUserData");

// What holds two bodies to each other
class rigid_body_constraint
{
public:
	rigid_body *b1;
	rigid_body *b2;
	rigid_body_constraint *m_next;
};
class rigid_body_constraint_custom_orientation : public rigid_body_constraint
{
public:
	int m_ps_cache_list[5];
	bool m_active;
	bool m_no_orientation_correction;
	float m_torque_resistance_pitch_roll;
	float m_torque_resistance_yaw;
	float m_torque_resistance_yaw_max_collision_speed;
	float m_upright_strength;
};
static_assert(sizeof(rigid_body_constraint_custom_orientation) == 0x40, "rigid_body_constraint_custom_orientation");
class rigid_body_constraint_custom_path : public rigid_body_constraint
{
public:
	unsigned char unknown18[8];
	phys_mat44 m_path_mat;
	phys_vec3 b1_r_loc;
	user_rigid_body *m_urb;
	int m_timestamp;
	float m_spring_scale;
	int m_list_psc[4];
};
static_assert(sizeof(rigid_body_constraint_custom_path) == 0x90, "rigid_body_constraint_custom_path");  // m_urb is at 0x70

// The simulation; its functions have the server's names, of the physics library
class phys_sys
{
public:
	static user_rigid_body *create_user_rigid_body(int no_error);
	static rigid_body_constraint_custom_path *create_rbc_custom_path(rigid_body *const b1, rigid_body *const b2, int no_error);
	static void destroy(user_rigid_body *const urb);
	static void destroy(rigid_body_constraint_custom_orientation *const rbc);
};

// physics/phys_main.cpp
void Phys_EnterPhysicsCriticalSection();
void Phys_LeavePhysicsCriticalSection();
void Phys_ObjDestroy(PhysObjUserData *id);  // an int on the server
void Phys_BodyGrabSnapshotNitrous(PhysObjUserData &userData, float deltaT);
struct PhysGlob
{
	int timeLastUpdate;
	// ..: not read yet
};
extern PhysGlob physGlob;
void PhysPrint(const char *fmt, ...);
void phys_full_multiply_mat(phys_mat44 &dest, const phys_mat44 &left, const phys_mat44 &right);
void *PMM_ALLOC(unsigned int size, unsigned int alignment);
#endif
