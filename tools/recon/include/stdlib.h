// VC100 (VS2010) <stdlib.h>, as far as the reconstruction needs it.
//
// Build environment, not game source. The functions resolve to the original binary's CRT through the hybrid link.
#pragma once

#ifdef __cplusplus
extern "C" {
#else
typedef __WCHAR_TYPE__ wchar_t;  // a keyword in C++
#endif

int atoi(const char *str);
int rand(void);
double atof(const char *str);
__int64 _atoi64(const char *str);
void *malloc(__SIZE_TYPE__ size);
void *calloc(__SIZE_TYPE__ count, __SIZE_TYPE__ size);
void *realloc(void *ptr, __SIZE_TYPE__ size);
void free(void *ptr);
__SIZE_TYPE__ wcstombs(char *dest, const wchar_t *src, __SIZE_TYPE__ count);
void qsort(void *base, __SIZE_TYPE__ count, __SIZE_TYPE__ size, int (*compare)(const void *, const void *));

#ifdef __cplusplus
}
#endif
