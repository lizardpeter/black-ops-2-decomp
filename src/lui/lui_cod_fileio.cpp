// lui/lui_cod_fileio.cpp (the Xbox 360 client's LUI_CoD_FileIO.obj; the dedicated server has no LUI)
//
// LUI's Lua scripts are raw files in the fastfiles: package.path is "ui_mp/?.lua; ui/?.lua;", and the loader
// (luaL_loadfile, 14069B5A0) takes the file through LUI_CoD_GetRawFile and reads it with LUI_CoD_FFReader.
#define T6_SOURCE "lui/lui_cod_fileio.cpp"

#include "database/db_registry.h"
#include "universal/dvar.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

// Store MP 1406B1680, ZM 1406AED70 (Xbox 360 82A4CCD8; a static there). The file's name lowercased, looked up without
// waiting or an error. The copy has no length check: a name of 1024 characters or more runs past the stack buffer
// (B0052; the Xbox 360's buffer is 1072 bytes, with no check either).
XAssetHeader LUI_CoD_GetRawFile(const char *filename)
{
	char lowered[1024];
	const size_t len = strlen(filename);
	for (size_t i = 0; i < len; i++)
		lowered[i] = (char)tolower(filename[i]);
	lowered[len] = 0;
	return DB_FindXAssetHeader(ASSET_TYPE_RAWFILE, lowered, false, 0);
}

#ifdef T6_STORE
struct lua_State;
extern const dvar_t *lui_checksum_enabled;  // Store MP 141F037A8, ZM 141F01828 (registered in Com_RegisterDvars)
extern unsigned int s_luiChecksum;           // Store MP 1443C5628, ZM 1443C36A8 (name made up)
// Store MP 1404E8740, ZM 1404E94E0 (name made up): CRC-32 of `len` bytes continued from `crc`
unsigned int LUI_ChecksumContinue(const char *data, int len, unsigned int crc);

// Store MP 1406B15F0, ZM 1406AECE0 (name made up; the Xbox 360 client's MAP has no reader beside LUI_CoD_GetRawFile).
// The lua_Reader luaL_loadfile (14069B5A0) hands the raw file to: the whole buffer, its length in *size, every time
// it is called (bugs.tsv B0124). With lui_checksum_enabled (Dvar_GetBool inlined: a string value read with atoi) the
// buffer is added to s_luiChecksum each time.
const char *LUI_CoD_FFReader(lua_State *L, void *ud, size_t *size)
{
	(void)L;
	const RawFile *rawfile = static_cast<const RawFile *>(ud);
	if (!rawfile)
		return nullptr;
	*size = rawfile->len;
	if (!rawfile->len)
		return nullptr;
	const dvar_t *checksum = lui_checksum_enabled;
	if (checksum && (checksum->type == DVAR_TYPE_BOOL ? checksum->current.enabled : atoi(checksum->current.string) != 0))
		s_luiChecksum = LUI_ChecksumContinue(rawfile->buffer, rawfile->len, s_luiChecksum);
	return rawfile->buffer;
}
#endif

