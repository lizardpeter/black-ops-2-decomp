// universal/com_math_anglevectors.cpp, Store builds
#define T6_SOURCE "universal/com_math_anglevectors.cpp"
#ifdef T6_STORE
#include "universal/com_math.h"
#include "universal/q_shared.h"
#include <math.h>
#include <xmmintrin.h>

extern "C" __m128 Store_SinCosPair(float yaw,float pitch);
extern "C" __m128 __libm_sse2_sincosf_(float angle);

// 00768340 (140464B70): the right vector has the opposite sign to AnglesToAxis's left.
void AngleVectors(const vec3_t &angles,vec3_t *forward,vec3_t *right,vec3_t *up)
{
    const float radians=0.017453292f;
    float pair[4];
    _mm_storeu_ps(pair,Store_SinCosPair(angles.y*radians,angles.x*radians));
    const float sy=pair[0],cy=pair[1],sp=pair[2],cp=pair[3];
    if(forward){
        forward->x=cp*cy;
        forward->y=cp*sy;
        forward->z=-sp;
    }
    if(!right&&!up) return;
    float roll[4];
    _mm_storeu_ps(roll,__libm_sse2_sincosf_(angles.z*radians));
    const float sr=roll[0],cr=roll[1];
    if(right){
        right->x=cr*sy-sr*sp*cy;
        right->y=-(cr*cy)-sr*sp*sy;
        right->z=-(sr*cp);
    }
    if(up){
        up->x=cr*sp*cy+sr*sy;
        up->y=cr*sp*sy-sr*cy;
        up->z=cr*cp;
    }
}

// 00768670 (140464E60): accepts non-unit quaternions.
void QuatToAxis(const vec4_t &quat,vec3_t *const axis)
{
    const float x=quat.x,y=quat.y,z=quat.z,w=quat.w;
    const float magSqr=(w*w+y*y)+(z*z+x*x);
    const float scale=2.0f/magSqr; // B0498: no zero-magnitude guard in the Store
    const float xx=x*x*scale,yy=y*y*scale,zz=z*z*scale;
    const float xy=y*(x*scale),xz=z*(x*scale),yz=z*(y*scale);
    const float wx=w*(x*scale),wy=w*(y*scale),wz=(z*scale)*w;
    axis[0].x=1.0f-(zz+yy);
    axis[0].y=wz+xy;
    axis[0].z=xz-wy;
    axis[1].x=xy-wz;
    axis[1].y=1.0f-(zz+xx);
    axis[1].z=yz+wx;
    axis[2].x=wy+xz;
    axis[2].y=yz-wx;
    axis[2].z=1.0f-(yy+xx);
}

// UCOMISS followed by JNE treats an unordered component like zero.
static bool Store_AxisIsVertical(const vec3_t &vec)
{
    return !(vec.y<0.0f||vec.y>0.0f||vec.x<0.0f||vec.x>0.0f);
}

// 00768910 (140465200)
#ifdef T6_STORE_SP
static // Campaign only has the inlined pitch calculation
#endif
float vectosignedpitch(const vec3_t &vec)
{
    if(Store_AxisIsVertical(vec)) return vec.z<=0.0f?90.0f:-90.0f;
    return atan2f(vec.z,sqrtf(vec.x*vec.x+vec.y*vec.y))*-57.295776f;
}

// 00768810 (140465130)
void vectosignedangles(const vec3_t &vec,vec3_t &angles)
{
    const float yaw=Store_AxisIsVertical(vec)?0.0f:atan2f(vec.y,vec.x)*57.295776f;
    const float pitch=vectosignedpitch(vec);
    angles.y=yaw;
    angles.x=pitch;
    angles.z=0.0f;
}

// 007689B0 (140464FE0): rotate the left vector back through yaw and pitch to extract signed roll.
void AxisToSignedAngles(const vec3_t *const axis,vec3_t &angles)
{
    vectosignedangles(axis[0],angles);
    float pair[4];
    _mm_storeu_ps(pair,Store_SinCosPair(angles.y*-0.017453292f,angles.x*-0.017453292f));
    const vec3_t &left=axis[1];
    const float x=pair[1]*left.x-pair[0]*left.y;
    const float y=pair[1]*left.y+pair[0]*left.x;
    const float horizontal=left.z*pair[2]+x*pair[3];
    const float vertical=left.z*pair[3]-x*pair[2];
    if(!(y<0.0f||y>0.0f||horizontal<0.0f||horizontal>0.0f)){
        angles.z=vertical>0.0f?90.0f:-90.0f;
        return;
    }
    const float roll=atan2f(vertical,sqrtf(horizontal*horizontal+y*y))*-57.295776f;
    angles.z=y>=0.0f?-roll:(roll>=0.0f?roll-180.0f:roll+180.0f);
}
#endif
