// gfx_d3d/r_material_load_obj.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_material_load_obj.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 14072A800  gfx_d3d/r_material_load_obj.cpp:460 (CoDMPServer_PC 00A46A60)
// Store MP 14072A800, ZM 1407283B0, SP 1405E0AE0 (server R_DrawSurfStandardPrepassSortKey 00A46A60).
unsigned int R_DrawSurfStandardPrepassSortKey(const Material *material){
    const MaterialTechniqueSet *techSet=material->techniqueSet;
    const MaterialTechnique *prepassTech=techSet->techniques[0];
    if(prepassTech==nullptr){
        return (techSet->techniques[1]!=nullptr)?3u:2u;
    }
    if((prepassTech->flags&0x400u)!=0){
        return 3u;
    }
    if((material->stateFlags&4u)!=0){
        return 2u;
    }
    if(strstr(techSet->name,"flag_")==nullptr&&(prepassTech->flags&4u)!=0&&(material->stateFlags&1u)!=0){
        return 0u;
    }
    return 1u;
}

// 14072A8A0  gfx_d3d/r_material_load_obj.cpp:9118 (CoDMPServer_PC 00A4EB30)
// Store MP 14072A8A0, ZM 140728450, SP 1405E0B80 (server Material_CompareBySortKeyAndTechnique 00A4EB30).
int Material_CompareBySortKeyAndTechnique(
    const Material *mtl0,
    const Material *mtl1,
    const MaterialTechniqueSet **techSet,
    const MaterialTechnique **techniqueLit,
    const MaterialTechnique **techniqueEmissive)
{
    const MaterialTechniqueSet *ts0=mtl0->techniqueSet;
    const MaterialTechniqueSet *ts1=mtl1->techniqueSet;
    const MaterialTechnique *lit0=ts0->techniques[4];
    const MaterialTechnique *lit1=ts1->techniques[4];
    const MaterialTechnique *emissive0=ts0->techniques[3];
    const MaterialTechnique *emissive1=ts1->techniques[3];
    techniqueLit[0]=lit0;
    techniqueLit[1]=lit1;
    techniqueEmissive[0]=emissive0;
    techniqueEmissive[1]=emissive1;
    techSet[0]=ts0;
    techSet[1]=ts1;

    const unsigned int gf0=mtl0->gameFlags;
    const unsigned int gf1=mtl1->gameFlags;
    int diff=static_cast<int>((gf0>>3)&1u)-static_cast<int>((gf1>>3)&1u);
    if(diff!=0){
        return diff;
    }
    diff=static_cast<int>(lit1!=nullptr)-static_cast<int>(lit0!=nullptr);
    if(diff!=0){
        return diff;
    }
    diff=static_cast<int>(emissive1!=nullptr)-static_cast<int>(emissive0!=nullptr);
    if(diff!=0){
        return diff;
    }
    const int hasPrepass0=(ts0->techniques[0]!=nullptr)?1:0;
    const int hasPrepass1=(ts1->techniques[0]!=nullptr)?1:0;
    diff=static_cast<int>((mtl0->stateFlags>>2)&1u)-static_cast<int>((mtl1->stateFlags>>2)&1u);
    if(diff!=0){
        return diff;
    }
    diff=static_cast<int>(mtl0->sortKey)-static_cast<int>(mtl1->sortKey);
    if(diff!=0){
        return diff;
    }
    const int bit1_0=static_cast<int>((gf0>>1)&1u);
    const int bit1_1=static_cast<int>((gf1>>1)&1u);
    const int bit8_0=static_cast<int>((gf0>>8)&1u);
    const int bit8_1=static_cast<int>((gf1>>8)&1u);
    if(lit0!=nullptr){
        diff=bit1_1-bit1_0;
        if(diff!=0){
            return diff;
        }
        diff=hasPrepass0-hasPrepass1;
        if(diff!=0){
            return diff;
        }
        return 0;
    }
    return bit8_0-bit8_1;
}

// 14072A9F0  gfx_d3d/r_material_load_obj.cpp:9238 (CoDMPServer_PC 00A4EE40)
// Store MP 14072A9F0, ZM 1407285A0, SP 1405E0CD0 (server Material_Compare 00A4EE40).
bool Material_Compare(const Material *mtl0,const Material *mtl1){
    const MaterialTechniqueSet *techSet[2];
    const MaterialTechnique *techniqueLit[2];
    const MaterialTechnique *techniqueEmissive[2];
    int cmp=Material_CompareBySortKeyAndTechnique(mtl0,mtl1,techSet,techniqueLit,techniqueEmissive);
    if(cmp!=0){
        return cmp<0;
    }
    const unsigned int key0=R_DrawSurfStandardPrepassSortKey(mtl0);
    const unsigned int key1=R_DrawSurfStandardPrepassSortKey(mtl1);
    if(key0!=key1){
        return static_cast<int>(key0-key1)<0;
    }
    const int stateBit3_0=static_cast<int>((mtl0->stateFlags>>3)&1u);
    const int stateBit3_1=static_cast<int>((mtl1->stateFlags>>3)&1u);
    if(stateBit3_1!=stateBit3_0){
        return (stateBit3_1-stateBit3_0)<0;
    }
    auto copyVsName=[](char (&dst)[128],const char *src){
        if(src==nullptr){
            dst[0]=0;
            return;
        }
        for(int i=0;i<128;++i){
            dst[i]=src[i];
            if(src[i]==0){
                return;
            }
        }
        dst[127]=0;
    };
    if(techniqueLit[0]!=nullptr){
        cmp=strcmp(techniqueLit[0]->passArray[0].pixelShader->name,techniqueLit[1]->passArray[0].pixelShader->name);
        if(cmp!=0){
            return cmp<0;
        }
        if(stateBit3_0!=0){
            const Material *mtls[2]={mtl0,mtl1};
            const MaterialPass *passes[2]={&techniqueLit[0]->passArray[0],&techniqueLit[1]->passArray[0]};
            cmp=R_ComparePixelConsts(mtls,passes);
            if(cmp!=0){
                return cmp<0;
            }
        }
        char vs0[128],vs1[128];
        copyVsName(vs0,techniqueLit[0]->passArray[0].vertexShader->name);
        copyVsName(vs1,techniqueLit[1]->passArray[0].vertexShader->name);
        cmp=strcmp(vs0,vs1);
        if(cmp!=0){
            return cmp<0;
        }
    }else if(techniqueEmissive[0]!=nullptr){
        cmp=strcmp(techniqueEmissive[0]->passArray[0].pixelShader->name,techniqueEmissive[1]->passArray[0].pixelShader->name);
        if(cmp!=0){
            return cmp<0;
        }
        const Material *mtls[2]={mtl0,mtl1};
        const MaterialPass *passes[2]={&techniqueEmissive[0]->passArray[0],&techniqueEmissive[1]->passArray[0]};
        cmp=R_ComparePixelConsts(mtls,passes);
        if(cmp!=0){
            return cmp<0;
        }
        char vs0[128],vs1[128];
        copyVsName(vs0,techniqueEmissive[0]->passArray[0].vertexShader->name);
        copyVsName(vs1,techniqueEmissive[1]->passArray[0].vertexShader->name);
        cmp=strcmp(vs0,vs1);
        if(cmp!=0){
            return cmp<0;
        }
    }
    if(techSet[0]!=nullptr&&techSet[1]!=nullptr){
        cmp=strcmp(techSet[0]->name,techSet[1]->name);
        if(cmp!=0){
            return cmp<0;
        }
    }
    return strcmp(mtl0->name,mtl1->name)<0;
}
#endif
