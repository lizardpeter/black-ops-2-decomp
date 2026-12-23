// physics/phys_main.cpp (CoDMPServer_PC: phys_main.obj), Store builds: the world's pieces near a box, gathered once
// for many traces.
#ifdef T6_STORE

#include "bgame/bg_collision_store.h"

// 007EBEE0  physics/phys_main.cpp:169 (140541020): makes sure what a box swept from start to end may touch is held
template <int CAPACITY>
void colgeom_visitor_inlined_t<CAPACITY>::update(const vec3_t &start, const vec3_t &end, const vec3_t &mins,
                                                 const vec3_t &maxs, int mask)
{
	const float fFudge = 1.0f;
	const vec3_t expand = {{70.0f, 70.0f, 20.0f}};  // how far beyond it to gather, when that isn't held yet
	vec3_t mn, mx;
	for (int i = 0; i < 3; ++i)
	{
		const float center = (maxs[i] + mins[i]) * 0.5f;
		const float half = maxs[i] - center;
		const float from = center + start[i];
		const float to = center + end[i];
		mn[i] = (to < from ? to : from) - half - fFudge;
		mx[i] = (to > from ? to : from) + half + fFudge;
	}
	update(mn, mx, mask, expand);
}
template void colgeom_visitor_inlined_t<300>::update(const vec3_t &start, const vec3_t &end, const vec3_t &mins,
                                                     const vec3_t &maxs, int mask);
#endif
