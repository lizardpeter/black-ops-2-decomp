// database/db_registry.cpp: the asset pools.
#pragma once

enum XAssetType : int
{
	ASSET_TYPE_FONT = 20,
	ASSET_TYPE_FONTICON = 21,
	ASSET_TYPE_LOCALIZE_ENTRY = 24,
	ASSET_TYPE_WEAPON = 25,
	ASSET_TYPE_ATTACHMENT = 29,
	ASSET_TYPE_RAWFILE = 41,
	ASSET_TYPE_VEHICLEDEF = 50,
};

struct Font_s;

// A text or binary file loaded from a fastfile (Lua scripts, configs, ...)
struct RawFile
{
	const char *name;
	int len;
	const char *buffer;
};
#ifdef T6_STORE
static_assert(sizeof(RawFile) == 0x18 && __builtin_offsetof(RawFile, buffer) == 0x10, "RawFile");
#else
static_assert(sizeof(RawFile) == 0xC && __builtin_offsetof(RawFile, buffer) == 0x8, "RawFile");
#endif

union XAssetHeader
{
	Font_s *font;
	RawFile *rawfile;
	void *data;
};

XAssetHeader DB_FindXAssetHeader(XAssetType type, const char *name, bool errorIfMissing, int waitTime);
