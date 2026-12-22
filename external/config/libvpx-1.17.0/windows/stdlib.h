/* the freestanding build's, and what libvpx needs besides */
#pragma once
#include_next <stdlib.h>
#define abs(x) __builtin_abs(x)
long strtol(const char *text, char **end, int base);
unsigned long strtoul(const char *text, char **end, int base);
