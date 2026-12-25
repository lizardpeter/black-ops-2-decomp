// cgame/cg_event.cpp, Store build. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "EffectsCore/fx_system_store.h"
#include "cgame/cg_script_store.h"

int DObjGetBoneIndex(const DObj *obj, unsigned int name, unsigned char *index, int modelNum);

// 0044EEC0  cgame/cg_event.cpp:647 (1400EB590; CG_GetBoneIndex and FX_PlayBoltedEffect inlined)
unsigned int CG_PlayBoltedEffect(LocalClientNum_t localClientNum, const FxEffectDef *fxDef, int dobjHandle, unsigned int boneName)
{
	int fxBoneIndex = FX_NO_BONE;
	if (boneName)
	{
		unsigned char boneIndex = 0xFE;  // where the search starts; none
		const DObj *obj = Com_GetClientDObj(dobjHandle, localClientNum);
		if (obj && DObjGetBoneIndex(obj, boneName, &boneIndex, -1))
			fxBoneIndex = boneIndex;
	}
	const FxSystem *system = fx_systemPool;
	const unsigned int handle = FX_SpawnBoltedEffect(localClientNum, fxDef, cgArray->time, dobjHandle, fxBoneIndex);
	FX_EffectRemoveBaseRefByHandle(system, handle);
	return handle;
}
#endif
