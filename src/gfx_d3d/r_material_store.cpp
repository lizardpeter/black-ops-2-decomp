// gfx_d3d/r_material.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_material.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140719AB0  gfx_d3d/r_material.cpp:1166 (CoDMPServer_PC 00A28B20; the Store's copy reads varGfxStateBits itself)
// Original Store MP 140719AB0, ZM 140717660, SP 1405C0620: the server's Load_CreateStateBits with
// R_HW_CreateRasterizerState inlined, reading varGfxStateBits itself.
void Load_CreateStateBits() {
    GfxStateBits *stateBits=varGfxStateBits;
    if(!Dvar_GetBool(store_imageCreateDvar)) {
        stateBits->rasterizerState=nullptr;
        stateBits->blendState=nullptr;
        stateBits->depthStencilState=nullptr;
        return;
    }
    D3D11_RASTERIZER_DESC desc;
    memset(&desc,0,sizeof(desc));
    const unsigned bits0=stateBits->loadBits[0];
    desc.FillMode=((~(bits0>>31))&1u)|2u;   // bit 31: wireframe (2), else solid (3)
    desc.CullMode=s_cullTable[(bits0>>14)&3u];
    desc.DepthClipEnable=1;
    desc.ScissorEnable=1;
    const unsigned polygonOffset=(stateBits->loadBits[1]>>4)&3u;
    if(polygonOffset==3u) {  // shadow-map offset, from the dvars
        desc.DepthBias=static_cast<int>(0u-static_cast<unsigned>(Dvar_GetInt(sm_polygonOffsetBias)));
        desc.SlopeScaledDepthBias=-Dvar_GetFloat(sm_polygonOffsetScale);
    } else {
        desc.DepthBias=static_cast<int>(polygonOffset<<8);
        desc.SlopeScaledDepthBias=static_cast<float>(polygonOffset);
    }
    ID3D11RasterizerState *rast=nullptr;
    do {  // ID3D11Device::CreateRasterizerState (slot 22)
        T6_COM_CALL(DX(device),22,HRESULT(WINAPI *)(ID3D11Device *,const D3D11_RASTERIZER_DESC *,ID3D11RasterizerState **),&desc,&rast);
    } while(alwaysfails);
    stateBits->rasterizerState=rast;
    stateBits->blendState=R_HW_CreateBlendState(stateBits->loadBits[0]);
    stateBits->depthStencilState=R_HW_CreateDepthStencilState(stateBits->loadBits[1],0xff);
}

// 140719C70  gfx_d3d/r_material.cpp:1183 (CoDMPServer_PC 00A28B80)
// Original Store MP 140719C70, ZM 140717820, SP 1405C07E0.
void Load_CreateMaterialPixelShader(GfxPixelShaderLoadDef *loadDef,MaterialPixelShader *mtlShader) {
    if(!Dvar_GetBool(store_imageCreateDvar)) {
        mtlShader->ps=nullptr;
        return;
    }
    // ID3D11Device::CreatePixelShader (slot 15); the only Create call here not retried.
    T6_COM_CALL(DX(device),15,HRESULT(WINAPI *)(ID3D11Device *,const void *,__SIZE_TYPE__,void *,ID3D11PixelShader **),loadDef->program,loadDef->programSize,nullptr,&mtlShader->ps);
    __atomic_fetch_add(&store_totalExternalBytes,10000,__ATOMIC_SEQ_CST);
}

// 140719D10  gfx_d3d/r_material.cpp:1207 (CoDMPServer_PC 00A28C40)
// Original Store MP 140719D10, ZM 1407178C0, SP 1405C0880.
void Load_CreateMaterialVertexShader(GfxVertexShaderLoadDef *loadDef,MaterialVertexShader *mtlShader) {
    if(!Dvar_GetBool(store_imageCreateDvar)) {
        mtlShader->vs=nullptr;
        return;
    }
    do {  // ID3D11Device::CreateVertexShader (slot 12)
        T6_COM_CALL(DX(device),12,HRESULT(WINAPI *)(ID3D11Device *,const void *,__SIZE_TYPE__,void *,ID3D11VertexShader **),loadDef->program,loadDef->programSize,nullptr,&mtlShader->vs);
    } while(alwaysfails);
    __atomic_fetch_add(&store_totalExternalBytes,10000,__ATOMIC_SEQ_CST);
}

// 140719DA0  gfx_d3d/r_material.cpp (not in the server under this name; file inferred: split out of the server's Load_BuildVertexDecl (00A28E10, r_material.cpp:1364))
// Original Store MP 140719DA0, ZM 140717950, SP 1405C0910: the inner loop of the server's Load_BuildVertexDecl
// (00A28E10), split out as a helper in the Store build.
ID3D11InputLayout *Material_BuildVertexDecl(const MaterialStreamRouting *routingData,int streamCount,const unsigned char *sourceTable,const void *program,unsigned int programSize) {
    D3D11_INPUT_ELEMENT_DESC elemTable[256];
    unsigned elemCount=0;
    for(int i=0;i<streamCount;++i) {
        const unsigned char src=routingData[i].source;
        const unsigned char *srcInfo=sourceTable+src*3u;
        const unsigned char streamIndex=srcInfo[0];
        if(streamIndex==0xff) return nullptr;
        if(streamIndex!=0xfe) {
            const unsigned char dest=routingData[i].dest;
            unsigned insertAt=elemCount;
            while(insertAt>0 && elemTable[insertAt-1].InputSlot>streamIndex) {
                elemTable[insertAt]=elemTable[insertAt-1];
                --insertAt;
            }
            D3D11_INPUT_ELEMENT_DESC &elem=elemTable[insertAt];
            elem.SemanticName=s_streamDestInfo[dest].semanticName;
            elem.SemanticIndex=s_streamDestInfo[dest].semanticIndex;
            elem.Format=srcInfo[2];
            elem.InputSlot=streamIndex;
            elem.AlignedByteOffset=srcInfo[1];
            elem.InputSlotClass=0;
            elem.InstanceDataStepRate=0;
            ++elemCount;
        }
    }
    ID3D11InputLayout *decl=nullptr;
    if(DX(device)!=nullptr) {
        do {  // ID3D11Device::CreateInputLayout (slot 11)
            T6_COM_CALL(DX(device),11,HRESULT(WINAPI *)(ID3D11Device *,const D3D11_INPUT_ELEMENT_DESC *,unsigned,const void *,__SIZE_TYPE__,ID3D11InputLayout **),
                        elemTable,elemCount,program,programSize,&decl);
        } while(alwaysfails);
    }
    return decl;
}

// 140719F20  gfx_d3d/r_material.cpp:1364 (CoDMPServer_PC 00A28E10)
// Original Store MP 140719F20, ZM 140717AD0, SP 1405C0A90.
void Load_BuildVertexDecl(MaterialVertexDeclaration **mtlVertDecl,MaterialPass *pass) {
    MaterialStreamRouting data[16];
    memcpy(data,(*mtlVertDecl)->routing.data,sizeof(data));
    for(int vertDeclType=0;vertDeclType<20;++vertDeclType) {
        if(Dvar_GetBool(store_imageCreateDvar)) {
            MaterialVertexShader *vs=pass->vertexShader;
            ID3D11InputLayout *decl=Material_BuildVertexDecl(data,(*mtlVertDecl)->streamCount,
                                                             s_streamSourceInfo[vertDeclType],
                                                             vs->loadDef.program,vs->loadDef.programSize);
            (*mtlVertDecl)->routing.decl[vertDeclType]=decl;
        } else {
            (*mtlVertDecl)->routing.decl[vertDeclType]=nullptr;
        }
    }
    (*mtlVertDecl)->isLoaded=true;
}

extern const dvar_t *store_r_loadForRenderer;  // 1427E7070

// 140211020  gfx_d3d/r_material.cpp:1693 (CoDMPServer_PC 00A29410; the asset type's release handler, 1408E8A50)
// With r_loadForRenderer, each state-bits entry's three state objects released: depth-stencil, blend, rasterizer.
void Material_ReleaseMaterialResources(Material *mtl) {
    if(store_r_loadForRenderer==nullptr||!Dvar_GetBool(store_r_loadForRenderer))
        return;
    for(int i=0;i<mtl->stateBitsCount;++i){
        IUnknown_Release(mtl->stateBitsTable[i].depthStencilState);
        IUnknown_Release(mtl->stateBitsTable[i].blendState);
        IUnknown_Release(mtl->stateBitsTable[i].rasterizerState);
    }
}

// 14071A000  gfx_d3d/r_material.cpp:1773 (CoDMPServer_PC 00A29B10)
// Original Store MP 14071A000, ZM 140717BB0, SP 1405C0B70.
// Each resource pointer is cleared to nullptr inside the alwaysfails retry loop (records/bugs.tsv B0031).
void Material_ReleaseTechniqueSetResources(MaterialTechniqueSet *techniqueSet) {
    for(int techIndex=0;techIndex<36;++techIndex) {
        MaterialTechnique *technique=techniqueSet->techniques[techIndex];
        if(technique==nullptr) continue;
        for(int passIndex=0;passIndex<static_cast<int>(technique->passCount);++passIndex) {
            MaterialPass &pass=technique->passArray[passIndex];
            if(pass.pixelShader->ps!=nullptr) {
                do {
                    IUnknown_Release(pass.pixelShader->ps);
                    const bool retry=alwaysfails!=0;
                    pass.pixelShader->ps=nullptr;
                    if(!retry) break;
                } while(true);
            }
            if(pass.vertexShader->vs!=nullptr) {
                do {
                    IUnknown_Release(pass.vertexShader->vs);
                    const bool retry=alwaysfails!=0;
                    pass.vertexShader->vs=nullptr;
                    if(!retry) break;
                } while(true);
            }
            MaterialVertexDeclaration *decl=pass.vertexDecl;
            if(decl->isLoaded) {
                decl->isLoaded=false;
                for(int declIndex=0;declIndex<20;++declIndex) {
                    if(decl->routing.decl[declIndex]!=nullptr) {
                        do {
                            IUnknown_Release(decl->routing.decl[declIndex]);
                            const bool retry=alwaysfails!=0;
                            decl->routing.decl[declIndex]=nullptr;
                            if(!retry) break;
                        } while(true);
                    }
                }
            }
        }
    }
}

// 14071A140  gfx_d3d/r_material.cpp:1894 (CoDMPServer_PC 00A29550)
void Material_WarmAllShaders()
{
    int step=Dvar_GetInt(r_shaderWarmingPerFrame);
    int perFrame=store_materialWarmPerFrame+step;
    if(perFrame>50){
        perFrame=50;
    }
    store_materialWarmPerFrame=perFrame;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    int start=DX(lastMaterialWarmed);
    int end=start+store_materialWarmPerFrame;
    if(end>store_materialCount){
        end=store_materialCount;
    }
    for(int m=start;m<end;++m){
        Material *mtl=store_sortedMaterials[m];
        MaterialTechniqueSet *techSet=mtl->techniqueSet;
        for(int t=0;t<36;++t){
            MaterialTechnique *tech=techSet->techniques[t];
            if(tech!=nullptr){
                for(int p=0;p<static_cast<int>(tech->passCount);++p){
                    MaterialPass *pass=&tech->passArray[p];
                    T6_COM_CALL(DX(context),9,void(WINAPI *)(ID3D11DeviceContext *,ID3D11PixelShader *,void *,unsigned int),pass->pixelShader->ps,nullptr,0u);
                    T6_COM_CALL(DX(context),12,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,unsigned int,int),0u,0u,0);
                    T6_COM_CALL(DX(context),9,void(WINAPI *)(ID3D11DeviceContext *,ID3D11PixelShader *,void *,unsigned int),nullptr,nullptr,0u);
                    gfxCmdBufState.pixelShader=nullptr;
                }
            }
        }
    }
    DX(lastMaterialWarmed)=end;
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    if(end==store_materialCount){
        store_materialWarmPerFrame=0;
        DX(lastMaterialWarmed)=0;
        Dvar_SetBoolFromSource(r_warmShaders,false,DVAR_SOURCE_INTERNAL);
    }
}
#endif
