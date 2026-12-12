// enhanced/gfx_vk/vk_query.cpp: the engine's queries (vk_query.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_query.h"

#include <string.h>

namespace gfxvk {
namespace {

struct Lock
{
	volatile int *flag;
	explicit Lock(volatile int *f) : flag(f)
	{
		while (__atomic_exchange_n(flag, 1, __ATOMIC_ACQUIRE) != 0)
		{
			while (__atomic_load_n(flag, __ATOMIC_RELAXED) != 0)
			{
			}
		}
	}
	~Lock() { __atomic_store_n(flag, 0, __ATOMIC_RELEASE); }
};

void GiveBack(QueryStore *store, Query *query)
{
	memset(query, 0, sizeof(*query));
	store->freeQueries[store->freeCount++] = static_cast<uint32_t>(query - store->queries);
}

}  // namespace

bool CreateQueryStore(QueryStore *store, Device *device)
{
	memset(store, 0, sizeof(*store));
	store->device = device;
	VkQueryPoolCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
	info.queryType = VK_QUERY_TYPE_OCCLUSION;
	info.queryCount = QUERY_POOL_SIZE * QUERY_SLOTS;
	if (device->vk.CreateQueryPool(device->handle, &info, nullptr, &store->pool) != VK_SUCCESS)
	{
		store->pool = VK_NULL_HANDLE;
		return false;
	}
	for (uint32_t i = 0; i < QUERY_POOL_SIZE; ++i)
		store->freeQueries[i] = QUERY_POOL_SIZE - 1 - i;
	store->freeCount = QUERY_POOL_SIZE;
	return true;
}

void DestroyQueryStore(QueryStore *store)
{
	if (store->device == nullptr)
		return;
	if (store->pool != VK_NULL_HANDLE)
		store->device->vk.DestroyQueryPool(store->device->handle, store->pool, nullptr);
	memset(store, 0, sizeof(*store));
}

Query *CreateQuery(QueryStore *store, uint32_t kind)
{
	if (kind != QUERY_EVENT && kind != QUERY_OCCLUSION)
		return nullptr;
	Lock lock(&store->lock);
	if (store->freeCount == 0)
		return nullptr;
	const uint32_t index = store->freeQueries[--store->freeCount];
	Query *query = &store->queries[index];
	memset(query, 0, sizeof(*query));
	query->live = true;
	query->refs = 1;
	query->kind = static_cast<QueryKind>(kind);
	query->state = QUERY_IDLE;
	query->firstSlot = index * QUERY_SLOTS;
	query->current = QUERY_SLOTS - 1;  // the first begin takes slot 0
	return query;
}

void RetainQuery(QueryStore *store, Query *query)
{
	if (query == nullptr)
		return;
	Lock lock(&store->lock);
	++query->refs;
}

void ReleaseQuery(QueryStore *store, Query *query, uint32_t frame)
{
	if (query == nullptr)
		return;
	Lock lock(&store->lock);
	if (query->refs == 0)
	{
		++store->overReleases;
		return;
	}
	if (--query->refs != 0)
		return;
	if (store->releasedCount == QUERY_RELEASE_QUEUE)
	{
		// the queue is full: wait for the GPU, then this one can go now
		store->device->vk.DeviceWaitIdle(store->device->handle);
		GiveBack(store, query);
		return;
	}
	store->released[store->releasedCount].query = query;
	store->released[store->releasedCount].frame = frame;
	++store->releasedCount;
}

void CollectReleasedQueries(QueryStore *store, uint32_t finishedFrame)
{
	Lock lock(&store->lock);
	uint32_t kept = 0;
	for (uint32_t i = 0; i < store->releasedCount; ++i)
	{
		if (static_cast<int32_t>(finishedFrame - store->released[i].frame) >= 0)
			GiveBack(store, store->released[i].query);
		else
			store->released[kept++] = store->released[i];
	}
	store->releasedCount = kept;
}

void BeginQuery(QueryStore *store, Query *query, VkCommandBuffer commands)
{
	if (query == nullptr || query->kind != QUERY_OCCLUSION)
		return;
	Device *const device = store->device;
	const uint32_t next = (query->current + 1) % QUERY_SLOTS;
	query->state = QUERY_BEGUN;
	if (query->slotUsed[next] && !FrameFinished(device, query->slotFrame[next]))
	{
		// every slot is on its way (begun more often than frames go by): this begin and its end are dropped, and
		// GetData keeps answering for the last one that counted
		__atomic_add_fetch(&store->droppedBegins, 1, __ATOMIC_RELAXED);
		query->dropped = true;
		return;
	}
	const uint32_t slot = query->firstSlot + next;
	// a slot starts unavailable and is reset before every use; the frame that last used it has finished
	device->vk.ResetQueryPool(device->handle, store->pool, slot, 1);
	device->vk.CmdBeginQuery(commands, store->pool, slot, device->occlusionQueryPrecise ? VK_QUERY_CONTROL_PRECISE_BIT : 0);
	query->dropped = false;
	query->current = next;
	query->slotUsed[next] = false;  // nothing to read until it is ended
}

void EndQuery(QueryStore *store, Query *query, VkCommandBuffer commands, uint32_t frame)
{
	if (query == nullptr)
		return;
	if (query->kind == QUERY_EVENT)
	{
		query->endFrame = frame;
		query->state = QUERY_ENDED;
		return;
	}
	if (query->state != QUERY_BEGUN)
		return;  // an end with no begin
	if (!query->dropped)
	{
		store->device->vk.CmdEndQuery(commands, store->pool, query->firstSlot + query->current);
		query->slotFrame[query->current] = frame;
		query->slotUsed[query->current] = true;
		query->endFrame = frame;
	}
	// after a dropped begin the result is the last slot that counted, if any did
	query->state = query->slotUsed[query->current] ? QUERY_ENDED : QUERY_IDLE;
}

QueryData GetQueryData(QueryStore *store, Query *query, uint64_t *data)
{
	if (query == nullptr || query->state != QUERY_ENDED || !FrameFinished(store->device, query->endFrame))
		return QUERY_DATA_NOT_READY;
	if (query->kind == QUERY_EVENT)
	{
		if (data != nullptr)
			*data = 1;
		return QUERY_DATA_READY;
	}
	uint64_t samples = 0;
	const VkResult result = store->device->vk.GetQueryPoolResults(store->device->handle, store->pool,
		query->firstSlot + query->current, 1, sizeof(samples), &samples, sizeof(samples), VK_QUERY_RESULT_64_BIT);
	if (result != VK_SUCCESS)
		return QUERY_DATA_NOT_READY;
	if (data != nullptr)
		*data = samples;
	return QUERY_DATA_READY;
}

uint32_t LiveQueryCount(const QueryStore *store)
{
	return QUERY_POOL_SIZE - store->freeCount;
}

}  // namespace gfxvk
#endif  // T6_VULKAN
