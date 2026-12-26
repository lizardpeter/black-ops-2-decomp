// Capture formatted server commands, configstrings and every call to the asset and map helpers.
#include "game_mp_script_probe.h"
#include "bgame/bg_animstatedef_store.h"

void Scr_SetCullDist();
void Scr_VisionSetNaked();
void Scr_VisionSetNight();
void Scr_VisionSetLastStand();
void GScr_Announcement();
void GScr_ClientAnnouncement();
void GScr_AllClientsPrint();
void GScr_MapExists();
void GScr_IsValidGameType();
void GScr_ClientPrint();
void GScr_SetGameEndTime();
void GScr_PrecacheAnimStateDef();
void GScr_GetClientFieldVersion();

static void (*const methods[])() = {
	Scr_SetCullDist,
	Scr_VisionSetNaked,
	Scr_VisionSetNight,
	Scr_VisionSetLastStand,
	GScr_Announcement,
	GScr_ClientAnnouncement,
	GScr_AllClientsPrint,
	GScr_MapExists,
	GScr_IsValidGameType,
	GScr_ClientPrint,
	GScr_SetGameEndTime,
	GScr_PrecacheAnimStateDef,
	GScr_GetClientFieldVersion,
};

struct Output
{
	int id;
	int channel;
	int first;
	int last;
	unsigned limit;
	const char *text;
	const char *field;
	scr_animtree_t tree;
	unsigned short name;
	char message[128];
	char context[40];
};
static Output sent;

void SV_SetConfigstring(int index, const char *value)
{
	sent.id = index;
	snprintf(sent.message, sizeof(sent.message), "%s", value);
}
void SV_GameSendServerCommand(ClientNum_t num, svscmd_type type, const char *text)
{
	sent.channel = 1 + type;
	SV_SetConfigstring(num, text);
}
void SV_SendServerCommand(client_t *cl, svscmd_type type, const char *fmt, ...)
{
	sent.channel = 4 + type + (cl != nullptr ? 8 : 0);
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(sent.message, sizeof(sent.message), fmt, ap);
	va_end(ap);
}
void Scr_ConstructMessageString(int first, int last, const char *context, char *message, unsigned size)
{
	sent.first = first;
	sent.last = last;
	sent.limit = size;
	snprintf(sent.context, sizeof(sent.context), "%s", context);
	snprintf(message, size, "message for %d through %d", first, last);
}
void SV_SetGameEndTime(int time) { sent.id = time; }
int SV_MapExists(const char *name)
{
	sent.text = name;
	return name && name[0] == 'm' ? -2 : 0;
}
const char *Scr_GetGameTypeNameForScript(const char *name)
{
	sent.text = name;
	return name && name[0] == 'g' ? name : nullptr;
}
unsigned BG_GetClientFieldVersion(const char *set, const char *field)
{
	sent.text = set;
	sent.field = field;
	return set == field ? 0xFFFF0001 : 36;
}
scr_animtree_t Scr_GetAnimTree(scriptInstance_t inst, unsigned index, unsigned user)
{
	ReadArgument(inst, index, user);
	return {reinterpret_cast<XAnim_s *>(&sent)};
}
void BG_AnimStateDef_Precache(int aiIndex, scr_animtree_t tree, unsigned short name)
{
	sent.id = aiIndex;
	sent.tree = tree;
	sent.name = name;
}

extern "C" MS char *Format(const char *fmt, unsigned long long arg, unsigned long long arg2, int value)
{
	if (!strcmp(fmt, "%g"))
	{
		double number;
		memcpy(&number, &arg, sizeof(arg));
		return va(fmt, number);
	}
	if (fmt[0] == '"')
		return va(fmt, reinterpret_cast<const char *>(arg), static_cast<int>(arg2));
	return va(fmt, static_cast<int>(arg), reinterpret_cast<const char *>(arg2), value);
}
extern "C" MS void Send(client_t *cl, svscmd_type type, const char *fmt, const char *text)
{
	SV_SendServerCommand(cl, type, fmt, text);
}
extern "C" MS void SendOne(ClientNum_t num, svscmd_type type, const char *text)
{
	SV_GameSendServerCommand(num, type, text);
}
extern "C" MS void Construct(int first, int last, const char *ctx, char *out, unsigned limit)
{
	Scr_ConstructMessageString(first, last, ctx, out, limit);
}
extern "C" MS void Config(int index, const char *text) { SV_SetConfigstring(index, text); }
extern "C" MS void EndTime(int time) { SV_SetGameEndTime(time); }
extern "C" MS int Map(const char *name) { return SV_MapExists(name); }
extern "C" MS const char *GameType(const char *name) { return Scr_GetGameTypeNameForScript(name); }
extern "C" MS unsigned Version(const char *set, const char *field) { return BG_GetClientFieldVersion(set, field); }
extern "C" MS scr_animtree_t Tree(scriptInstance_t inst, unsigned i, unsigned user) { return Scr_GetAnimTree(inst, i, user); }
extern "C" MS void Precache(int aiIndex, scr_animtree_t tree, unsigned short name)
{
	BG_AnimStateDef_Precache(aiIndex, tree, name);
}

static char strings[76];
extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "map one");
	strcpy(strings + 52, "game type");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[4]) = scrMemTreePub;
	const float times[] = {0.0f, 0.0005f, -0.00151f, 0.5f, -0.5f, 1.75f, 1.25e12f};
	for (int seed = 0; seed < 84; ++seed)
	{
		args.count = 1 + seed % 4;
		args.numbers[0] = seed * -8.25f;
		args.numbers[1] = times[seed % 7];
		args.strings[0] = 1 + seed % 2;
		args.strings[1] = 1 + (seed / 2) % 2;
		args.strings[2] = seed + 0x12345;
		args.entity.entnum = seed % 18;
		args.entity.classnum = seed % 5 == 1;
		g_entities[args.entity.entnum].s.number = binary.entities[args.entity.entnum].s.number = (seed + 1) % 18;
		for (int j = 0; j < 4; ++j)
			args.integers[j] = 73 * j - seed;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			sent = {};
			RunScript(binary, methods[i], image + rvas[i]);
			Output expected = sent;
			ScriptResult vm = result;
			sent = {};
			RunScript(source, methods[i], nullptr);
			if (memcmp(&sent, &expected, sizeof(sent)) || memcmp(&result, &vm, sizeof(result)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
