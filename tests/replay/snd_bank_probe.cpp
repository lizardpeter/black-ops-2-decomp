// Compare the frame-rate switch on every byte value, including invalid indices.
#include "sound/snd_bank_store.h"

#define MS __attribute__((ms_abi))

extern "C" int rates(unsigned int (MS *original)(const SndAssetBankEntry *))
{
	SndAssetBankEntry entry = {};
	for (unsigned int i = 0; i < 256; ++i)
	{
		entry.frameRateIndex = static_cast<unsigned char>(i);
		if (original(&entry) != SND_AssetBankGetFrameRate(&entry))
			return static_cast<int>(i + 1);
	}
	return 0;
}
