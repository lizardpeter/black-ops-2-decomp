// gfx_d3d/r_material_consts.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_material_consts.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 1407701D0  gfx_d3d/r_material_consts.cpp:41 (CoDMPServer_PC 00A9EBA0)
// Store MP 1407701D0, ZM 14076DD10, SP 14061D2B0 (server R_GetPixelLiteralConsts 00A9EBA0).
void R_GetPixelLiteralConsts(const Material *mtl,const MaterialPass *pass,GfxShaderConstantBlock *pixelLiteralConsts){
    pixelLiteralConsts->count=0;
    unsigned int remaining=pass->stableArgCount;
    if(remaining==0){
        return;
    }
    const MaterialShaderArgument *arg=pass->args+pass->perPrimArgCount+pass->perObjArgCount;
    while(arg->type<MTL_ARG_MATERIAL_PIXEL_CONST){
        ++arg;
        if(--remaining==0){
            return;
        }
    }
    const MaterialConstantDef *constDef=mtl->constantTable;
    while(arg->type==MTL_ARG_MATERIAL_PIXEL_CONST){
        while(constDef->nameHash!=arg->u.nameHash){
            ++constDef;
        }
        const unsigned int encodedDest=((static_cast<unsigned int>(arg->buffer)*0x990u)+static_cast<unsigned int>(arg->location.offset))>>2;
        unsigned int idx=pixelLiteralConsts->count;
        while(idx>0&&pixelLiteralConsts->dest[idx-1]>encodedDest){
            pixelLiteralConsts->dest[idx]=pixelLiteralConsts->dest[idx-1];
            pixelLiteralConsts->value[idx]=pixelLiteralConsts->value[idx-1];
            --idx;
        }
        pixelLiteralConsts->dest[idx]=static_cast<unsigned short>(encodedDest);
        pixelLiteralConsts->value[idx]=constDef->literal;
        pixelLiteralConsts->count+=1;
        ++arg;
        if(--remaining==0){
            return;
        }
    }
    while(arg->type==MTL_ARG_LITERAL_PIXEL_CONST){
        const unsigned int encodedDest=((static_cast<unsigned int>(arg->buffer)*0x990u)+static_cast<unsigned int>(arg->location.offset))>>2;
        unsigned int idx=pixelLiteralConsts->count;
        while(idx>0&&pixelLiteralConsts->dest[idx-1]>encodedDest){
            pixelLiteralConsts->dest[idx]=pixelLiteralConsts->dest[idx-1];
            pixelLiteralConsts->value[idx]=pixelLiteralConsts->value[idx-1];
            --idx;
        }
        pixelLiteralConsts->dest[idx]=static_cast<unsigned short>(encodedDest);
        pixelLiteralConsts->value[idx]=arg->u.literalConst;
        pixelLiteralConsts->count+=1;
        ++arg;
        if(--remaining==0){
            return;
        }
    }
}

// 140770360  gfx_d3d/r_material_consts.cpp:92 (CoDMPServer_PC 00A9ECC0)
// Store MP 140770360, ZM 14076DEA0, SP 14061D440 (server R_ComparePixelConsts 00A9ECC0).
int R_ComparePixelConsts(const Material *const *mtl,const MaterialPass *const *pass){
    unsigned int codeConstCount[2]={0,0};
    unsigned short codeConsts[2][256];
    GfxShaderConstantBlock pixelLiteralConsts[2];
    for(int i=0;i<2;++i){
        codeConstCount[i]=0;
        pixelLiteralConsts[i].count=0;
        const MaterialPass *p=pass[i];
        unsigned int remaining=p->stableArgCount;
        const MaterialShaderArgument *arg=p->args+p->perPrimArgCount+p->perObjArgCount;
        if(remaining==0){
            continue;
        }
        while(arg->type<MTL_ARG_CODE_PIXEL_CONST){
            ++arg;
            if(--remaining==0){
                break;
            }
        }
        if(remaining==0){
            continue;
        }
        while(arg->type==MTL_ARG_CODE_PIXEL_CONST){
            codeConsts[i][codeConstCount[i]++]=arg->u.codeConst.index;
            ++arg;
            if(--remaining==0){
                break;
            }
        }
        if(remaining!=0){
            R_GetPixelLiteralConsts(mtl[i],p,&pixelLiteralConsts[i]);
        }
    }
    if(codeConstCount[0]!=codeConstCount[1]){
        return static_cast<int>(codeConstCount[0]-codeConstCount[1]);
    }
    for(unsigned int j=0;j<codeConstCount[0];++j){
        if(codeConsts[0][j]!=codeConsts[1][j]){
            return static_cast<int>(codeConsts[0][j])-static_cast<int>(codeConsts[1][j]);
        }
    }
    if(pixelLiteralConsts[0].count!=pixelLiteralConsts[1].count){
        return static_cast<int>(pixelLiteralConsts[0].count-pixelLiteralConsts[1].count);
    }
    for(unsigned int j=0;j<pixelLiteralConsts[0].count;++j){
        if(pixelLiteralConsts[0].dest[j]!=pixelLiteralConsts[1].dest[j]){
            return static_cast<int>(pixelLiteralConsts[0].dest[j])-static_cast<int>(pixelLiteralConsts[1].dest[j]);
        }
        const float *v0=pixelLiteralConsts[0].value[j];
        const float *v1=pixelLiteralConsts[1].value[j];
        for(int k=0;k<4;++k){
            if(v0[k]<v1[k]){
                return -1;
            }
            if(v0[k]>v1[k]){
                return 1;
            }
        }
    }
    return 0;
}
#endif
