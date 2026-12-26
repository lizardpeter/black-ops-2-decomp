// bgame/bg_weapons_attachment.h: mp/attachmenttable.csv, the attachments and the weapon options (camouflage, reticles
// and so on) a class can have. Store x64 layout.
#pragma once
#include "bgame/bg_public.h"

#ifdef T6_STORE

struct StringTable;

enum
{
	ATTACHMENT_NONE = 0,
	ATTACHMENT_TYPE_COUNT = 0x1E,
	ATTACHMENT_INVALID = 0x1E,

	MAX_WEAPON_OPTIONS = 100,  // 72 in the server
};

enum eAttachmentPoint
{
	ATTACHMENT_POINT_NONE = 0,
	ATTACHMENT_POINT_TOP = 1,
	ATTACHMENT_POINT_BOTTOM = 2,
	ATTACHMENT_POINT_TRIGGER = 3,
	ATTACHMENT_POINT_MUZZLE = 4,
	ATTACHMENT_POINT_GUNPERK = 5,
	ATTACHMENT_POINT_COUNT = 6,
};

enum eWeaponOptionGroup
{
	WEAPONOPTION_GROUP_CAMO = 0,
	WEAPONOPTION_GROUP_TAG = 1,
	WEAPONOPITON_GROUP_EMBLEM = 2,
	WEAPONOPTION_GROUP_RETICLE = 3,
	WEAPONOPTION_GROUP_LENS = 4,
	WEAPONOPTION_GROUP_RETICLE_COLOR = 5,
	WEAPONOPTION_GROUP_COUNT = 6,
};

// The table's columns that are read (eAttachmentTableColumns); the names are descriptive.
enum
{
	ATTACHMENT_COLUMN_POINT = 1,
	ATTACHMENT_COLUMN_GROUP = 2,  // s_attachmentGroupNames
	ATTACHMENT_COLUMN_DISPLAY_NAME = 3,
	ATTACHMENT_COLUMN_REFERENCE = 4,
	ATTACHMENT_COLUMN_COUNT = 5,
	ATTACHMENT_COLUMN_IMAGE = 6,
	ATTACHMENT_COLUMN_DESCRIPTION = 7,
	ATTACHMENT_COLUMN_COMPATIBLE = 11,
	ATTACHMENT_COLUMN_ALLOCATION_COST = 12,
	ATTACHMENT_COLUMN_UNLOCK_LEVEL = 13,
	ATTACHMENT_COLUMN_UNLOCK_PLEVEL = 14,
	ATTACHMENT_COLUMN_IS_ELITE = 18,
};

struct WeaponAttachmentTableEntry
{
	const char *displayName;
	const char *referenceName;
	const char *pointName;
	const char *imageName;
	const char *description;
	char allocationCost;
	char count;
	char unlockLvl;
	signed char unlockPLevel : 7;
	unsigned char isElite : 1;
	int referenceHash;
};
static_assert(sizeof(WeaponAttachmentTableEntry) == 0x30, "WeaponAttachmentTableEntry (Store)");
static_assert(__builtin_offsetof(WeaponAttachmentTableEntry, referenceHash) == 0x2C, "WeaponAttachmentTableEntry (Store)");

struct AttachmentTableEntry
{
	int attachmentIndex;  // eAttachment
	int attachmentPointIndex;  // eAttachmentPoint
	WeaponAttachmentTableEntry values;
	unsigned long long compatibleAttachments;  // a bit for each eAttachment
	bool isValid;
};
static_assert(sizeof(AttachmentTableEntry) == 0x48, "AttachmentTableEntry (Store)");  // 1406540B7
static_assert(__builtin_offsetof(AttachmentTableEntry, compatibleAttachments) == 0x38, "AttachmentTableEntry (Store)");

struct WeaponOptionTableEntry
{
	short weaponOptionIndex;
	short subOtionIndex;  // sic: its place in its group
	int weaponOptionGroup;  // eWeaponOptionGroup
	WeaponAttachmentTableEntry values;
	bool isValid;
};
static_assert(sizeof(WeaponOptionTableEntry) == 0x40, "WeaponOptionTableEntry (Store)");  // 140653D89
static_assert(__builtin_offsetof(WeaponOptionTableEntry, isValid) == 0x38, "WeaponOptionTableEntry.isValid (Store)");

const char *BG_GetAttachmentName(int index);
eAttachment BG_GetAttachmentIndex(const char *name);
int BG_GetWeaponOptionUnlockPLevel(int weaponOption);
int BG_GetWeaponOptionFromName(const char *optionName);
void BG_LoadWeaponAttachmentTableRow(const StringTable *attachmentTable, int row, WeaponAttachmentTableEntry *entry);
void BG_LoadAttachmentRow(const StringTable *attachmentTable, int row, AttachmentTableEntry *entry, int *count);
void BG_LoadWeaponOptions(const StringTable *attachmentTable);
void BG_LoadWeaponAttachmentTable(bool isMpMap);

#endif
