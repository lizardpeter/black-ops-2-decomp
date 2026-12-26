// Drive both renderer acknowledgements from the wait hook, recording the state
// seen by every event, sleep, quit check and renderer wait.
#include "gfx_d3d/r_dx.h"
#include "qcommon/threads.h"
#include <asm/prctl.h>
#include <cstdint>
#include <cstring>
#include <sys/syscall.h>
#include <unistd.h>

#define MS __attribute__((ms_abi))
GfxGlobals r_glob;
HANDLE backendEvent[2];
volatile unsigned int g_mainThreadBlocked;
int store_140E61798;
void R_BeginRemoteScreenUpdate();
void R_EndRemoteScreenUpdate();

namespace {
struct Call {
    unsigned kind,argument,blocked;
    int nesting,notify;
};
struct Trace {
    Call calls[48];
    unsigned count,threadReads;
    int nesting,notify;
    unsigned blocked;
};
Trace *trace;
GfxGlobals *globals;
volatile unsigned *blocked;
unsigned remaining[2];
bool mainThread,cached;
alignas(16) unsigned char teb[0x60],tls[0x40];
void *slots[]={tls};
unsigned long savedGS;
void Record(unsigned kind,unsigned arg=0)
{
    if(trace->count<48)
        trace->calls[trace->count++]={kind,arg,*blocked,globals->remoteScreenUpdateNesting,globals->screenUpdateNotify};
}
}

extern "C" int RemoteThread(int enable)
{
    if(!enable) return syscall(SYS_arch_prctl,ARCH_SET_GS,savedGS);
    if(syscall(SYS_arch_prctl,ARCH_GET_GS,&savedGS)) return -1;
    *reinterpret_cast<void ***>(teb+0x58)=slots;
    return syscall(SYS_arch_prctl,ARCH_SET_GS,teb);
}

bool Sys_IsMainThread()
{
    if(!cached) ++trace->threadReads;
    return mainThread;
}
void Sys_CheckQuitRequest(){Record(3);}
int Sys_WaitRenderer()
{
    Record(4);
    unsigned &left=remaining[globals->remoteScreenUpdateNesting==0];
    if(left<=1) globals->screenUpdateNotify=1;
    else --left;
    return 0;
}
extern "C" BOOL WINAPI SetEvent(HANDLE event)
{
    Record(1,static_cast<unsigned>(reinterpret_cast<uintptr_t>(event)));
    return TRUE;
}
extern "C" void WINAPI Sleep(DWORD ms){Record(2,ms);}
extern "C" MS DWORD ThreadHook(){++trace->threadReads; return mainThread?17:29;}
extern "C" MS BOOL EventHook(HANDLE event){return SetEvent(event);}
extern "C" MS void SleepHook(DWORD ms){Sleep(ms);}
extern "C" MS void QuitHook(){Sys_CheckQuitRequest();}
extern "C" MS int WaitHook(){return Sys_WaitRenderer();}

extern "C" int CompareRemote(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Function=void (MS *)();
    cached=seed&1;
    mainThread=(seed&2)==0;
    const int levels[]={-1,0,1,1,2,7};
    for(int which=0;which<2;++which){
        Trace traces[2]={};
        for(int pass=0;pass<2;++pass){
            const bool original=pass==0;
            trace=&traces[pass];
            globals=original?reinterpret_cast<GfxGlobals *>(image+rvas[2]):&r_glob;
            blocked=original?reinterpret_cast<volatile unsigned *>(image+rvas[3]):&g_mainThreadBlocked;
            *blocked=seed%7;
            globals->startedRenderThread=seed&4;
            globals->remoteScreenUpdateInGame=(seed>>3)&1;
            globals->screenUpdateNotify=(seed>>4)&1;
            globals->remoteScreenUpdateNesting=levels[(seed>>6)%6];
            remaining[0]=1+(seed>>8)%4;
            remaining[1]=1+(seed>>9)%5;
            store_140E61798=seed&32?10:8;
            backendEvent[1]=reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x71e160));
            if(original){
                *reinterpret_cast<unsigned *>(image+rvas[4])=17;
                *reinterpret_cast<unsigned *>(tls+0x3c)=cached?(mainThread?17:29):0;
                *reinterpret_cast<int *>(image+rvas[5])=store_140E61798;
                *reinterpret_cast<HANDLE *>(image+rvas[6])=backendEvent[1];
                reinterpret_cast<Function>(image+rvas[which])();
            }else{
                if(which) R_EndRemoteScreenUpdate();
                else R_BeginRemoteScreenUpdate();
            }
            trace->nesting=globals->remoteScreenUpdateNesting;
            trace->notify=globals->screenUpdateNotify;
            trace->blocked=*blocked;
        }
        if(memcmp(traces,traces+1,sizeof(Trace))) return which+1;
    }
    return 0;
}
