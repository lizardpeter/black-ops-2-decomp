// game/pathnode_load_obj.cpp, Store build: the nodes of a map that is being connected. Each comment gives the server's
// address and the Store MP's.
#define T6_SOURCE "game/pathnode_load_obj.cpp"
#ifdef T6_STORE
#include "game/g_script.h"
#include "game/pathnode_store.h"
#include "qcommon/qcommon.h"

struct node_spawn_t  // name made up
{
	const char *name;
	nodeType type;
};
extern node_spawn_t nodespawns[];

// 008A38F0  game/pathnode_load_obj.cpp:484 (1405571E0)
nodeType G_GetNodeTypeFromClassname(const char *classname)
{
	for (const node_spawn_t *spawn = nodespawns; spawn->name; ++spawn)
	{
		const char *a = spawn->name;
		const char *b = classname;
		while (*a == *b && *a)
		{
			++a;
			++b;
		}
		if (*a == *b)
			return spawn->type;
	}
	Com_Error(ERR_DROP, "%s doesn't have a spawn function", classname);
	return NODE_PATHNODE;
}
#endif
