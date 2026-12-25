// bgame/bg_weapons_load_obj.cpp (CoDMPServer_PC: bg_weapons_load_obj.obj)
//
// Weapons, their flame tables and their strings from text files. Store builds.
#ifdef T6_STORE
#define T6_SOURCE "bgame/bg_weapons_load_obj.cpp"

#include "bgame/bg_weapons_store.h"
#include "database/db_registry.h"
#include "t6_static.h"
#include "universal/com_files_store.h"

#include <string.h>

extern int surfaceTypeSoundListCount;
extern flameTable *bg_flameTables[8];
extern unsigned int bg_nextParseFlameTableIndex;
T6_STATIC int s_numWeaponGripAnimSubstrings T6_AT("", "s_numWeaponGripAnimSubstrings");

// 00974CA0  bg_weapons_load_obj.cpp:1946 (inlined in BG_ClearWeaponDef 1406546B0)
void BG_ClearWeaponDefInternal()
{
	surfaceTypeSoundListCount = 0;
}

// 009758D0  bg_weapons_load_obj.cpp:2308 (140657050)
//
// The distances from which a weapon does less damage: the first and the last are never left at 0, and none may be
// shorter than the one before it.
void BG_CheckWeaponDamageRanges(WeaponVariantDef *weapVariantDef)
{
	WeaponDef *weapDef = weapVariantDef->weapDef;
	if (!(weapDef->damageRange[0] > 0.0f))
		weapDef->damageRange[0] = 999999.0f;
	if (weapDef->damageRange[5] <= 0.0f)
		weapDef->damageRange[5] = 999999.1f;
	float lastRange = weapDef->damageRange[0];
	for (int i = 1; i < 5; ++i)
	{
		if (!(weapDef->damageRange[i] >= 0.0f))
		{
			weapDef->damageRange[i] = 0.0f;
			continue;
		}
		if (weapDef->damageRange[i] > 0.001f && weapDef->damageRange[i] < lastRange)
			Com_Error(ERR_DROP, "Damage range distances went backwards for weapon %s ", weapVariantDef->szInternalName);
		lastRange = weapDef->damageRange[i];
	}
}

// 00975AC0  bg_weapons_load_obj.cpp:2387 (140657120)
void SetConfigString(char **ppszConfigString, const char *pszKeyValue)
{
	if (!*pszKeyValue)
	{
		*ppszConfigString = (char *)"";
		return;
	}
	char *copy = (char *)Hunk_AllocLowAlign((int)strlen(pszKeyValue) + 1, 1);
	strcpy(copy, pszKeyValue);
	*ppszConfigString = copy;
}

// 00975E80  bg_weapons_load_obj.cpp:2578 (140657610)
flameTable *BG_GetFlameTable(const char *folder, const char *name)
{
	for (unsigned int i = 0; i < bg_nextParseFlameTableIndex; ++i)
	{
		if (!I_stricmp(bg_flameTables[i]->name, name))
			return bg_flameTables[i];
	}
	return BG_LoadFlameTableInternal(folder, name);
}

// Inlined, from universal/com_files.cpp:6059: FS_FOpenFileByMode for reading. The size of the file, -1 for none.
static int FS_FOpenFileRead(const char *qpath, long long *f)
{
	store_142155E08 = 1;
	const FsThread thread = FS_GetCurrentThread();
	int fileSize = -1;
	if (thread == FS_THREAD_INVALID)
		*f = 0;
	else
		fileSize = FS_FOpenFileReadForThread(qpath, f, thread);
	if (*f)
	{
		fsh[*f].fileSize = fileSize;
		fsh[*f].streamed = 0;
	}
	fsh[*f].handleSync = 0;
	return fileSize;
}

// 00975EE0  bg_weapons_load_obj.cpp:3068 (140657690)
//
// Reads a weapon's file without its identifier into a buffer of WEAPON_FILE_BUFFER_SIZE bytes. The server prints a
// warning for each thing that can be wrong with it; the Store only returns false.
bool BG_LoadWeaponFile(const char *szFileName, char *szBuffer)
{
	const char *const identifier = "WEAPONFILE";
	const int identifierLength = 10;
	long long hFile;
	int fileLength = FS_FOpenFileRead(szFileName, &hFile);
	if (fileLength < 0)
		return false;
	FS_Read(szBuffer, identifierLength, hFile);
	szBuffer[identifierLength] = '\0';
	fileLength -= identifierLength;
	if (strncmp(szBuffer, identifier, identifierLength) || fileLength >= WEAPON_FILE_BUFFER_SIZE)
	{
		FS_FCloseFile((int)hFile);
		return false;
	}
	memset(szBuffer, 0, WEAPON_FILE_BUFFER_SIZE);
	FS_Read(szBuffer, fileLength, hFile);
	szBuffer[fileLength] = '\0';
	FS_FCloseFile((int)hFile);
	return !strchr(szBuffer, '"') && !strchr(szBuffer, ';');  // Info_Validate
}

// 00975FF0  bg_weapons_load_obj.cpp:3243 (inlined in BG_ClearWeaponDef 1406546B0)
//
// The rest reads files the Store, which always loads fastfiles, never looks for.
void BG_LoadWeaponMergeSupport(bool)
{
	s_numWeaponGripAnimSubstrings = 0;
}

// 00977820  bg_weapons_load_obj.cpp:4034 (1406593F0)
WeaponVariantDef *BG_LoadDefaultWeaponVariantDef()
{
	return (WeaponVariantDef *)DB_FindXAssetHeader(ASSET_TYPE_WEAPON, "none", true, -1).data;
}

// 0040D9C0  bg_attachments_load_obj.cpp:396 (1400B1360), with BG_LoadDefaultWeaponAttachment_FastFile
WeaponAttachment *BG_LoadDefaultWeaponAttachment()
{
	return static_cast<WeaponAttachment *>(DB_FindXAssetHeader(ASSET_TYPE_ATTACHMENT, "defaultattachment", true, -1).data);
}
#endif
