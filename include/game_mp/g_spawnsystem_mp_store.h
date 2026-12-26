#pragma once
#include "universal/q_shared.h"

// game_mp/g_spawnsystem_mp.cpp: the spawn points, and each team's best ones first
struct SortedPointArray
{
	int spawnPointsByIndex[200];
	int count;
	int unknown324;
};
struct SpawnPoint
{
	vec3_t origin;
	float weight[9];
	float baseWeight[9];
	int entNum;
	int teamMask;
	float yaw;
	unsigned char unknown60[0xC0 - 0x60];
};
struct SpawnInfluencer;
struct SpawnSystem_t
{
	SortedPointArray sortedTeamSpawnPoints[9];
	SpawnPoint spawnPoints[200];
	int spawnPointCount;
	bool spawnPointsArchived;
	unsigned char unknownB26D[0x18B78 - 0xB26D];
	SpawnInfluencer *sortedInfluencers[272];
	int sortedInfluencerCount;
	int lastInfluencerSortTime;
	int debugMode;  // eSpawnSystemDebugMode
	unsigned char unknown19404[0x474FC - 0x19404];
	int spawnPointIdShift;
};
static_assert(__builtin_offsetof(SpawnSystem_t, spawnPoints) == 0x1C68, "SpawnSystem_t.spawnPoints");
static_assert(__builtin_offsetof(SpawnPoint, baseWeight) == 0x30, "SpawnPoint.baseWeight");
static_assert(__builtin_offsetof(SpawnSystem_t, spawnPointCount) == 0xB268, "SpawnSystem_t.spawnPointCount");
static_assert(__builtin_offsetof(SpawnSystem_t, spawnPointsArchived) == 0xB26C, "SpawnSystem_t.spawnPointsArchived");
static_assert(__builtin_offsetof(SpawnSystem_t, spawnPointIdShift) == 0x474FC, "SpawnSystem_t.spawnPointIdShift");
static_assert(__builtin_offsetof(SpawnPoint, yaw) == 0x5C, "SpawnPoint.yaw");
static_assert(sizeof(SpawnPoint) == 0xC0, "SpawnPoint");
static_assert(__builtin_offsetof(SpawnSystem_t, sortedInfluencers) == 0x18B78, "SpawnSystem_t.sortedInfluencers");
static_assert(__builtin_offsetof(SpawnSystem_t, sortedInfluencerCount) == 0x193F8, "SpawnSystem_t.sortedInfluencerCount");
static_assert(__builtin_offsetof(SpawnSystem_t, debugMode) == 0x19400, "SpawnSystem_t.debugMode");
extern SpawnSystem_t spawnSystem;

// Name made up: takes an influencer out of the list the spawn system walks.
void SpawnSystem_RemoveInfluencerFromList(SpawnInfluencer *influencer);

void SpawnSystem_SetPointsBaseWeight(int teammask, vec3_t &objective_position, float angle, float score);
