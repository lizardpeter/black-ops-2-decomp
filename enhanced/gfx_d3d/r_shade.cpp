// Enhanced gfx_d3d/r_shade.cpp:
// - both renderers: R_SetPassPixelShaderStableArguments with its constant lookup bounded (P0044, B0032) and a
//   multi-row code constant's other rows made stale (B0033);
// - Direct3D: R_SetPassShaderStableArguments with its lookups bounded (P0044), and R_SetVertexData starting the frame's
//   dynamic vertex buffer over when the vertices don't fit (P0043, B0030). The Vulkan build's are in
//   enhanced/gfx_vk/r_shade.cpp.
#define T6_SOURCE "gfx_d3d/r_shade.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "enhanced/material_lookup.h"

// src: Store MP 140773EA0, ZM 1407719E0 (no renderer calls: the same in both builds)
void R_SetPassPixelShaderStableArguments(const StoreCmdBufContext *context,unsigned int argCount,const MaterialShaderArgument *arg) {
    const Material *material=context->state->material;
    while(arg->type<MTL_ARG_CODE_PIXEL_CONST) {
        ++arg;
        if(--argCount==0) return;
    }
    if(arg->type==MTL_ARG_CODE_PIXEL_CONST) {
        do {
            const unsigned rawBits=arg->u.rawBits;
            const unsigned index=arg->u.codeConst.index;
            const unsigned buffer=arg->buffer;
            const unsigned offset=arg->location.offset;
            const unsigned long long tag=(static_cast<unsigned long long>(context->source->constVersions[index])<<32)|rawBits;
            unsigned long long *slot=&context->state->pixelConstState[buffer][offset>>2];
            if(*slot!=tag) {
                *slot=tag;
                // B0033: the constant's other rows' tags made stale too, as R_SetVertexShaderConstantFromCode does
                for(unsigned r=1;r<(rawBits>>24);++r) slot[r]=~0ull;
                GfxCmdBufState *state=context->state;
                const unsigned bytes=(rawBits>>24)<<4;
                memcpy(state->prim.constants[buffer]+offset,context->source->input.consts[index],bytes);
                state->prim.constantsDirty[buffer]=true;
            }
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_CODE_PIXEL_CONST);
    }
    const MaterialConstantDef *constDef=material->constantTable;
    if(arg->type==MTL_ARG_MATERIAL_PIXEL_CONST) {
        do {
            const MaterialConstantDef *def=Material_FindByHash(constDef,material->constantTable,material->constantCount,
                arg->u.nameHash);
            GfxCmdBufState *state=context->state;
            if(def==nullptr) {  // B0032: not in the table, nothing set
                ++arg;
                if(--argCount==0) return;
                continue;
            }
            const unsigned offset=arg->location.offset;
            const unsigned buffer=arg->buffer;
            state->pixelConstState[buffer][offset>>2]=~0ull;
            memcpy(state->prim.constants[buffer]+offset,def->literal,arg->size);
            state->prim.constantsDirty[buffer]=true;
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_MATERIAL_PIXEL_CONST);
    }
    if(arg->type==MTL_ARG_LITERAL_PIXEL_CONST) {
        do {
            GfxCmdBufState *state=context->state;
            const unsigned offset=arg->location.offset;
            const unsigned buffer=arg->buffer;
            state->pixelConstState[buffer][offset>>2]=~0ull;
            memcpy(state->prim.constants[buffer]+offset,arg->u.literalConst,arg->size);
            state->prim.constantsDirty[buffer]=true;
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_LITERAL_PIXEL_CONST);
    }
}

#ifndef T6_EXPLICIT
// src: Store MP 140774090, ZM 140771BD0
void R_SetPassShaderStableArguments(const StoreCmdBufContext *context,unsigned int argCount,const MaterialShaderArgument *arg) {
    const Material *material=context->state->material;
    const MaterialConstantDef *constDef=material->constantTable;
    if(constDef!=nullptr && arg->type==MTL_ARG_MATERIAL_VERTEX_CONST) {
        do {
            const MaterialConstantDef *def=Material_FindByHash(constDef,material->constantTable,material->constantCount,
                arg->u.nameHash);
            GfxCmdBufState *state=context->state;
            if(def==nullptr) {  // B0032: not in the table, nothing set
                ++arg;
                if(--argCount==0) return;
                continue;
            }
            const unsigned offset=arg->location.offset;
            const unsigned buffer=arg->buffer;
            state->vertexConstState[buffer][offset>>2]=~0ull;
            memcpy(state->prim.constants[buffer]+offset,def->literal,arg->size);
            state->prim.constantsDirty[buffer]=true;
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_MATERIAL_VERTEX_CONST);
    }
    if(arg->type==MTL_ARG_LITERAL_VERTEX_CONST) {
        do {
            GfxCmdBufState *state=context->state;
            const unsigned offset=arg->location.offset;
            const unsigned buffer=arg->buffer;
            state->vertexConstState[buffer][offset>>2]=~0ull;
            memcpy(state->prim.constants[buffer]+offset,arg->u.literalConst,arg->size);
            state->prim.constantsDirty[buffer]=true;
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_LITERAL_VERTEX_CONST);
    }
    const MaterialTextureDef *texDef=material->textureTable;
    if(arg->type==MTL_ARG_MATERIAL_PIXEL_SAMPLER) {
        do {
            const Material *curMat=context->state->material;
            const MaterialTextureDef *def=Material_FindByHash(texDef,material->textureTable,material->textureCount,
                arg->u.nameHash);
            if(def==nullptr) {  // B0032: not in the table, nothing bound
                ++arg;
                if(--argCount==0) return;
                continue;
            }
            texDef=def;
            GfxImage *image=texDef->image;
            const unsigned char sampState=texDef->samplerState;
            if(texDef->isMatureContent!=0 && context->source->input.data->hideMatureContent!=0) {
                if((curMat->surfaceTypeBits&0xe0000000u)>0x20000000u) image=store_grayImage;
            }
            BindSampler(context->state,arg->location.textureIndex,arg->location.samplerIndex,sampState,image);
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_MATERIAL_PIXEL_SAMPLER);
    }
    if(arg->type==MTL_ARG_CODE_VERTEX_CONST) {
        do {
            R_SetVertexShaderConstantFromCode(context,arg);
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_CODE_VERTEX_CONST);
    }
    if(arg->type==MTL_ARG_CODE_PIXEL_SAMPLER) {
        do {
            const unsigned codeSampler=arg->u.codeSampler;
            GfxCmdBufSourceState *source=context->source;
            GfxImage *image=source->input.codeImages[codeSampler];
            const unsigned char sampState=source->input.codeImageSamplerStates[codeSampler];
            if(image==nullptr) TextureFromCodeError(context->state,codeSampler);
            BindSampler(context->state,arg->location.textureIndex,arg->location.samplerIndex,sampState,image);
            ++arg;
            if(--argCount==0) return;
        } while(arg->type==MTL_ARG_CODE_PIXEL_SAMPLER);
    }
}


// src: Store MP 140774700, ZM 140772240 R_SetVertexData: 32-byte vertices appended to the frame's dynamic vertex
// buffer, the byte offset returned. B0030: the original appended past the buffer's end (the server only asserted
// that they fit); here, as R_SetIndexDataIndexCount does for indices, a batch that doesn't fit in what is left starts
// the buffer over: mapped with WRITE_DISCARD at offset 0, so the draws already made keep the old contents. A batch
// larger than the whole buffer (more than a 16-bit index can reach) isn't written.
int R_SetVertexData(GfxCmdBufState *state,const void *data,int vertexCount) {
    Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
    const int bytes=vertexCount<<5;
    GfxVertexBufferState *vb=state->backEndData->dynamicVertexBuffer;
    if(static_cast<long long>(vb->used)+bytes>vb->total)
        vb->used=0;
    const int used=vb->used;
    ID3D11Buffer *buffer=vb->buffer;
    D3D11_MAPPED_SUBRESOURCE mapped={};
    MapBuffer(buffer,used!=0?D3D11_MAP_WRITE_NO_OVERWRITE:D3D11_MAP_WRITE_DISCARD,&mapped);
    auto *dest=static_cast<unsigned char *>(mapped.pData)+static_cast<long long>(used);
    if(mapped.pData!=nullptr && bytes>=0 && bytes<=vb->total) memcpy(dest,data,static_cast<__SIZE_TYPE__>(bytes));
    T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned),buffer,0u);
    const int offset=vb->used;
    vb->used=offset+bytes;
    Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
    return offset;
}
#endif  // !T6_EXPLICIT
#endif  // T6_STORE
