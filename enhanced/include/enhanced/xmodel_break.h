// R_DrawXModelSurfCheckBreak (server 00A500B0, gfx_d3d/r_draw_xmodel.h:20) as the enhanced build uses it: whether the
// next model surface's entity needs a new draw batch, because the state the batch set up from its first entity (its
// texture override, depth range, material time and burn amount) doesn't hold for it.
//
// P0049 (B0034, B0035): the original's callers pass TEXTURE_OVERRIDE as true, so (index ^ current) & 1 compares only
// the override index's lowest bit, and an un-overridden entity (-1) after one with override 1, 3, ... shares its
// batch, drawn with the other's textures. The camera pass also passes 0 for the batch's depth-hack flags, so a world
// surface after a view-model entity is drawn in the view-model depth range. Here the whole index and the batch's
// own flags are compared.
#pragma once
#include "gfx_d3d/r_store_local.h"

#include <string.h>

inline unsigned int Enhanced_FloatBits(float f)
{
    unsigned int bits;
    memcpy(&bits, &f, sizeof(bits));
    return bits;
}

// ent: the next surface's entity, or null for a world surface (gfxEntIndex 0). The batch values are those of its
// first surface: textureOverride -1 for none, depthHackFlags as the batch set them.
inline bool Enhanced_XModelEntityBreaksBatch(const GfxEntity *ent, int textureOverride, unsigned int depthHackFlags,
                                             unsigned int materialTimeBits, unsigned int burnBits)
{
    if(ent == nullptr)
        return textureOverride != -1 || depthHackFlags != 0 || materialTimeBits != 0 || burnBits != 0;
    return ent->textureOverrideIndex != textureOverride ||
           (ent->renderFxFlags & 0x40000000u) != depthHackFlags ||
           Enhanced_FloatBits(ent->materialTime) != materialTimeBits ||
           Enhanced_FloatBits(ent->destructibleBurnAmount) != burnBits;
}
