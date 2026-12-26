// qcommon/cm_trace.cpp (CoDMPServer_PC: cm_trace.obj), Store builds.
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include "bgame/bg_collision_store.h"
#include "demo/demo.h"
#include <math.h>

void CM_TransformedBoxTrace(trace_t *trace, const vec3_t &start, const vec3_t &end, const vec3_t &mins,
                            const vec3_t &maxs, unsigned __int64 model, int mask, const vec3_t &origin,
                            const vec3_t &angles);

// 006AEBD0  cm_trace.cpp:4257 (14038F000). Trace down through each patch, keeping the closest
// intersection above or below pt. Equal distances keep the first patch.
bool CM_GetHeliHeight(const vec3_t &pt, float checkdist, float *result, bool checkDisabledPatches)
{
	const vec3_t top = {{pt.x, pt.y, pt.z + checkdist}};
	const vec3_t bottom = {{pt.x, pt.y, pt.z - checkdist}};
	float best = 3.402823466e+38f;
	bool found = false;
	for (int i = 0; i < num_heli_height_lock_patches; ++i)
	{
		const auto &patch = heli_height_lock_patches[i];
		if (!checkDisabledPatches && !patch.enabled)
			continue;
		trace_t trace = {};
		trace.fraction = 1.0f;
		trace.boneIndex = 0xFE;
		CM_TransformedBoxTrace(&trace, top, bottom, vec3_origin, vec3_origin, patch.brushmodel, -1,
		                       patch.origin, vec3_origin);
		if (trace.fraction != 1.0f)
		{
			const float z = (bottom.z - top.z) * trace.fraction + top.z;
			const float distance = fabsf(z - pt.z);
			if (distance < best)
			{
				*result = z;
				found = true;
				best = distance;
			}
		}
	}
	return found;
}
#endif
