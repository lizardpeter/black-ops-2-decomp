/* the freestanding build's, and what the exe does not import */
#pragma once
#include_next <math.h>
static inline double t6_round(double x)
{
    return x < 0 ? -floor(0.5 - x) : floor(x + 0.5);
}
#define round t6_round
#define fabs __builtin_fabs
