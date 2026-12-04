// gfx_d3d/r_shade.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_shade.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140773B90  gfx_d3d/r_shade.cpp:90 (CoDMPServer_PC 00AA25B0)
// Original Store MP 140773B90, ZM 1407716D0, SP 140615350.
void R_SetVertexShaderConstantFromCode(const StoreCmdBufContext *context,const MaterialShaderArgument *routingData) {
    GfxCmdBufSourceState *source=context->source;
    GfxCmdBufState *state=context->state;
    const unsigned buffer=routingData->buffer;
    const unsigned offset=routingData->location.offset;
    unsigned long long *slot=&state->vertexConstState[buffer][offset>>2];
    const unsigned index=routingData->u.codeConst.index;
    const unsigned rawBits=routingData->u.rawBits;
    const unsigned long long highBits=static_cast<unsigned long long>(rawBits)<<32;
    if(index>=CONST_SRC_FIRST_CODE_MATRIX) {
        const unsigned matrixGroup=(index-CONST_SRC_FIRST_CODE_MATRIX)>>2;
        const unsigned long long tag=highBits|source->matrixVersions[matrixGroup];
        if(*slot==tag) return;
        *slot=tag;
        const unsigned rowCount=rawBits>>24;
        for(unsigned r=1;r<rowCount;++r) slot[r]=~0ull;
        const float *matrixRows=R_GetCodeMatrix(source,index,routingData->u.codeConst.firstRow);
        memcpy(state->prim.constants[buffer]+offset,matrixRows,static_cast<__SIZE_TYPE__>(rowCount<<4));
        state->prim.constantsDirty[buffer]=true;
    } else {
        const unsigned long long tag=highBits|source->constVersions[index];
        if(*slot==tag) return;
        *slot=tag;
        memcpy(state->prim.constants[buffer]+offset,source->input.consts[index],16);
        state->prim.constantsDirty[buffer]=true;
    }
}

// 140773CF0  gfx_d3d/r_shade.cpp:333 (CoDMPServer_PC 00AA3020)
// Original Store MP 140773CF0, ZM 140771830, SP 1406154B0 (R_SetPassShaderObjectArguments inlined).
void R_SetupPassPerObjectArgs(const StoreCmdBufContext *context) {
    GfxCmdBufState *state=context->state;
    const MaterialPass *pass=state->pass;
    unsigned argCount=pass->perObjArgCount;
    if(argCount==0) return;
    const MaterialShaderArgument *arg=pass->args+pass->perPrimArgCount;
    while(arg->type==MTL_ARG_CODE_VERTEX_CONST) {
        R_SetVertexShaderConstantFromCode(context,arg);
        ++arg;
        if(--argCount==0) return;
    }
    if(arg->type!=MTL_ARG_CODE_PIXEL_SAMPLER) return;
    GfxCmdBufSourceState *source=context->source;
    GfxCmdBufState *samplerState=context->state;
    do {
        const unsigned codeSampler=arg->u.codeSampler;
        GfxImage *image=source->input.codeImages[codeSampler];
        const unsigned char sampState=source->input.codeImageSamplerStates[codeSampler];
        if(image==nullptr) TextureFromCodeError(state,codeSampler);
        BindSampler(samplerState,arg->location.textureIndex,arg->location.samplerIndex,sampState,image);
        ++arg;
        if(--argCount==0) return;
    } while(arg->type==MTL_ARG_CODE_PIXEL_SAMPLER);
}

// 140773EA0  gfx_d3d/r_shade.cpp:349 (CoDMPServer_PC 00AA3060)
// Original Store MP 140773EA0, ZM 1407719E0, SP 140615660.
// Like R_SetPassShaderStableArguments, the material->constantTable lookup has no bounds check in the Store build
// (records/bugs.tsv B0032), and MTL_ARG_CODE_PIXEL_CONST only invalidates the first cache slot even when rowCount > 1
// (records/bugs.tsv B0033).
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
            while(constDef->nameHash!=arg->u.nameHash) ++constDef;
            GfxCmdBufState *state=context->state;
            const unsigned offset=arg->location.offset;
            const unsigned buffer=arg->buffer;
            state->pixelConstState[buffer][offset>>2]=~0ull;
            memcpy(state->prim.constants[buffer]+offset,constDef->literal,arg->size);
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

// 140774090  gfx_d3d/r_shade.cpp:788 (CoDMPServer_PC 00AA35C0)
// Original Store MP 140774090, ZM 140771BD0, SP 140615850.
// The server's end-of-table asserts on material->constantTable and material->textureTable are compiled out in the
// Store build, leaving unbounded linear pointer scans if a hash is missing (records/bugs.tsv B0032).
void R_SetPassShaderStableArguments(const StoreCmdBufContext *context,unsigned int argCount,const MaterialShaderArgument *arg) {
    const Material *material=context->state->material;
    const MaterialConstantDef *constDef=material->constantTable;
    if(constDef!=nullptr && arg->type==MTL_ARG_MATERIAL_VERTEX_CONST) {
        do {
            while(constDef->nameHash!=arg->u.nameHash) ++constDef;
            GfxCmdBufState *state=context->state;
            const unsigned offset=arg->location.offset;
            const unsigned buffer=arg->buffer;
            state->vertexConstState[buffer][offset>>2]=~0ull;
            memcpy(state->prim.constants[buffer]+offset,constDef->literal,arg->size);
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
            while(texDef->nameHash!=arg->u.nameHash) ++texDef;
            GfxImage *image=texDef->image;
            const unsigned char sampState=texDef->samplerState;
            if(texDef->isMatureContent!=0 && GfxBackEndData_hideMatureContent(context->source->input.data)!=0) {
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

// 1407743E0  gfx_d3d/r_shade.cpp:950 (CoDMPServer_PC 00AA3790)
// Original Store MP 1407743E0, ZM 140771F20, SP 140615BA0: appends 16-bit indices to the frame's dynamic index buffer
// (starting over at the front when they don't fit) and binds it; returns the first index.
int R_SetIndexDataIndexCount(GfxCmdBufState *state,const unsigned short *indices,int indexCount) {
    // The original reads the buffer pointer once before taking the lock and once after; both reads see the same object.
    GfxIndexBufferState *ib=GfxBackEndData_dynamicIndexBuffer(state->backEndData);
    Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
    GfxIndexBufferState *locked=GfxBackEndData_dynamicIndexBuffer(state->backEndData);
    if(locked->used+indexCount>locked->total) locked->used=0;
    const int baseIndex=locked->used;
    const int used=ib->used;
    ID3D11Buffer *buffer=ib->buffer;
    D3D11_MAPPED_SUBRESOURCE mapped={};
    MapRetried(buffer,used!=0?D3D11_MAP_WRITE_NO_OVERWRITE:D3D11_MAP_WRITE_DISCARD,&mapped);
    auto *dest=static_cast<unsigned char *>(mapped.pData)+static_cast<long long>(used*2);
    if(dest!=nullptr) memcpy(dest,indices,static_cast<__SIZE_TYPE__>(indexCount*2));
    T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned),buffer,0u);
    if(state->prim.indexBuffer!=buffer) {  // R_ChangeIndices: IASetIndexBuffer (slot 19)
        state->prim.indexBuffer=buffer;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),buffer,DXGI_FORMAT_R16_UINT,0u);
    }
    if(dest!=nullptr) ib->used+=indexCount;
    Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
    return baseIndex;
}

// 140774530  gfx_d3d/r_shade.cpp:1195 (CoDMPServer_PC 00AA39E0)
// Original Store MP 140774530, ZM 140772070, SP 140615CC0 (R_SetVertexShader inlined).
void R_UpdateVertexDecl(GfxCmdBufState *state) {
    const MaterialPass *pass=state->pass;
    const MaterialVertexDeclaration *decl=pass->vertexDecl;
    const MaterialVertexShader *shader=pass->vertexShader;
    ID3D11InputLayout *layout=decl?decl->routing.decl[state->prim.vertDeclType]:nullptr;
    if(state->prim.vertexDecl!=layout) {  // IASetInputLayout (slot 17)
        T6_COM_CALL(state->prim.device,17,void(WINAPI *)(ID3D11DeviceContext *,ID3D11InputLayout *),layout);
        state->prim.vertexDecl=layout;
        decl=pass->vertexDecl;
    }
    if(decl->routing.decl[state->prim.vertDeclType]==nullptr) {
        Com_Error(ERR_FATAL,"Vertex type %i doesn't have the information used by shader %s in material %s\n",
                  state->prim.vertDeclType,shader->name,state->material->name);
    }
    if(state->vertexShader!=shader) {  // VSSetShader (slot 11)
        T6_COM_CALL(state->prim.device,11,void(WINAPI *)(ID3D11DeviceContext *,ID3D11VertexShader *,void *,unsigned),
                    shader?shader->vs:nullptr,nullptr,0u);
        state->vertexShader=shader;
    }
}

// 140774620  gfx_d3d/r_shade.cpp:1281 (CoDMPServer_PC 00AA3B40)
// Original Store MP 140774620, ZM 140772160, SP 140615DB0 (R_SetPixelShader inlined).
void R_SetupPass(const StoreCmdBufContext *context,unsigned int passIndex) {
    GfxCmdBufState *state=context->state;
    const MaterialPass *pass=&state->technique->passArray[passIndex];
    state->pass=pass;
    state->passIndex=passIndex;
    const Material *material=state->material;
    Store_SetState(state,&material->stateBitsTable[passIndex+material->stateBitsEntry[state->techType]]);
    const MaterialPixelShader *pixelShader=pass->pixelShader;
    if(state->pixelShader!=pixelShader) {  // PSSetShader (slot 9)
        T6_COM_CALL(state->prim.device,9,void(WINAPI *)(ID3D11DeviceContext *,ID3D11PixelShader *,void *,unsigned),
                    pixelShader?pixelShader->ps:nullptr,nullptr,0u);
        state->pixelShader=pixelShader;
    }
    if(pass->stableArgCount!=0) {
        const MaterialShaderArgument *args=pass->args+pass->perPrimArgCount+pass->perObjArgCount;
        R_SetPassShaderStableArguments(context,pass->stableArgCount,args);
    }
}

// 140774700  gfx_d3d/r_shade.cpp (not in the server under this name; file inferred: the server's R_SetVertexData (00AA3C40, r_shade.cpp:1391))
// Original Store MP 140774700, ZM 140772240, SP 140615E90: the server's R_SetVertexData (00AA3C40) for 32-byte
// vertices; returns the byte offset. The server's asserts that the data fits are gone and nothing starts the buffer
// over (records/bugs.tsv B0030).
int Store_SetVertexData(GfxCmdBufState *state,const void *data,int vertexCount) {
    Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
    const int bytes=vertexCount<<5;
    GfxVertexBufferState *vb=GfxBackEndData_dynamicVertexBuffer(state->backEndData);
    const int used=vb->used;
    ID3D11Buffer *buffer=vb->buffer;
    D3D11_MAPPED_SUBRESOURCE mapped={};
    MapRetried(buffer,used!=0?D3D11_MAP_WRITE_NO_OVERWRITE:D3D11_MAP_WRITE_DISCARD,&mapped);
    auto *dest=static_cast<unsigned char *>(mapped.pData)+static_cast<long long>(used);
    if(dest!=nullptr) memcpy(dest,data,static_cast<__SIZE_TYPE__>(bytes));
    T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned),buffer,0u);
    const int offset=vb->used;
    vb->used=offset+bytes;
    Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
    return offset;
}
#endif
