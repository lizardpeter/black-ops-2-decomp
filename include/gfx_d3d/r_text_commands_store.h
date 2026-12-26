#pragma once
#ifdef T6_STORE
#include "gfx_d3d/r_draw_commands_store.h"

struct Font_s;
struct GfxCmdDrawText2D {
    GfxCmdHeader header;
    int type;
    float x,y,w,h,rotation;
    Font_s *font;
    float xScale,yScale;
    GfxColor color;
    int maxChars,renderFlags,cursorPos;
    char cursorLetter;
    GfxColor glowForceColor;
    int fxBirthTime,fxLetterTime,fxDecayStartTime,fxDecayDuration;
    int fxRedactDecayStartTime,fxRedactDecayDuration;
    const Material *fxMaterial;
    const Material *fxMaterialGlow;
    float padding;
    char text[3];
};
static_assert(offsetof(GfxCmdDrawText2D,x)==8&&offsetof(GfxCmdDrawText2D,rotation)==0x18&&
              offsetof(GfxCmdDrawText2D,font)==0x20&&offsetof(GfxCmdDrawText2D,color)==0x30&&
              offsetof(GfxCmdDrawText2D,renderFlags)==0x38&&offsetof(GfxCmdDrawText2D,cursorLetter)==0x40&&
              offsetof(GfxCmdDrawText2D,glowForceColor)==0x44&&offsetof(GfxCmdDrawText2D,fxBirthTime)==0x48&&
              offsetof(GfxCmdDrawText2D,fxMaterial)==0x60&&offsetof(GfxCmdDrawText2D,padding)==0x70&&
              offsetof(GfxCmdDrawText2D,text)==0x74&&sizeof(GfxCmdDrawText2D)==0x78,"Store GfxCmdDrawText2D");

void R_AddCmdDrawTextWithCursorInternal(const char *,int,Font_s *,float,float,float,float,float,float,
                                        const vec4_t &,int,int,char,float);
void R_AddCmdDrawTextWithEffectsInternal(const char *,int,Font_s *,float,float,float,float,float,float,
                                         const vec4_t &,int,const vec4_t &,Material *,Material *,int,int,int,int);
void R_AddCmdDrawTextWithCOD7TypeWriterEffectsInternal(const char *,int,Font_s *,float,float,float,float,float,
                                                       const vec4_t &,int,const vec4_t &,Material *,Material *,int,int,int,int);
void R_AddCmdDrawTextWithRedactEffectsInternal(const char *,int,Font_s *,float,float,float,float,float,
                                               const vec4_t &,int,const vec4_t &,Material *,Material *,int,int,int,int,int,int);
void R_AddCmdDrawConsoleTextInternal(const char *,int,int,int,Font_s *,float,float,float,float,const vec4_t &,int);
#endif
