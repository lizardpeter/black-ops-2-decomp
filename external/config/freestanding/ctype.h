#pragma once
#define isdigit(c) ((unsigned)(c) - 48 < 10)
#define isalpha(c) (((unsigned)(c) | 32) - 97 < 26)
