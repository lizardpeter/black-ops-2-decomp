// game/pathnode.cpp, Store build: the script commands about path nodes. Each comment gives the server's address and the
// Store MP's.
#define T6_SOURCE "game/pathnode.cpp"
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "game/actor_store.h"
#include "game/pathnode_store.h"

void pathnode_resized_links_add(pathnode_t *from, pathnode_t *to, bool dynamic);
int Scr_GetOffset(scriptInstance_t inst, unsigned int classnum, const char *name);

// The node types scripts may give priority to
struct PriorityNodeType  // name made up
{
	int type;
	const char *name;
};
extern PriorityNodeType priorityAllowedNodes[10];

// The fields of a node scripts look nodes up by
struct node_field_t
{
	const char *name;
	unsigned int constId;
	long long ofs;
	int size;
	int type;  // fieldtype_t
	unsigned int whichbits;
	void (*getter)(pathnode_t *node, int offset);
};
static_assert(sizeof(node_field_t) == 0x30, "node_field_t");
extern node_field_t pathnodeFields[];  // name made up: `fields` of pathnode.cpp
enum { F_STRING = 5 };

// 00898260  game/pathnode.cpp:3091 (140552600)
pathnode_t *Scr_GetPathnode(scriptInstance_t inst, unsigned int index)
{
	scr_entref_t entref = Scr_GetEntityRef(SCRIPTINSTANCE_SERVER, index);
	if (entref.classnum == 2)
		return &gameWorldCurrent->nodes[entref.entnum];
	Scr_ParamError(SCRIPTINSTANCE_SERVER, index, "not a pathnode");
	return nullptr;
}

// 0089C750  game/pathnode.cpp:802 (14054E690)
void Scr_UnsetTurretNode()
{
	pathnode_t *node = Scr_GetPathnode(SCRIPTINSTANCE_SERVER, 0);
	if (node->type != NODE_TURRET)
	{
		SCR_ERROR("Can only do this call for node_turret");
		return;
	}
	node->turretEntNumber = -1;
}

// 0089D4C0  game/pathnode.cpp:2864 (140551D90): with no arguments, or more than two, it writes through null
void Scr_SetEnableNode()
{
	pathnode_t *node = nullptr;
	int enable = 1;
	switch (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
	{
	case 2:
		enable = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
		// fall through
	case 1:
		node = Scr_GetPathnode(SCRIPTINSTANCE_SERVER, 0);
		break;
	}
	if (enable)
		node->spawnflags &= ~PNF_DISABLED;
	else
		node->spawnflags |= PNF_DISABLED;
}

// 0089C600  game/pathnode.cpp:621 (14054E230)
void Scr_SetNodePriority()
{
	pathnode_t *node = Scr_GetPathnode(SCRIPTINSTANCE_SERVER, 0);
	int priority = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	bool allowed = false;
	for (const PriorityNodeType &type : priorityAllowedNodes)
	{
		if (node->type == type.type)
		{
			allowed = true;
			break;
		}
	}
	if (!allowed)
	{
		SCR_ERROR("Cannot enable disable priority for this node type. Priority can only be set for :");
		for (const PriorityNodeType &type : priorityAllowedNodes)
			SCR_ERROR(type.name);
	}
	if (priority)
		node->spawnflags |= PNF_PRIORITY;
	else
		node->spawnflags &= ~PNF_PRIORITY;
}

// 0089C6F0  game/pathnode.cpp:772 (14054E5C0)
void Scr_SetTurretNode()
{
	pathnode_t *node = Scr_GetPathnode(SCRIPTINSTANCE_SERVER, 0);
	if (node->type != NODE_TURRET)
	{
		SCR_ERROR("Can only set arc angle for node_turret");
		return;
	}
	gentity_t *turret = Scr_GetEntity(1);
	if (!turret->pTurretInfo)
		SCR_ERROR("Entity is not a turret");
	node->turretEntNumber = static_cast<short>(turret->s.number);
}

// 0089CEC0  game/pathnode.cpp:2118 (140550460): the one node whose field has the name
void Scr_GetNode()
{
	unsigned int name = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	int offset = Scr_GetOffset(SCRIPTINSTANCE_SERVER, 2, Scr_GetString(SCRIPTINSTANCE_SERVER, 1));
	if (offset < 0)
		return;
	const node_field_t *field = &pathnodeFields[offset];
	if (field->type != F_STRING)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "key is not internally a string");
	pathnode_t *found = nullptr;
	for (pathnode_t *node = gameWorldCurrent->nodes; node != gameWorldCurrent->nodes + g_path.actualNodeCount; ++node)
	{
		unsigned short value = *reinterpret_cast<unsigned short *>(reinterpret_cast<char *>(node) + field->ofs);
		if (!value || value != name)
			continue;
		if (found)
			SCR_ERROR("getnode used with more than one node");
		found = node;
	}
	if (found)
	{
		int number = static_cast<int>(found - gameWorldCurrent->nodes);
		Scr_AddObject(SCRIPTINSTANCE_SERVER,
		              Scr_GetEntityId(SCRIPTINSTANCE_SERVER, number, 2, Com_LocalClients_GetPrimary()));
	}
}

// 0089D470  game/pathnode.cpp:2786 (140551CD0)
void Scr_CanClaimNode()
{
	pathnode_t *node = Scr_GetPathnode(SCRIPTINSTANCE_SERVER, 0);
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 1);
	Scr_AddBool(SCRIPTINSTANCE_SERVER, !((team == 1 || team == 2) && node->iValidTime[team] > 0));
}

// where a team's four bits are in dangerousNodeTime, for a team from 1 to 8
static int DangerShift(int team)
{
	return (team * 4 - 4) & 31;
}

// 00898120  game/pathnode.cpp:2728 (140551B00, with Node_MarkDangerous inlined)
void ScrCmd_SetDangerousNode(scr_entref_t entref)
{
	if (entref.classnum != 2)
	{
		SCR_ERROR("SetDangerous not called on pathnode");
		return;
	}
	pathnode_t *node = &gameWorldCurrent->nodes[entref.entnum];
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	int dangerous = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (static_cast<unsigned int>(team - 1) >= 8)
		return;
	int shift = DangerShift(team);
	int mask = 0xF << shift;
	// for the eighth team the shift brings the sign down, so 8 marks and more count as negative and start again at 0
	int count = ((node->dangerousNodeTime & mask) >> shift) + (dangerous ? 1 : -1);
	if (count > 15)
		count = 15;
	if (count < 0)
		count = 0;
	node->dangerousNodeTime = (node->dangerousNodeTime & ~mask) | count << shift;
}

// 008981B0  game/pathnode.cpp:2751 (140551BE0)
void ScrCmd_IsDangerousNode(scr_entref_t entref)
{
	if (entref.classnum != 2)
	{
		SCR_ERROR("IsDangerous not called on pathnode");
		return;
	}
	const pathnode_t *node = &gameWorldCurrent->nodes[entref.entnum];
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	int count = 0;
	if (static_cast<unsigned int>(team - 1) < 8)
		count = (node->dangerousNodeTime & 0xF << DangerShift(team)) >> DangerShift(team);
	Scr_AddBool(SCRIPTINSTANCE_SERVER, count > 0);
}

// 008A0BC0  game/pathnode.cpp:2901 (140551DE0)
void Scr_LinkNodes()
{
	pathnode_t *from = Scr_GetPathnode(SCRIPTINSTANCE_SERVER, 0);
	pathnode_t *to = Scr_GetPathnode(SCRIPTINSTANCE_SERVER, 1);
	if (from->type == NODE_BADNODE || to->type == NODE_BADNODE)
		return;
	if (!(from->spawnflags & PNF_DYNAMIC) && !(to->spawnflags & PNF_DYNAMIC))
	{
		pathnode_resized_links_add(from, to, true);
		return;
	}
	SCR_ERROR(va("Attempt to link to either a dynamically spawned node, or a node that is associated with one failed. "
	             "n1 (%0.2f, %0.2f, %0.2f) n2 (%0.2f, %0.2f, %0.2f)",
	             from->vOrigin.x, from->vOrigin.y, from->vOrigin.z, to->vOrigin.x, to->vOrigin.y, to->vOrigin.z));
}

// 0089E760  game/pathnode.cpp:6639 (inlined): one disconnection less for the link; the last one gone, it moves back
// among the links in use
static void Path_ConnectPath(pathnode_t *node, unsigned int to)
{
	if (node->spawnflags & (PNF_LINKS_FIXED | PNF_DYNAMIC) || gameWorldCurrent->nodes[to].type == NODE_BADNODE)
		return;
	for (int i = node->wLinkCount; i < node->totalLinkCount; ++i)
	{
		pathlink_s *link = &node->Links[i];
		if (link->nodeNum != to)
			continue;
		if (--link->disconnectCount == 0)
		{
			pathlink_s connected = *link;
			*link = node->Links[node->wLinkCount];
			node->Links[node->wLinkCount] = connected;
			++node->wLinkCount;
		}
		return;
	}
}

// 0089E820  game/pathnode.cpp:6711 (140555640)
void Path_ConnectPathsForEntity(gentity_t *ent)
{
	PathLinkInfo *links = g_path.pathLinkInfoArray;
	ent->flags |= 0x4000000;
	unsigned short first = ent->disconnectedLinks;
	if (!first)
		return;
	ent->disconnectedLinks = 0;
	// the entity's list goes back among the free ones
	links[links[first].prev].next = 0;
	links[links[0].prev].next = first;
	unsigned short last = links[first].prev;
	links[first].prev = links[0].prev;
	links[0].prev = last;
	for (unsigned short i = first; i; i = links[i].next)
		Path_ConnectPath(&gameWorldCurrent->nodes[links[i].from], links[i].to);
}
enum : int { NODE_CLAIMED = 0x7FFFFFFF };  // name made up: pathnode_t.iFreeTime of a node that is taken
void Path_ClaimNode(pathnode_t *node, sentient_t *claimer);
void Path_RelinquishNode(sentient_t *claimer, int timeUntilRelinquished);
void Sentient_BanNearNodes(sentient_t *self);

// 0089A970  game/pathnode.cpp:6083 (1405550E0): the nodes it overlaps are taken with it
void Path_ClaimNode(pathnode_t *node, sentient_t *claimer)
{
	node->pOwner.setSentient(claimer);
	node->iFreeTime = NODE_CLAIMED;
	for (int i = 0; i < 2 && node->wOverlapNode[i] >= 0; ++i)
	{
		pathnode_t *otherNode = &gameWorldCurrent->nodes[node->wOverlapNode[i]];
		otherNode->pOwner.setSentient(nullptr);
		++otherNode->wOverlapCount;
		otherNode->iFreeTime = NODE_CLAIMED;
	}
	// Path_ClaimNodeInternal
	claimer->pClaimedNode = node;
	claimer->banNodeTime = 0;
	Sentient_BanNearNodes(claimer);
}

// 0089AD00  game/pathnode.cpp:6217 (1405553B0): free at once, or after the time for all but the one that had it
void Path_RelinquishNode(sentient_t *claimer, int timeUntilRelinquished)
{
	pathnode_t *node = claimer->pClaimedNode;
	claimer->pClaimedNode = nullptr;
	Scr_Notify(claimer->ent, scr_const.node_relinquished, 0);
	claimer->bNearestNodeValid = 0;
	if (claimer->ent->actor)
		reinterpret_cast<StoreActor *>(claimer->ent->actor)->animscriptOverrideRunTo = 0;
	int freeTime = timeUntilRelinquished > 0 ? level.time + timeUntilRelinquished : 0;
	sentient_t *owner = timeUntilRelinquished > 0 ? claimer : nullptr;
	node->iFreeTime = freeTime;
	node->pOwner.setSentient(owner);
	for (int i = 0; i < 2 && node->wOverlapNode[i] >= 0; ++i)
	{
		pathnode_t *otherNode = &gameWorldCurrent->nodes[node->wOverlapNode[i]];
		if (!--otherNode->wOverlapCount)
		{
			otherNode->pOwner.setSentient(owner);
			otherNode->iFreeTime = freeTime;
		}
	}
}
#endif
