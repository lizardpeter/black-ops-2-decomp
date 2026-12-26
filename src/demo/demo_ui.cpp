// demo/demo_ui.cpp (server 009209B0, line 1135). Store inlines Demo_GetDuration and Demo_GetSegmentTransition.
#define T6_SOURCE "demo/demo_ui.cpp"
#ifdef T6_STORE
#include "demo/demo.h"
#include "ui/ui.h"
#include <stdio.h>

void UI_SecondsAsTimeDisplay(int seconds, char *buffer, int size);
float Demo_GetHighlightReelStarsForPriority(int priority);

static const char *const demo_transition_enum_string[] = {"MENU_DEMO_TRANSITION_CUT", "MENU_DEMO_TRANSITION_FADE"};

static char *Demo_GetDuration(char *buffer, int duration)
{
	sprintf(buffer, "%02i:%02i", duration / 60000, duration % 60000 / 1000);
	return va("%s", buffer);
}

// MP 1405F7530, ZM 1405F7430
char *Demo_GetSegmentInformation(int index, const char *what)
{
	char buffer[64] = {};
	if (!demo.playbackInited || !what)
		return const_cast<char *>("");

	// B0875: neither the segment index nor the transition is range checked.
	demoPlayback *playback = demo.playback;
	if (!I_stricmp(what, "name"))
		return playback->segments[index].name;
	if (!I_stricmp(what, "duration"))
		return va("%d", playback->segments[index].duration);
	if (!I_stricmp(what, "durationTimeDisplay"))
		return Demo_GetDuration(buffer, playback->segments[index].duration);
	if (!I_stricmp(what, "durationLocString"))
	{
		UI_SecondsAsTimeDisplay(playback->segments[index].duration / 1000, buffer, sizeof(buffer));
		return va("%s", buffer);
	}
	if (!I_stricmp(what, "transition"))
	{
		const char *key = index == playback->segmentCount - 1 ? "MENU_NONE"
			: demo_transition_enum_string[playback->segments[index].transition];
		return va("%s", UI_SafeTranslateString(key));
	}
	if (!I_stricmp(what, "transitionValue"))
		return va("%d", playback->segments[index].transition);

	const bool display = !I_stricmp(what, "totalClipDurationTimeDisplay");
	if (display || !I_stricmp(what, "totalClipDuration"))
	{
		unsigned int total = 0;
		for (int i = 0; i < playback->segmentCount; ++i)
			total += playback->segments[i].duration;
		return display ? Demo_GetDuration(buffer, (int)total) : va("%d", (int)total);
	}
	if (!I_stricmp(what, "score"))
		return va("%d", playback->segments[index].highlightReelPriority);
	if (!I_stricmp(what, "stars"))
		return va("%0.1f", Demo_GetHighlightReelStarsForPriority(playback->segments[index].highlightReelPriority));
	return const_cast<char *>("");
}
#endif
