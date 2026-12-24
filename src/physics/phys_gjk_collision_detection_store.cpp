// physics/phys_gjk_collision_detection.cpp and phys_gjk_cache_system.h (CoDMPServer_PC), Store builds: keeping a
// movement's collision queries. All inlined into bg_slidemove.cpp's gjkcc_prolog and gjkcc_epilog in the Store.
#ifdef T6_STORE
#define T6_SOURCE "physics/phys_gjk_collision_detection.cpp"

#include "physics/phys_gjkcc_store.h"
#include "t6_static.h"

T6_STATIC const phys_vec3 CACHED_QUERY_RESIZE_EXTRA T6_AT("", "CACHED_QUERY_RESIZE_EXTRA");  // 10 each way

// phys_transient_allocator::capture_state, inlined. The original copies the whole structure, four bytes of padding that
// it never set with it.
static void CaptureState(const phys_transient_allocator &allocator, phys_transient_allocator::allocator_state &state)
{
	state.m_first_block = allocator.m_first_block;
	state.m_cur = allocator.m_cur;
	state.m_end = allocator.m_end;
	state.m_total_memory_allocated = allocator.m_total_memory_allocated;
}

// 00953F70  phys_gjk_cache_system.h:389: drops the pairs that were not tested since the last time
void phys_heap_gjk_cache_system_avl_tree::update_cache()
{
	phys_gjk_cache_info_internal **link = &m_list_head;
	while (phys_gjk_cache_info_internal *info = *link)
	{
		if (info->m_flags & phys_gjk_cache_info::FLAG_WAS_TOUCHED)
		{
			link = &info->m_next_gjk_ci;
			info->m_flags &= ~phys_gjk_cache_info::FLAG_WAS_TOUCHED;
		}
		else
		{
			*link = info->m_next_gjk_ci;
			m_search_tree.remove(info->m_key);
			--m_count;
			PMM_FREE(info, sizeof(*info), 16);
		}
	}
}

// 007EA010  phys_gjk_collision_detection.cpp:1176: gathers what the last movement's queries would touch from here
void gjk_query_output::cached_query_prolog(bool is_server_thread, colgeom_visitor_inlined_t<300> *proximity_data,
                                           int proximity_mask, const vec3_t &start_origin)
{
	const vec3_t start = start_origin;
	if (m_accum_query_info.m_query_contents)
	{
		const phys_vec3 &mn = m_accum_query_info.m_query_aabb_min;
		const phys_vec3 &mx = m_accum_query_info.m_query_aabb_max;
		m_cached_query_info.m_query_aabb_min.x = start.x + mn.x - CACHED_QUERY_RESIZE_EXTRA.x;
		m_cached_query_info.m_query_aabb_min.y = start.y + mn.y - CACHED_QUERY_RESIZE_EXTRA.y;
		m_cached_query_info.m_query_aabb_min.z = start.z + mn.z - CACHED_QUERY_RESIZE_EXTRA.z;
		m_cached_query_info.m_query_aabb_max.x = start.x + mx.x + CACHED_QUERY_RESIZE_EXTRA.x;
		m_cached_query_info.m_query_aabb_max.y = start.y + mx.y + CACHED_QUERY_RESIZE_EXTRA.y;
		m_cached_query_info.m_query_aabb_max.z = start.z + mx.z + CACHED_QUERY_RESIZE_EXTRA.z;
		m_cached_query_info.m_query_contents = m_accum_query_info.m_query_contents;
		m_cached_query_info.m_query_flags = m_accum_query_info.m_query_flags;
		cached_query_resize(is_server_thread, proximity_data, proximity_mask);
	}
	// accum_query_reset
	m_accum_start_origin.x = start.x;
	m_accum_start_origin.y = start.y;
	m_accum_start_origin.z = start.z;
	m_accum_query_info.m_query_contents = 0;
	m_accum_query_info.m_query_flags = 0;
	CaptureState(m_allocator, m_allocator_state);
}

// 007EA250  phys_gjk_collision_detection.cpp:1196: keeps the box the queries asked for, seen from where it started
void gjk_query_output::cached_query_epilog()
{
	m_accum_query_info.m_query_aabb_min.x -= m_accum_start_origin.x;
	m_accum_query_info.m_query_aabb_min.y -= m_accum_start_origin.y;
	m_accum_query_info.m_query_aabb_min.z -= m_accum_start_origin.z;
	m_accum_query_info.m_query_aabb_max.x -= m_accum_start_origin.x;
	m_accum_query_info.m_query_aabb_max.y -= m_accum_start_origin.y;
	m_accum_query_info.m_query_aabb_max.z -= m_accum_start_origin.z;
	reset_cache();
	CaptureState(m_allocator, m_allocator_state);
}
#endif
