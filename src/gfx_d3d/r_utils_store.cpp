// gfx_d3d/r_utils.cpp, Store build
#define T6_SOURCE "gfx_d3d/r_utils.cpp"
#ifdef T6_STORE
extern "C" unsigned char store_colorBytePermute[16]; // MP 143012E70

// 1400F2040  Xbox 360 client MAP: R_ConvertColorToBytes 82C80C98
void R_ConvertColorToBytes(const float *colorFloat,unsigned char *colorBytes)
{
    // The two permute inputs are the same four dwords. Only the first output word is stored.
    unsigned int lanes[8];
    for(int i=0;i<4;++i){
        const float value=colorFloat[i]*255.0f+0.5f;
        // After clamping, truncating is the same as floor. MINPS takes 255 for NaN.
        const float capped=value<255.0f?value:255.0f;
        lanes[i]=lanes[i+4]=capped>0.0f?static_cast<unsigned int>(capped):0u;
    }
    const unsigned char *const bytes=reinterpret_cast<const unsigned char *>(lanes);
    for(int i=0;i<4;++i){
        colorBytes[i]=bytes[store_colorBytePermute[3-i]];
    }
}
#endif
