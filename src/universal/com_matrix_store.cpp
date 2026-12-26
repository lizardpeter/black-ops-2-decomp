// universal/com_math.cpp, Store builds
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"

static float Store_MultiplyColumn(const vec3_t &row,const vec3_t *matrix,int col)
{
    return row.x*matrix[0][col]+row.y*matrix[1][col]+row.z*matrix[2][col];
}

// 00762230  universal/com_math.cpp:1484 (140461740)
// B0505: the product writes directly to out. MatrixMultiplyEquals saves the right input.
void MatrixMultiply(const vec3_t *const in1,const vec3_t *const in2,vec3_t *const out)
{
    for(int row=0;row<3;++row)
        for(int col=0;col<3;++col) out[row][col]=Store_MultiplyColumn(in1[row],in2,col);
}

// 00762450  universal/com_math.cpp:1529 (1404618D0)
void MatrixVecMultiplyProject(const vec4_t *const mulMat,const vec3_t &mulVec,vec3_t &solution)
{
    const vec3_t v=mulVec;
    const auto transform=[&](const vec4_t &row){
        return (v.x*row.x+v.y*row.y)+(v.z*row.z+row.w);
    };
    // B0506: no check for a zero homogeneous coordinate.
    const float scale=1.0f/transform(mulMat[3]);
    for(int i=0;i<3;++i) solution[i]=transform(mulMat[i])*scale;
}

// CoDMP_X360 826AD8B8  com_math.obj (140461A50)
void MatrixMultiplyEquals(const vec3_t *const in,vec3_t *const inOut)
{
    // B0505: only the right matrix is saved in full. When squaring a matrix
    // in place, the last input row is read again between stores.
    const vec3_t right[3]={inOut[0],inOut[1],inOut[2]};
    for(int col=0;col<3;++col) inOut[2][col]=Store_MultiplyColumn(in[2],right,col);
    for(int row=0;row<2;++row){
        const vec3_t left=in[row];
        for(int col=0;col<3;++col) inOut[row][col]=Store_MultiplyColumn(left,right,col);
    }
}

// 00762550  universal/com_math.cpp:1663 (140461CB0)
// B0505: unlike MatrixMultiply, this writes the rotation one column at a time.
void MatrixMultiply43(const vec3_t *const in1,const vec3_t *const in2,vec3_t *const out)
{
    for(int col=0;col<3;++col)
        for(int row=0;row<3;++row) out[row][col]=Store_MultiplyColumn(in1[row],in2,col);
    for(int col=0;col<3;++col){
        const vec3_t &t=in1[3];
        out[3][col]=(t.x*in2[0][col]+t.y*in2[1][col])+(t.z*in2[2][col]+in2[3][col]);
    }
}

// 00762B10  universal/com_math.cpp:1889 (140461ED0)
void MatrixInverse(const vec3_t *const in,vec3_t *const out)
{
    const vec3_t &a=in[0],&b=in[1],&c=in[2];
    const float minor=b.y*c.z-b.z*c.y;
    const float det=minor*a.x-(a.y*c.z-a.z*c.y)*b.x+(a.y*b.z-a.z*b.y)*c.x;
    // B0507: no singularity or input/output overlap check in Store.
    const float scale=1.0f/det;
    // Preserve the sign of NaNs by negating the rounded product.
    const auto negative=[](float value){ const volatile float rounded=value; return -rounded; };
    out[0].x=minor*scale;
    out[0].y=negative((a.y*c.z-c.y*a.z)*scale);
    out[0].z=(a.y*b.z-a.z*b.y)*scale;
    out[1].x=negative((b.x*c.z-c.x*b.z)*scale);
    out[1].y=(a.x*c.z-c.x*a.z)*scale;
    out[1].z=negative((a.x*b.z-b.x*a.z)*scale);
    out[2].x=(c.y*b.x-c.x*b.y)*scale;
    out[2].y=negative((c.y*a.x-c.x*a.y)*scale);
    out[2].z=(b.y*a.x-b.x*a.y)*scale;
}

// 00762D20  universal/com_math.cpp:1919 (140462080)
void MatrixInverseOrthogonal43(const vec3_t *const in,vec3_t *const out)
{
    for(int i=0;i<3;++i)
        for(int j=0;j<3;++j) out[i][j]=in[j][i];
    vec3_t origin;
    for(int i=0;i<3;++i) origin[i]=-in[3][i];
    for(int i=0;i<3;++i) out[3][i]=Store_MultiplyColumn(origin,out,i);
}
#endif
