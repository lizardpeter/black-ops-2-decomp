// vcs/vcs.cpp's Atari 2600 machine, Store layout (x64): the server PDB's types (analysis/CoDMPServer_PC/pdb/types.h)
// with the two pointers (TIAState::pixels, Machine::ROM) widened, checked against the Store's own accesses in
// VCS_Start 140479140 and VCS_Frame 1404797C0.
#pragma once
#include <stddef.h>

enum ROMType : int {
    ROM_2K_MIRROR=0,
    ROM_4K=1,
    ROM_2_4K=2,
    ROM_2_4K_DPC=3,
};

struct ROMInfo {
    const char *name;
    ROMType type;
    void *data;
    unsigned int size;
    bool usesPaddles;
};
static_assert(offsetof(ROMInfo,type)==0x8 && offsetof(ROMInfo,data)==0x10 && offsetof(ROMInfo,size)==0x18
    && offsetof(ROMInfo,usesPaddles)==0x1c,"Store ROMInfo");

struct MOSState {
    unsigned short PC;
    unsigned char SP;
    unsigned char X;
    unsigned char Y;
    unsigned char A;
    unsigned char SR;
};

struct PIAState {
    int interval;
    int intervalRemaining;
    unsigned char stat;
    unsigned char timer;
    unsigned char SWCHA;
    unsigned char SWCHB;
    unsigned char RAM[128];
};

struct AudioState {
    unsigned char AUDC;
    unsigned char AUDV;
    unsigned char AUDF;
    unsigned char output;
    int dividerCount;
    int dividerMax;
    unsigned int poly_4;
    unsigned int poly_5;
    unsigned int poly_9;
};

struct SndDspBiquadState {
    float y[4];
    float x[4];
};

struct TIAState {
    void *pixels;
    int pitch;
    int height;
    int linePosition;
    int lineCount;
    int state;
    bool pendingVSync;
    int posP0;
    int posP1;
    int posM0;
    int posM1;
    int posBL;
    int HMP0;
    int HMP1;
    int HMM0;
    int HMM1;
    int HMBL;
    unsigned char GRP0;
    unsigned char GRP0D;
    unsigned char GRP1;
    unsigned char GRP1D;
    unsigned char ENABL;
    unsigned char ENABLD;
    unsigned char GRPCache[4][9];
    unsigned char GRPCached[4];
    unsigned char CTRLPF;
    unsigned char PF0;
    unsigned char PF1;
    unsigned char PF2;
    unsigned char playFieldCache[40];
    bool playFieldDirty;
    unsigned char NUSIZ0;
    unsigned char REFP0;
    unsigned char NUSIZ1;
    unsigned char REFP1;
    unsigned char xCache[2][160];
    bool xCacheDirty[2];
    AudioState audio[2];
    int audioCycles;
    int audioResampleCount;
    int audioReadSample;
    int audioWriteSample;
    unsigned char audioBuffer[4096];
    SndDspBiquadState outputFilter;
    float dcBlockX;
    float dcBlockY;
    unsigned char reg[64];
};
static_assert(offsetof(TIAState,linePosition)==0x10 && offsetof(TIAState,state)==0x18
    && offsetof(TIAState,audio)==0x1ec && offsetof(TIAState,audioResampleCount)==0x220
    && offsetof(TIAState,audioBuffer)==0x22c && sizeof(TIAState)==0x1298,"Store TIAState");

struct DPCChannel {
    unsigned short counter;
    unsigned char top;
    unsigned char bottom;
    unsigned char flag;
    unsigned char musicMode;
    unsigned char osc;
};

struct DPCState {
    DPCChannel channel[8];
    unsigned char rnd;
};

struct Machine {
    MOSState MOS;
    PIAState PIA;
    TIAState TIA;
    ROMInfo *ROM;
    DPCState DPC;
    int bank;
    int paddle[4];
    unsigned int paddleCycles[4];
    int debug;
    unsigned int MOSCycles;
    unsigned int PIACycles;
    unsigned int TIACycles;
    unsigned int DPCCycles;
};
static_assert(offsetof(Machine,PIA)==0x8 && offsetof(Machine,TIA)==0x98 && offsetof(Machine,ROM)==0x1330
    && offsetof(Machine,paddle)==0x1380 && offsetof(Machine,MOSCycles)==0x13a4
    && offsetof(Machine,DPCCycles)==0x13b0 && sizeof(Machine)==0x13b8,"Store Machine");

unsigned char ReadByte(Machine *machine,unsigned short address);  // vcs/vcs.cpp
