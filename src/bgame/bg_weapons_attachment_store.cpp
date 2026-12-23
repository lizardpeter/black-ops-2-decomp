// bgame/bg_weapons_attachment.cpp (CoDMPServer_PC: bg_weapons_attachment.obj)
//
// mp/attachmenttable.csv: the attachments, what each goes with and the weapon options. Store builds.
#ifdef T6_STORE
#define T6_SOURCE "bgame/bg_weapons_attachment.cpp"

#include "bgame/bg_weapons_attachment_store.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/q_parse_store.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

T6_STATIC const char *s_attachmentNames[ATTACHMENT_TYPE_COUNT] T6_AT("", "s_attachmentNames")
	T6_INIT(= { "none", "acog", "dualclip", "dualoptic", "dw", "extbarrel", "extclip", "extramags", "fastads", "fastreload",
	            "fmj", "gl", "grip", "holo", "ir", "is", "longbreath", "mk", "mms", "rangefinder", "reflex", "rf", "sf",
	            "silencer", "stackfire", "stalker", "steadyaim", "swayreduc", "tacknife", "vzoom" });
T6_STATIC const char *s_attachmentPointNames[ATTACHMENT_POINT_COUNT] T6_AT("", "s_attachmentPointNames")
	T6_INIT(= { "none", "top", "bottom", "trigger", "muzzle", "gunperk" });
T6_STATIC const char *s_attachmentGroupNames[2] T6_AT("", "s_attachmentGroupNames") T6_INIT(= { "attachment", "weaponoption" });
T6_STATIC const char *s_weaponOptionGroupNames[WEAPONOPTION_GROUP_COUNT] T6_AT("", "s_weaponOptionGroupNames")
	T6_INIT(= { "camo", "tag", "emblem", "reticle", "lens", "reticle_color" });
T6_STATIC int s_attachmentNameHashes[ATTACHMENT_TYPE_COUNT] T6_AT("", "s_attachmentNameHashes");
T6_STATIC AttachmentTableEntry s_weaponTableAttachments[ATTACHMENT_TYPE_COUNT] T6_AT("", "s_weaponTableAttachments");
T6_STATIC int s_numWeaponTableAttachments T6_AT("", "s_numWeaponTableAttachments");
T6_STATIC WeaponOptionTableEntry s_weaponTableWeaponOptions[MAX_WEAPON_OPTIONS] T6_AT("", "s_weaponTableWeaponOptions");
T6_STATIC int s_numweaponTableWeaponOptions T6_AT("", "s_numweaponTableWeaponOptions");
T6_STATIC int s_numweaponTableWeaponOptionsForGroup[WEAPONOPTION_GROUP_COUNT] T6_AT("", "s_numweaponTableWeaponOptionsForGroup");
T6_STATIC int s_weaponOptionListForGroup[WEAPONOPTION_GROUP_COUNT][MAX_WEAPON_OPTIONS] T6_AT("", "s_weaponOptionListForGroup");

extern "C" unsigned int store_143ED8224;  // the game mode bits Com_GameMode_IsMode tests
bool G_ExitAfterConnectPaths();  // game/g_main_common.cpp

// ---- inlined helpers -------------------------------------------------------------------------------------------

// qcommon/com_gamemodes.cpp:119
enum GameModes
{
	GAMEMODE_LOCAL_SPLITSCREEN = 2,
	GAMEMODE_THEATER = 5,
	GAMEMODE_LEAGUE_MATCH = 6,
};
static bool Com_GameMode_IsMode(GameModes mode)
{
	return (store_143ED8224 & (1u << mode)) != 0;
}

// 00955800  bg_unlockable_items_mp.cpp:1421. Online the server has a dvar for it, allItemsUnlocked; the Store does not.
static bool BG_UnlockablesAllItemsUnlocked()
{
	if (Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH))
		return true;
	const bool online = Com_SessionMode_IsMode(SESSIONMODE_ONLINE);
	const bool privateMatch = Com_SessionMode_IsMode(SESSIONMODE_PRIVATE);
	if (online && !privateMatch)
		return false;
	return Com_GameMode_IsMode(GAMEMODE_LOCAL_SPLITSCREEN) || Com_SessionMode_IsMode(SESSIONMODE_SYSTEMLINK) ||
	       (online && privateMatch && !Com_GameMode_IsMode(GAMEMODE_THEATER));
}

// universal/q_shared.h:1048, without its length
static int Com_HashString(const char *fname)
{
	if (!fname)
		return 0;
	int hash = 0x1505;
	for (; *fname; ++fname)
		hash = hash * 33 + tolower(*fname);
	return hash;
}

// 0076BC00  universal/com_stringtable.cpp:214
static const char *StringTable_GetColumnValueForRow(const StringTable *table, int row, int column)
{
	if (column >= table->columnCount || row >= table->rowCount || row < 0)
		return "";
	const char *value = table->values[table->columnCount * row + column].string;
	return value ? value : "";
}

// universal/q_parse.cpp:213, 235 and 1077
static void Com_EndParseSession()
{
	ParseThreadInfo *info = Com_GetParseThreadInfo();
	if (!info->parseInfoNum)
		Com_Error(ERR_FATAL, "\x15" "Com_EndParseSession: session underflow");
	--info->parseInfoNum;
}

static void Com_SetSpaceDelimited(bool spaceDelimited)
{
	ParseThreadInfo *info = Com_GetParseThreadInfo();
	info->parseInfo[info->parseInfoNum].spaceDelimited = spaceDelimited;
}

static const char *Com_ParseOnLine(const char **data_p)
{
	ParseThreadInfo *info = Com_GetParseThreadInfo();
	parseInfo_t *parse = &info->parseInfo[info->parseInfoNum];
	if (parse->ungetToken)
	{
		parse->ungetToken = false;
		if (!parse->spaceDelimited)
			return parse->token;
		*data_p = parse->backup_text;
		parse->lines = parse->backup_lines;
	}
	return Com_ParseExt(data_p, 0);
}

// 00971CF0, 00971D80  bg_weapons_attachment.cpp:108, 159
static const char *BG_GetAttachmentName(int index)
{
	return index == ATTACHMENT_INVALID ? nullptr : s_attachmentNames[index];
}

static int BG_GetAttachmentPointIndex(const char *name)
{
	if (name && *name)
	{
		for (int i = 0; i < ATTACHMENT_POINT_COUNT; ++i)
		{
			if (!I_strcmp(name, s_attachmentPointNames[i]))
				return i;
		}
	}
	return ATTACHMENT_POINT_COUNT;
}

// ----------------------------------------------------------------------------------------------------------------

// 00971D40  bg_weapons_attachment.cpp:130 (140653500)
eAttachment BG_GetAttachmentIndex(const char *name)
{
	if (name && *name)
	{
		const int hash = Com_HashString(name);
		for (int i = 0; i < ATTACHMENT_TYPE_COUNT; ++i)
		{
			if (s_attachmentNameHashes[i] == hash)
				return (eAttachment)i;
		}
	}
	return (eAttachment)ATTACHMENT_INVALID;
}

// 00972370  bg_weapons_attachment.cpp:479 (140653650)
int BG_GetWeaponOptionUnlockPLevel(int weaponOption)
{
	if (BG_UnlockablesAllItemsUnlocked() || weaponOption < 0)
		return 0;
	int optionCount = 0;
	for (int group = 0; group < WEAPONOPTION_GROUP_COUNT; ++group)
		optionCount += s_numweaponTableWeaponOptionsForGroup[group];
	if (weaponOption >= optionCount || !s_weaponTableWeaponOptions[weaponOption].isValid)
		return 0;
	return s_weaponTableWeaponOptions[weaponOption].values.unlockPLevel;
}

// 00972490  bg_weapons_attachment.cpp:529 (1406536E0)
int BG_GetWeaponOptionFromName(const char *optionName)
{
	const int hash = Com_HashString(optionName);
	for (int i = 0; i < s_numweaponTableWeaponOptions; ++i)
	{
		const WeaponOptionTableEntry *option = &s_weaponTableWeaponOptions[i];
		if (option->isValid && option->values.referenceHash == hash && !I_stricmp(option->values.referenceName, optionName))
			return option->weaponOptionIndex;
	}
	return -1;
}

// 00972530  bg_weapons_attachment.cpp:545 (1406537A0): the columns an attachment and a weapon option share
void BG_LoadWeaponAttachmentTableRow(const StringTable *attachmentTable, int row, WeaponAttachmentTableEntry *entry)
{
	entry->referenceName = StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_REFERENCE);
	entry->referenceHash = Com_HashString(entry->referenceName);
	entry->pointName = StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_POINT);
	entry->displayName = StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_DISPLAY_NAME);
	entry->imageName = StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_IMAGE);
	entry->description = StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_DESCRIPTION);
	entry->allocationCost = (char)atoi(StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_ALLOCATION_COST));
	entry->count = (char)atoi(StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_COUNT));
	entry->unlockLvl = (char)atoi(StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_UNLOCK_LEVEL));
	entry->unlockPLevel = atoi(StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_UNLOCK_PLEVEL));
	entry->isElite = atoi(StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_IS_ELITE));
}

// 00972680  bg_weapons_attachment.cpp:577 (140653A60)
//
// The server says so when a name in the list of compatible attachments is unknown; the Store sets the bit past the
// last attachment, as the server does after it.
void BG_LoadAttachmentRow(const StringTable *attachmentTable, int row, AttachmentTableEntry *entry, int *count)
{
	BG_LoadWeaponAttachmentTableRow(attachmentTable, row, &entry->values);
	entry->attachmentIndex = BG_GetAttachmentIndex(entry->values.referenceName);
	entry->attachmentPointIndex = BG_GetAttachmentPointIndex(entry->values.pointName);
	entry->values.referenceName = BG_GetAttachmentName(entry->attachmentIndex);
	entry->values.pointName =
		entry->attachmentPointIndex == ATTACHMENT_POINT_COUNT ? nullptr : s_attachmentPointNames[entry->attachmentPointIndex];

	entry->compatibleAttachments = 0;
	const char *parseLocation = StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_COMPATIBLE);
	Com_BeginParseSession("compatibleAttachments");
	Com_SetSpaceDelimited(false);
	for (;;)
	{
		const char *name = Com_ParseOnLine(&parseLocation);
		if (!parseLocation || !name)
			break;
		entry->compatibleAttachments |= 1ULL << BG_GetAttachmentIndex(name);
	}
	Com_EndParseSession();
	++*count;
	entry->isValid = true;
}

// Inlined, 00972920  bg_weapons_attachment.cpp:631. An option of an unknown group counts but is not valid; the server
// warns about it.
static void BG_LoadWeaponOptionRow(const StringTable *attachmentTable, int row, WeaponOptionTableEntry *entry, short *count)
{
	BG_LoadWeaponAttachmentTableRow(attachmentTable, row, &entry->values);
	entry->weaponOptionIndex = *count;
	int group = WEAPONOPTION_GROUP_COUNT;
	const char *groupName = entry->values.pointName;
	if (groupName && *groupName)
	{
		for (group = 0; group < WEAPONOPTION_GROUP_COUNT; ++group)
		{
			if (!I_stricmp(groupName, s_weaponOptionGroupNames[group]))
				break;
		}
	}
	entry->weaponOptionGroup = group;
	if (group != WEAPONOPTION_GROUP_COUNT)
		entry->isValid = true;
	++*count;
}

// 00972AE0  bg_weapons_attachment.cpp:668 (140653CC0)
//
// The weapon options, and for each group a list of its options.
void BG_LoadWeaponOptions(const StringTable *attachmentTable)
{
	if (!attachmentTable)
		return;
	memset(s_weaponTableWeaponOptions, 0, sizeof(s_weaponTableWeaponOptions));
	short count = 0;
	for (int row = 0; row < attachmentTable->rowCount; ++row)
	{
		if (I_stricmp(StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_GROUP), s_attachmentGroupNames[1]))
			continue;
		if (count >= MAX_WEAPON_OPTIONS)
			break;
		BG_LoadWeaponOptionRow(attachmentTable, row, &s_weaponTableWeaponOptions[s_numweaponTableWeaponOptions], &count);
		++s_numweaponTableWeaponOptions;
	}

	memset(s_weaponOptionListForGroup, 0, sizeof(s_weaponOptionListForGroup));
	for (int group = 0; group < WEAPONOPTION_GROUP_COUNT; ++group)
		s_numweaponTableWeaponOptionsForGroup[group] = 0;
	for (int group = 0; group < WEAPONOPTION_GROUP_COUNT; ++group)
	{
		short inGroup = 0;
		for (int i = 0; i < s_numweaponTableWeaponOptions; ++i)
		{
			WeaponOptionTableEntry *option = &s_weaponTableWeaponOptions[i];
			if (!option->isValid || option->weaponOptionGroup != group)
				continue;
			option->subOtionIndex = inGroup;
			s_weaponOptionListForGroup[group][inGroup] = i;
			++inGroup;
		}
		s_numweaponTableWeaponOptionsForGroup[group] = inGroup;
	}
}

// 00972C50  bg_weapons_attachment.cpp:720 (140653EF0)
//
// The server also checks the names' order and hashes and that attachments go with each other both ways; the Store
// builds have none of it.
void BG_LoadWeaponAttachmentTable(bool)
{
	T6_STATIC bool firstTime T6_AT("BG_LoadWeaponAttachmentTable", "firstTime") T6_INIT(= true);

	s_numWeaponTableAttachments = 0;
	s_numweaponTableWeaponOptions = 0;
	if (G_ExitAfterConnectPaths())
		return;
	if (firstTime)
	{
		firstTime = false;
		for (int i = 0; i < ATTACHMENT_TYPE_COUNT; ++i)
			s_attachmentNameHashes[i] = Com_HashString(s_attachmentNames[i]);
	}

	const StringTable *attachmentTable = nullptr;
	StringTable_GetAsset("mp/attachmenttable.csv", &attachmentTable);
	if (!attachmentTable->columnCount || !attachmentTable->rowCount)
		Com_Error(ERR_DROP, "\x15" "Couldn't load file or file is invalid '%s'", "mp/attachmenttable.csv");
	int count = 0;
	for (int row = 0; row < attachmentTable->rowCount; ++row)
	{
		if (I_stricmp(StringTable_GetColumnValueForRow(attachmentTable, row, ATTACHMENT_COLUMN_GROUP), s_attachmentGroupNames[0]))
			continue;
		if (count >= ATTACHMENT_TYPE_COUNT)
			break;
		AttachmentTableEntry *entry = &s_weaponTableAttachments[s_numWeaponTableAttachments];
		BG_LoadAttachmentRow(attachmentTable, row, entry, &count);
		if (entry->attachmentIndex != ATTACHMENT_INVALID)
			++s_numWeaponTableAttachments;
	}
	BG_LoadWeaponOptions(attachmentTable);
}
#endif
