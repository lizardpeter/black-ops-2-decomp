// The C library functions the console's drawing calls that the Store build doesn't import: the Store's
// VS2019 code inlined them where it used them, so they're built here on the CRT the Store does import (P0026).
// - sprintf: MSVC's own inline sprintf: __stdio_common_vsprintf with the module's printf options
//   (__local_stdio_printf_options) and the legacy null termination option. The exe's copy (1400B0350) is replaced by
//   this one too, so it must be the same.
// - vsnprintf: C99's, __stdio_common_vsprintf with the module's options and the standard snprintf behavior option.
// - ceil: -floor(-x), on the Store's floor (exact for every double, infinities and NaNs included).
// Store build only.
#ifdef T6_STORE
#include <stdarg.h>
#include <stddef.h>

extern "C" int __stdio_common_vsprintf(unsigned long long options, char *buffer, size_t bufferCount,
                                       const char *format, void *locale, va_list argList);
extern "C" double floor(double x);
extern "C" unsigned long long *__local_stdio_printf_options();  // the exe's (MP 1400B02D0, ZM 1400B0220)

#define CRT_PRINTF_LEGACY_VSPRINTF_NULL_TERMINATION 1ULL

extern "C" int sprintf(char *buffer, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	const unsigned long long options = *__local_stdio_printf_options() | CRT_PRINTF_LEGACY_VSPRINTF_NULL_TERMINATION;
	const int result = __stdio_common_vsprintf(options, buffer, (size_t)-1, format, nullptr, args);
	va_end(args);
	return result < 0 ? -1 : result;
}

#define CRT_PRINTF_STANDARD_SNPRINTF_BEHAVIOR 2ULL

extern "C" int vsnprintf(char *buffer, size_t bufferCount, const char *format, va_list args)
{
	const unsigned long long options = *__local_stdio_printf_options() | CRT_PRINTF_STANDARD_SNPRINTF_BEHAVIOR;
	const int result = __stdio_common_vsprintf(options, buffer, bufferCount, format, nullptr, args);
	return result < 0 ? -1 : result;
}

extern "C" double ceil(double x)
{
	return -floor(-x);
}
#endif
