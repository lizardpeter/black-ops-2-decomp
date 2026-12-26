// qcommon/com_gametypesettings.cpp (CoDMPServer_PC: com_gametypesettings.obj), the Store build's functions: a private
// match's own rules, kept in a DDL buffer.
#ifdef T6_STORE
#define T6_SOURCE "qcommon/com_gametypesettings.cpp"

#include <stdlib.h>
#include <string.h>

#include "bgame/bg_weapons_attachment_store.h"
#include "ddl/ddl.h"
#include "ddl/ddl_state.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/q_shared.h"

enum GameTypeSettingsType : int;
enum { GAMETYPE_SETTINGS_FAST_COUNT = 9 };  // name made up: the settings whose place is looked up once

extern unsigned char s_currentGametypeSettings[];
extern ddlState_t s_ddlStateFastSettings[GAMETYPE_SETTINGS_FAST_COUNT];  // name made up
extern ddlState_t s_ddlStateRestrictedItems;
extern ddlState_t s_ddlStateRestrictedAttachments;

struct GametypeSettingsUploadInfo  // name made up: s_uploadInfo's
{
	int numTags;
	char fileName[256];
	char name[22];
	char description[64];
};
T6_STATIC GametypeSettingsUploadInfo s_uploadInfo T6_AT("", "s_uploadInfo");

int BG_UnlockablesGetItemIndexFromRef(const char *itemName);
eAttachment BG_GetAttachmentIndex(const char *name);
ddlPrimitiveTypes_e Com_GametypeSettings_GetDDLMemberTypeForSetting(const char *settingName);  // -1 for no such one
bool Com_GametypeSettings_SetUInt(const char *settingName, unsigned int value);
bool Com_GametypeSettings_SetFloat(const char *settingName, float value);

// qcommon/com_gametypesettings.cpp (1403950E0). The server's looks a setting up by its name.
unsigned int Com_GametypeSettings_GetUInt(GameTypeSettingsType setting)
{
	if ((unsigned int)setting >= GAMETYPE_SETTINGS_FAST_COUNT)
		return 0;
	return DDL_GetUInt(&s_ddlStateFastSettings[setting], s_currentGametypeSettings);
}

// The flag of one item or attachment in a list of them.
static inline void Com_GametypeSettings_Restrict(const ddlState_t *list, int index)  // name made up
{
	ddlState_t state;
	if (DDL_MoveTo(list, &state, 1, va("%d", index)))
		DDL_SetUInt(&state, 1, s_currentGametypeSettings);
}

// 006B90D0  qcommon/com_gametypesettings.cpp:381 (140395580)
void Com_GametypeSettings_RestrictItem_f()
{
	if (Cmd_Argc() != 2)
		return;
	const int itemIndex = BG_UnlockablesGetItemIndexFromRef(Cmd_Argv(1));
	if (itemIndex != -1)
		Com_GametypeSettings_Restrict(&s_ddlStateRestrictedItems, itemIndex);
}

// qcommon/com_gametypesettings.cpp (140395640)
void Com_GametypeSettings_RestrictAttachment_f()
{
	if (Cmd_Argc() != 2)
		return;
	const eAttachment attachment = BG_GetAttachmentIndex(Cmd_Argv(1));
	if (attachment != 30)  // ATTACHMENT_TYPE_COUNT
		Com_GametypeSettings_Restrict(&s_ddlStateRestrictedAttachments, attachment);
}

// qcommon/com_gametypesettings.cpp (140395470): "gametype_setting <name> <value>"
void Com_GametypeSettings_GametypeSetting_f()
{
	const int argc = Cmd_Argc();
	if (argc < 2)
		return;
	const char *settingName = Cmd_Argv(1);
	const int type = Com_GametypeSettings_GetDDLMemberTypeForSetting(settingName);
	if (type == -1 || argc < 3)
		return;
	if (type == 5 || type == 6)  // DDL_FLOAT_TYPE, DDL_FIXEDPOINT_TYPE
		Com_GametypeSettings_SetFloat(settingName, (float)atof(Cmd_Argv(2)));
	else
		Com_GametypeSettings_SetUInt(settingName, atoi(Cmd_Argv(2)));
}

// 006B8EF0  qcommon/com_gametypesettings.cpp:821 (140396B40)
void Com_GametypeSettings_ClearUploadInfo_f()
{
	memset(s_uploadInfo.description, 0, sizeof(s_uploadInfo.description));
	memset(s_uploadInfo.name, 0, sizeof(s_uploadInfo.name));
	memset(s_uploadInfo.fileName, 0, sizeof(s_uploadInfo.fileName));
	s_uploadInfo.numTags = 0;
}
#endif
