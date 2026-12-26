// game_mp/g_utils_mp.cpp, Store build: the names the server gives numbers (config strings), and new entities. Each
// comment gives the server's address and the Store MP's.
#define T6_SOURCE "game_mp/g_utils_mp.cpp"
#ifdef T6_STORE
#include "game/g_script_args_store.h"

unsigned int SL_FindLowercaseString(const char *str);
unsigned int SL_FindStringOfSize(const char *str, unsigned int len);
struct XModel *SV_XModelGet(const char *name);

extern XModel *cached_models[MAX_MODELS];
extern const dvar_t *loc_warnings;
extern const dvar_t *loc_warningsAsErrors;
extern const dvar_t *tu14_initialize_groundEntityNum;

enum { CS_LOWERCASE = 0x3F1 };  // name made up: config strings from here on ignore case
enum { AVOID_HANDLE_NONE = 'a' };  // gentity_t.avoidHandle: 97 handles, this is none of them

// 006ED430  server_mp/sv_init_mp.cpp (inlined)
static unsigned int SV_GetConfigstringConst(int index)
{
	return sv.configstrings[index];
}

// 008362B0  clientscript/cscr_stringlist.cpp (inlined)
static unsigned int SL_FindString(const char *str)
{
	int len = 0;
	while (str[len])
		++len;
	return SL_FindStringOfSize(str, len + 1);
}

// name made up: the search the functions below have inlined: the name's number, or the first free one
static int FindConfigstring(unsigned int name, int start, int max, bool &found)
{
	int i = 1;
	for (; i < max; ++i)
	{
		unsigned int string = SV_GetConfigstringConst(start + i);
		if (string == scr_const._)
			break;
		if (string == name)
		{
			found = true;
			return i;
		}
	}
	found = false;
	return i;
}

// 00641300 (inlined here with create set): G_FindConfigstringIndex, once the name isn't empty
static int G_AddConfigstring(const char *name, unsigned int string, int start, int max)
{
	bool found;
	int i = FindConfigstring(string, start, max, found);
	if (found)
		return i;
	if (i == max)
		Com_Error(ERR_DROP, "\x15G_FindConfigstringIndex: overflow (%d): '%s'", start, name);
	SV_SetConfigstring(start + i, name);
	return i;
}

// 00641300 (140307970): a name's number among the config strings from start on. A new name gets one with create set;
// without, it is an error, or 0 when there is no message for one
int G_FindConfigstringIndex(const char *name, int start, int max, int create, const char *errormsg)
{
	if (!name || !*name)
		return 0;
	unsigned int string = start < CS_LOWERCASE ? SL_FindString(name) : SL_FindLowercaseString(name);
	bool found;
	int i = FindConfigstring(string, start, max, found);
	if (found)
		return i;
	if (create)
	{
		if (i == max)
			Com_Error(ERR_DROP, "\x15G_FindConfigstringIndex: overflow (%d): '%s'", start, name);
		SV_SetConfigstring(start + i, name);
		return i;
	}
	if (errormsg)
		SCR_ERROR(va("%s \"%s\" not precached", errormsg, name));
	return 0;
}

// 00641430 (140307AA0): with loc_warnings set and loc_warningsAsErrors clear, a string that isn't precached is added
int G_LocalizedStringIndex(const char *string)
{
	if (!*string)
		return 0;
	int create = level.initializing;
	const char *errormsg = "localized string";
	bool warnings = Dvar_GetBool(loc_warnings);
	bool warningsAsErrors = Dvar_GetBool(loc_warningsAsErrors);
	if (!create)
	{
		if (!warnings)
			create = 1;
		else if (!warningsAsErrors)
			errormsg = nullptr;
	}
	int index = G_FindConfigstringIndex(string, CS_LOCALIZED_STRINGS, MAX_LOCALIZED_STRINGS, create, errormsg);
	if (!index && !create && warnings && !warningsAsErrors && *string)
		return G_AddConfigstring(string, SL_FindString(string), CS_LOCALIZED_STRINGS, MAX_LOCALIZED_STRINGS);
	return index;
}

// 00641730 (140307C40)
int G_MaterialIndex(const char *name)
{
	int initializing = level.initializing;
	char shaderName[64];  // a longer name writes past it: only the server's asserts check
	int length = 0;
	do
		shaderName[length] = name[length];
	while (name[length++]);
	for (char *c = shaderName; *c; ++c)
	{
		if (*c >= 'A' && *c <= 'Z')
			*c += 'a' - 'A';
	}
	if (!shaderName[0])
		return 0;
	bool found;
	int i = FindConfigstring(SL_FindLowercaseString(shaderName), CS_MATERIALS, MAX_MATERIALS, found);
	if (found)
		return i;
	if (!initializing)
	{
		SCR_ERROR(va("%s \"%s\" not precached", "material", shaderName));
		return 0;
	}
	if (i == MAX_MATERIALS)
		Com_Error(ERR_DROP, "\x15G_FindConfigstringIndex: overflow (%d): '%s'", CS_MATERIALS, shaderName);
	SV_SetConfigstring(CS_MATERIALS + i, shaderName);
	return i;
}

// 00641920 (140307D70)
int G_ModelIndex(const char *name)
{
	if (!*name)
		return 0;
	bool found;
	int i = FindConfigstring(SL_FindLowercaseString(name), CS_MODELS, MAX_MODELS, found);
	if (found)
		return i;
	if (!level.initializing)
		SCR_ERROR(va("model '%s' not precached", name));
	if (i == MAX_MODELS)
		Com_Error(ERR_DROP, "\x15G_ModelIndex: overflow");
	cached_models[i] = SV_XModelGet(name);
	SV_SetConfigstring(CS_MODELS + i, name);
	return i;
}

// 00641D30  game_mp/g_utils_mp.cpp:379 (140307F70). Ratios of -1 and +1 select opposite faces.
void G_GetEntityBoundsPoint(const gentity_t *ent, float ratioFromCenterX, float ratioFromCenterY,
                            float ratioFromCenterZ, vec3_t &result)
{
	vec3_t axis[3];
	AnglesToAxis(ent->currentAngles, axis);
	const vec3_t ratios = {{ratioFromCenterX, ratioFromCenterY, ratioFromCenterZ}};
	vec3_t testPoint;
	for (int i = 0; i < 3; ++i)
	{
		float half = (ent->maxs[i] - ent->mins[i]) * 0.5f;
		testPoint[i] = half + ent->mins[i] + half * ratios[i];
	}
	for (int i = 0; i < 3; ++i)
		result[i] = testPoint.y * axis[1][i] + testPoint.x * axis[0][i] + testPoint.z * axis[2][i];
	for (int i = 0; i < 3; ++i)
		result[i] += ent->currentOrigin[i];
}

// 006427D0  game_mp/g_utils_mp.cpp:433 (140308450)
int G_TagIndex(const char *name)
{
	enum { CS_TAGS = 0xA41 };
	if (!name || !*name)
		return 0;
	return G_AddConfigstring(name, SL_FindLowercaseString(name), CS_TAGS, 64);
}

// 00642B10 (1403084E0)
int G_RumbleIndex(const char *name)
{
	if (!name || !*name)
		return 0;
	return G_AddConfigstring(name, SL_FindLowercaseString(name), CS_RUMBLES, MAX_RUMBLES);
}

// 00643770 (140309E20)
void G_InitGentity(gentity_t *e)
{
	e->nextFree = nullptr;
	e->r.inuse = 1;
	Scr_SetString(&e->classname, scr_const.noclass);
	e->eventTime = 0;
	e->avoidHandle = AVOID_HANDLE_NONE;
	e->s.number = static_cast<int>(e - g_entities);
	e->birthTime = level.time;
	e->freeAfterEvent = 0;
	if (Dvar_GetBool(tu14_initialize_groundEntityNum))
		e->s.groundEntityNum = MAX_GENTITIES - 1;
}

// 00643B70  game_mp/g_utils_mp.cpp:1579 (inlined)
static void G_ClearGroundEntity(gentity_t *ent)
{
	trajectory_t &pos = ent->s.lerp.pos;
	if ((ent->s.eType == ET_MISSILE || ent->s.eType == ET_SCRIPTMOVER) &&
	    !pos.trType && ent->s.groundEntityNum != ENTITYNUM_WORLD)
	{
		pos.trType = 6;  // TR_GRAVITY
		pos.trTime = level.time;
		pos.trDuration = 0;
		pos.trBase = ent->currentOrigin;
		pos.trDelta = {{0.0f, 0.0f, 0.0f}};
	}
	ent->s.groundEntityNum = ENTITYNUM_NONE;
}

// 00643C00  game_mp/g_utils_mp.cpp:1595 (14030A070)
void G_ClearGroundEntityRefs(gentity_t *ent)
{
	if (!(ent->flags & 0x100000))
		return;
	for (int i = 0; i < level.num_entities; ++i)
	{
		gentity_t *other = &g_entities[i];
		if (other->r.inuse && other->s.groundEntityNum == ent->s.number)
			G_ClearGroundEntity(other);
	}
}

// 00645560  game_mp/g_utils_mp.cpp:1880 (14030AF60): an entity that is only an event, gone a moment later. The server's
// limits on other events in Zombies are gone from the multiplayer exe.
extern int gNumPhysExplosionSpheres;
extern gentity_t gDudEntity;
extern const dvar_t *sv_maxPhysExplosionSpheres;
gentity_t *G_TempEntity(const vec3_t &origin, int event)
{
	enum { EV_PHYS_EXPLOSION_SPHERE = 0x58, ET_EVENTS = 0x15 };  // descriptive
	if (event == EV_PHYS_EXPLOSION_SPHERE)
	{
		const int max = -Dvar_GetInt(sv_maxPhysExplosionSpheres);  // no limit for a positive value
		if (max >= 0)
		{
			if (gNumPhysExplosionSpheres >= max)
			{
				gDudEntity.s.clientMask[0] = 0;
				return &gDudEntity;
			}
			++gNumPhysExplosionSpheres;
		}
	}
	gentity_t *ent = G_Spawn();
	ent->s.eType = static_cast<short>(ET_EVENTS + event);
	Scr_SetString(&ent->classname, scr_const.tempEntity);
	ent->eventTime = level.time;
	ent->sharedEventTime = level.time;
	ent->freeAfterEvent = 1;
	const vec3_t snapped = {{static_cast<float>(static_cast<int>(origin.x)),
	                         static_cast<float>(static_cast<int>(origin.y)),
	                         static_cast<float>(static_cast<int>(origin.z))}};
	ent->s.lerp.pos.trBase = snapped;  // G_SetOrigin (inlined)
	ent->s.lerp.pos.trType = 0;
	ent->s.lerp.pos.trTime = 0;
	ent->s.lerp.pos.trDuration = 0;
	ent->s.lerp.pos.trDelta = {{0.0f, 0.0f, 0.0f}};
	ent->currentOrigin = snapped;
	SV_LinkEntity(ent);
	return ent;
}

// 00645790  game_mp/g_utils_mp.cpp:2087 (inlined in Store MP, 14030B680 in Store ZM)
gentity_t *G_PlaySoundAlias(gentity_t *ent, unsigned int alias, unsigned int /*notifyString*/, unsigned int tag)
{
	if (!alias)
		return nullptr;
	gentity_t *sound = G_TempEntity(ent->currentOrigin, 4);  // EV_SOUND_ALIAS
	sound->r.svFlags |= 8;  // SVF_BROADCAST
	sound->s.loopSoundId = alias;
	sound->s.otherEntityNum = static_cast<short>(ent->s.number);
	sound->s.secondBcAlias = tag;
	return sound;
}

// 00645830  game_mp/g_utils_mp.cpp:2146 (inlined): the entity that has the clients play it
void G_RegisterSoundWait(gentity_t *ent, unsigned int alias, unsigned int notifyString);
unsigned int SND_FindAliasId(const char *name);
static gentity_t *G_PlaySoundAliasWithNotify(gentity_t *ent, unsigned int alias, unsigned int notifyString,
                                             unsigned int tag)
{
	enum { EV_SOUND_ALIAS = 4, EV_SOUND_ALIAS_NOTIFY = 5 };  // descriptive
	gentity_t *sound = G_TempEntity(ent->currentOrigin, notifyString ? EV_SOUND_ALIAS_NOTIFY : EV_SOUND_ALIAS);
	sound->s.loopSoundId = alias;
	sound->s.otherEntityNum = static_cast<short>(ent->s.number);
	sound->s.secondBcAlias = tag;
	if (notifyString)
		G_RegisterSoundWait(ent, alias, notifyString);
	return sound;
}

// 00617DA0  game_mp/g_scr_main_mp.cpp:3153 (1402D39F0)
void ScrCmd_PlaySoundWithNotify(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	unsigned int alias = 0;
	unsigned int notifyString = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		alias = SND_FindAliasId(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		notifyString = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 1);
	if (ent && alias)
		G_PlaySoundAliasWithNotify(ent, alias, notifyString, 0);
}
void AnglesToAxis(const vec3_t &angles, vec3_t *const axis);

// 00641B90  game_mp/g_utils_mp.cpp:364 (140307E60): the middle of an entity's box, in the world
void G_EntityCentroid(const gentity_t *ent, vec3_t &centroid)
{
	vec3_t axis[3];
	AnglesToAxis(ent->currentAngles, axis);
	vec3_t offset;
	offset.x = (ent->mins.x + ent->maxs.x) * 0.5f;
	offset.y = (ent->mins.y + ent->maxs.y) * 0.5f;
	offset.z = (ent->mins.z + ent->maxs.z) * 0.5f;
	centroid.x = offset.y * axis[1].x + offset.x * axis[0].x + offset.z * axis[2].x;
	centroid.y = offset.x * axis[0].y + offset.y * axis[1].y + offset.z * axis[2].y;
	centroid.z = offset.x * axis[0].z + offset.y * axis[1].z + offset.z * axis[2].z;
	centroid.x += ent->currentOrigin.x;
	centroid.y += ent->currentOrigin.y;
	centroid.z += ent->currentOrigin.z;
}
#endif
