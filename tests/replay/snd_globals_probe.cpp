#include "sound/snd_globals_store.h"

SndDriverGlobals *g_snd_global_constants;
unsigned int g_snd_defaultHash;

#define MS __attribute__((ms_abi))
extern "C" int compare(const SndMaster *(MS *master)(unsigned int), const SndSidechainDuck *(MS *duck)(unsigned int),
                       const SndFutz *(MS *futz)(unsigned int), SndDriverGlobals **globals, unsigned int *defaultHash)
{
	SndMaster masters[4] = {};
	SndSidechainDuck ducks[4] = {};
	SndFutz futzes[4] = {};
	const unsigned int keys[] = {0, 0x80000000u, 0, 0xFFFFFFFFu, 42};
	for (int i = 0; i < 4; ++i)
	{
		masters[i].id = keys[i];
		ducks[i].id = keys[3 - i];
		futzes[i].id = keys[i + 1];
	}
	SndDriverGlobals driver = {};
	driver.masters = masters;
	driver.voiceDucks = ducks;
	driver.futzes = futzes;
	for (int n = -1; n <= 4; ++n)
	{
		*globals = g_snd_global_constants = n < 0 ? nullptr : &driver;
		driver.masterCount = n;
		driver.voiceDuckCount = 4 - n;
		driver.futzCount = (n + 3) % 5;
		for (unsigned int fallback : keys)
		{
			*defaultHash = g_snd_defaultHash = fallback;
			for (unsigned int id : keys)
			{
				if (master(id) != SND_GetMaster(id))
					return 1;
				if (duck(id) != SND_GetVoiceDuck(id))
					return 2;
				if (futz(id) != SND_GetFutz(id))
					return 3;
			}
		}
	}
	return 0;
}
