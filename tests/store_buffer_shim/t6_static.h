// Host replay shim for tools/recon/include/t6_static.h: original globals and thread-locals as plain host ones
#pragma once
#define T6_STATIC static
#define T6_GLOBAL extern
#define T6_AT(...)
#define T6_INIT(...)
#define T6_THREAD thread_local
