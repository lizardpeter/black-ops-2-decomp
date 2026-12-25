// EffectsCore/fx_draw.cpp and fx_marks.cpp, Store build: the effects' jobs for the worker threads. Each comment gives the
// server's address, file and line and the Store MP's address.
#ifdef T6_STORE
#include "bgame/bg_public.h"
#include "gfx_d3d/r_store_local.h"
#include "qcommon/qcommon.h"

#include <string.h>

struct FxDrawSpriteGeoCmd;
struct FxElemSetupCmd;
struct FxElemDef;
void FX_SMPDraw_MakeSpriteGeo(FxDrawSpriteGeoCmd *cmd);
void FX_ElemSetupWorker(FxElemSetupCmd *cmd);

struct FxSpatialFrame
{
	float quat[4];
	vec3_t origin;
};
struct FxAddMarkCmd
{
	LocalClientNum_t localClientNum;
	const FxElemDef *elemDef;
	FxSpatialFrame spatialFrame;
	int randomSeed;
	unsigned int markEntnum;
	bool markViewmodel;
	vec3_t viewOffset;
};
static_assert(sizeof(FxAddMarkCmd) == 0x48 && __builtin_offsetof(FxAddMarkCmd, viewOffset) == 0x38, "FxAddMarkCmd (Store)");
void FX_CreateImpactMarkInternal(LocalClientNum_t localClientNum, const FxElemDef *elemDef, const FxSpatialFrame *spatialFrame,
                                 int randomSeed, const vec3_t &viewOffset, unsigned int markEntnum, bool markViewmodel);

// universal/com_workercmds.cpp's jqCallbackPre and jqCallbackPost (inlined): a command of up to 0xD0 bytes is in the batch
// itself, a larger one in memory of its own, freed after it
static const jqWorkerCmd *BatchWorkerCmd(const jqBatch *batch)  // name made up
{
	const jqWorkerCmd *workerCmd;
	memcpy(&workerCmd, &batch->ParamData[0], sizeof(workerCmd));
	return workerCmd;
}
static void *jqCallbackPre(jqBatch *batch)
{
	return BatchWorkerCmd(batch)->dataSize > 0xD0 ? batch->Input : &batch->ParamData[3];
}
static void jqCallbackPost(jqBatch *batch)
{
	if (BatchWorkerCmd(batch)->dataSize > 0xD0)
		jqFreeBatchData(batch->Input);
}

// 005879C0  EffectsCore/fx_draw.cpp:4268 (14023D0E0)
int fx_draw_sprite_geoCallback(jqBatch *batch)
{
	FX_SMPDraw_MakeSpriteGeo(static_cast<FxDrawSpriteGeoCmd *>(jqCallbackPre(batch)));
	jqCallbackPost(batch);
	return 0;
}

// 00587A60  EffectsCore/fx_draw.cpp:4286 (14023D330)
int fx_elemsetupCallback(jqBatch *batch)
{
	FX_ElemSetupWorker(static_cast<FxElemSetupCmd *>(jqCallbackPre(batch)));
	jqCallbackPost(batch);
	return 0;
}

// 00592060  EffectsCore/fx_marks.cpp:1186 (1402430A0)
int fx_add_markCallback(jqBatch *batch)
{
	const FxAddMarkCmd *cmd = static_cast<const FxAddMarkCmd *>(jqCallbackPre(batch));
	FX_CreateImpactMarkInternal(cmd->localClientNum, cmd->elemDef, &cmd->spatialFrame, cmd->randomSeed, cmd->viewOffset,
	                            cmd->markEntnum, cmd->markViewmodel);
	jqCallbackPost(batch);
	return 0;
}
#endif
