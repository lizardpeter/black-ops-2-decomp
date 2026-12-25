// enhanced/vcs/vcs_hooks.cpp: the Atari 2600 emulator's picture (P0106). A material without its image, or a texture that
// can't be made, leaves the emulator stopped instead of crashing (B0102), and the picture is copied row by row, and only
// into a texture that could be mapped (B0104). The faithful file is src/vcs/vcs_hooks_store.cpp.
#define T6_SOURCE "vcs/vcs_hooks.cpp"
#if defined(T6_STORE) && !defined(T6_EXPLICIT)  // the Vulkan renderer's are in enhanced/gfx_vk/vcs_hooks.cpp
#include "gfx_d3d/r_store_local.h"
#include "database/db_registry.h"
#include "universal/win_common.h"
#include "qcommon/qcommon.h"
#include "vcs/vcs_store.h"
#include "client/client.h"
#include <string.h>

// D3D11_TEXTURE2D_DESC and D3D11_SHADER_RESOURCE_VIEW_DESC (a Texture2D view), as far as they are used here
struct VCS_TextureDesc {
    unsigned int width;
    unsigned int height;
    unsigned int mipLevels;
    unsigned int arraySize;
    unsigned int format;
    unsigned int sampleCount;
    unsigned int sampleQuality;
    unsigned int usage;
    unsigned int bindFlags;
    unsigned int cpuAccessFlags;
    unsigned int miscFlags;
};
static_assert(sizeof(VCS_TextureDesc)==0x2c,"D3D11_TEXTURE2D_DESC");
struct VCS_ViewDesc {
    unsigned int format;
    unsigned int viewDimension;
    unsigned int mostDetailedMip;
    unsigned int mipLevels;
    unsigned long long unused;
    unsigned char rest[0x10];
};
static_assert(sizeof(VCS_ViewDesc)==0x28,"D3D11_SHADER_RESOURCE_VIEW_DESC");

extern ROMInfo s_game;                         // 1421E1B58
extern LocalClientNum_t s_localClientNum;      // 1441D92FC
extern GfxImage *s_framebuffer;                // 1441FBF88
extern Machine *s_machine;                     // 1441FBF90
extern unsigned char *s_pixels;                // 1441FBFA0: the emulator's 32-bit picture, s_width x s_height
extern int s_width;                            // 1441FB40C
extern int s_height;                           // 1441FBF98
extern unsigned int s_machineTime;             // 1441FBF9C: milliseconds x 3 the machine has run to
extern Machine machine;                        // 1444DB230 (vcs/vcs.cpp): the one machine
// g_sd's fields (sound/sd_api.cpp; g_sd has no Store layout yet, so its three fields used here stand alone)
extern bool (*g_sd_vcsCallback)(float *,unsigned int,unsigned int,bool *);  // 140D240F8: g_sd.vcsCallback
extern volatile unsigned int g_sd_buffersSubmitted;                         // 140A7B60C: g_sd.buffersSubmitted
extern volatile int g_sd_threadExit;                                         // 140A7B608: g_sd.threadExit
bool VCS_AudioCallback(float *samples,unsigned int count,unsigned int channels,bool *done);  // 140479020
int I_stricmp(const char *s0,const char *s1);
int Sys_Milliseconds();
Material *Material_RegisterHandle(const char *name,int imageTrack,bool errorIfMissing,int waitTime);
float CL_GamepadAxisValue(LocalClientNum_t localClientNum,int axis);  // 1401A2C30
bool VCS_RunFrame(Machine *machine);  // 140478F80 (vcs/vcs.cpp; LTCG dropped the argument: it runs machine)
extern CRITICAL_SECTION s_criticalSectionDxDevice;

// D3D11_MAPPED_SUBRESOURCE
struct VCS_MappedSubresource {
    unsigned char *data;
    unsigned int rowPitch;
    unsigned int depthPitch;
};

// keyNum_t's keys read here (the server's names)
enum : int {
    K_BUTTON_A=0x01,
    K_ENTER=0x0d,
    K_BUTTON_START=0x0e,
    K_BUTTON_BACK=0x0f,
    K_DPAD_UP=0x14,
    K_APAD_UP=0x1c,
    K_SPACE=0x20,
    K_BACKSPACE=0x7f,
    K_UPARROW=0x9a,
};

// Key_IsDown (client/cl_keys.cpp), inlined
static inline int Key_IsDown(LocalClientNum_t localClientNum,int key)
{
    return playerKeys[localClientNum].keys[key].down;
}

// vcs/vcs.cpp's input and screen setters, inlined
static inline void VCS_SetInput(Machine *m,int player,unsigned char directions,bool fire)
{
    unsigned char mask;
    unsigned char value;
    if(player==0){
        if(!s_game.usesPaddles){
            value=static_cast<unsigned char>(~(directions<<4));
            mask=0xf0;
            if(fire)
                m->TIA.reg[0x3c]&=0x7f;
            else
                m->TIA.reg[0x3c]|=0x80;
        }else{
            mask=0xc0;
            value=static_cast<unsigned char>((fire?0:1)+0x7f);
        }
    }else if(!s_game.usesPaddles){
        value=static_cast<unsigned char>(~directions);
        mask=0xf;
        if(fire)
            m->TIA.reg[0x3d]&=0x7f;
        else
            m->TIA.reg[0x3d]|=0x80;
    }else{
        mask=0xc;
        value=fire?0xf7:8;
    }
    m->PIA.SWCHA=static_cast<unsigned char>((m->PIA.SWCHA&~mask)|(value&mask));
}
static inline void VCS_SetPaddle(Machine *m,int paddle,float value)
{
    float position=(value+1.0f)*0.5f;
    if(position>=1.0f)
        position=1.0f;
    else if(!(position>-0.0f))
        position=0.0f;
    int resistance=13000-static_cast<int>(position*10000.0f);
    if(resistance>=0x70d0)
        resistance=0x70d0;
    if(resistance<=0)
        resistance=0;
    if(paddle==0)
        m->paddle[0]=resistance;
    else if(paddle==1)
        m->paddle[2]=resistance;
}
static inline void VCS_PressReset(Machine *m)
{
    m->PIA.SWCHB&=0xfe;
}
static inline void VCS_PressSelect(Machine *m)
{
    m->PIA.SWCHB&=0xfd;
}
static inline void VCS_SetScreen(Machine *m,void *pixels,int pitch,int height)
{
    m->TIA.pixels=pixels;
    m->TIA.pitch=pitch;
    m->TIA.height=height;
}

// vcs/vcs.cpp's machine set-up (VCS_CreateMachine, VCS_InitMachine, VCS_ResetMachine, InitAudio), inlined
static inline void InitAudio(Machine *m)
{
    memset(m->TIA.audioBuffer,0,sizeof(m->TIA.audioBuffer));
    m->TIA.audio[0].poly_4=0xf;
    m->TIA.audio[0].poly_5=0x1f;
    m->TIA.audio[0].poly_9=0x1ff;
    m->TIA.audio[1].poly_4=0xf;
    m->TIA.audio[1].poly_5=0x1f;
    m->TIA.audio[1].poly_9=0x1ff;
    m->TIA.audioReadSample=0x800;
    m->TIA.audioWriteSample=0;
    m->TIA.audioResampleCount=0;
}
static inline void VCS_ResetMachine(Machine *m)
{
    const unsigned char low=ReadByte(m,0xfffc);
    const unsigned char high=ReadByte(m,0xfffd);
    m->MOS.PC=static_cast<unsigned short>(high<<8|low);
    m->PIA.SWCHB=0xb;
    m->DPCCycles=0;
    m->PIACycles=0;
    m->MOSCycles=0;
    m->TIACycles=0;
    m->PIA.interval=0x40;
    m->PIA.stat=0;
    m->PIA.timer=0xfe;
    m->PIA.intervalRemaining=0x40;
    InitAudio(m);
    m->TIA.state=0;
    m->TIA.linePosition=-0x44;
}
static inline Machine *VCS_CreateMachine()
{
    memset(&machine,0,sizeof(machine));
    return &machine;
}
static inline bool VCS_InitMachine(Machine *m,ROMInfo *info)
{
    memset(m,0,sizeof(*m));
    m->debug=0;
    m->bank=0;
    m->ROM=info;
    VCS_ResetMachine(m);
    return true;
}

// sound/sd_api.cpp's SD_SetVcsCallback and SD_Sync, inlined: waits up to 50 ms for the mixer to submit two buffers
static inline void SD_SetVcsCallback(bool (*callback)(float *,unsigned int,unsigned int,bool *))
{
    g_sd_vcsCallback=callback;
    const unsigned int until=g_sd_buffersSubmitted+2;
    for(int waited=0;g_sd_buffersSubmitted<until && g_sd_threadExit==0 && waited<50;++waited)
        Sleep(1);
}

// 140479140: loads the ROM rawfile and starts the machine on it, showing its picture in the material vcs_1's
// first image, or for target3D in the first image of mc/vcs_3d's with semantic 13. The image is made a CPU-writable
// RGBA texture once; the picture buffer is remade when the image's size changes. As the server, but without the
// warning for an unknown ROM size.
void VCS_Start(LocalClientNum_t localClientNum,const char *rom,int target3D)
{
    Sys_EnterCriticalSection(CRITSECT_VCS);
    RawFile *file=static_cast<RawFile *>(DB_FindXAssetHeader(static_cast<int>(ASSET_TYPE_RAWFILE),rom,true,-1));
    if(file==nullptr){
        Sys_LeaveCriticalSection(CRITSECT_VCS);
        return;
    }
    s_game.name=file->name;
    s_game.data=const_cast<char *>(file->buffer);
    s_game.size=file->len;
    s_game.usesPaddles=I_stricmp(rom,"vcs/kaboom.bin")==0;
    if(s_game.size==0x800)
        s_game.type=ROM_2K_MIRROR;
    else if(s_game.size==0x1000)
        s_game.type=ROM_4K;
    else if(s_game.size==0x2000)
        s_game.type=ROM_2_4K;
    else if(s_game.size==0x28ff || s_game.size==0x2900)
        s_game.type=ROM_2_4K_DPC;
    else
        s_game.type=ROM_4K;
    s_localClientNum=localClientNum;
    GfxImage *image;
    if(target3D==0){
        Material *material=Material_RegisterHandle("vcs_1",3,true,-1);
        image=material->textureTable!=nullptr?material->textureTable->image:nullptr;
        s_framebuffer=image;
    }else{
        Material *material=Material_RegisterHandle("mc/vcs_3d",3,true,-1);
        s_framebuffer=nullptr;
        image=nullptr;
        for(unsigned int i=0;i<material->textureCount;++i){
            if(image!=nullptr)
                break;
            if(material->textureTable[i].semantic==13){
                image=material->textureTable[i].image;
                s_framebuffer=image;
            }
        }
    }
    if(image==nullptr || image->texture.basemap==nullptr){
        s_machine=nullptr;  // B0102: no picture to show the game in, so it doesn't start; one that ran is stopped
        Sys_LeaveCriticalSection(CRITSECT_VCS);
        return;
    }
    void *resource;
    VCS_TextureDesc desc;
    T6_COM_CALL(image->texture.basemap,7,void(WINAPI *)(void *,void **),&resource);  // GetResource
    T6_COM_CALL(resource,10,void(WINAPI *)(void *,VCS_TextureDesc *),&desc);          // GetDesc
    T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));                           // Release
    if(desc.cpuAccessFlags!=0x10000){
        T6_COM_CALL(s_framebuffer->texture.basemap,2,unsigned long(WINAPI *)(void *));
        s_framebuffer->texture.basemap=nullptr;
        desc.miscFlags=0;
        desc.width=s_framebuffer->width;
        desc.height=s_framebuffer->height;
        desc.mipLevels=1;
        desc.arraySize=1;
        desc.format=0x1c;             // DXGI_FORMAT_R8G8B8A8_UNORM
        desc.sampleCount=1;
        desc.sampleQuality=0;
        desc.usage=2;                 // D3D11_USAGE_DYNAMIC
        desc.bindFlags=8;             // D3D11_BIND_SHADER_RESOURCE
        desc.cpuAccessFlags=0x10000;  // D3D11_CPU_ACCESS_WRITE
        void *map=nullptr;
        const bool made=T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const VCS_TextureDesc *,const void *,void **),&desc,
            nullptr,&map)>=0;  // CreateTexture2D
        VCS_ViewDesc viewDesc;
        viewDesc.format=desc.format;
        viewDesc.viewDimension=4;     // D3D11_SRV_DIMENSION_TEXTURE2D
        viewDesc.mostDetailedMip=0;
        viewDesc.mipLevels=0xffffffff;
        viewDesc.unused=0;
        if(made){
            if(T6_COM_CALL(DX(device),7,long(WINAPI *)(void *,void *,const VCS_ViewDesc *,void *),map,&viewDesc,
                   s_framebuffer)<0)  // CreateShaderResourceView, into s_framebuffer->texture
                s_framebuffer->texture.basemap=nullptr;
            T6_COM_CALL(map,2,unsigned long(WINAPI *)(void *));
        }
        if(s_framebuffer->texture.basemap==nullptr){
            s_machine=nullptr;
            Sys_LeaveCriticalSection(CRITSECT_VCS);
            return;
        }
    }
    if(s_pixels==nullptr || s_framebuffer->width!=s_width || s_framebuffer->height!=s_height){
        operator delete(s_pixels,0);  // B0103: new[] freed with the sized delete, no size set
        s_pixels=static_cast<unsigned char *>(operator new[](s_framebuffer->height*s_framebuffer->width*4));
        GfxImage *framebuffer=s_framebuffer;
        memset(s_pixels,0,framebuffer->height*framebuffer->width*4);
        s_width=framebuffer->width;
        s_height=framebuffer->height;
    }
    s_machine=VCS_CreateMachine();
    VCS_InitMachine(s_machine,&s_game);
    SD_SetVcsCallback(VCS_AudioCallback);
    s_machineTime=Sys_Milliseconds()*3;
    Sys_LeaveCriticalSection(CRITSECT_VCS);
}

// 1404797C0: each client frame, feeds the local client's buttons to the running machine (both joysticks and both
// paddles read the same controller; the Store adds the arrow keys, Space, Enter and Backspace beside the gamepad's),
// runs it in 50-unit steps (1/60 s at the x3 clock) until it has caught up or a step took over 16 ms, and copies its
// picture into the framebuffer texture. 
void VCS_Frame()
{
    const LocalClientNum_t localClientNum=s_localClientNum;
    unsigned char directions=0;
    Sys_EnterCriticalSection(CRITSECT_VCS);
    if(s_machine!=nullptr){
        for(int i=0;i<4;++i){
            if(Key_IsDown(localClientNum,K_DPAD_UP+i)!=0 || Key_IsDown(localClientNum,K_APAD_UP+i)!=0
                || Key_IsDown(localClientNum,K_UPARROW+i)!=0)
                directions|=1<<i;
        }
        VCS_SetInput(s_machine,0,directions,
            Key_IsDown(localClientNum,K_BUTTON_A)==1 || Key_IsDown(localClientNum,K_SPACE)==1);
        VCS_SetPaddle(s_machine,0,CL_GamepadAxisValue(localClientNum,0));
        VCS_SetInput(s_machine,1,directions,
            Key_IsDown(localClientNum,K_BUTTON_A)==1 || Key_IsDown(localClientNum,K_SPACE)==1);
        VCS_SetPaddle(s_machine,1,CL_GamepadAxisValue(localClientNum,0));
        if(Key_IsDown(localClientNum,K_BUTTON_START)!=0 || Key_IsDown(localClientNum,K_ENTER)!=0)
            VCS_PressReset(s_machine);
        if(Key_IsDown(localClientNum,K_BUTTON_BACK)!=0 || Key_IsDown(localClientNum,K_BACKSPACE)!=0)
            VCS_PressSelect(s_machine);
        s_framebuffer->pixels=s_pixels;
        VCS_SetScreen(s_machine,s_pixels,s_framebuffer->width*4,200);
        while(s_machineTime<static_cast<unsigned int>(Sys_Milliseconds()*3)){
            const int start=Sys_Milliseconds();
            VCS_RunFrame(s_machine);
            s_machineTime+=50;
            if(Sys_Milliseconds()-start>16)
                break;
        }
        EnterCriticalSection(&s_criticalSectionDxDevice);
        void *resource;
        T6_COM_CALL(s_framebuffer->texture.basemap,7,void(WINAPI *)(void *,void **),&resource);  // GetResource
        VCS_MappedSubresource mapped;
        if(T6_COM_CALL(DX(context),14,long(WINAPI *)(void *,void *,unsigned int,unsigned int,unsigned int,void *),
               resource,0,4,0,&mapped)>=0){  // Map, D3D11_MAP_WRITE_DISCARD
            const int rowBytes=s_framebuffer->width*4;
            for(int row=0;row<s_framebuffer->height;++row)  // B0104: by the texture's row pitch
                memcpy(mapped.data+row*static_cast<int>(mapped.rowPitch),s_pixels+row*rowBytes,rowBytes);
            T6_COM_CALL(DX(context),15,void(WINAPI *)(void *,void *,unsigned int),resource,0);  // Unmap
        }
        T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));
        LeaveCriticalSection(&s_criticalSectionDxDevice);
        s_framebuffer->pixels=nullptr;
    }
    Sys_LeaveCriticalSection(CRITSECT_VCS);
}
#endif
