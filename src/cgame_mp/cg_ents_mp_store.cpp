// cgame_mp/cg_ents_mp.cpp, Store build: the entities the client draws. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "cgame/cg_script_store.h"

DObj *CG_PreProcess_GetDObj(LocalClientNum_t localClientNum, int entIndex, int entType, XModel *model, XModel *model2);

struct DestructibleDef  // only what is read here
{
	const char *name;
	XModel *model;
};
struct DestructibleHead  // name made up: Destructible, up to its definition
{
	unsigned char unknown0[0x20];  // entNum ..
	DestructibleDef *ddef;
};

// 004488A0  cgame_mp/cg_ents_mp.cpp:5819 (inlined): the enemy's model of an entity that isn't the player's own, unless it is on
// his side, or on that of the player he watches
static int CG_WhatModelShouldLocalPlayerSee(const cg_t *cgameGlob, const centity_t *cent, int centTeam, int friendlyModel, int enemyModel)
{
	if (!enemyModel || cent->nextState.lerp.teamAndOwnerIndex >> 4 == cgameGlob->clientNum)
		return friendlyModel;
	if (!centTeam)
		return enemyModel;
	int localTeam = cgameGlob->bgs.clientinfo[cgameGlob->clientNum].team;
	if ((cgameGlob->predictedPlayerState.otherFlags & 2) && !cgameGlob->inKillCam)
		localTeam = cgameGlob->bgs.clientinfo[cgameGlob->predictedPlayerState.clientNum].team;
	return localTeam == centTeam ? friendlyModel : enemyModel;
}

// 00449BE0  cgame_mp/cg_ents_mp.cpp:1069 (1400E1010; Destructible_GetDDef inlined)
DObj *CG_ScriptMover_GetDObj(LocalClientNum_t localClientNum, centity_t *cent)
{
	XModel *model;
	if (cent->destructible)
		model = static_cast<const DestructibleHead *>(cent->destructible)->ddef->model;
	else if (cent->packed_bits[1] & 4)
		model = cgsArray->gameModels[cent->nextState.index];
	else
		model = cgsArray->gameModels[CG_WhatModelShouldLocalPlayerSee(cgArray, cent, cent->nextState.lerp.teamAndOwnerIndex & 0xF,
		                                                              cent->nextState.index, cent->nextState.enemyModel)];
	return CG_PreProcess_GetDObj(localClientNum, cent->nextState.number, cent->nextState.eType, model, nullptr);
}
#endif
