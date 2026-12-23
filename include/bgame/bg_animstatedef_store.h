// bgame/bg_animstatedef.h, Store build: the AI's animation states, from animstatedefs/<name>.asd text files.
#pragma once
#ifdef T6_STORE
struct XAnim_s;

struct scr_animtree_t
{
	XAnim_s *anims;
};

struct AnimSubState
{
	unsigned short animIndex;
	unsigned short alias;
};

struct AnimState
{
	unsigned short name;
	unsigned short notify;
	unsigned char flags;
	unsigned char size;  // of subStates
	AnimSubState *subStates;
};
static_assert(sizeof(AnimState) == 0x10 && __builtin_offsetof(AnimState, subStates) == 8, "AnimState");

struct AnimStateDef
{
	scr_animtree_t tree;
	unsigned short name;
	unsigned short size;  // of states
	AnimState *states;
};
static_assert(sizeof(AnimStateDef) == 0x18 && __builtin_offsetof(AnimStateDef, states) == 0x10, "AnimStateDef");

enum
{
	MAX_ANIMSTATEDEFS = 8,
	MAX_ANIMSTATES = 256,
	MAX_ANIMSUBSTATES = 64,
	MAX_ACTORS = 32,
};

extern AnimStateDef animStateDefs[MAX_ANIMSTATEDEFS];
extern AnimStateDef *aiIndexMap[MAX_ACTORS];
#endif
