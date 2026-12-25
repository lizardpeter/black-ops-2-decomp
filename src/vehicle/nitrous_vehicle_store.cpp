// vehicle/nitrous_vehicle.cpp, Store build: the vehicles the physics library drives. Each comment gives the server's
// address and the Store MP's.
#define T6_SOURCE "vehicle/nitrous_vehicle.cpp"
#ifdef T6_STORE
#include "bgame/bg_vehicle_store.h"
#include "game/g_script_args_store.h"
#include "physics/phys_objects_store.h"

#include "t6_static.h"

#include <math.h>

// minspec_mutex, the physics library's lock (inlined)
static void Lock(volatile int *mutex)
{
	int expected;
	do
		expected = 0;
	while (!__atomic_compare_exchange_n(mutex, &expected, 1, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST));
}
static void Unlock(volatile int *mutex)
{
	int expected = 1;
	__atomic_compare_exchange_n(mutex, &expected, 0, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

static void SetVector(phys_vec3 &to, float x, float y, float z)  // name made up; the fourth number is left as it was
{
	to.x = x;
	to.y = y;
	to.z = z;
}
static void SetMat(phys_mat44 &to, const phys_mat44 &from)  // name made up
{
	SetVector(to.x, from.x.x, from.x.y, from.x.z);
	SetVector(to.y, from.y.x, from.y.y, from.y.z);
	SetVector(to.z, from.z.x, from.z.y, from.z.z);
	SetVector(to.w, from.w.x, from.w.y, from.w.z);
}

// 007CEA00  vehicle/nitrous_vehicle.cpp:328 (1404BF440): takes the vehicle's body away
void NitrousVehicle::pause_physics(bool shutdown)
{
	Lock(&m_mutex);
	if (!(m_flags & NITROUS_PAUSED))
	{
		PhysPrint("Pause vehicle 0x%X, user data 0x%X\n", this, m_phys_user_data);
		if (!shutdown)
		{
			SetMat(m_mat, m_phys_user_data->m2w);  // Phys_ObjGetPosition
			for (int i = 0; i < 6; ++i)            // remove_wheels
				m_wheels[i] = nullptr;
			if (m_orientation_constraint)
				phys_sys::destroy(m_orientation_constraint);
			m_orientation_constraint = nullptr;
		}
		if (m_vpc)
		{
			phys_sys::destroy(m_vpc->m_urb);  // path_constraint_destroy
			m_vpc = nullptr;
		}
		m_flags |= NITROUS_PAUSED;
		Phys_ObjDestroy(m_phys_user_data);
		m_phys_user_data = nullptr;
		m_forward_vel = 0.0f;
	}
	Unlock(&m_mutex);
}

// 007CD6F0  vehicle/nitrous_vehicle.cpp:775 (1404C0810): a tank stops when a tread is gone, and that side's wheels are half
// as big
void NitrousVehicle::destructible_damage(const char *notifyLabel, int)
{
	T6_STATIC unsigned int s_tankWheelJnts[6]
		T6_AT("NitrousVehicle::destructible_damage", "s_tankWheelJnts");
	if (!notifyLabel)
		return;
	if (!s_tankWheelJnts[0])
	{
		s_tankWheelJnts[0] = scr_const.tag_wheel_front_left;
		s_tankWheelJnts[1] = scr_const.tag_wheel_middle_left;
		s_tankWheelJnts[2] = scr_const.tag_wheel_back_left;
		s_tankWheelJnts[3] = scr_const.tag_wheel_front_right;
		s_tankWheelJnts[4] = scr_const.tag_wheel_middle_right;
		s_tankWheelJnts[5] = scr_const.tag_wheel_back_right;
	}
	int i = 0;
	int max = -1;
	if (!I_strcmp(notifyLabel, "left_tread_destroyed"))
	{
		i = 0;
		max = 3;
		m_speed_scale = 0.0f;
	}
	else if (!I_strcmp(notifyLabel, "right_tread_destroyed"))
	{
		i = 3;
		max = 6;
		m_speed_scale = 0.0f;
	}
	if (m_speed_scale < 0.0f)
		m_speed_scale = 1.0f;
	const unsigned short *wheelTags[6] = {  // s_wheelTags
		&scr_const.tag_wheel_front_left, &scr_const.tag_wheel_front_right, &scr_const.tag_wheel_back_left,
		&scr_const.tag_wheel_back_right, &scr_const.tag_wheel_middle_left, &scr_const.tag_wheel_middle_right,
	};
	for (; i < max; ++i)
	{
		for (int wheel = 0; wheel < 6; ++wheel)
		{
			if (s_tankWheelJnts[i] == *wheelTags[wheel])
				m_wheels[wheel]->m_wheel_radius = m_parameter->m_wheel_radius * 0.5f;
		}
	}
}

// 007CF0E0  vehicle/nitrous_vehicle.cpp:843 (1404C0A70)
void NitrousVehicle::_update_orientation_constraint()
{
	bool active = (m_flags & (NITROUS_ON_PATH | NITROUS_PLAYER | 4) && !(m_flags & 0x200)) || m_flags & NITROUS_ON_PATH_RAIL;
	bool noCorrection = false;
	if (!m_num_colliding_wheels && !m_phys_user_data->body->m_contact_count && m_vehicle_def->cameraMode != 4)
	{
		noCorrection = true;
		if (m_vehicle_def->type == 4)  // a boat
			noCorrection = m_phys_user_data->underwater > 0;
	}
	if (m_parameter->m_drive_on_walls)
	{
		active = m_num_colliding_wheels == 0;
		noCorrection = !active;
	}
	m_orientation_constraint->m_active = active;
	m_orientation_constraint->m_no_orientation_correction = noCorrection;
	if (fabsf(m_forward_vel) > m_parameter->m_peel_out_max_speed && m_flags & NITROUS_PLAYER)
		m_orientation_constraint->m_torque_resistance_yaw_max_collision_speed = m_parameter->m_speed_max;
	else
		m_orientation_constraint->m_torque_resistance_yaw_max_collision_speed = 0.0f;
	if (m_flags & NITROUS_NO_UPRIGHT)
	{
		m_orientation_constraint->m_active = false;
		m_orientation_constraint->m_torque_resistance_pitch_roll = 0.0f;
		m_orientation_constraint->m_torque_resistance_yaw = 0.0f;
		m_orientation_constraint->m_upright_strength = 0.0f;
		m_orientation_constraint->m_no_orientation_correction = true;
		for (int i = 0; i < 6; ++i)
		{
			if (m_wheels[i])
			{
				m_wheels[i]->m_roll_stability_factor = 0.0f;
				m_wheels[i]->m_pitch_stability_factor = 0.0f;
			}
		}
	}
}

// 007D3F70  vehicle/nitrous_vehicle_constraint.cpp:99 (inlined): holds the body to a path, at first to where it is
static rigid_body_constraint_custom_path *path_constraint_create(rigid_body *rb)
{
	user_rigid_body *urb = phys_sys::create_user_rigid_body(1);
	urb->set(nullptr);
	rigid_body_constraint_custom_path *vpc = phys_sys::create_rbc_custom_path(rb, urb, 1);
	SetVector(vpc->b1_r_loc, 0.0f, 0.0f, 0.0f);
	SetMat(vpc->m_path_mat, rb->m_mat);
	vpc->m_urb = urb;
	urb->set(&vpc->m_path_mat);
	vpc->m_timestamp = physGlob.timeLastUpdate;  // Phys_GetCurrentTime
	vpc->m_spring_scale = 1.0f;
	return vpc;
}

// 007D0130  vehicle/nitrous_vehicle.cpp:1471 (1404C1F60): attach_mode 0 lets the path hold the vehicle's body, any other lets
// the vehicle drive itself along it
void NitrousVehicle::start_path(int attach_mode)
{
	Phys_EnterPhysicsCriticalSection();
	int flags = m_flags & ~(4 | NITROUS_ON_PATH_RAIL | NITROUS_ON_PATH);
	if (attach_mode)
	{
		m_flags = flags | NITROUS_ON_PATH | 0x2000;
	}
	else
	{
		m_flags = flags | NITROUS_ON_PATH_RAIL;
		if (flags & NITROUS_PAUSED)
		{
			vec3_t origin = m_owner->currentOrigin;
			vec3_t axis[3];
			AnglesToAxis(m_owner->currentAngles, axis);
			SetVector(m_mat.x, axis[0].x, axis[0].y, axis[0].z);
			SetVector(m_mat.y, axis[1].x, axis[1].y, axis[1].z);
			SetVector(m_mat.z, axis[2].x, axis[2].y, axis[2].z);
			SetVector(m_mat.w, origin.x, origin.y, origin.z);
			SV_LinkEntity(m_owner);
		}
		else if (!m_vpc)
		{
			m_vpc = path_constraint_create(m_phys_user_data->body);
			for (int i = 0; i < 6; ++i)
			{
				if (m_wheels[i])
				{
					m_wheels[i]->m_fwd_fric_k = 0.01f;
					m_wheels[i]->m_side_fric_k = 0.01f;
				}
			}
		}
	}
	Phys_LeavePhysicsCriticalSection();
}
#endif
