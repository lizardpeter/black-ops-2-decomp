#pragma once
enum dvarType_t {
    DVAR_TYPE_INVALID=0,
    DVAR_TYPE_BOOL=1,
    DVAR_TYPE_FLOAT=2,
    DVAR_TYPE_FLOAT_2=3,
    DVAR_TYPE_FLOAT_3=4,
    DVAR_TYPE_FLOAT_4=5,
    DVAR_TYPE_INT=6,
    DVAR_TYPE_ENUM=7,
    DVAR_TYPE_STRING=8,
    DVAR_TYPE_COLOR=9
};
union DvarValue {
    bool enabled;
    int integer;
    unsigned int unsignedInt;
    float value;
    float vector[4];
    const char *string;
    unsigned char color[4];
    unsigned char raw[16];
};
union DvarLimits {
    struct {
        int stringCount;
        const char **strings;
    } enumeration;
    struct {
        int min;
        int max;
    } integer;
    struct {
        float min;
        float max;
    } value;
};
struct dvar_t {
    const char *name;
    const char *description;
    int hash;
    unsigned int flags;
    int type;
    bool modified;
    DvarValue current;
    DvarValue latched;
    DvarValue reset;
    DvarLimits domain;
    dvar_t *hashNext;
};
enum DvarSetSource {
    DVAR_SOURCE_INTERNAL=0,
    DVAR_SOURCE_EXTERNAL=1,
    DVAR_SOURCE_SCRIPT=2,
    DVAR_SOURCE_DEVGUI=3
};
bool Dvar_GetBool(const dvar_t *dvar);
int Dvar_GetInt(const dvar_t *dvar);
float Dvar_GetFloat(const dvar_t *dvar);
int Dvar_ValuesEqual(dvarType_t type,DvarValue val0,DvarValue val1);
void Dvar_SetBoolFromSource(const dvar_t *dvar,bool value,DvarSetSource source);
dvar_t *Dvar_FindMalleableVar(const char *dvarName);
void Dvar_SetIntFromSource(const dvar_t *dvar,int value,DvarSetSource source);
void Dvar_SetFloatFromSource(const dvar_t *dvar,float value,DvarSetSource source);
void Dvar_SetBool(const dvar_t *dvar,bool value);
void Dvar_SetInt(const dvar_t *dvar,int value);
void Dvar_SetVariant(dvar_t *dvar,DvarValue value,DvarSetSource source);
void Dvar_StringToColor(const char *string,unsigned char *color);

// qcommon/threads_interlock.h's read/write lock (include/universal/dvar.h): Windows' 32-bit longs as int here
struct FastCriticalSection
{
	volatile int readCount;
	volatile int writeCount;
};
