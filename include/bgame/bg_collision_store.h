// What the player's and the vehicles' movement hand to the collision code and get back (CoDMPServer_PC's names),
// Store x64 layout; only the fields reconstructed code uses.
#pragma once
#include "qcommon/qcommon.h"
#include "universal/q_shared.h"

struct trace_t
{
	alignas(16) float normal[4];  // hybrid_vector
	float fraction;               // 1 when nothing was hit
	int sflags;
	int cflags;
	int hitType;                  // TraceHitType
	unsigned short hitId;
	unsigned short modelIndex;
	unsigned short partName;
	unsigned short boneIndex;
	unsigned short partGroup;
	bool allsolid;
	bool startsolid;
	bool walkable;
	const void *staticModel;      // cStaticModel_s
	int hitPartition;
};
static_assert(sizeof(trace_t) == 0x40, "trace_t (Store)");
static_assert(__builtin_offsetof(trace_t, allsolid) == 0x2A, "trace_t.allsolid");                // 1406403F0
static_assert(__builtin_offsetof(trace_t, walkable) == 0x2C, "trace_t.walkable");                // 140640407

struct col_prim_t
{
	int type;
	const void *prim;  // CollisionAabbTree or cbrush_t, by type
};
static_assert(sizeof(col_prim_t) == 0x10, "col_prim_t (Store)");

struct col_context_t
{
	int mask;
	const col_prim_t *prims;
	int nprims;
	void *ignoreEntParams;  // IgnoreEntParams
	int passEntityNum0;
	int passEntityNum1;
	int staticmodels;
	int locational;
	unsigned char *priorityMap;
	int (*collide_entity_func)(int entityNum);

	col_context_t()
		: mask(0), prims(nullptr), nprims(0), ignoreEntParams(nullptr), passEntityNum0(0x3FF), passEntityNum1(0x3FF),
		  staticmodels(0), locational(0), priorityMap(nullptr), collide_entity_func(nullptr)
	{
	}
};
static_assert(sizeof(col_context_t) == 0x40, "col_context_t (Store)");
static_assert(__builtin_offsetof(col_context_t, passEntityNum0) == 0x20, "col_context_t.passEntityNum0");

// physics/: what a box swept through the world may touch, kept from one trace to the next and gathered again only
// when a trace leaves the box it was gathered for. Its virtual functions are only declared here: the exe's own run.
struct colgeom_visitor_t
{
	virtual void destroy(unsigned int flags) = 0;  // the scalar deleting destructor
	virtual void prolog() = 0;
	virtual void epilog() = 0;
	virtual void visit_partition(const void *tree) = 0;
	virtual void visit_brush(const void *brush) = 0;
	// the box, the contents wanted, and how far to go beyond the box when it is gathered again
	virtual void update(const vec3_t &mn, const vec3_t &mx, int mask, const vec3_t &expand) = 0;

	alignas(16) unsigned char unknown10[0x80 - 0x10];  // m_mn .. m_threadInfo
};

template <int CAPACITY>
class colgeom_visitor_inlined_t : public colgeom_visitor_t
{
public:
	int nprims;
	bool overflow;
	col_prim_t prims[CAPACITY];

	using colgeom_visitor_t::update;
	void update(const vec3_t &start, const vec3_t &end, const vec3_t &mins, const vec3_t &maxs, int mask);
};
static_assert(sizeof(colgeom_visitor_inlined_t<300>) == 0x1350, "colgeom_visitor_inlined_t<300> (Store)");
