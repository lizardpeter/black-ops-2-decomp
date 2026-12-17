// Enhanced gfx_d3d/r_screenshot.cpp: the screenshot resamplers (P0046, B0042). The faithful ones
// (src/gfx_d3d/r_screenshot_store.cpp) take bytesPerPixel and use 3 regardless, and the upsampler writes a copy of
// the last source pixel one pixel past the source before it starts. Here every one of bytesPerPixel's channels is
// resampled with the same arithmetic, and the upsampler reads the last pixel itself where it would have read that
// copy, so nothing is written outside the destination. With 3 bytes a pixel (the only caller's) the output is the
// original's.
#define T6_SOURCE "gfx_d3d/r_screenshot.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

namespace {
const int MAX_CHANNELS=4;
int Channels(int bytesPerPixel) { return bytesPerPixel<1 ? 1 : bytesPerPixel>MAX_CHANNELS ? MAX_CHANNELS : bytesPerPixel; }
}

// src: Store MP 14073C5F0 R_ResampleImageDown1D (stride in pixels)
void R_ResampleImageDown1D(int oldSize,int newSize,int stride,int bytesPerPixel,const unsigned char *src,unsigned char *dst)
{
    if(newSize<=0)
        return;
    const int channels=Channels(bytesPerPixel);
    const float invOldSize=1.0f/static_cast<float>(oldSize);
    const int step=stride*bytesPerPixel;
    int accumWeight=newSize;
    for(int i=0;i<newSize;++i){
        int sum[MAX_CHANNELS];
        for(int c=0;c<channels;++c) sum[c]=src[c]*accumWeight;
        src+=step;
        int rem=accumWeight-oldSize+newSize;
        while(rem<=0){
            for(int c=0;c<channels;++c) sum[c]+=src[c]*newSize;
            src+=step;
            accumWeight+=newSize;
            rem+=newSize;
        }
        accumWeight+=newSize-oldSize;
        const int lastWeight=newSize-accumWeight;
        for(int c=0;c<channels;++c){
            sum[c]+=src[c]*lastWeight;
            dst[c]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(sum[c])*invOldSize+0.5f));
        }
        dst+=step;
    }
}

// src: Store MP 14073C7F0 R_UpsampleImage1D: backwards, so it can run in place. The original's copy of the last pixel
// one pixel past the source is what it reads as the last pixel's neighbour; here that neighbour is the last pixel.
void R_UpsampleImage1D(int oldSize,int newSize,int stride,int bytesPerPixel,unsigned char *src,unsigned char *dst)
{
    const int channels=Channels(bytesPerPixel);
    const float halfInvNewSize=0.5f/static_cast<float>(newSize);
    const int step=stride*bytesPerPixel;
    unsigned char *const last=src+static_cast<long long>(oldSize-1)*step;
    unsigned char *srcCur=last;
    unsigned char *dstCur=dst+static_cast<long long>(newSize-1)*step;
    unsigned char lastPixel[MAX_CHANNELS];
    for(int c=0;c<channels;++c) lastPixel[c]=last[c];  // read before an in-place pass writes over it
    int weight1=newSize-oldSize;
    int weight0=oldSize+newSize;
    const int stepWeight=oldSize*2;
    for(int i=newSize-1;i>=0;--i){
        int sum[MAX_CHANNELS];
        if(srcCur>=src){
            const unsigned char *next=srcCur==last ? lastPixel : srcCur+step;
            const unsigned char *cur=srcCur==last ? lastPixel : srcCur;
            for(int c=0;c<channels;++c) sum[c]=next[c]*weight1+cur[c]*weight0;
        }else{
            const int wSum=weight0+weight1;
            for(int c=0;c<channels;++c) sum[c]=src[c]*wSum;
        }
        for(int c=0;c<channels;++c)
            dstCur[c]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(sum[c])*halfInvNewSize+0.5f));
        dstCur-=step;
        weight0+=stepWeight;
        weight1-=stepWeight;
        if(weight1<0){
            weight0-=newSize*2;
            weight1+=newSize*2;
            srcCur-=step;
        }
    }
}

// src: Store MP 14073CA60 R_ResampleImage: rows, then columns, in place, at bytesPerPixel
void R_ResampleImage(int oldWidth,int oldHeight,int newWidth,int newHeight,int bytesPerPixel,unsigned char *data)
{
    const long long bpp=bytesPerPixel;
    if(oldWidth>newWidth){
        unsigned char *src=data;
        unsigned char *dst=data;
        for(int y=0;y<oldHeight;++y){
            R_ResampleImageDown1D(oldWidth,newWidth,1,bytesPerPixel,src,dst);
            src+=oldWidth*bpp;
            dst+=newWidth*bpp;
        }
    }else if(oldWidth<newWidth){
        unsigned char *src=data+static_cast<long long>(oldHeight-1)*oldWidth*bpp;
        unsigned char *dst=data+static_cast<long long>(oldHeight-1)*newWidth*bpp;
        for(int y=oldHeight-1;y>=0;--y){
            R_UpsampleImage1D(oldWidth,newWidth,1,bytesPerPixel,src,dst);
            src-=oldWidth*bpp;
            dst-=newWidth*bpp;
        }
    }
    if(oldHeight>newHeight){
        unsigned char *col=data;
        for(int x=0;x<newWidth;++x){
            R_ResampleImageDown1D(oldHeight,newHeight,newWidth,bytesPerPixel,col,col);
            col+=bpp;
        }
    }else if(oldHeight<newHeight){
        unsigned char *col=data+static_cast<long long>(newWidth-1)*bpp;
        for(int x=newWidth-1;x>=0;--x){
            R_UpsampleImage1D(oldHeight,newHeight,newWidth,bytesPerPixel,col,col);
            col-=bpp;
        }
    }
}
#endif
