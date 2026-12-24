#pragma once

// The server PDB's GfxDepthOfField, at the start of GfxPostFxInfo
struct GfxDepthOfField {
    float viewModelStart;
    float viewModelEnd;
    float nearStart;
    float nearEnd;
    float farStart;
    float farEnd;
    float nearBlur;
    float farBlur;
    bool useAltMaterial;
};
static_assert(sizeof(GfxDepthOfField)==0x24,"GfxDepthOfField");
