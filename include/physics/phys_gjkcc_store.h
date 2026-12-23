// physics/ and bgame/bg_slidemove.cpp: the collision geometry a character's movement gathers and keeps from one
// command to the next (CoDMPServer_PC's types), Store x64 layout; only the parts reconstructed code uses.
#pragma once
#include "bgame/bg_collision_store.h"

struct phys_vec3
{
	float x, y, z, w;
};

template <class KEY, class T, class ACCESSOR>
class phys_inplace_avl_tree
{
public:
	T *m_tree_root;

	void remove(const KEY &key);
};

template <class T>
struct phys_inplace_avl_tree_node
{
	T *m_left;
	T *m_right;
	int m_balance;
};

class phys_gjk_geom_id_pair_key
{
public:
	unsigned int m_id1;
	unsigned int m_id2;
};

// Where two shapes' last test ended, to start the next one from
class phys_gjk_cache_info
{
public:
	enum
	{
		FLAG_WAS_TOUCHED = 1,  // used since the last update_cache (name after get_flag_was_touched)
	};
	alignas(16) unsigned char unknown0[0x74];  // m_support_dir .. m_support_count
	phys_gjk_geom_id_pair_key m_key;
	unsigned int m_flags;
};

class phys_heap_gjk_cache_system_avl_tree
{
public:
	struct phys_gjk_cache_info_internal : phys_gjk_cache_info
	{
		struct avl_tree_accessor
		{
		};
		phys_inplace_avl_tree_node<phys_gjk_cache_info_internal> m_avl_tree_node;
		phys_gjk_cache_info_internal *m_next_gjk_ci;
	};
	int m_count;  // of m_list_phys_gjk_cache_info_internal, an allocator
	phys_inplace_avl_tree<phys_gjk_geom_id_pair_key, phys_gjk_cache_info_internal, phys_gjk_cache_info_internal::avl_tree_accessor>
		m_search_tree;
	int m_max_num_gjk_ci;
	phys_gjk_cache_info_internal *m_list_head;

	void update_cache();
};
static_assert(sizeof(phys_heap_gjk_cache_system_avl_tree::phys_gjk_cache_info_internal) == 0xA0, "phys_gjk_cache_info_internal (Store)");
static_assert(sizeof(phys_heap_gjk_cache_system_avl_tree) == 0x20, "phys_heap_gjk_cache_system_avl_tree (Store)");

class phys_transient_allocator
{
public:
	struct allocator_state
	{
		void *m_first_block;
		char *m_cur;
		char *m_end;
		unsigned int m_total_memory_allocated;
	};
	void *m_first_block;
	char *m_cur;
	char *m_end;
	unsigned int m_total_memory_allocated;
	int m_mutex;
	void *m_slot_pool;
};

struct cached_query_info_t
{
	alignas(16) phys_vec3 m_query_aabb_min;
	alignas(16) phys_vec3 m_query_aabb_max;
	int m_query_contents;  // 0: nothing asked yet
	unsigned int m_query_flags;
};

// What a movement may touch: gathered at its start for the box the last one asked for, a little larger
struct gjk_query_output
{
	alignas(16) unsigned char unknown0[0x90];  // the vftable, m_query_aabb_min .. m_bpei_database
	phys_transient_allocator m_allocator;
	phys_transient_allocator::allocator_state m_allocator_state;
	unsigned char unknownD8[0x110 - 0xD8];     // m_ent_count .. m_dent_query_visitor_count
	cached_query_info_t m_cached_query_info;
	alignas(16) phys_vec3 m_accum_start_origin;
	cached_query_info_t m_accum_query_info;    // what the queries since the start asked for, together
	int m_total_query_count;
	int m_total_cached_query_count;

	void cached_query_prolog(bool is_server_thread, colgeom_visitor_inlined_t<300> *proximity_data, int proximity_mask,
	                         const vec3_t &start_origin);
	void cached_query_epilog();
	void cached_query_resize(bool is_server_thread, colgeom_visitor_inlined_t<300> *proximity_data, int proximity_mask);

private:
	void reset_cache();
};
static_assert(__builtin_offsetof(gjk_query_output, m_allocator_state) == 0xB8, "gjk_query_output.m_allocator_state (Store)");
static_assert(__builtin_offsetof(gjk_query_output, m_cached_query_info) == 0x110, "gjk_query_output.m_cached_query_info (Store)");
static_assert(sizeof(gjk_query_output) == 0x190, "gjk_query_output (Store)");

// One character's
struct gjkcc_info
{
	alignas(16) unsigned char unknown0[0x78];  // m_cg_to_world_xform .. m_maxs
	phys_heap_gjk_cache_system_avl_tree m_gjk_cache;
	gjk_query_output m_gjk_query_output;
	volatile long m_active;                    // a lock: between a prolog and its epilog
	bool m_is_server_thread;
	void *m_cg_;                               // gjk_base_t
	vec3_t m_last_origin;
};
static_assert(__builtin_offsetof(gjkcc_info, m_gjk_query_output) == 0xA0, "gjkcc_info.m_gjk_query_output (Store)");
static_assert(__builtin_offsetof(gjkcc_info, m_last_origin) == 0x240, "gjkcc_info.m_last_origin (Store)");
static_assert(sizeof(gjkcc_info) == 0x250, "gjkcc_info (Store)");  // 140630CB0 allocates it

struct generic_avl_map_node_t
{
	void *m_data;
	unsigned int m_avl_key;
	phys_inplace_avl_tree_node<generic_avl_map_node_t> m_avl_node_info;
};
static_assert(__builtin_offsetof(generic_avl_map_node_t, m_avl_node_info) == 0x10, "generic_avl_map_node_t (Store)");

struct gjkcc_info_database_t
{
	phys_inplace_avl_tree<unsigned int, generic_avl_map_node_t, generic_avl_map_node_t> m_map;
	volatile long m_token;  // a lock
	int m_gcci_count;
	bool m_is_server_thread;
};

void PMM_FREE(void *ptr, unsigned int size, unsigned int alignment);
generic_avl_map_node_t *generic_avl_map_add(phys_inplace_avl_tree<unsigned int, generic_avl_map_node_t, generic_avl_map_node_t> *map,
                                            void *data, unsigned int key);
