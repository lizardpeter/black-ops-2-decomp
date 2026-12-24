// game/g_hudelem.cpp, Store build: hud elements' script commands. Each comment gives the server's address and the Store
// MP's.
#define T6_SOURCE "game/g_hudelem.cpp"
#ifdef T6_STORE
#include "game/g_hudelem_store.h"
#include "game/g_script_args_store.h"
#include "gfx_d3d/r_font.h"
#include "ui/ui.h"

#include <stdio.h>

void BG_LerpHudColors(const hudelem_s *elem, int time, hudelem_color_t *toColor);
enum msgLocErrType_t { LOCMSG_SAFE = 0 };
const char *SEH_LocalizeTextMessage(const char *pszInputBuffer, const char *pszMessageType, msgLocErrType_t errType);
const char *Scr_GetGameTypeNameForScript(const char *pszGameTypeScript);
extern "C" char *strncat(char *dst, const char *src, size_t count);

enum
{
	// hudelem_s.type; descriptive, from the commands that make them
	HE_TYPE_TEXT = 1,
	HE_TYPE_GAMETYPE = 5,
	HE_TYPE_MATERIAL = 8,
	HE_TYPE_WAYPOINT = 0xF,

	HUDELEMFLAG_WAYPOINT_OPTION = 0x1000,  // hudelem_s.flags; name made up, setwaypoint's fourth argument
	MAX_FADE_SECONDS = 60,
	MAX_SOUND_IDS = 32,
};

// name made up (Call of Duty 4's HudElem_ClearTypeSettings, inlined): what one type of element would leave to the next
static void HudElem_ClearTypeSettings(game_hudelem_s *hud)
{
	hud->elem.width = 0;
	hud->elem.height = 0;
	hud->elem.materialIndex = 0;
	hud->elem.fromX = 0.0f;
	hud->elem.fromY = 0.0f;
	hud->elem.fromAlignOrg = 0;
	hud->elem.fromAlignScreen = 0;
	hud->elem.fromWidth = 0;
	hud->elem.fromHeight = 0;
	hud->elem.scaleStartTime = 0;
	hud->elem.scaleTime = 0;
	hud->elem.time = 0;
	hud->elem.duration = 0;
	hud->elem.value = 0.0f;
	hud->elem.text = 0;
}

// 005DF530 (14028EEB0): the string's place among a field's names goes into the field's bits
void HudElem_SetEnumString(game_hudelem_s *hud, const game_hudelem_field_t *f, const char **names, int nameCount)
{
	char *field = reinterpret_cast<char *>(hud) + f->ofs;
	int value;
	switch (f->size)
	{
	case 1:
		value = *field;
		break;
	case 2:
		value = *reinterpret_cast<short *>(field);
		break;
	case 4:
		value = *reinterpret_cast<int *>(field);
		break;
	default:
		value = 0;
		break;
	}
	const char *selected = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	for (int i = 0; i < nameCount; ++i)
	{
		if (I_stricmp(selected, names[i]))
			continue;
		value = (value & ~(f->mask << (f->shift & 31))) | i << (f->shift & 31);
		if (f->size == 1)
			*field = static_cast<char>(value);
		else if (f->size == 2)
			*reinterpret_cast<short *>(field) = static_cast<short>(value);
		else if (f->size == 4)
			*reinterpret_cast<int *>(field) = value;
		return;
	}
	char errormsg[2048];
	sprintf(errormsg, "\"%s\" is not a valid value for hudelem field \"%s\"\nShould be one of:", selected, f->name);
	for (int i = 0; i < nameCount; ++i)
	{
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wstrncat-size"
		strncat(errormsg, va(" %s", names[i]), sizeof(errormsg));  // the original's size: not what is left of it
#pragma clang diagnostic pop
		errormsg[sizeof(errormsg) - 1] = '\0';
	}
	SCR_ERROR(errormsg);
}

// 005E25D0 (140291910)
void HECmd_SetText(scr_entref_t entref)
{
	game_hudelem_s *hud = HECmd_GetHudElem(entref);
	HudElem_ClearTypeSettings(hud);
	char string[1024];
	Scr_ConstructMessageString(0, Scr_GetNumParam(SCRIPTINSTANCE_SERVER) - 1, "Hud Elem String", string,
	                           sizeof(string));
	hud->elem.type = HE_TYPE_TEXT;
	hud->elem.text = static_cast<short>(G_LocalizedStringIndex(string));
}

// 005E1A90 (140291990)
void HECmd_ClearAllTextAfterHudElem(scr_entref_t entref)
{
	game_hudelem_s *hud = HECmd_GetHudElem(entref);
	if (!hud->elem.text)
	{
		SCR_ERROR("Hud elem doesn't reference any text.  Make sure to call setText before using "
		          "clearAllTextAfterHudElem.");
	}
	for (int i = hud->elem.text + 1; i < MAX_LOCALIZED_STRINGS; ++i)
		SV_SetConfigstring(CS_LOCALIZED_STRINGS + i, "");
}

// 005E26B0 (140291A00)
void HECmd_SetMaterial(scr_entref_t entref)
{
	game_hudelem_s *hud = HECmd_GetHudElem(entref);
	int numParam = Scr_GetNumParam(SCRIPTINSTANCE_SERVER);
	if (numParam != 1 && numParam != 3)
		SCR_ERROR("USAGE: <hudelem> setShader(\"materialname\"[, optional_width, optional_height]);");
	int materialIndex = G_MaterialIndex(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	int width = 0;
	int height = 0;
	if (numParam != 1)
	{
		width = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
		if (width < 0)
			Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, va("width %i < 0", width));
		height = Scr_GetInt(SCRIPTINSTANCE_SERVER, 2);
		if (height < 0)
			Scr_ParamError(SCRIPTINSTANCE_SERVER, 2, va("height %i < 0", height));
	}
	HudElem_ClearTypeSettings(hud);
	hud->elem.type = HE_TYPE_MATERIAL;
	hud->elem.materialIndex = static_cast<unsigned char>(materialIndex);
	hud->elem.width = static_cast<short>(width);
	hud->elem.height = static_cast<short>(height);
}

// 005E2E10 (1402920B0)
void HECmd_SetWaypoint(scr_entref_t entref)
{
	game_hudelem_s *hud = HECmd_GetHudElem(entref);
	int numParam = Scr_GetNumParam(SCRIPTINSTANCE_SERVER);
	int constantSize = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	hud->elem.type = HE_TYPE_WAYPOINT;
	hud->elem.value = static_cast<float>(constantSize);
	if (numParam == 1)
		hud->elem.offscreenMaterialIdx = 0;
	if (numParam > 1)
	{
		const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 1);
		if (name && *name)
			hud->elem.offscreenMaterialIdx = static_cast<unsigned char>(G_MaterialIndex(name));
	}
	if (numParam > 2)
		hud->elem.time = Scr_GetInt(SCRIPTINSTANCE_SERVER, 2);
	if (numParam > 3 && Scr_GetInt(SCRIPTINSTANCE_SERVER, 3))
		hud->elem.flags |= HUDELEMFLAG_WAYPOINT_OPTION;
}

// 005E2F20 (1402921F0)
void HECmd_FadeOverTime(scr_entref_t entref)
{
	game_hudelem_s *hud = HECmd_GetHudElem(entref);
	float seconds = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (!(seconds > 0.0f))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("fade time %g <= 0", seconds));
	else if (seconds > MAX_FADE_SECONDS)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("fade time %g > 60", seconds));
	BG_LerpHudColors(&hud->elem, level.time, &hud->elem.fromColor);
	hud->elem.fadeStartTime = level.time;
	hud->elem.fadeTime = static_cast<short>(RoundHalfUp(seconds * 1000.0f));
}

// 005E3270 (140292500)
void HECmd_MoveOverTime(scr_entref_t entref)
{
	game_hudelem_s *hud = HECmd_GetHudElem(entref);
	float seconds = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (!(seconds > 0.0f))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("move time %g <= 0", seconds));
	else if (seconds > MAX_FADE_SECONDS)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("move time %g > 60", seconds));
	hud->elem.moveStartTime = level.time;
	hud->elem.moveTime = static_cast<short>(RoundHalfUp(seconds * 1000.0f));
	hud->elem.fromX = hud->elem.x;
	hud->elem.fromY = hud->elem.y;
	hud->elem.fromAlignOrg = hud->elem.alignOrg;
	hud->elem.fromAlignScreen = hud->elem.alignScreen;
}

// 005E1C70 (140292740)
void HECmd_SetGameTypeString(scr_entref_t entref)
{
	game_hudelem_s *hud = HECmd_GetHudElem(entref);
	const char *gameType = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	if (!gameType || !Scr_GetGameTypeNameForScript(gameType))
		return;
	SV_SetConfigstring(CS_GAMETYPE_NAME, gameType);
	HudElem_ClearTypeSettings(hud);
	hud->elem.type = HE_TYPE_GAMETYPE;
	hud->elem.value = 20.0f;
}

// 005E3370 (140292860)
void HECmd_SetPulseFX(scr_entref_t entref)
{
	game_hudelem_s *hud = HECmd_GetHudElem(entref);
	hud->elem.fxBirthTime = level.time;
	unsigned short *times[] = {&hud->elem.fxLetterTime, &hud->elem.fxDecayStartTime, &hud->elem.fxDecayDuration};
	for (int i = 0; i < 3; ++i)
	{
		int time = Scr_GetInt(SCRIPTINSTANCE_SERVER, i);
		if (time < 0)
			Scr_ParamError(SCRIPTINSTANCE_SERVER, i, va("Time (%i) must be greater than zero.", time));
		*times[i] = static_cast<unsigned short>(time);
	}
	if (hud->clientNum == MAX_GENTITIES - 1)
	{
		SCR_ERROR("SetPulseFX called on a non-client entity hud element\n");
		return;
	}
	playerState_s *ps = &level.clients[hud->clientNum].ps;
	ps->hudElemLastAssignedSoundID = (ps->hudElemLastAssignedSoundID + 1) % MAX_SOUND_IDS;
	if (!ps->hudElemLastAssignedSoundID)
		ps->hudElemLastAssignedSoundID = 1;
	hud->elem.soundID = static_cast<unsigned char>(ps->hudElemLastAssignedSoundID);
}

// 005E1DD0 (140292D20, with UI_TextWidth inlined for a scale of 1)
void HECmd_GetTextWidth(scr_entref_t entref)
{
	game_hudelem_s *hud = HECmd_GetHudElem(entref);
	if (hud->elem.type != HE_TYPE_TEXT)
		SCR_ERROR("GetTextWidth called on a non text type hud elem");
	char text[128];
	SV_GetConfigstring(CS_LOCALIZED_STRINGS + hud->elem.text, text, sizeof(text));
	const char *localized = SEH_LocalizeTextMessage(text, text, LOCMSG_SAFE);
	if (!localized)
		localized = text;
	Font_s *font = UI_GetFontHandleDefault(hud->elem.fontScale);
	float scale = 48.0f / static_cast<float>(font->pixelHeight);
	int width = RoundHalfUp(static_cast<float>(R_TextWidth(INVALID_LOCAL_CLIENT, localized, 0, font)) * scale);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, width / 2);
}
#endif
