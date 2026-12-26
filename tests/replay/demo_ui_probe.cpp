#include "demo/demo.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cstdint>

#define MS __attribute__((ms_abi))
demoMain demo;
int I_stricmp(const char *a, const char *b) { return strcasecmp(a, b); }
static demoPlayback playback;
static char result[128];
static char translated[128];

char *va(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	vsnprintf(result, sizeof(result), format, args);
	va_end(args);
	return result;
}

const char *UI_SafeTranslateString(const char *key)
{
	snprintf(translated, sizeof(translated), "translated %s", key);
	return translated;
}

void UI_SecondsAsTimeDisplay(int seconds, char *buffer, int size)
{
	snprintf(buffer, size, "seconds %d size %d", seconds, size);
}

float Demo_GetHighlightReelStarsForPriority(int score)
{
	return score * 0.123f;
}

extern "C" MS const char *Translate(const char *key) { return UI_SafeTranslateString(key); }
extern "C" MS void Seconds(int n, char *buf, int size) { UI_SecondsAsTimeDisplay(n, buf, size); }
extern "C" MS float Stars(int n) { return Demo_GetHighlightReelStarsForPriority(n); }
extern "C" MS int ClockFormat(char *buffer, const char *format, int minutes, int seconds)
{
	return snprintf(buffer, 64, format, minutes, seconds);
}

// Windows duplicates the double in the second integer argument register for variadic calls.
extern "C" MS char *Format(const char *format, uintptr_t arg)
{
	if (!strcmp(format, "%s"))
		return va(format, (const char *)arg);
	if (!strcmp(format, "%d"))
		return va(format, (int)arg);
	double stars;
	memcpy(&stars, &arg, sizeof(stars));
	return va(format, stars);
}

extern "C" const char *Query(demoMain *original, uintptr_t fn, int count, int index, const char *key, int duration)
{
	demoMain &state = original ? *original : demo;
	state.playbackInited = count >= 0;
	state.playback = state.playbackInited ? &playback : nullptr;
	playback.segmentCount = count;
	for (int i = 0; i < 20; ++i)
	{
		auto &segment = playback.segments[i];
		snprintf(segment.name, sizeof(segment.name), "segment %d", i);
		segment.duration = int(unsigned(duration) + i * 1001);
		segment.highlightReelPriority = i * 37 - 10;
		segment.transition = i % 2;
	}
	using Get = char *(MS *)(int, const char *);
	char *s = fn ? Get(fn)(index, key) : Demo_GetSegmentInformation(index, key);
	if (s == playback.segments[index].name)
		return "name by reference";
	return s;
}
