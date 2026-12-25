// qcommon/keyvaluepairs.cpp, Store build: each zone's named values.
#pragma once
#ifdef T6_STORE
struct KeyValuePair
{
	int keyHash;
	int namespaceHash;
	const char *value;
};
struct KeyValuePairs
{
	const char *name;
	int numVariables;
	KeyValuePair *keyValuePairs;
};
static_assert(sizeof(KeyValuePair) == 0x10 && sizeof(KeyValuePairs) == 0x18, "KeyValuePairs");

enum
{
	ASSET_ZONE_COUNT = 64,  // name made up: how many zones can be loaded
};
extern KeyValuePairs *s_keyValuePairs[ASSET_ZONE_COUNT + 1] __asm__("t6s@qcommon/keyvaluepairs.cpp@@s_keyValuePairs");
extern int s_lastLoadedZoneIndex __asm__("t6s@qcommon/keyvaluepairs.cpp@@s_lastLoadedZoneIndex");

// 006C7160  qcommon/keyvaluepairs.cpp:82 (inlined)
inline void KeyValuePairs_Add(KeyValuePairs *kvp, int zoneIndex)
{
	s_keyValuePairs[zoneIndex] = kvp;
	s_lastLoadedZoneIndex = zoneIndex;
}
#endif
