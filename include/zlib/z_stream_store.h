// zlib 1.2.3, as compiled into the Store applications (Windows x64).
#pragma once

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
static_assert(__builtin_offsetof(z_stream_s,next_out)==0x10 && __builtin_offsetof(z_stream_s,state)==0x28 && __builtin_offsetof(z_stream_s,zalloc)==0x30
    && __builtin_offsetof(z_stream_s,opaque)==0x40 && sizeof(z_stream_s)==0x58,"Store z_stream_s");
