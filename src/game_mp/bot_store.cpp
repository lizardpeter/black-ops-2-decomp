// game_mp/bot.cpp and bot_navigation.cpp, Store build: where a bot is going. Each comment gives the server's address and
// the Store MP's.
#define T6_SOURCE "game_mp/bot.cpp"
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "game/pathnode_store.h"

bot_goal_t *Bot_GetCurrentGoal(bot_t *bot);
void Bot_FreePath(bot_t *bot);
void Path_Clear(path_t *pPath);
extern const dvar_t *com_maxclients;

enum { CS_ACTIVE = 5 };  // client_t's state

// 005B6B40  game_mp/bot_navigation.cpp:495 (inlined)
static void Bot_PathClear(bot_t *bot)
{
	if (bot->path.wPathLen > 0)
	{
		Bot_FreePath(bot);
		Path_Clear(&bot->path);
		bot->path.iPathClearedTime = level.time;
	}
}

// 005B0DE0  game_mp/bot.cpp:361 (14025D8A0): the goal of the highest priority, the earliest of those; nullptr for none
bot_goal_t *Bot_GetCurrentGoal(bot_t *bot)
{
	bot_goal_t *best = nullptr;
	for (bot_goal_t &goal : bot->goals)
	{
		if (best ? goal.priority > best->priority || (goal.priority == best->priority && goal.time < best->time)
		         : goal.priority != 0)
			best = &goal;
	}
	return best;
}

// name made up: the script waiting for the goal by its name hears that it failed
static void Bot_NotifyFailed(const bot_t *bot, const bot_goal_t *goal)
{
	Scr_AddConstString(SCRIPTINSTANCE_SERVER, scr_const.failed);
	Scr_Notify(bot->ent, goal->notify, 1);
}

// 005B1040  game_mp/bot.cpp:483 (14025D940)
void Bot_GoalFailed(bot_t *bot, bot_goal_t *goal)
{
	if (!goal->priority)
		return;
	if (Bot_GetCurrentGoal(bot) == goal)
		Bot_PathClear(bot);
	if (goal->notify)
		Bot_NotifyFailed(bot, goal);
	goal->priority = 0;
}

// 005B0E60, 005B10A0  game_mp/bot.cpp:391, :508 (14025D9F0): Bot_AddGoal inlined. A goal of the same name is replaced and
// keeps its time, one in use or not; else the first unused one is taken, or the first of a lower priority, whose script
// hears that it failed.
bool G_BotGoalAdd(const client_t *cl, const vec3_t &goalPos, pathnode_t *goalNode, float radius, int priority,
                  unsigned short notify)
{
	bot_t *bot = &level.bots[static_cast<int>(cl - svs.clients)];
	const vec3_t position = goalNode ? goalNode->vOrigin : goalPos;
	for (bot_goal_t &goal : bot->goals)
	{
		if (goal.notify == notify)
		{
			goal.position = position;
			goal.priority = priority;
			goal.radius = radius;
			goal.node = goalNode;
			return true;
		}
	}
	bot_goal_t *taken = nullptr;
	for (int i = 0; i < 4 && !taken; ++i)
	{
		if (!bot->goals[i].priority)
			taken = &bot->goals[i];
	}
	for (int i = 0; i < 4 && !taken; ++i)
	{
		if (priority > bot->goals[i].priority)
			taken = &bot->goals[i];
	}
	if (!taken)
		return false;
	if (taken->priority > 0 && taken->notify)
		Bot_NotifyFailed(bot, taken);
	taken->position = position;
	taken->radius = radius;
	taken->node = goalNode;
	taken->priority = priority;
	taken->notify = notify;
	taken->time = level.time;
	return true;
}

// 005B1870  game_mp/bot.cpp:1124 (14025EAC0), Bot_InvalidatePath inlined: a bot whose path has a node with a link taken
// out starts over
void Bot_InvalidatePaths()
{
	const int maxClients = Dvar_GetInt(com_maxclients);
	for (int n = 0; n < maxClients; ++n)
	{
		const client_t *cl = &svs.clients[n];
		if (cl->header.state != CS_ACTIVE || !cl->bIsTestClient || !cl->gentity)
			continue;
		bot_t *bot = &level.bots[cl->gentity->s.number];
		bool blocked = false;
		for (int i = bot->path.wPathLen - 1; i >= 0 && !blocked; --i)
		{
			const int nodeNum = bot->path.pts[i].iNodeNum;
			if (nodeNum < 0)
				continue;
			const pathnode_t *node = &gameWorldCurrent->nodes[nodeNum];
			for (int link = 0; link < node->totalLinkCount && !blocked; ++link)
				blocked = node->Links[link].disconnectCount != 0;
		}
		if (blocked)
			Bot_PathClear(bot);
	}
}

// 005B6770  game_mp/bot_navigation.cpp:86 (140261CC0), Bot_FreePathNode and Bot_NodeFree inlined: one bot of the team
// fewer uses each node. The first word of iValidTime holds four bits a team; a count that is 0 already goes to -1, which
// fills the bits of every team after it too.
void Bot_FreePath(bot_t *bot)
{
	for (short i = 0; i < bot->path.wPathLen; ++i)
	{
		const int nodeNum = bot->path.pts[i].iNodeNum;
		if (nodeNum < 0)
			continue;
		const int team = bot->ent->client->team;
		if (team < 1 || team > 8)
			continue;
		int &users = gameWorldCurrent->nodes[nodeNum].iValidTime[0];
		const int shift = 4 * (team - 1);
		const int mask = 0xF << shift;
		users = (((users & mask) >> shift) - 1) << shift | (users & ~mask);
	}
}
#endif
