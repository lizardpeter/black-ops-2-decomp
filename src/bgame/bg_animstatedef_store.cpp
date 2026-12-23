// bgame/bg_animstatedef.cpp (Store builds): the AI's animation states, from animstatedefs/<name>.asd text files. So
// far the table of loaded definitions, the tokens and the copy of a parsed one.
#ifdef T6_STORE

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "clientscript/cscr_memorytree.h"
#include "clientscript/cscr_stringlist.h"
#include "qcommon/qcommon.h"
#include "universal/q_shared.h"
#include "scr_const.h"
#include "universal/q_parse_store.h"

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

// 0040C130 (1400B05C0): the server's takes what the token is ("state name") second; the Store's has it built in.
void BG_AnimStateDef_ValidateAgainstPropertyNames(const char *token, const char *filename);
// 0040C340 (1400B0800): the server's also takes the allocator, which it never uses.
void BG_AnimStateDef_Parse(AnimStateDef *def);

// 0040C050  bgame/bg_animstatedef.cpp:64 (1400B03B0)
// Makes an AI use a definition with an animation tree, entering the pair in the table if it's new.
void BG_AnimStateDef_Precache(int aiIndex, scr_animtree_t animtree, unsigned short animStateDefName)
{
	int i;
	for (i = 0; i < MAX_ANIMSTATEDEFS; ++i)
	{
		if (!animStateDefs[i].name)
		{
			animStateDefs[i].tree.anims = animtree.anims;
			animStateDefs[i].name = animStateDefName;
			SL_AddRefToString(animStateDefName);
			break;
		}
		if (animStateDefs[i].tree.anims == animtree.anims && animStateDefs[i].name == animStateDefName)
			break;
	}
	if (i == MAX_ANIMSTATEDEFS)
		Com_Error(ERR_DROP, "BG_PrecacheAnimStateDef: Exceeded max number of animStateDefs (%d)\n", MAX_ANIMSTATEDEFS);
	aiIndexMap[aiIndex] = &animStateDefs[i];
}

// 0040C0D0  bgame/bg_animstatedef.cpp:92 (1400B0460)
void BG_AnimStateDef_ParseError(const char *filename, const char *msg, ...)
{
	char text[1024];
	va_list va;
	va_start(va, msg);
	_vsnprintf(text, sizeof(text), msg, va);
	va_end(va);
	Com_Error(ERR_DROP, "\x15%s: (file %s, line %i)", text, filename, Com_GetCurrentParseLine());
}

// 1400B0500  the Xbox 360 client's BG_AnimStateDef_GetNextToken (the server inlines it: 0040C1D0, 0040C340)
// The next token in lower case, "" at the end of the line, or of the file if it may cross lines. token holds 1024
// characters; a longer one would lose its terminator, but Com_Parse's own token buffer is no longer.
void BG_AnimStateDef_GetNextToken(const char **data_p, char *token, bool crossLines)
{
	*token = '\0';
	const char *parsed = crossLines ? Com_Parse(data_p) : Com_ParseOnLine(data_p);
	if (!parsed || !*parsed)
		return;
	for (int i = 0; i < 1024; ++i)
	{
		token[i] = (char)tolower(parsed[i]);
		if (!token[i])
			break;
	}
}

// 0040C1D0  bgame/bg_animstatedef.cpp:172 (1400B06A0)
// What follows "notify": the notify's name, or "done", the default.
void BG_AnimStateDef_TokenizeNotify(AnimState *state, const char **data_p, char *token, const char *filename)
{
	BG_AnimStateDef_GetNextToken(data_p, token, false);
	if (!*token)
		BG_AnimStateDef_ParseError(
		    filename, va("BG_AnimStateDef_Parse: unexpected line break or end of file while parsing %s", "notify declaration"));
	if (!I_strcmp(token, "{"))
		BG_AnimStateDef_ParseError(
		    filename, "BG_AnimStateDef_Parse: for state name '%s', notify was used, but no notify string was specified",
		    SL_ConvertToString(state->name));
	if (I_stricmp(token, "done"))
	{
		BG_AnimStateDef_ValidateAgainstPropertyNames(token, filename);
		state->notify = (unsigned short)SL_GetStringOfSize(token, 0, (unsigned int)strlen(token) + 1);
	}
}

// 0040C9D0  bgame/bg_animstatedef.cpp:320 (1400B1050)
// Parses a definition into the largest one there can be, then copies what it uses to memory of the caller's.
void BG_AnimStateDef_Load_Internal(AnimStateDef *def, void *(*Alloc)(int))
{
	AnimState states[MAX_ANIMSTATES];
	AnimSubState subStates[MAX_ANIMSTATES][MAX_ANIMSUBSTATES];
	AnimStateDef animStateDefMax;
	memset(&animStateDefMax, 0, sizeof(animStateDefMax));
	memset(states, 0, sizeof(states));
	memset(subStates, 0, sizeof(subStates));
	animStateDefMax.states = states;
	for (int i = 0; i < MAX_ANIMSTATES; ++i)
	{
		states[i].notify = scr_const.done;
		states[i].subStates = subStates[i];
	}
	animStateDefMax.tree.anims = def->tree.anims;
	animStateDefMax.name = def->name;
	BG_AnimStateDef_Parse(&animStateDefMax);

	def->size = animStateDefMax.size;
	def->states = (AnimState *)Alloc(def->size * (int)sizeof(AnimState));
	for (int stateIndex = 0; stateIndex < def->size; ++stateIndex)
	{
		const AnimState *from = &animStateDefMax.states[stateIndex];
		AnimState *to = &def->states[stateIndex];
		to->name = from->name;
		to->notify = from->notify;
		to->flags = from->flags;
		to->size = from->size;
		to->subStates = (AnimSubState *)Alloc(to->size * (int)sizeof(AnimSubState));
		for (int i = 0; i < to->size; ++i)
		{
			to->subStates[i].animIndex = from->subStates[i].animIndex;
			to->subStates[i].alias = from->subStates[i].alias;
		}
	}
}
#endif
