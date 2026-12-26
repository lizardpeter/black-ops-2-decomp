// ui/ui_emblem.cpp, Store build: the emblem editor. Types and offsets: the server's PDB, laid out for x64
// (tools/pdb/layout64.py), which the editor's loads and stores agree with.
#pragma once
#ifdef T6_STORE
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "qcommon/qcommon.h"
#include "universal/q_shared.h"

struct EmblemFilterState
{
	const char *loc;
	unsigned short include;
	unsigned short exclude;
};
static_assert(sizeof(EmblemFilterState) == 0x10 && offsetof(EmblemFilterState, include) == 8 &&
              offsetof(EmblemFilterState, exclude) == 10, "EmblemFilterState");

// client/cl_compositing.h
struct CompositeEmblemLayer
{
	short icon;  // -1: an empty layer
	vec4_t color;
	vec2_t pos;
	vec2_t scale;
	float angle;
	bool outline;
	bool flip;
};
static_assert(sizeof(CompositeEmblemLayer) == 0x2C && offsetof(CompositeEmblemLayer, pos) == 0x14 &&
                  offsetof(CompositeEmblemLayer, flip) == 0x29,
              "CompositeEmblemLayer");

enum { MAX_EMBLEM_LAYERS = 32, MAX_RECENT_COLORS = 20 };  // names made up

// bgame/bg_emblems.cpp: the emblem players of these levels have before they make one; -1 for none
struct BGDefaultEmblem
{
	int minlevel;
	int maxlevel;
	CompositeEmblemLayer layers[MAX_EMBLEM_LAYERS];
	int layerCount;
};
static_assert(sizeof(BGDefaultEmblem) == 0x58C && offsetof(BGDefaultEmblem, layerCount) == 0x588, "BGDefaultEmblem");
extern BGDefaultEmblem s_defaultEmblems[24];
extern unsigned char s_emblemSwatchColors[][13][4];  // GfxColor

void BG_EmblemsClearDefaults();
void BG_EmblemsGenerateDefault(ControllerIndex_t controllerIndex, int level, CompositeEmblemLayer *layers,
                               int layerCount);
int BG_EmblemsGetPurchasedLayerCount(ControllerIndex_t controllerIndex);

// 00930C70  bgame/bg_emblems.cpp:2281 (inlined): the first free slot; with none left the server prints an error
static inline void BG_EmblemsSetDefaultForLevel(int minlevel, int maxlevel, const CompositeEmblemLayer *layers,
                                                int layerCount)
{
	for (BGDefaultEmblem &def : s_defaultEmblems)
	{
		if (def.minlevel != -1)
			continue;
		def.layerCount = layerCount;
		def.minlevel = minlevel;
		def.maxlevel = maxlevel;
		memcpy(def.layers, layers, layerCount * sizeof(CompositeEmblemLayer));
		return;
	}
}

// 004F33F0  client/cl_compositing.cpp:632 (inlined)
static inline void CL_CompositeResetLayer(CompositeEmblemLayer *layer)
{
	layer->pos.v[0] = layer->pos.v[1] = 0.0f;
	layer->scale.v[0] = layer->scale.v[1] = 0.0f;
	layer->angle = 0.0f;
	layer->outline = false;
	layer->flip = false;
}
// 004F3450  client/cl_compositing.cpp:644 (inlined)
static inline void CL_CompositeClearLayer(CompositeEmblemLayer *layer)
{
	for (float &c : layer->color.v)
		c = 0.0f;
	CL_CompositeResetLayer(layer);
	layer->icon = -1;
}
// 004F3500  client/cl_compositing.cpp:665 (inlined): takes a layer out, the last one becoming empty
static inline void CL_CompositeShiftLayersUp(CompositeEmblemLayer *layers, int selectedLayer, int layerCount)
{
	memmove(&layers[selectedLayer], &layers[selectedLayer + 1],
	        static_cast<ptrdiff_t>(layerCount - selectedLayer - 1) * sizeof(CompositeEmblemLayer));
	CL_CompositeClearLayer(&layers[layerCount - 1]);
}

// live/live_fileshare.h
struct bdTag
{
	uint64_t unknown0[3];
};
struct fileshareUploadInfo_t
{
	unsigned char metaData[255];
	bdTag tags[60];
	int numTags;
	char fileName[256];
	char name[22];
	char description[64];
};
static_assert(sizeof(fileshareUploadInfo_t) == 0x800 && offsetof(fileshareUploadInfo_t, numTags) == 0x6A0 &&
                  offsetof(fileshareUploadInfo_t, description) == 0x7BA,
              "fileshareUploadInfo_t");
#endif
