// Store XModel and its collision maps, up through the fields used by xanim and the renderer.
#pragma once
#include <stddef.h>

struct Material;
struct StoreXSurface;

struct XModelLodInfo {
    float dist;
    unsigned short numsurfs;
    unsigned short surfIndex;
    int partBits[5];
};
static_assert(offsetof(XModelLodInfo,numsurfs)==0x4 && offsetof(XModelLodInfo,surfIndex)==0x6 && sizeof(XModelLodInfo)==0x1c,"Store XModelLodInfo");

struct PhysGeomList {
    unsigned int count;
    struct PhysGeomInfo *geoms;
    int contents;
};
struct Collmap {
    PhysGeomList *geomList;
};
static_assert(offsetof(PhysGeomList,contents)==0x10 && sizeof(Collmap)==8,"Store collision maps");

struct XModel {
    const char *name;
    unsigned char numBones;
    unsigned char numRootBones;
    unsigned char numsurfs;
    unsigned char lodRampType;
    unsigned char pad0[4];
    unsigned short *boneNames;
    unsigned char *parentList;
    short *quats;
    float *trans;
    unsigned char *partClassification;
    void *baseMat;
    StoreXSurface *surfs;
    Material **materialHandles;
    XModelLodInfo lodInfo[4];
    void *collSurfs;  // XModelCollSurf_s
    int numCollSurfs;
    int contents;
    unsigned char unknownD0[0xf4 - 0xd0];
    short numLods;
    unsigned char unknownF6[0x110 - 0xf6];
    struct PhysPreset *physPreset;
    unsigned char numCollmaps;
    Collmap *collmaps;
    struct PhysConstraints *physConstraints;
    unsigned char unknown130[0x140 - 0x130];
};
static_assert(sizeof(XModel)==0x140 && offsetof(XModel,physConstraints)==0x128,"Store XModel");
static_assert(offsetof(XModel, boneNames) == 0x10, "XModel.boneNames");
static_assert(offsetof(XModel,contents)==0xcc && offsetof(XModel,numLods)==0xf4,"Store XModel contents and levels");
static_assert(offsetof(XModel,numCollmaps)==0x118 && offsetof(XModel,collmaps)==0x120,"Store XModel collision maps");
static_assert(offsetof(XModel,numsurfs)==0xa && offsetof(XModel,surfs)==0x40 && offsetof(XModel,lodInfo)==0x50,"Store XModel");
