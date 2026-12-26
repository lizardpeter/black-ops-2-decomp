// Products, projective divide and inverses in the ordinary and in-place cases.
#include "universal/q_shared.h"
#include <cstring>

void MatrixMultiply(const vec3_t *const,const vec3_t *const,vec3_t *const);
void MatrixVecMultiplyProject(const vec4_t *const,const vec3_t &,vec3_t &);
void MatrixMultiplyEquals(const vec3_t *const,vec3_t *const);
void MatrixMultiply43(const vec3_t *const,const vec3_t *const,vec3_t *const);
void MatrixInverse(const vec3_t *const,vec3_t *const);
void MatrixInverseOrthogonal43(const vec3_t *const,vec3_t *const);

#define MS __attribute__((ms_abi))
extern "C" int CompareMatrices(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Multiply=void (MS *)(const vec3_t *,const vec3_t *,vec3_t *);
    using Project=void (MS *)(const vec4_t *,const vec3_t &,vec3_t &);
    using Unary=void (MS *)(const vec3_t *,vec3_t *);
    unsigned random=seed;
    auto sample=[&](){
        random=1664525u*random+1013904223u;
        return static_cast<int>(random)/134217728.0f;
    };
    vec4_t projection[4];
    vec3_t values[3][4];
    for(int i=0;i<4;++i){
        for(float &v:projection[i].v) v=sample();
        for(auto &matrix:values) for(float &v:matrix[i].v) v=sample();
        if(seed%8==0&&i<3){
            values[0][i]={};
            values[0][i][i]=1.0f;
        }
    }
    if(seed%11==0) values[0][2]=values[0][0];
    if(seed%17==0) values[0][1]={};
    if(seed%13==0) projection[3]={};
    for(int i=0;i<6;++i){
        vec3_t ref[3][4],ours[3][4];
        memcpy(ref,values,sizeof(ref));
        memcpy(ours,values,sizeof(ours));
        const int dest=seed%5<3?2:seed%5-3;
        if(i==0||i==3){
            reinterpret_cast<Multiply>(image+rvas[i])(ref[0],ref[1],ref[dest]);
            (i?MatrixMultiply43:MatrixMultiply)(ours[0],ours[1],ours[dest]);
        }else if(i==1){
            reinterpret_cast<Project>(image+rvas[i])(projection,ref[0][0],ref[dest][0]);
            MatrixVecMultiplyProject(projection,ours[0][0],ours[dest][0]);
        }else{
            reinterpret_cast<Unary>(image+rvas[i])(ref[0],ref[dest]);
            const auto function=i==2?MatrixMultiplyEquals:(i==4?MatrixInverse:MatrixInverseOrthogonal43);
            function(ours[0],ours[dest]);
        }
        if(memcmp(ref,ours,sizeof(ref))) return i+1;
    }
    return 0;
}
