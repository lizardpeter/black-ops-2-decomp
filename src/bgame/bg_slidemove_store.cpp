// bgame/bg_slidemove.cpp (CoDMPServer_PC: bg_slidemove.obj)
//
// What Pmove does before and after a character moves: finds the collision geometry kept for it, brings that up to date,
// and keeps what was used. Store builds.
#ifdef T6_STORE

#include "bgame/bg_pmove_store.h"
#include "physics/phys_gjkcc_store.h"
#include "t6_static.h"

T6_GLOBAL gjkcc_info_database_t g_gjkcc_info_server_database;
T6_GLOBAL gjkcc_info_database_t g_gjkcc_info_client_database;

extern "C" long _InterlockedCompareExchange(volatile long *destination, long exchange, long comparand);
#pragma intrinsic(_InterlockedCompareExchange)

// The Store's has a first argument in front of the server's, which it doesn't read (140630CB0)
gjkcc_info *create_gjkcc_info(const void *unused, const gjkcc_input_t &gjkcc_in, bool is_server_thread, const vec3_t &origin);

// gjkcc_info_database_t's and gjkcc_info's Lock and Unlock, inlined. Neither waits: the server asserts that the lock
// was free, the Store goes on without it.
static void Lock(volatile int *token)
{
	_InterlockedCompareExchange(reinterpret_cast<volatile long *>(token), 1, 0);
}

static void Unlock(volatile int *token)
{
	_InterlockedCompareExchange(reinterpret_cast<volatile long *>(token), 0, 1);
}

static generic_avl_map_node_t *FindNode(const gjkcc_info_database_t *database, unsigned int gjkcc_id)  // name made up
{
	generic_avl_map_node_t *node = database->m_map.m_tree_root;
	while (node && gjkcc_id != node->m_avl_key)
		node = gjkcc_id < node->m_avl_key ? node->m_avl_node_info.m_left : node->m_avl_node_info.m_right;
	return node;
}

// 0094EFC0  bg_slidemove.cpp:221 (140631190; a member of the database on the server, which its caller picks)
gjkcc_info *gjkcc_info_find(unsigned int gjkcc_id, bool is_server_thread)
{
	gjkcc_info_database_t *database = is_server_thread ? &g_gjkcc_info_server_database : &g_gjkcc_info_client_database;
	Lock(&database->m_token);
	auto *info = static_cast<gjkcc_info *>(FindNode(database, gjkcc_id)->m_data);  // it must be there
	Unlock(&database->m_token);
	return info;
}

// 00954B00  bg_slidemove.cpp:288 (140631230)
void gjkcc_prolog(gjkcc_input_t *gjkcc_in, const vec3_t *origin)
{
	// gjkcc_info_database_t::gjkcc_info_find_or_create, inlined
	gjkcc_info_database_t *database = gjkcc_in->is_server_thread ? &g_gjkcc_info_server_database : &g_gjkcc_info_client_database;
	Lock(&database->m_token);
	generic_avl_map_node_t *node = FindNode(database, gjkcc_in->gjkcc_id);
	if (!node)
	{
		gjkcc_info *created = create_gjkcc_info(nullptr, *gjkcc_in, database == &g_gjkcc_info_server_database, *origin);
		node = generic_avl_map_add(&database->m_map, created, gjkcc_in->gjkcc_id);
		++database->m_gcci_count;
	}
	auto *info = static_cast<gjkcc_info *>(node->m_data);
	Unlock(&database->m_token);

	Lock(&info->m_active);
	info->m_gjk_query_output.cached_query_prolog(gjkcc_in->is_server_thread,
	                                             reinterpret_cast<colgeom_visitor_inlined_t<300> *>(gjkcc_in->proximity_data),
	                                             gjkcc_in->proximity_mask, *origin);
}

// 009540B0  bg_slidemove.cpp:340 (1406314C0)
void gjkcc_epilog(gjkcc_input_t *gjkcc_in, const vec3_t *origin)
{
	gjkcc_info *info = gjkcc_info_find(gjkcc_in->gjkcc_id, gjkcc_in->is_server_thread);
	info->m_gjk_cache.update_cache();
	info->m_gjk_query_output.cached_query_epilog();
	info->m_last_origin = *origin;
	Unlock(&info->m_active);
}
#endif
