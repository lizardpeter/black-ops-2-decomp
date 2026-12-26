// ui/ui_main.h: arguments substituted into a localized menu string.
#pragma once
#ifdef T6_STORE
struct ConversionArguments
{
	int argCount;
	const char *args[9];
};
static_assert(sizeof(ConversionArguments) == 0x50, "ConversionArguments (x64)");
#endif
