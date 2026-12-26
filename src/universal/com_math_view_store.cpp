// universal/com_math.cpp, Store builds
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/com_math.h"
#include "universal/q_shared.h"
#include <math.h>

void AxisToAngles(const vec3_t *const axis,vec3_t &angles);

// 00760E60  universal/com_math.cpp:532 (140460A10)
float LinearTrackAngle(float tgt,float cur,float rate,float deltaTime)
{
    while(tgt-cur>180.0f) tgt-=360.0f;
    while(tgt-cur< -180.0f) tgt+=360.0f;
    // B0500: LTCG specialized deltaTime to 50 ms.
    const float difference=tgt-cur;
    float step=rate*0.05f;
    if(difference<=0.0f) step=-step;
    if(fabsf(difference)>0.001f&&fabsf(step)<=fabsf(difference)) tgt=step+cur;
    return AngleDelta(tgt,0.0f);
}

// 00763EF0  universal/com_math.cpp:2688 (140462AC0)
void MatrixForViewer(const vec3_t &origin,const vec3_t *const axis,vec4_t *const mtx)
{
    // Use right, up and forward in the first three columns, with translation in row four.
    for(int col=0;col<3;++col){
        const vec3_t &direction=axis[(col+1)%3];
        for(int row=0;row<3;++row) mtx[row].v[col]=col?direction[row]:-direction[row];
        mtx[3].v[col]=-(mtx[0].v[col]*origin.x+mtx[1].v[col]*origin.y+mtx[2].v[col]*origin.z);
    }
    mtx[0].w=0.0f;
    mtx[1].w=0.0f;
    mtx[2].w=0.0f;
    mtx[3].w=1.0f;
}

// 00764B90  universal/com_math.cpp:3167 (140462EC0)
// AxisToAngles only reads the forward and left vectors. Skip both homogeneous components.
void Axis4ToAngles(const vec4_t *const axis,vec3_t &angles)
{
    vec3_t basis[2];
    for(int row=0;row<2;++row)
        for(int col=0;col<3;++col) basis[row][col]=axis[row].v[col];
    AxisToAngles(basis,angles);
}

// 007656D0  universal/com_math.cpp:3798 (140463010)
int IsPosInsideArc(const vec3_t &pos,float posRadius,const vec3_t &arcOrigin,float arcRadius,
                   float arcAngle0,float arcAngle1,float arcHalfHeight)
{
    float x=pos.x-arcOrigin.x;
    float y=pos.y-arcOrigin.y;
    const float distance=sqrtf(y*y+x*x);
    const float inv=1.0f/(distance>0.0f?distance:1.0f);
    x*=inv;
    y*=inv;
    // B0501: Store specializes posRadius to 15, even if another value is passed.
    const float separation=distance-15.0f;
    if(separation*separation>arcRadius*arcRadius||
       pos.z<arcOrigin.z-arcHalfHeight||pos.z>arcOrigin.z+arcHalfHeight) return 0;
    float posYaw=0.0f;
    if(x!=0.0f||y!=0.0f){
        posYaw=atan2f(y,x)*57.295776f;
        if(posYaw<0.0f) posYaw+=360.0f;
    }
    posYaw=AngleNormalize360(posYaw);
    return arcAngle1<=arcAngle0 ? posYaw<arcAngle1||arcAngle0<posYaw
                                : posYaw<arcAngle1&&arcAngle0<posYaw;
}
#endif
