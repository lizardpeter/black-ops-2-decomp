#include "command_list_fixture.h"

void R_AddCmdSetCustomConstantInternal(unsigned,const vec4_t &);
void R_AddCmdBeginViewInternal(const GfxSceneDef *,const GfxViewParms *);
void R_AddCmdSetViewportValuesInternal(int,int,int,int);
void R_AddCmdSetScissorValuesInternal(bool,int,int,int,int);
void R_AddCmdClearScreenInternal(int,const vec4_t &,float,unsigned char);
void R_AddCmdProjectionSet2DInternal();

extern "C" int CompareCommands(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Constant=void (MS *)(unsigned,const vec4_t &);
    using Begin=void (MS *)(const GfxSceneDef *,const GfxViewParms *);
    using Viewport=void (MS *)(int,int,int,int);
    using Scissor=void (MS *)(bool,int,int,int,int);
    using Clear=void (MS *)(int,const vec4_t &,float,unsigned char);
    using Projection=void (MS *)();
    const int x=int(seed)*7-150,y=1024-int(seed)*2,w=15+int(seed),h=320-int(seed%127);
    const vec4_t color={{float(x),float(y),float(w),float(h)}};
    const GfxSceneDef scene={x,float(y),{color.x,color.y,color.z}};
    const auto *parms=reinterpret_cast<const GfxViewParms *>(&scene);
    const int sizes[]={24,32,20,24,28,8};
    for(int i=0;i<6;++i){
        const int margin=int(seed%5)-2;
        const int available=sizes[i]+(i==5?margin:int(seed%97));
        CommandListFixture fixture(image,rvas+6,seed,available,i!=5);
        auto *entry=image+rvas[i];
        switch(i){
        case 0:
            reinterpret_cast<Constant>(entry)(seed,color);
            R_AddCmdSetCustomConstantInternal(seed,color);
            break;
        case 1:
            reinterpret_cast<Begin>(entry)(&scene,parms);
            R_AddCmdBeginViewInternal(&scene,parms);
            break;
        case 2:
            reinterpret_cast<Viewport>(entry)(x,y,w,h);
            R_AddCmdSetViewportValuesInternal(x,y,w,h);
            break;
        case 3:
            reinterpret_cast<Scissor>(entry)(seed&1,x,y,w,h);
            R_AddCmdSetScissorValuesInternal(seed&1,x,y,w,h);
            break;
        case 4:
            reinterpret_cast<Clear>(entry)(x,color,float(y),seed);
            R_AddCmdClearScreenInternal(x,color,float(y),seed);
            break;
        default:
            reinterpret_cast<Projection>(entry)();
            R_AddCmdProjectionSet2DInternal();
        }
        if(!fixture.equal()) return i+1;
    }
    return 0;
}
