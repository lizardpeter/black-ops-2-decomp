// gfx_d3d/r_screenshot.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_screenshot.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 14073CC00  gfx_d3d/r_screenshot.cpp:650 (CoDMPServer_PC 00A641A0)
bool R_GetBackBufferData(int x,int y,int width,int height,int bytesPerPixel,unsigned char *buffer)
{
    (void)x;
    (void)y;
    (void)bytesPerPixel;
    ID3D11Texture2D *backBuf=nullptr;
    HRESULT hr=T6_COM_CALL(DX(swapChain),9,HRESULT(WINAPI *)(IDXGISwapChain *,unsigned int,const IID *,void **),0u,&IID_ID3D11Texture2D,reinterpret_cast<void **>(&backBuf));
    if(hr<0){
        return false;
    }
    unsigned int desc[11]={};
    T6_COM_CALL(backBuf,10,void(WINAPI *)(ID3D11Texture2D *,unsigned int *),desc);
    ID3D11Device *backBufDev=nullptr;
    T6_COM_CALL(backBuf,7,void(WINAPI *)(ID3D11Texture2D *,ID3D11Device **),&backBufDev);
    ID3D11Texture2D *srcTex=backBuf;
    if(desc[5]>1u){
        unsigned int resolveDesc[11];
        memcpy(resolveDesc,desc,sizeof(resolveDesc));
        resolveDesc[5]=1u;
        resolveDesc[6]=0u;
        resolveDesc[7]=0u;
        resolveDesc[8]=0u;
        resolveDesc[9]=0u;
        ID3D11Texture2D *resolvedTex=nullptr;
        hr=T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Texture2D **),resolveDesc,nullptr,&resolvedTex);
        if(hr<0){
            IUnknown_Release(backBuf);
            return false;
        }
        EnterCriticalSection(&s_criticalSectionDxDevice);
        T6_COM_CALL(DX(context),57,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Texture2D *,unsigned int,ID3D11Texture2D *,unsigned int,unsigned int),resolvedTex,0u,backBuf,0u,desc[4]);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
        srcTex=resolvedTex;
        T6_COM_CALL(srcTex,10,void(WINAPI *)(ID3D11Texture2D *,unsigned int *),desc);
        IUnknown_Release(backBuf);
    }
    desc[7]=3u;
    desc[8]=0u;
    desc[9]=0x20000u;
    ID3D11Texture2D *stagingTex=nullptr;
    hr=T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Texture2D **),desc,nullptr,&stagingTex);
    if(hr<0||stagingTex==nullptr){
        IUnknown_Release(srcTex);
        return false;
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),47,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Texture2D *,ID3D11Texture2D *),stagingTex,srcTex);
    IUnknown_Release(srcTex);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    hr=T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,ID3D11Texture2D *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),stagingTex,0u,1u,0u,&mapped);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    if(hr<0){
        do{
            IUnknown_Release(stagingTex);
            bool retry=store_142155DFC!=0;
            stagingTex=nullptr;
            if(!retry)break;
        }while(true);
        return false;
    }
    const auto *srcBytes=static_cast<const unsigned char *>(mapped.pData);
    unsigned char *dstBytes=buffer;
    if(height>0){
        ptrdiff_t rowStep=static_cast<int>(mapped.RowPitch)-width*4;
        for(int row=0;row<height;++row){
            for(int col=0;col<width;++col){
                dstBytes[0]=srcBytes[2];
                dstBytes[1]=srcBytes[1];
                dstBytes[2]=srcBytes[0];
                srcBytes+=4;
                dstBytes+=3;
            }
            srcBytes+=rowStep;
        }
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Texture2D *,unsigned int),stagingTex,0u);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    IUnknown_Release(stagingTex);
    return true;
}

// 14073C5F0  gfx_d3d/r_screenshot.cpp (not in the server under this name; file inferred: screenshot resampling)
// B0042: bytesPerPixel is ignored and 3-byte RGB stride (stride * 3) is hardcoded.
void R_ResampleImageDown1D(int oldSize,int newSize,int stride,int bytesPerPixel,const unsigned char *src,unsigned char *dst)
{
    (void)bytesPerPixel;
    if(newSize<=0){
        return;
    }
    float invOldSize=1.0f/static_cast<float>(oldSize);
    int step=stride*3;
    int accumWeight=newSize;
    for(int i=0;i<newSize;++i){
        int r=src[0]*accumWeight;
        int g=src[1]*accumWeight;
        int b=src[2]*accumWeight;
        src+=step;
        int rem=accumWeight-oldSize+newSize;
        while(rem<=0){
            r+=src[0]*newSize;
            g+=src[1]*newSize;
            b+=src[2]*newSize;
            src+=step;
            accumWeight+=newSize;
            rem+=newSize;
        }
        accumWeight+=newSize-oldSize;
        int lastWeight=newSize-accumWeight;
        r+=src[0]*lastWeight;
        g+=src[1]*lastWeight;
        b+=src[2]*lastWeight;
        dst[0]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(r)*invOldSize+0.5f));
        dst[1]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(g)*invOldSize+0.5f));
        dst[2]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(b)*invOldSize+0.5f));
        dst+=step;
    }
}

// 14073C7F0  gfx_d3d/r_screenshot.cpp (not in the server under this name; file inferred: screenshot resampling)
// B0042: bytesPerPixel is ignored (hardcodes 3-byte RGB stride), and duplicates the last source pixel into
// src[oldSize * stride * 3] (one stride past the end of the source row/column) before running the backward loop.
void R_UpsampleImage1D(int oldSize,int newSize,int stride,int bytesPerPixel,unsigned char *src,unsigned char *dst)
{
    (void)bytesPerPixel;
    float halfInvNewSize=0.5f/static_cast<float>(newSize);
    int step=stride*3;
    unsigned char *srcCur=src+static_cast<long long>((oldSize-1)*stride)*3;
    unsigned char *dstCur=dst+static_cast<long long>((newSize-1)*stride)*3;
    srcCur[step+0]=srcCur[0];
    srcCur[step+1]=srcCur[1];
    srcCur[step+2]=srcCur[2];
    int weight1=newSize-oldSize;
    int weight0=oldSize+newSize;
    int stepWeight=oldSize*2;
    for(int i=newSize-1;i>=0;--i){
        int r,g,b;
        if(srcCur>=src){
            r=srcCur[step+0]*weight1+srcCur[0]*weight0;
            g=srcCur[step+1]*weight1+srcCur[1]*weight0;
            b=srcCur[step+2]*weight1+srcCur[2]*weight0;
        }else{
            int wSum=weight0+weight1;
            r=src[0]*wSum;
            g=src[1]*wSum;
            b=src[2]*wSum;
        }
        dstCur[0]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(r)*halfInvNewSize+0.5f));
        dstCur[1]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(g)*halfInvNewSize+0.5f));
        dstCur[2]=static_cast<unsigned char>(Store_FloorToInt(static_cast<float>(b)*halfInvNewSize+0.5f));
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

// 14073CA60  gfx_d3d/r_screenshot.cpp (not in the server under this name; file inferred: screenshot resampling)
void R_ResampleImage(int oldWidth,int oldHeight,int newWidth,int newHeight,int bytesPerPixel,unsigned char *data)
{
    (void)bytesPerPixel;
    if(oldWidth>newWidth){
        unsigned char *src=data;
        unsigned char *dst=data;
        for(int y=0;y<oldHeight;++y){
            R_ResampleImageDown1D(oldWidth,newWidth,1,3,src,dst);
            src+=static_cast<long long>(oldWidth)*3;
            dst+=static_cast<long long>(newWidth)*3;
        }
    }else if(oldWidth<newWidth){
        unsigned char *src=data+static_cast<long long>((oldHeight-1)*oldWidth)*3;
        unsigned char *dst=data+static_cast<long long>((oldHeight-1)*newWidth)*3;
        for(int y=oldHeight-1;y>=0;--y){
            R_UpsampleImage1D(oldWidth,newWidth,1,3,src,dst);
            src-=static_cast<long long>(oldWidth)*3;
            dst-=static_cast<long long>(newWidth)*3;
        }
    }
    if(oldHeight>newHeight){
        unsigned char *col=data;
        for(int x=0;x<newWidth;++x){
            R_ResampleImageDown1D(oldHeight,newHeight,newWidth,3,col,col);
            col+=3;
        }
    }else if(oldHeight<newHeight){
        unsigned char *col=data+static_cast<long long>(newWidth-1)*3;
        for(int x=newWidth-1;x>=0;--x){
            R_UpsampleImage1D(oldHeight,newHeight,newWidth,3,col,col);
            col-=3;
        }
    }
}

// 14073CEB0  gfx_d3d/r_screenshot.cpp (not in the server under this name; file inferred: screenshots)
unsigned char *R_TakeResampledScreenshot(int width,int height,int bytesPerPixel,int headerSize)
{
    (void)bytesPerPixel;
    int dispW=vidConfig.displayWidth;
    int dispH=vidConfig.displayHeight;
    int maxW=(width>=dispW)?width:dispW;
    int maxH=(height>=dispH)?height:dispH;
    size_t allocSize=static_cast<size_t>(headerSize+maxW*maxH*3);
    auto *buf=static_cast<unsigned char *>(malloc(allocSize));
    if(buf==nullptr){
        Store_ImageAllocFatal();
    }
    memset(buf,0,allocSize);
    if(!R_GetBackBufferData(0,0,vidConfig.displayWidth,vidConfig.displayHeight,3,buf+headerSize)){
        free(buf);
        return nullptr;
    }
    R_ResampleImage(vidConfig.displayWidth,vidConfig.displayHeight,width,height,3,buf+headerSize);
    return buf;
}
#endif
