// P0198. Store MP 1404A4850. Preserve the cached-index shortcut and search order.
#define T6_SOURCE "xanim/dobj.cpp"
#ifdef T6_STORE
#include "xanim/xmodel_store.h"
#include "xanim/xanim_store.h"
#include "../simd_cpu.h"

namespace {

inline unsigned FindShort(const unsigned short *names, unsigned count, unsigned name)
{
	unsigned i = 0;
	for (; i < count; ++i)
		if (names[i] == name)
			break;
	return i;
}

__attribute__((target("avx2"))) unsigned FindWide(const unsigned short *names, unsigned count, unsigned name)
{
	const __m256i key = _mm256_set1_epi16(static_cast<short>(name));
	if (count < 16)
	{
		if (count < 8)
			return FindShort(names, count, name);
		const __m128i value = _mm256_castsi256_si128(key);
		const __m128i first = _mm_loadu_si128(reinterpret_cast<const __m128i *>(names));
		const __m128i last = _mm_loadu_si128(reinterpret_cast<const __m128i *>(names + count - 8));
		const unsigned lo = _mm_movemask_epi8(_mm_cmpeq_epi16(first, value));
		const unsigned hi = _mm_movemask_epi8(_mm_cmpeq_epi16(last, value));
		const unsigned mask = lo | (hi << (2 * (count - 8)));
		return mask ? __builtin_ctz(mask) / 2 : count;
	}
	unsigned i = 0;
	for (; i + 16 <= count; i += 16)
	{
		const __m256i ids = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(names + i));
		const unsigned mask = _mm256_movemask_epi8(_mm256_cmpeq_epi16(ids, key));
		if (mask)
			return i + __builtin_ctz(mask) / 2;
	}
	// Anchor the last vector at the end. Any overlap has already missed,
	// so the lowest matching lane still gives the first index.
	if (i != count)
	{
		const __m256i tail = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(names + count - 16));
		const unsigned mask = _mm256_movemask_epi8(_mm256_cmpeq_epi16(tail, key));
		return mask ? count - 16 + __builtin_ctz(mask) / 2 : count;
	}
	return count;
}

// Keep the full search off the cached-hit path.
__attribute__((noinline)) int FindUncachedBone(const DObj *obj, unsigned int name, unsigned char *index, int modelNum)
{
	// Do not truncate a non-representable script string to a matching low word.
	if (name > 65535u)
	{
		*index = 255;
		return 0;
	}
	unsigned char baseBone = 0;
	for (int i = 0; i < obj->numModels; ++i)
	{
		const XModel *model = obj->models[i];
		if (modelNum == -1 || modelNum == i)
		{
			const unsigned count = model->numBones;
			const unsigned bone = count >= 8 && UseAVX2()
				? FindWide(model->boneNames, count, name) : FindShort(model->boneNames, count, name);
			if (bone < count)
			{
				*index = static_cast<unsigned char>(baseBone + bone);
				return 1;
			}
		}
		baseBone += model->numBones;
	}
	*index = 255;
	return 0;
}

} // namespace

int DObjGetBoneIndex(const DObj *obj, unsigned int name, unsigned char *index, int modelNum)
{
	unsigned int boneIndex = *index;
	if (boneIndex == 255)
		return 0;
	if (boneIndex < obj->numBones)
	{
		for (int i = 0; i < obj->numModels; ++i)
		{
			const XModel *model = obj->models[i];
			if (boneIndex < model->numBones)
			{
				if (name == model->boneNames[boneIndex])
					return 1;
				break;
			}
			boneIndex -= model->numBones;
		}
	}
	return FindUncachedBone(obj, name, index, modelNum);
}
#endif
