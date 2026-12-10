// gfx_d3d/rb_query.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// The occlusion queries behind the sun flare and the effects' visibility tests: 40 slots, each with a query object
// per frame parity. The server has none of this code; the functions are known from the Xbox 360 client's MAP
// (rb_query.obj) and OcclusionQuery from the server's PDB.
#define T6_SOURCE "gfx_d3d/rb_query.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include <string.h>

// 14073FD70 (name made up): adds the query's 16 x 16 pixel sprite to the tess buffer. The third and fourth
// parameters are not read.
void store_14073FD70(const float *position,bool isWorldPos,int unused0,int unused1,unsigned int color,float depthBias);

// MSVC's inline floorf: toward zero, then one down for a negative value with a fraction; a value that does not fit
// an int is left as it is
static float Store_FloorInline(float value)
{
    int whole=static_cast<int>(value);
    if(whole!=static_cast<int>(0x80000000u)&&static_cast<float>(whole)!=value){
        whole-=__builtin_signbit(value)?1:0;
        value=static_cast<float>(whole);
    }
    return value;
}

// 140740270  gfx_d3d/rb_query.cpp (Xbox 360 client MAP: RB_DrawOcclusionQuerySprite 82CB4500)
// Draws one query's sprite inside its query object and reads back what the same object counted two frames ago. A
// slot whose query object could not be created falls back to how much of the sprite is on screen.
void RB_DrawOcclusionQuerySprite(OcclusionQuery *occlusionQuery)
{
    if(!occlusionQuery->isValidPos){
        return;
    }
    // a negative frame count would index before the arrays (bugs.tsv B0063)
    const int queryIndex=r_glob.backEndFrameCount%2;
    if(occlusionQuery->query[queryIndex]==nullptr){
        const GfxMatrix *const viewProj=&gfxCmdBufSourceState.viewParms3D->viewProjectionMatrix;
        const float *const pos=occlusionQuery->position;
        const float w=pos[0]*viewProj->m[0][3]+pos[1]*viewProj->m[1][3]+pos[2]*viewProj->m[2][3];
        if(!(w>0.0f)){
            occlusionQuery->lastVisibility=0.0f;
            return;
        }
        int right=static_cast<int>(vidConfig.displayWidth);
        int bottom=static_cast<int>(vidConfig.displayHeight);
        float x=pos[0]*viewProj->m[0][0]+pos[1]*viewProj->m[1][0]+pos[2]*viewProj->m[2][0];
        x=((x/w+1.0f)*static_cast<float>(right)-16.0f)*0.5f+0.5f;
        x=Store_FloorInline(x);
        float y=pos[0]*viewProj->m[0][1]+pos[1]*viewProj->m[1][1]+pos[2]*viewProj->m[2][1];
        const int px=static_cast<int>(x);
        y=((y/w+1.0f)*static_cast<float>(bottom)-16.0f)*0.5f+0.5f;
        y=Store_FloorInline(y);
        const int py=static_cast<int>(y);
        const int left=px<0?0:px;
        if(px+16<=right){
            right=px+16;
        }
        const int top=py<0?0:py;
        if(py+16<=bottom){
            bottom=py+16;
        }
        if(right<=left||bottom<=top){
            occlusionQuery->lastVisibility=0.0f;
            return;
        }
        occlusionQuery->lastVisibility=static_cast<float>((bottom-top)*(right-left))*(1.0f/256.0f);
        if(occlusionQuery->lastVisibility!=0.0f){
            occlusionQuery->hitNum=0;
        }
        return;
    }
    RB_SetTessTechnique(store_additiveMaterial,2);
    RB_SetIdentity();
    store_14073FD70(occlusionQuery->position,occlusionQuery->isWorldPos,0,0,0xff000000u,occlusionQuery->depthBias);
    float visibility;
    if(occlusionQuery->issued[queryIndex]){
        const unsigned int samples=RB_HW_ReadOcclusionQuery(occlusionQuery->query[queryIndex]);
        if(samples==0xFFFFFFFFu){
            occlusionQuery->error=true;
        }
        // the sprite's 256 pixels times the samples per pixel
        const unsigned int total=DX(multiSampleType)<<8;
        if(samples>total){
            occlusionQuery->error=true;
        }
        visibility=static_cast<float>(static_cast<long long>(samples))/static_cast<float>(static_cast<long long>(total));
        if(visibility>1.0f){
            visibility=1.0f;
        }
    }else{
        visibility=0.0f;
    }
    if(!occlusionQuery->error){
        occlusionQuery->lastVisibility=visibility;
    }
    occlusionQuery->error=false;
    ID3D11Query *query=occlusionQuery->query[queryIndex];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),27,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),query);  // Begin
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    RB_EndTessSurface();
    query=occlusionQuery->query[queryIndex];
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),28,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),query);  // End
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    occlusionQuery->issued[queryIndex]=true;
}

// 140740BE0  gfx_d3d/rb_query.cpp (Xbox 360 client MAP: RB_AllocOcclusionQuery 82CB4EC8)
// The first free slot, or 0xFFFF. The Store build does not read the position: the slot starts without one.
unsigned short RB_AllocOcclusionQuery(int localClientNum,const float *position,bool isWorldPos,float depthBias)
{
    (void)position;
    EnterCriticalSection(&s_criticalSectionOcclusionQuery);
    unsigned short handle=0;
    for(;;){
        OcclusionQuery *const occlusionQuery=&s_occlusionQueries[handle];
        if(!occlusionQuery->enabled){
            occlusionQuery->isWorldPos=isWorldPos;
            occlusionQuery->depthBias=depthBias;
            occlusionQuery->enabled=true;
            occlusionQuery->error=false;
            occlusionQuery->isValidPos=false;
            occlusionQuery->lastVisibility=0.0f;
            occlusionQuery->localClientNum=localClientNum;
            occlusionQuery->hitNum=0;
            occlusionQuery->issued[0]=false;
            occlusionQuery->issued[1]=false;
            break;
        }
        if(++handle>=40){
            handle=0xFFFF;
            break;
        }
    }
    LeaveCriticalSection(&s_criticalSectionOcclusionQuery);
    return handle;
}

// 1407405B0  gfx_d3d/rb_query.cpp (Xbox 360 client MAP: RB_InitOcclusionQueries 82CB49D8)
// Once: every slot cleared, with no client. R_CreateForInitOrReset calls it before the query objects are created.
extern bool s_occlusionQueriesInited;
void RB_InitOcclusionQueries()
{
    EnterCriticalSection(&s_criticalSectionOcclusionQuery);
    if(!s_occlusionQueriesInited){
        for(int i=0;i<40;++i){
            memset(&s_occlusionQueries[i],0,sizeof(s_occlusionQueries[i]));
            s_occlusionQueries[i].localClientNum=-1;
        }
        s_occlusionQueriesInited=true;
    }
    LeaveCriticalSection(&s_criticalSectionOcclusionQuery);
}
#endif
