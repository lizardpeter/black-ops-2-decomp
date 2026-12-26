// Store bdArray and bdHashMap specializations used by bdAddressMap and
// bdSocketRouter. Node ownership differs between the router containers.
#ifdef T6_STORE
#include "demonware/bd_net_start.h"
#include "demonware/bd_remote_task.h"

extern "C" void BdFree(void *);

namespace
{
using References = BdNetArray<BdReferencable *>;

struct RouterNode
{
	BdReferencable *value;
	BdReferencable *key;
	unsigned char unknown10[8];
	RouterNode *next;
};

struct RouterMap
{
	unsigned size, capacity;
	float loadFactor;
	unsigned threshold;
	RouterNode **buckets;
};

struct RouterSet
{
	unsigned char unknown0[8];
	RouterMap map;
};

static_assert(__builtin_offsetof(RouterNode, next) == 0x18);
static_assert(__builtin_offsetof(RouterMap, buckets) == 0x10);
static_assert(__builtin_offsetof(RouterSet, map) == 8);

template<bool releaseKey, bool releaseValue> void Clear(RouterMap *map)
{
	for (unsigned i = 0; i < map->capacity; ++i)
	{
		auto *node = map->buckets[i];
		while (node)
		{
			auto *next = node->next;
			if (releaseKey)
				ReleaseOwned(node->key);
			if (releaseValue)
				ReleaseOwned(node->value);
			BdFree(node);
			node = next;
		}
		map->buckets[i] = nullptr;
	}
	map->size = 0;
}
}

extern "C" References *BdConstructNetArray(References *self)
{
	self->data = nullptr;
	self->capacity = self->size = 0;
	return self;
}

extern "C" void BdDestroyNetArray(References *self)
{
	BdFree(self->data);
	BdConstructNetArray(self);
}

extern "C" void BdReleaseAddressHandles(References *, BdReferencable **handles, unsigned count)
{
	for (unsigned i = 0; i < count; ++i)
		ReleaseOwned(handles[i]);
}

extern "C" void BdDestroyAddressHandles(References *self)
{
	BdReleaseAddressHandles(self, self->data, self->size);
	BdDestroyNetArray(self);
}

extern "C" void BdDestroyAddressMap(References *self)
{
	BdDestroyAddressHandles(self);
}

extern "C" void BdDestroyRouterReferences(References *self)
{
	BdDestroyAddressHandles(self);
}

extern "C" void BdClearRouterMap(RouterMap *self)
{
	Clear<true, false>(self);
}

extern "C" void BdClearRouterReferencePairs(RouterMap *self)
{
	Clear<true, true>(self);
}

extern "C" void BdDestroyRouterMap(RouterMap *self)
{
	BdClearRouterMap(self);
	BdFree(self->buckets);
}

extern "C" void BdDestroyRouterSet(RouterSet *self)
{
	Clear<false, false>(&self->map);
	BdFree(self->map.buckets);
}
#endif
