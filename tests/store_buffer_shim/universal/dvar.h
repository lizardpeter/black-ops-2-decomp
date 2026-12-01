#pragma once
enum dvarType_t {DVAR_TYPE_BOOL=1,DVAR_TYPE_FLOAT=2,DVAR_TYPE_INT=6,DVAR_TYPE_ENUM=7,DVAR_TYPE_STRING=8};
struct dvar_t {
    unsigned char pad0[0x18];
    int type;
    int flags;
    union {bool enabled;int integer;float value;const char *string;unsigned char raw[16];} current;
};
bool Dvar_GetBool(const dvar_t *dvar);
int Dvar_GetInt(const dvar_t *dvar);
float Dvar_GetFloat(const dvar_t *dvar);
