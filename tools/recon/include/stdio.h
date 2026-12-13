// VC100 (VS2010) <stdio.h>, as far as the reconstruction needs it.
//
// Build environment, not game source. The functions resolve to the original binary's CRT through the hybrid link.
// On x64 (the Store build, linked against the UCRT) _vsnprintf is a header inline over __stdio_common_vsprintf, as
// the UCRT's <stdio.h> defines it: the Store exe has no copy of its own to link to (its va inlines it), so the
// reconstruction compiles the same inline. Its options come from the exe's one __local_stdio_printf_options
// (1400B02D0, noinline in the UCRT), which the CRT's startup sets up, and __stdio_common_vsprintf is the exe's import.
#pragma once

#include <stdarg.h>

typedef __SIZE_TYPE__ size_t;

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _iobuf FILE;

#ifdef __x86_64__
unsigned long long *__local_stdio_printf_options(void);
int __stdio_common_vsprintf(unsigned long long options, char *buffer, size_t bufferCount, const char *format,
	void *locale, va_list argList);

// _CRT_INTERNAL_PRINTF_LEGACY_VSPRINTF_NULL_TERMINATION: _vsnprintf's own behaviour (no terminator when the text fills
// the buffer, -1 when it doesn't fit)
static inline int _vsnprintf(char *buffer, size_t count, const char *format, va_list argptr)
{
	const int result = __stdio_common_vsprintf(*__local_stdio_printf_options() | 1, buffer, count, format, 0, argptr);
	return result < 0 ? -1 : result;
}
#else
int _vsnprintf(char *buffer, size_t count, const char *format, va_list argptr);
#endif
int sprintf(char *buffer, const char *format, ...);
FILE *fopen(const char *filename, const char *mode);
size_t fwrite(const void *buffer, size_t size, size_t count, FILE *stream);
int fclose(FILE *stream);

#ifdef __cplusplus
}
#endif
