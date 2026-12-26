// gfx_d3d/r_rendercmds.cpp, Store builds
#define T6_SOURCE "gfx_d3d/r_rendercmds.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_text_commands_store.h"
#include "universal/dvar.h"
#include <string.h>

extern "C" const dvar_t *store_r_dualPlayActive;
void R_ConvertColorToBytes(const float *,unsigned char *);

static GfxCmdDrawText2D *Store_TextCommand(int length,int maxChars,Font_s *font,float x,float y,float w,
                                         float xScale,float yScale,float rotation,const vec4_t &color,int style)
{
    // B0516: only the command header truncates the aligned text size to 16 bits.
    const int bytes=(int(sizeof(GfxCmdDrawText2D))+length)&~3;
    auto *cmd=static_cast<GfxCmdDrawText2D *>(Store_GetCommandBuffer(17,bytes,false,true));
    if(!cmd) return nullptr;
    cmd->type=0;
    cmd->x=x;
    cmd->y=y;
    cmd->w=w;
    cmd->rotation=rotation;
    cmd->font=font;
    cmd->xScale=xScale;
    cmd->yScale=yScale;
    R_ConvertColorToBytes(color.v,cmd->color.array);
    cmd->maxChars=maxChars;
    cmd->renderFlags=style==3?4:style==6?12:style==128?1:0;
    return cmd;
}

// 00A2C320  gfx_d3d/r_rendercmds.cpp:1944. The Store cursor entry doubles
// as the base command for the three effects writers, which consume its result.
static GfxCmdDrawText2D *AddBaseDrawTextCmd(const char *text,int maxChars,Font_s *font,float x,float y,float w,
                                           float xScale,float yScale,float rotation,const vec4_t &color,int style,
                                           int cursorPos,char cursor,float padding)
{
    if(!*text&&cursorPos<0) return nullptr;
    const int length=static_cast<int>(strlen(text));
    auto *cmd=Store_TextCommand(length,maxChars,font,x,y,w,xScale,yScale,rotation,color,style);
    if(!cmd) return nullptr;
    if(Dvar_GetBool(store_r_dualPlayActive)) cmd->yScale*=0.5f;
    if(padding>0.0f){
        cmd->renderFlags|=0x80;
        cmd->padding=padding;
    }
    if(cursorPos>=0){
        cmd->renderFlags|=2;
        cmd->cursorPos=cursorPos;
        cmd->cursorLetter=cursor;
    }
    memcpy(cmd->text,text,length+1);
    return cmd;
}

// 00A2C540  gfx_d3d/r_rendercmds.cpp:2011 (14071C880)
void R_AddCmdDrawTextWithCursorInternal(const char *text,int maxChars,Font_s *font,float x,float y,float w,
                                        float xScale,float yScale,float rotation,const vec4_t &color,int style,
                                        int cursorPos,char cursor,float padding)
{
    AddBaseDrawTextCmd(text,maxChars,font,x,y,w,xScale,yScale,rotation,color,style,cursorPos,cursor,padding);
}

static void Store_TextGlow(GfxCmdDrawText2D *cmd,const vec4_t &color,const vec4_t &glowColor)
{
    if(glowColor.a<0.0f||glowColor.a>0.0f){
        cmd->renderFlags|=0x30;
        const float glow[4]={glowColor.r*0.1f,glowColor.g*0.1f,glowColor.b*0.1f,color.a*glowColor.a};
        R_ConvertColorToBytes(glow,cmd->glowForceColor.array);
    }
}

static void Store_TextEffect(GfxCmdDrawText2D *cmd,int flags,Material *fxMaterial,Material *fxMaterialGlow,
                             int fxBirthTime,int fxLetterTime,int fxDecayStartTime,int fxDecayDuration)
{
    cmd->renderFlags|=flags;
    cmd->fxMaterial=fxMaterial;
    cmd->fxMaterialGlow=fxMaterialGlow;
    cmd->fxBirthTime=fxBirthTime;
    cmd->fxLetterTime=fxLetterTime;
    cmd->fxDecayStartTime=fxDecayStartTime;
    cmd->fxDecayDuration=fxDecayDuration;
    cmd->padding=0.0f;
}

// 00A2CC30  gfx_d3d/r_rendercmds.cpp:2176 (14071CAA0)
void R_AddCmdDrawTextWithEffectsInternal(const char *text,int maxChars,Font_s *font,float x,float y,float w,
                                         float xScale,float yScale,float rotation,const vec4_t &color,int style,
                                         const vec4_t &glowColor,Material *fxMaterial,Material *fxMaterialGlow,
                                         int fxBirthTime,int fxLetterTime,int fxDecayStartTime,int fxDecayDuration)
{
    auto *cmd=AddBaseDrawTextCmd(text,maxChars,font,x,y,w,xScale,yScale,rotation,color,style,-1,0,0.0f);
    if(!cmd) return;
    Store_TextGlow(cmd,color,glowColor);
    if(fxMaterial&&fxMaterialGlow&&fxBirthTime)
        Store_TextEffect(cmd,0x880,fxMaterial,fxMaterialGlow,fxBirthTime,fxLetterTime,fxDecayStartTime,fxDecayDuration);
}

// 00A2D1B0  gfx_d3d/r_rendercmds.cpp:2220 (14071CC10)
void R_AddCmdDrawTextWithCOD7TypeWriterEffectsInternal(const char *text,int maxChars,Font_s *font,float x,float y,
                                                       float xScale,float yScale,float rotation,const vec4_t &color,
                                                       int style,const vec4_t &glowColor,Material *fxMaterial,Material *fxMaterialGlow,
                                                       int fxBirthTime,int fxLetterTime,int fxDecayStartTime,int fxDecayDuration)
{
    // B0517: the two specialized effects ignore rotation.
    auto *cmd=AddBaseDrawTextCmd(text,maxChars,font,x,y,1.0f,xScale,yScale,0.0f,color,style,-1,0,0.0f);
    if(!cmd) return;
    Store_TextGlow(cmd,color,glowColor);
    if(fxBirthTime)
        Store_TextEffect(cmd,0x1000,fxMaterial,fxMaterialGlow,fxBirthTime,fxLetterTime,fxDecayStartTime,fxDecayDuration);
}

// 00A2D470  gfx_d3d/r_rendercmds.cpp:2232 (14071CD70)
void R_AddCmdDrawTextWithRedactEffectsInternal(const char *text,int maxChars,Font_s *font,float x,float y,
                                              float xScale,float yScale,float rotation,const vec4_t &color,int style,
                                              const vec4_t &glowColor,Material *fxMaterial,Material *fxMaterialGlow,
                                              int fxBirthTime,int fxLetterTime,int fxDecayStartTime,int fxDecayDuration,
                                              int fxRedactDecayStartTime,int fxRedactDecayDuration)
{
    // B0517: this specialization also overrides maxChars.
    auto *cmd=AddBaseDrawTextCmd(text,0x7fffffff,font,x,y,1.0f,xScale,yScale,0.0f,color,style,-1,0,0.0f);
    if(!cmd) return;
    Store_TextGlow(cmd,color,glowColor);
    if(fxBirthTime){
        Store_TextEffect(cmd,0x4000,fxMaterial,fxMaterialGlow,fxBirthTime,fxLetterTime,fxDecayStartTime,fxDecayDuration);
        cmd->fxRedactDecayStartTime=fxRedactDecayStartTime;
        cmd->fxRedactDecayDuration=fxRedactDecayDuration;
    }
}

// 00A2DBA0  gfx_d3d/r_rendercmds.cpp:2348 (14071CEF0)
void R_AddCmdDrawConsoleTextInternal(const char *textPool,int poolSize,int firstChar,int charCount,Font_s *font,
                                     float x,float y,float xScale,float yScale,const vec4_t &color,int style)
{
    if(!charCount) return;
    auto *cmd=Store_TextCommand(charCount,0x7fffffff,font,x,y,1.0f,xScale,yScale,0.0f,color,style);
    if(!cmd) return;
    // B0518: CopyPoolTextToCmd assumes valid indices and handles a single wrap.
    const int remaining=poolSize-firstChar;
    if(charCount<=remaining) memcpy(cmd->text,textPool+firstChar,charCount);
    else{
        memcpy(cmd->text,textPool+firstChar,remaining);
        memcpy(cmd->text+remaining,textPool,charCount-remaining);
    }
    cmd->text[charCount]=0;
}
#endif
