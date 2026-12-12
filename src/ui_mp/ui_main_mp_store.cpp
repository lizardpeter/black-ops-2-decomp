// ui_mp/ui_main_mp.cpp, Store build (t6mp_msstore): the playlist population texture. The server's PDB has the PC
// code (UI_GeneratePlaylistPopulationTextureInternal 00718DF0 with EditPlaylistPopulationTexture), which the Store
// inlines into one function together with LargeLocal and zlib's inflateInit2_ and inflateEnd.
#define T6_SOURCE "ui_mp/ui_main_mp.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "universal/mem_largelocal.h"
#include "universal/win_common.h"
#include <string.h>

// A player position on the 1024 x 1024 map, and how many players are there
struct GeoPoint {
    unsigned short x;
    unsigned short y;
    unsigned short count;
};
static_assert(sizeof(GeoPoint)==6,"GeoPoint");

// zlib 1.2.3's z_stream and the three fields of its inflate_state that inflateInit2_ sets, x64 layout
struct z_stream_s {
    unsigned char *next_in;
    unsigned int avail_in;
    unsigned int total_in;
    unsigned char *next_out;
    unsigned int avail_out;
    unsigned int total_out;
    char *msg;
    struct inflate_state *state;
    unsigned char *(*zalloc)(unsigned char *opaque,unsigned int items,unsigned int size);
    void (*zfree)(unsigned char *opaque,unsigned char *address);
    unsigned char *opaque;
    int data_type;
    unsigned int adler;
    unsigned int reserved;
};
static_assert(offsetof(z_stream_s,next_out)==0x10 && offsetof(z_stream_s,state)==0x28 && offsetof(z_stream_s,zalloc)==0x30
    && offsetof(z_stream_s,opaque)==0x40 && sizeof(z_stream_s)==0x58,"Store z_stream_s");
struct inflate_state {
    int mode;
    int last;
    int wrap;                      // 8
    unsigned char unknownC[0x1c];
    unsigned int wbits;            // 28
    unsigned char unknown2C[0xc];
    unsigned char *window;         // 38
    unsigned char unknown40[0x2548-0x40];
};
static_assert(offsetof(inflate_state,wbits)==0x28 && offsetof(inflate_state,window)==0x38
    && sizeof(inflate_state)==0x2548,"Store inflate_state");

extern "C" int inflate(z_stream_s *strm,int flush);           // 1404B3680
extern "C" int inflateReset(z_stream_s *strm);                // 1404B3410
unsigned char *zcalloc(unsigned char *opaque,unsigned int items,unsigned int size);  // 1404B71F0 (zlib/zutil.cpp)
void zcfree(unsigned char *opaque,unsigned char *address);   // 1404B7240
int CompareGeoPoint(const void *a,const void *b);             // 140405360
extern "C" void qsort(void *base,size_t num,size_t width,int (*compare)(const void *,const void *));

// D3D11_TEXTURE2D_DESC and D3D11_SHADER_RESOURCE_VIEW_DESC (a Texture2D view), as far as they are used here
struct UI_TextureDesc {
    unsigned int width;
    unsigned int height;
    unsigned int mipLevels;
    unsigned int arraySize;
    unsigned int format;
    unsigned int sampleCount;
    unsigned int sampleQuality;
    unsigned int usage;
    unsigned int bindFlags;
    unsigned int cpuAccessFlags;
    unsigned int miscFlags;
};
static_assert(sizeof(UI_TextureDesc)==0x2c,"D3D11_TEXTURE2D_DESC");
struct UI_ViewDesc {
    unsigned int format;
    unsigned int viewDimension;
    unsigned int mostDetailedMip;
    unsigned int mipLevels;
    unsigned long long unused;
    unsigned char rest[0x10];
};
static_assert(sizeof(UI_ViewDesc)==0x28,"D3D11_SHADER_RESOURCE_VIEW_DESC");
struct UI_MappedSubresource {
    unsigned char *data;
    unsigned int rowPitch;
    unsigned int depthPitch;
};

// zlib's inflateInit2_ (windowBits 15, the version check folded away) and inflateEnd, inlined
static inline int inflateInit2_(z_stream_s *strm,int windowBits)
{
    strm->msg=nullptr;
    if(strm->zalloc==nullptr){
        strm->zalloc=zcalloc;
        strm->opaque=nullptr;
    }
    if(strm->zfree==nullptr)
        strm->zfree=zcfree;
    inflate_state *state=reinterpret_cast<inflate_state *>(strm->zalloc(strm->opaque,1,sizeof(inflate_state)));
    if(state==nullptr)
        return -4;  // Z_MEM_ERROR
    strm->state=state;
    state->window=nullptr;
    state->wrap=(windowBits>>4)+1;
    state->wbits=windowBits;
    return inflateReset(strm);
}
static inline int inflateEnd(z_stream_s *strm)
{
    if(strm->state==nullptr || strm->zfree==nullptr)
        return -2;  // Z_STREAM_ERROR
    if(strm->state->window!=nullptr)
        strm->zfree(strm->opaque,strm->state->window);
    strm->zfree(strm->opaque,reinterpret_cast<unsigned char *>(strm->state));
    strm->state=nullptr;
    return 0;
}

// EditPlaylistPopulationTexture (ui_mp/ui_main_mp.cpp:856-930), inlined: maps the image's texture, made an RGBA8
// dynamic texture first, for the CPU, and unmaps it when it goes out of scope
class EditPlaylistPopulationTexture {
public:
    void *resource;
    GfxImage *image;

    static void ReplaceTextureWithCpuWriteAccessTexture(GfxImage *img)
    {
        void *resource;
        UI_TextureDesc desc;
        T6_COM_CALL(img->texture.basemap,7,void(WINAPI *)(void *,void **),&resource);  // GetResource
        T6_COM_CALL(resource,10,void(WINAPI *)(void *,UI_TextureDesc *),&desc);         // GetDesc
        T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));                         // Release
        if(desc.cpuAccessFlags==0x10000)
            return;
        void *texture=nullptr;
        T6_COM_CALL(img->texture.basemap,2,unsigned long(WINAPI *)(void *));
        desc.width=img->width;
        desc.height=img->height;
        desc.cpuAccessFlags=0x10000;  // D3D11_CPU_ACCESS_WRITE
        desc.miscFlags=0;
        desc.mipLevels=1;
        desc.arraySize=1;
        desc.format=0x1c;             // DXGI_FORMAT_R8G8B8A8_UNORM
        desc.sampleCount=1;
        desc.sampleQuality=0;
        desc.usage=2;                 // D3D11_USAGE_DYNAMIC
        desc.bindFlags=8;             // D3D11_BIND_SHADER_RESOURCE
        if(T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const UI_TextureDesc *,const void *,void **),&desc,nullptr,
               &texture)<0)  // CreateTexture2D
            return;
        UI_ViewDesc srvd;
        srvd.unused=0;
        srvd.format=0x1c;
        srvd.viewDimension=4;         // D3D11_SRV_DIMENSION_TEXTURE2D
        srvd.mostDetailedMip=0;
        srvd.mipLevels=1;
        T6_COM_CALL(DX(device),7,long(WINAPI *)(void *,void *,const UI_ViewDesc *,void *),texture,&srvd,img);
        T6_COM_CALL(texture,2,unsigned long(WINAPI *)(void *));
    }
    explicit EditPlaylistPopulationTexture(GfxImage *img)
    {
        resource=nullptr;
        image=img;
        ReplaceTextureWithCpuWriteAccessTexture(img);
        Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
        T6_COM_CALL(image->texture.basemap,7,void(WINAPI *)(void *,void **),&resource);  // GetResource
        UI_MappedSubresource map;
        if(T6_COM_CALL(DX(context),14,long(WINAPI *)(void *,void *,unsigned int,unsigned int,unsigned int,void *),
               resource,0,4,0,&map)>=0){  // Map, D3D11_MAP_WRITE_DISCARD
            img->pixels=map.data;
            return;
        }
        T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));
        Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
        resource=nullptr;
    }
    ~EditPlaylistPopulationTexture()
    {
        if(resource==nullptr)
            return;
        T6_COM_CALL(DX(context),15,void(WINAPI *)(void *,void *,unsigned int),resource,0);  // Unmap
        T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));
        Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
        image->pixels=nullptr;
    }
};

static inline float UI_Sqrt(float f)
{
    return __builtin_sqrtf(f);  // sqrtss (the build has -fno-math-errno)
}

// 140405380 (ui_mp/ui_main_mp.cpp:951): draws the playlist population into img, a 1024 x 1024 texture: the zlib
// data is a point count and then 5-byte points (latitude and longitude in hundredths of a degree, a player count),
// which are put on the grid, sorted, merged where they share a cell, and drawn as greys by how many standard
// deviations their count is from the mean. As the server: the 4 MB clear assumes the image is 1024 x 1024, and
// clears through the image's old pixel pointer when the Map failed (bugs.tsv B0107); a point that comes with the
// end of the stream is put on the grid but not counted, and the mean leaves out the last cell (B0108); a failed
// state allocation in inflateInit2_ goes unnoticed and inflate reads an uninitialised state (B0109).
void UI_GeneratePlaylistPopulationTextureInternal(GfxImage *img,unsigned char *data)
{
    LargeLocal playlistPopulation_large_local(0x60000);
    GeoPoint *playlistPopulation=static_cast<GeoPoint *>(playlistPopulation_large_local.GetBuf());
    EditPlaylistPopulationTexture editPlaylistPopulateTexture(img);
    unsigned char *imgBytes=img->pixels;
    memset(imgBytes,0,0x400000);
    z_stream_s stream;
    stream.next_in=data;
    stream.avail_in=0x10000;
    stream.zalloc=nullptr;
    stream.zfree=nullptr;
    stream.opaque=nullptr;
    inflateInit2_(&stream,15);
    unsigned char readBuf[5];
    stream.next_out=readBuf;
    stream.avail_out=4;
    if(inflate(&stream,0)!=0){
        inflateEnd(&stream);
        return;
    }
    unsigned int count;
    memcpy(&count,readBuf,4);
    memset(playlistPopulation,0,0x60000);
    for(unsigned int p=0;p<count;++p){
        stream.next_out=readBuf;
        stream.avail_out=5;
        const int result=inflate(&stream,0);
        if(static_cast<unsigned int>(result)>1){
            count=p;
            break;
        }
        short latitude;
        short longitude;
        memcpy(&latitude,readBuf,2);
        memcpy(&longitude,readBuf+2,2);
        playlistPopulation[p].x=static_cast<unsigned short>(static_cast<int>(longitude*0.028444445f+512.0f)&0x3ff);
        playlistPopulation[p].y=static_cast<unsigned short>(static_cast<int>(latitude*0.056888889f+512.0f)&0x3ff);
        playlistPopulation[p].count=readBuf[4];
        if(result==1){  // Z_STREAM_END
            count=p;
            break;
        }
    }
    inflateEnd(&stream);
    qsort(playlistPopulation,count,sizeof(GeoPoint),CompareGeoPoint);
    float mean=0.0f;
    unsigned int cells=0;
    if(count>1){
        GeoPoint *cell=playlistPopulation;
        for(unsigned int p=1;p<count;++p){
            if(playlistPopulation[p].x==cell->x && playlistPopulation[p].y==cell->y){
                cell->count=static_cast<unsigned short>(cell->count+playlistPopulation[p].count);
                playlistPopulation[p].count=0;
            }else{
                mean+=static_cast<float>(cell->count);
                ++cells;
                cell=&playlistPopulation[p];
            }
        }
    }
    if(cells<2)
        cells=2;
    mean/=static_cast<float>(cells);
    if(count<=1)
        return;
    float stddev=0.0f;
    for(unsigned int p=1;p<count;++p){
        if(playlistPopulation[p].count!=0){
            const float delta=static_cast<float>(playlistPopulation[p].count)-mean;
            stddev+=delta*delta;
        }
    }
    stddev=UI_Sqrt(stddev/static_cast<float>(cells-1));
    for(unsigned int p=1;p<count;++p){
        const GeoPoint *point=&playlistPopulation[p];
        if(point->count==0)
            continue;
        float z=(static_cast<float>(point->count)-mean)/stddev;
        if(z>=1.0f)
            z=1.0f;
        else if(!(z>-1.0f))
            z=-1.0f;
        const unsigned int grey=static_cast<unsigned char>(static_cast<int>(z*63.0f+128.0f));
        *reinterpret_cast<unsigned int *>(imgBytes+static_cast<unsigned int>(((0x3ff-point->y)*img->width+point->x)*4))=
            grey*0x1010101;
    }
}
#endif
