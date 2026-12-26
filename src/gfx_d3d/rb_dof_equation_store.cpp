// gfx_d3d/rb_postfx.cpp, Store build
#define T6_SOURCE "gfx_d3d/rb_postfx.cpp"
#ifdef T6_STORE

// 1407607E0  Xbox 360 client MAP: RB_GetSceneDepthOfFieldEquation 82CD35D8
void RB_GetSceneDepthOfFieldEquation(float nearStart,float nearEnd,float farStart,float farEnd,float *equation,float zNear)
{
    const float scale=zNear*0.984375f;
    // The near plane constrains only the range test. Valid equations use the original endpoints.
    if(!(nearEnd>(nearStart-zNear>=0.0f?nearStart:zNear))){
        nearStart=0.0f;
        nearEnd=zNear*0.5f; // B0490: a zero near plane gives a degenerate fallback range
    }
    equation[0]=scale/(nearStart-nearEnd);
    equation[2]=nearEnd/(nearEnd-nearStart);
    if(farEnd>(zNear-farStart>=0.0f?zNear:farStart)){
        equation[1]=scale/(farEnd-farStart);
        equation[3]=farStart/(farStart-farEnd);
    }else{
        equation[1]=0.0f;
        equation[3]=0.0f;
    }
}
#endif
