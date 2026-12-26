#include "command_list_fixture.h"
#include "gfx_d3d/r_text_commands_store.h"
#include "universal/dvar.h"
#include <cstdlib>

extern "C" {
const dvar_t *store_r_dualPlayActive;
unsigned char store_colorBytePermute[16];
MS int HostAtoi(const char *value){return atoi(value);}
MS void *HostCopy(void *dst,const void *src,size_t bytes){return memcpy(dst,src,bytes);}
}

extern "C" int CompareTextCommands(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Cursor=void (MS *)(const char *,int,Font_s *,float,float,float,float,float,float,
                             const vec4_t &,int,int,char,float);
    using Effects=void (MS *)(const char *,int,Font_s *,float,float,float,float,float,float,
                              const vec4_t &,int,const vec4_t &,Material *,Material *,int,int,int,int);
    using Typewriter=void (MS *)(const char *,int,Font_s *,float,float,float,float,float,
                                 const vec4_t &,int,const vec4_t &,Material *,Material *,int,int,int,int);
    using Redact=void (MS *)(const char *,int,Font_s *,float,float,float,float,float,
                             const vec4_t &,int,const vec4_t &,Material *,Material *,int,int,int,int,int,int);
    using Console=void (MS *)(const char *,int,int,int,Font_s *,float,float,float,float,const vec4_t &,int);
    for(int i=0;i<16;++i) store_colorBytePermute[i]=4*((seed+i)%4);
    memcpy(image+rvas[8],store_colorBytePermute,16);
    dvar_t dual={};
    if(seed%5<3){
        dual.type=DVAR_TYPE_BOOL;
        dual.current.enabled=seed&1;
    }else{
        dual.type=DVAR_TYPE_STRING;
        dual.current.string=seed&1?"2":"0";
    }
    store_r_dualPlayActive=seed%5?&dual:nullptr;
    *reinterpret_cast<const dvar_t **>(image+rvas[9])=store_r_dualPlayActive;
    const vec4_t color={{0.5f,0.125f,1.0f,0.75f}},glow={{2.0f,5.0f,10.0f,seed&4?0.8f:0.0f}};
    char text[129];
    const int length=seed%129;
    for(int i=0;i<128;++i) text[i]='A'+i%26;
    text[length]=0;
    auto *font=reinterpret_cast<Font_s *>(&dual);
    auto *material=seed&8?reinterpret_cast<Material *>(&dual):nullptr;
    auto *glowMaterial=seed&16?reinterpret_cast<Material *>(text):nullptr;
    const int styles[]={0,1,3,6,128,7};
    const int style=styles[seed%6],maxChars=seed%67;
    const int cursor=seed&2?int(seed%47):-1;
    const int start=seed&1?123:0;
    const float padding=float(int(seed%3)-1)*1.75f;
    const int first=(seed*13)%128;
    for(int i=0;i<5;++i){
        const int bytes=(120+length)&~3;
        const int margin=int((seed/7)%8)-2;
        CommandListFixture fixture(image,rvas+5,seed,bytes+margin,false);
        auto *entry=image+rvas[i];
        switch(i){
        case 0:
            reinterpret_cast<Cursor>(entry)(text,maxChars,font,1,2,3,4,5,6,color,style,cursor,'|',padding);
            R_AddCmdDrawTextWithCursorInternal(text,maxChars,font,1,2,3,4,5,6,color,style,cursor,'|',padding);
            break;
        case 1:
            reinterpret_cast<Effects>(entry)(text,maxChars,font,1,2,3,4,5,6,color,style,glow,material,glowMaterial,start,21,32,43);
            R_AddCmdDrawTextWithEffectsInternal(text,maxChars,font,1,2,3,4,5,6,color,style,glow,material,glowMaterial,start,21,32,43);
            break;
        case 2:
            reinterpret_cast<Typewriter>(entry)(text,maxChars,font,1,2,4,5,6,color,style,glow,material,glowMaterial,start,21,32,43);
            R_AddCmdDrawTextWithCOD7TypeWriterEffectsInternal(text,maxChars,font,1,2,4,5,6,color,style,glow,material,glowMaterial,start,21,32,43);
            break;
        case 3:
            reinterpret_cast<Redact>(entry)(text,maxChars,font,1,2,4,5,6,color,style,glow,material,glowMaterial,start,21,32,43,54,65);
            R_AddCmdDrawTextWithRedactEffectsInternal(text,maxChars,font,1,2,4,5,6,color,style,glow,material,glowMaterial,start,21,32,43,54,65);
            break;
        default:
            reinterpret_cast<Console>(entry)(text,128,first,length,font,1,2,4,5,color,style);
            R_AddCmdDrawConsoleTextInternal(text,128,first,length,font,1,2,4,5,color,style);
        }
        if(!fixture.equal()) return i+1;
    }
    return 0;
}
