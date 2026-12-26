// universal/com_math.cpp, Store builds
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include <math.h>

static float Store_Dot3(const vec3_t &a,const vec3_t &b)
{
    return a.x*b.x+a.y*b.y+a.z*b.z;
}

static vec3_t Store_Delta(const vec3_t &point,const vec3_t &origin)
{
    vec3_t result;
    for(int i=0;i<3;++i) result[i]=point[i]-origin[i];
    return result;
}

// B0499: the three Store tests omit the server's nonnegative cosHalfFov assertion.
static bool Store_CullConeBox(const vec3_t &deltaMid,const vec3_t &coneDir,float cosHalfFov,
                              const vec3_t &boxHalfSize)
{
    // Start at the corner with the least projection along the cone direction.
    vec3_t corner;
    for(int i=0;i<3;++i){
        const float extent=coneDir[i]>=0.0f?boxHalfSize[i]:-boxHalfSize[i];
        corner[i]=deltaMid[i]-extent;
    }
    const float along=Store_Dot3(corner,coneDir);
    if(along>=0.0f) return true;
    vec3_t radial;
    for(int i=0;i<3;++i) radial[i]=coneDir[i]*-along+corner[i];
    const float radialSq=Store_Dot3(radial,radial);
    const float cosHalfFovSq=cosHalfFov*cosHalfFov;
    const float sinHalfFovSq=1.0f-cosHalfFovSq;
    if(!(cosHalfFovSq*radialSq>along*along*sinHalfFovSq)) return false;

    // Project the box onto the separating plane through the cone's apex.
    const float scale=cosHalfFov/sqrtf(sinHalfFovSq*radialSq);
    vec3_t normal;
    for(int i=0;i<3;++i) normal[i]=scale*radial[i]+coneDir[i];
    float distance=Store_Dot3(normal,deltaMid);
    for(int i=0;i<3;++i) distance-=fabsf(normal[i]*boxHalfSize[i]);
    return distance>=0.0f;
}

// 00766100  universal/com_math.cpp:4383 (140463530)
bool CullBoxFromCone(const vec3_t &coneOrg,const vec3_t &coneDir,float cosHalfFov,
                     const vec3_t &boxCenter,const vec3_t &boxHalfSize)
{
    return Store_CullConeBox(Store_Delta(boxCenter,coneOrg),coneDir,cosHalfFov,boxHalfSize);
}

// 00766430  universal/com_math.cpp:4455 (140463790)
bool CullBoxFromConicSectionOfSphere(const vec3_t &coneOrg,const vec3_t &coneDir,float cosHalfFov,
                                    float radius,const vec3_t &boxCenter,const vec3_t &boxHalfSize)
{
    const vec3_t deltaMid=Store_Delta(boxCenter,coneOrg);
    vec3_t distFromBoxToMid;
    for(int i=0;i<3;++i){
        const float gap=fabsf(deltaMid[i])-boxHalfSize[i];
        distFromBoxToMid[i]=gap>0.0f?gap:0.0f;
    }
    // The Store tests a double threshold, then rounds the single-precision quotient up.
    const float influenceRadius=cosHalfFov>1.0e-6?-floorf(-(radius/cosHalfFov)):radius;
    if(Store_Dot3(distFromBoxToMid,distFromBoxToMid)>influenceRadius*influenceRadius) return true;
    return Store_CullConeBox(deltaMid,coneDir,cosHalfFov,boxHalfSize);
}

// 00766790  universal/com_math.cpp:4527 (140463AB0)
bool CullSphereFromCone(const vec3_t &coneOrg,const vec3_t &coneDir,float cosHalfFov,
                        const vec3_t &sphereCenter,float radius)
{
    const vec3_t delta=Store_Delta(sphereCenter,coneOrg);
    const float along=Store_Dot3(coneDir,delta);
    if(along>=radius) return true;
    vec3_t radial;
    for(int i=0;i<3;++i) radial[i]=coneDir[i]*-along+delta[i];
    const float cosHalfFovSq=cosHalfFov*cosHalfFov;
    const float separation=sqrtf(1.0f-cosHalfFovSq)*along-radius;
    return Store_Dot3(radial,radial)*cosHalfFovSq>=separation*separation;
}
#endif
