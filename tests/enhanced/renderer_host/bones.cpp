#include <cassert>
#include <random>
#include <memory>
#define DObjGetBoneIndex OriginalBoneIndex
#include "src/xanim/dobj_store.cpp"
#undef DObjGetBoneIndex
#include "enhanced/xanim/dobj_simd.cpp"

int main()
{
	std::mt19937 rng(1404850);
	XModel models[3]{};
	XModel *list[] = {models, models + 1, models + 2};
	DObj obj{};
	obj.models = list;
	obj.numModels = 3;
	unsigned short names[3][84]{};
	for (unsigned i = 0; i < 50000; ++i)
	{
		obj.numBones = 0;
		for (unsigned j = 0; j < 3; ++j)
		{
			auto &model = models[j];
			model.numBones = rng() % 83;
			model.boneNames = names[j] + 1;
			obj.numBones += model.numBones;
			for (unsigned k = 0; k < model.numBones; ++k)
				model.boneNames[k] = 65535 - rng() % 64;
		}
		const unsigned name = 65535 - rng() % 64 + (i % 7 == 0 ? 65536 : 0);
		const int filter = static_cast<int>(rng() % 5) - 1;
		unsigned char a = rng() % 256, b = a;
		const int expected = OriginalBoneIndex(&obj, name, &a, filter);
		const int got = DObjGetBoneIndex(&obj, name, &b, filter);
		assert(expected == got && a == b);
	}
	if (HasAVX2())
	{
		// Leave no readable padding past the last valid name under ASan.
		for (unsigned n = 0; n <= 255; ++n)
		{
			auto storage = std::make_unique<unsigned short[]>(n + 1);
			auto *ids = storage.get() + 1;
			assert(FindWide(ids, n, 65535) == n);
			for (unsigned j = 0; j < n; ++j)
			{
				ids[j] = ids[n - 1] = 65535;
				assert(FindWide(ids, n, 65535) == j);
				ids[j] = ids[n - 1] = 0;
			}
		}
	}
}
