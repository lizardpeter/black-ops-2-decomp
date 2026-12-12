// enhanced/include/enhanced/gfx_vk/vk_query.h: the engine's queries. Where the Direct3D build holds an ID3D11Query
// (the occlusion queries of the coronas, the sun flare and the pixel counts; the event queries it uses as fences:
// dx.fencePool, dx.flushGpuQuery), the Vulkan build holds a Query.
//
// An event query is done once the frame it was ended in has finished on the GPU (vk_device.h FrameFinished). An
// occlusion query counts samples into a slot of one query pool; each query has a ring of slots, so it can be begun
// again while an earlier result is still on its way, and a slot is reset by the CPU (Vulkan 1.2's host query reset)
// once the frame that last ended it has finished. GetData reads the slot last ended without waiting, as D3D11's
// GetData does. Queries are counted as COM objects are and go once the frame they were released in has finished.
#pragma once
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_device.h"

namespace gfxvk {

enum : uint32_t
{
	QUERY_POOL_SIZE = 1024,      // queries alive at once (the engine makes about 400)
	QUERY_SLOTS = FRAME_SLOTS + 1,  // pool slots per query: as many frames as can be on their way, and one more
	QUERY_RELEASE_QUEUE = 1024,
};

// D3D11_QUERY's values for the two kinds the engine makes
enum QueryKind : uint32_t
{
	QUERY_EVENT = 0,
	QUERY_OCCLUSION = 1,
};

enum QueryState : uint32_t
{
	QUERY_IDLE,   // never ended (GetData: not ready)
	QUERY_BEGUN,
	QUERY_ENDED,
};

enum QueryData : uint32_t
{
	QUERY_DATA_READY,      // S_OK
	QUERY_DATA_NOT_READY,  // S_FALSE
};

struct Query
{
	bool live;
	uint32_t refs;
	QueryKind kind;
	QueryState state;
	uint32_t firstSlot;               // the query's ring in the pool
	uint32_t current;                 // the ring's slot begun last
	uint32_t slotFrame[QUERY_SLOTS];  // the frame each slot was last ended in
	bool slotUsed[QUERY_SLOTS];       // ended at least once (and so to be reset before it is begun again)
	uint32_t endFrame;                // the frame the query was last ended in
	bool dropped;                     // the last begin found no free slot (QueryStore::droppedBegins)
};

struct ReleasedQuery
{
	Query *query;
	uint32_t frame;
};

struct QueryStore
{
	Device *device;
	VkQueryPool pool;
	volatile int lock;
	Query queries[QUERY_POOL_SIZE];
	uint32_t freeQueries[QUERY_POOL_SIZE];
	uint32_t freeCount;
	ReleasedQuery released[QUERY_RELEASE_QUEUE];
	uint32_t releasedCount;
	uint32_t droppedBegins;  // begins with every slot of the ring still on its way: the query keeps its last result
	uint32_t overReleases;   // releases of a query with no reference left (an engine bug; nothing is freed twice)
};

bool CreateQueryStore(QueryStore *store, Device *device);
// The GPU must be idle.
void DestroyQueryStore(QueryStore *store);

// ID3D11Device::CreateQuery: one reference. Null for a kind the renderer has no form of (the engine makes only these
// two) or when the pool is full.
Query *CreateQuery(QueryStore *store, uint32_t kind);
void RetainQuery(QueryStore *store, Query *query);
void ReleaseQuery(QueryStore *store, Query *query, uint32_t frame);
void CollectReleasedQueries(QueryStore *store, uint32_t finishedFrame);

// ID3D11DeviceContext::Begin (occlusion queries only; an event query has no begin), recorded into `commands`.
void BeginQuery(QueryStore *store, Query *query, VkCommandBuffer commands);
// ID3D11DeviceContext::End: an occlusion query stops counting; an event query marks frame `frame`.
void EndQuery(QueryStore *store, Query *query, VkCommandBuffer commands, uint32_t frame);
// ID3D11DeviceContext::GetData without waiting: the sample count (an occlusion query) or TRUE (an event).
QueryData GetQueryData(QueryStore *store, Query *query, uint64_t *data);

uint32_t LiveQueryCount(const QueryStore *store);

}  // namespace gfxvk
#endif  // T6_VULKAN
