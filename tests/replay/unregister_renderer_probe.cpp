#include "qcommon/qcommon.h"
#include <cstring>

#define MS __attribute__((ms_abi))
cmd_function_s *cmd_functions;
void R_UnregisterCmds();
extern "C" MS int HostCompare(const char *a,const char *b){return strcmp(a,b);}

extern "C" int CompareUnregister(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Remove=void (MS *)();
    const char *names[]={"r_savesun","r_loadsun","imagelist","screenshot","r_applyPicmip","reloadmaterialtextures",
                         "screenshotJpeg","screenshotJPEG","Screenshot","version","r_loadsun2",""};
    cmd_function_s nodes[32]={},initial[32],result[32];
    unsigned random=seed;
    const int count=seed%33;
    for(int i=0;i<count;++i){
        random=random*1664525u+1013904223u;
        nodes[i].name=names[(random>>16)%12];
        nodes[i].next=i+1<count?nodes+i+1:nullptr;
        nodes[i].autoCompleteDir="untouched";
    }
    memcpy(initial,nodes,sizeof(nodes));
    auto &original=*reinterpret_cast<cmd_function_s **>(image+rvas[1]);
    original=count?nodes:nullptr;
    reinterpret_cast<Remove>(image+rvas[0])();
    cmd_function_s *head=original;
    memcpy(result,nodes,sizeof(nodes));
    memcpy(nodes,initial,sizeof(nodes));
    cmd_functions=count?nodes:nullptr;
    R_UnregisterCmds();
    return head!=cmd_functions||memcmp(nodes,result,sizeof(nodes));
}
