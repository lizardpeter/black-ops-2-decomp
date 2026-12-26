// demo/demo_playback.cpp (CoDMPServer_PC: demo_playback.obj)
#ifdef T6_STORE
#include "demo/demo.h"
#include "demo/demo_bits.h"
#include "cgame/cg_script_store.h"
#include "xanim/xanim_store.h"
#ifdef T6_STORE_ZM
#include "bgame/bg_animstatedef_store.h"
#endif

// XAnimGetTime is inlined here and reads xanim.cpp's animation pool.
#define T6_SOURCE "xanim/xanim.cpp"
T6_STATIC XAnimInfo g_xAnimInfo[] T6_AT("", "g_xAnimInfo");
#undef T6_SOURCE

XAnimTree_s *CScr_GetAnimTree(const centity_t *cent);
void XAnimClearTreeGoalWeightsInternal(XAnimTree_s *tree, unsigned int infoIndex, float blendTime, int forceBlendTime,
                                       int cmdIndex);
int XAnimSetCompleteGoalWeight(DObj *obj, unsigned int animIndex, float goalWeight, float goalTime, float rate,
                               unsigned int notifyName, unsigned int notifyType, int bRestart, int cmdIndex);
void XAnimSetTime(XAnimTree_s *tree, unsigned int animIndex, float time, int cmdIndex);
void MSG_WriteBits(msg_t *msg, int value, int bits);
void Demo_Destructible_WriteGameState(msg_t &msg, LocalClientNum_t localClientNum);
void Demo_Destructible_ReadGameState(msg_t &msg, LocalClientNum_t localClientNum);

namespace
{
// MSG_WriteRangedFloatBits and MSG_ReadRangedFloatBits, inlined for [0,1] at 16 bits.
void WriteAnimTime(msg_t *msg, const XAnimTree_s *tree, unsigned int animIndex)
{
	const unsigned int info = XAnimGetInfoIndex(tree, animIndex);
	const float time = info ? g_xAnimInfo[info].state.currentAnimTime : 0.0f;
	const float scaled = time * 65535.0f + 0.5f;
	// CVTTSS2SI also sends NaN and out-of-range conversions to the lower clamp.
	const int value = scaled > 0.0f && scaled < 2147483648.0f ? static_cast<int>(scaled) : 0;
	MSG_WriteBits(msg, value > 65535 ? 65535 : value, 16);
}

float ReadAnimTime(msg_t *msg)
{
	// B0825: the unsigned conversion also applies to MSG_ReadBits' -1 on overflow.
	return static_cast<unsigned int>(MSG_ReadBits(msg, 16)) * (1.0f / 65535.0f);
}

void WritePlayerAnim(msg_t *msg, const XAnimTree_s *tree, short anim)
{
	if (const unsigned int index = anim & ~ANIM_TOGGLEBIT)
		WriteAnimTime(msg, tree, index);
	else
		MSG_WriteBits(msg, 0, 16);
}
}  // namespace

#ifdef T6_STORE_ZM
// CG_IsActorCorpseInfoCurrent as inlined at 1405E26F4.
static bool CG_IsActorCorpseInfoCurrent(LocalClientNum_t localClientNum, int index)
{
	const actorInfo_t &corpse = cgsArray->actorCorpseInfo[index];
	const actorInfo_t &actor = cgArray->bgs.actorinfo[corpse.actorNum];
	const XAnim_s *actorAnims = actor.pXAnimTree ? actor.pXAnimTree->anims : nullptr;
	const XAnim_s *corpseAnims = corpse.pXAnimTree ? corpse.pXAnimTree->anims : nullptr;
	return actor.animInfo.lerp.animationState == corpse.animInfo.lerp.animationState &&
	       actor.animInfo.lerp.bAnimating == corpse.animInfo.lerp.bAnimating &&
	       actor.modelChecksum == corpse.modelChecksum && actorAnims == corpseAnims;
}

// 00911580  demo/demo_playback.cpp:3040 (ZM 1405E2430). BG_AnimStateDef_InUse folds to true only in ZM.
void Demo_WriteCustomSnapshotInformation_Actors(LocalClientNum_t localClientNum, msg_t *msg)
{
	// Entity numbers 22..53 are actors, 54..61 their corpses.
	for (int i = 0; i < 32 + 8; ++i)
	{
		const int entnum = 22 + i;
		const centity_t *cent = CG_GetEntity(localClientNum, entnum);
		const DObj *obj = Com_GetClientDObj(entnum, localClientNum);
		const bool present = (cent->packed_bits[0] & NEXT_VALID) && obj;
		MSG_WriteBitInline(msg, present);
		if (!present)
			continue;

		const entityState_s &es = cent->nextState;
		if (i >= 32)
		{
			const bool current = CG_IsActorCorpseInfoCurrent(localClientNum, i - 32);
			MSG_WriteBitInline(msg, current);
			if (!current)
			{
				MSG_WriteBitsInline(msg, es.lerp.useCount, 6);
				continue;
			}
		}

		// BG_AnimStateDef_GetCurrentAnimTime: the low byte selects the AI definition (B0826).
		const XAnimTree_s *tree = CScr_GetAnimTree(cent);
		const AnimStateDef *def = aiIndexMap[es.lerp.u.actor.aiType & 0xFF];
		const AnimState &state = def->states[es.animState & ~0x100];
		WriteAnimTime(msg, tree, state.subStates[es.actorAnimState.subState].animIndex);
	}
}

// 00911900  demo/demo_playback.cpp:3206, inlined in the ZM reader at 1405E3167.
static void Demo_ReadCustomSnapshotInformation_Actors(LocalClientNum_t localClientNum, msg_t *msg)
{
	cg_t *cg = cgArray;
	cgs_t *cgs = cgsArray;
	for (int i = 0; i < 32; ++i)
	{
		demo.playback->actorAnimTimeAtJump[i] = -1.0f;
		if (MSG_ReadBit(msg))
		{
			demo.playback->actorAnimTimeAtJump[i] = ReadAnimTime(msg);
			cg->bgs.actorinfo[i].animInfo.lerp.animationState = -1;
		}
	}
	for (int i = 0; i < 8; ++i)
	{
		demo.playback->actorCorpseAnimTimeAtJump[i] = -1.0f;
		demo.playback->actorCorpseOutOfSyncUseCount[i] = -1;
		if (!MSG_ReadBit(msg))
			continue;
		if (MSG_ReadBit(msg))
		{
			demo.playback->actorCorpseAnimTimeAtJump[i] = ReadAnimTime(msg);
			cgs->actorCorpseInfo[i].animInfo.lerp.animationState = -1;
		}
		else
			demo.playback->actorCorpseOutOfSyncUseCount[i] = MSG_ReadBits(msg, 6);
	}
}
#endif

// 00911700  demo/demo_playback.cpp:3116 (Store MP 1405E2CD0, ZM 1405E2AE0).
void Demo_WriteCustomSnapshotInformation(LocalClientNum_t localClientNum, msg_t *msg)
{
	for (int i = 0; i < demo.header.maxClients; ++i)  // B0169: the film supplies this bound
	{
		const playerState_s &ps = demo.snapshot.ps[i];
		const bool active = ps.commandTime > 0;
		MSG_WriteBitInline(msg, active);
		if (!active)
			continue;

		const centity_t *cent = CG_GetEntity(localClientNum, i);
		const DObj *obj = Com_GetClientDObj(i, localClientNum);
		MSG_WriteBitInline(msg, obj != nullptr);
		if (obj)
		{
			const XAnimTree_s *tree = CScr_GetAnimTree(cent);
			WritePlayerAnim(msg, tree, ps.torsoAnim);
			WritePlayerAnim(msg, tree, ps.legsAnim);
		}
	}
	Demo_Destructible_WriteGameState(*msg, localClientNum);
#ifdef T6_STORE_ZM
	Demo_WriteCustomSnapshotInformation_Actors(localClientNum, msg);
#endif
}

// 00911AB0  demo/demo_playback.cpp:3272 (Store MP 1405E3000, ZM 1405E2E10).
void Demo_ReadCustomSnapshotInformation(LocalClientNum_t localClientNum, msg_t *msg)
{
	for (int i = 0; i < demo.header.maxClients; ++i)  // B0169
	{
		if (!MSG_ReadBit(msg) || !MSG_ReadBit(msg))
			continue;
		const centity_t *cent = CG_GetEntity(localClientNum, i);
		DObj *obj = Com_GetClientDObj(i, localClientNum);
		if (!obj)
		{
			MSG_ReadBits(msg, 16);
			MSG_ReadBits(msg, 16);
			continue;
		}

		XAnimTree_s *tree = CScr_GetAnimTree(cent);
		if (const unsigned int root = XAnimGetInfoIndex(tree, 0))
			XAnimClearTreeGoalWeightsInternal(tree, root, 0.0f, 1, -1);

		const playerState_s &ps = demo.snapshot.ps[i];
		const unsigned int torso = ps.torsoAnim & ~ANIM_TOGGLEBIT;
		const float torsoTime = ReadAnimTime(msg);
		if (torso)
		{
			XAnimSetCompleteGoalWeight(obj, torso, 1.0f, 0.0f, 1.0f, 0, 0, 0, -1);
			XAnimSetTime(tree, torso, torsoTime, -1);
		}
		const unsigned int legs = ps.legsAnim & ~ANIM_TOGGLEBIT;
		const float legsTime = ReadAnimTime(msg);
		if (legs)
		{
			XAnimSetCompleteGoalWeight(obj, legs, torso ? 0.01f : 1.0f, 0.0f, 1.0f, 0, 0, 0, -1);
			XAnimSetTime(tree, legs, legsTime, -1);
		}
	}
	Demo_Destructible_ReadGameState(*msg, localClientNum);
#ifdef T6_STORE_ZM
	Demo_ReadCustomSnapshotInformation_Actors(localClientNum, msg);
#endif
}
#endif
