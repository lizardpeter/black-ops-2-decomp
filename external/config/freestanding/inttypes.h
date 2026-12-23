/* clang's own needs the system's, which the freestanding build has none of */
#pragma once
#include <stdint.h>
#define PRId64 "lld"
#define PRIu64 "llu"
#define PRIx64 "llx"
