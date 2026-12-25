// cgame/cg_scr_main.cpp, Store build: the client scripts' two commands of static models (on their own for the renderer's
// headers). Each comment gives the server's address and line and the Store MP's address.
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

enum scriptInstance_t : int;
int Scr_GetInt(scriptInstance_t inst, unsigned int index);
static const scriptInstance_t SCRIPTINSTANCE_CLIENT = static_cast<scriptInstance_t>(1);

// name made up: the static model's sign of its cull distance hides it
static float *StaticModelCullDist(unsigned int smodelIndex)
{
	return &store_world->dpvs.smodelDrawInsts[smodelIndex].cullDist;
}
// 00492430  cgame/cg_scr_main.cpp:6534 (140136A60; HideStaticModel inlined)
void CScr_HideStaticModel()
{
	float *cullDist = StaticModelCullDist(Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0));
	*cullDist = -__builtin_fabsf(*cullDist);
}
// 00492450  cgame/cg_scr_main.cpp:6551 (140136AB0; ShowStaticModel inlined)
void CScr_UnhideStaticModel()
{
	float *cullDist = StaticModelCullDist(Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0));
	*cullDist = __builtin_fabsf(*cullDist);
}
#endif
