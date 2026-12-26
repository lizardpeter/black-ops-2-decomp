// Compare the complete pointer list, including stale entries past the active range.
#include "game_mp/g_spawnsystem_mp_store.h"
#include <cstring>
#include <initializer_list>

#define MS __attribute__((ms_abi))
SpawnSystem_t spawnSystem;

extern "C" void *MS Move(void *dst, const void *src, size_t n)
{
	return memmove(dst, src, n);
}

extern "C" int CheckRemoval(unsigned char *entry, SpawnSystem_t *original)
{
	// The routine compares pointers without dereferencing them.
	unsigned char tokens[273];
	for (int n = 0; n <= 272; ++n)
	{
		for (int index : {-1, 0, n / 2, n - 1, n})
		{
			for (int mode = 0; mode <= 2; ++mode)
			{
				spawnSystem.debugMode = mode;
				spawnSystem.sortedInfluencerCount = n;
				spawnSystem.lastInfluencerSortTime = 345;
				for (int i = 0; i < 272; ++i)
					spawnSystem.sortedInfluencers[i] = reinterpret_cast<SpawnInfluencer *>(&tokens[i]);
				auto *target = reinterpret_cast<SpawnInfluencer *>(&tokens[index < 0 ? 272 : index]);
				*original = spawnSystem;
				reinterpret_cast<void (MS *)(SpawnInfluencer *)>(entry)(target);
				SpawnSystem_RemoveInfluencerFromList(target);
				if (memcmp(original->sortedInfluencers, spawnSystem.sortedInfluencers, sizeof(spawnSystem.sortedInfluencers))
				    || original->sortedInfluencerCount != spawnSystem.sortedInfluencerCount
				    || original->lastInfluencerSortTime != spawnSystem.lastInfluencerSortTime
				    || original->debugMode != spawnSystem.debugMode)
					return n + 1;
			}
		}
	}
	return 0;
}
