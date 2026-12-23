// bgame/bg_misc.cpp (CoDMPServer_PC: bg_misc.obj), Store builds.
#ifdef T6_STORE

#include "bgame/bg_public.h"
#include "universal/dvar.h"

const char *Com_LoadRawTextFile(const char *fullpath);
int Com_LoadDvarsFromBufferOptional(const char **dvarnames, bool *isOptional, unsigned int numDvars, const char *buffer,
                                    const char *filename);

// 010B4E90's table: what a .shock file may set
static const char *const bgShockDvarNames[32] = {
	"bg_shock_screenType", "bg_shock_screenBlurBlendTime", "bg_shock_screenBlurBlendFadeTime",
	"bg_shock_screenFlashWhiteFadeTime", "bg_shock_screenFlashShotFadeTime", "bg_shock_viewKickPeriod",
	"bg_shock_viewKickRadius", "bg_shock_viewKickFadeTime", "bg_shock_soundLoop", "bg_shock_soundLoopSilent",
	"bg_shock_soundEnd", "bg_shock_soundEndAbort", "bg_shock_sound", "bg_shock_soundFadeInTime",
	"bg_shock_soundFadeOutTime", "bg_shock_soundLoopFadeTime", "bg_shock_soundLoopEndDelay", "bg_shock_soundRoomType",
	"bg_shock_soundDryLevel", "bg_shock_soundWetLevel", "bg_shock_soundModEndDelay", "bg_shock_soundSnapshot",
	"bg_shock_lookControl", "bg_shock_lookControl_maxpitchspeed", "bg_shock_lookControl_maxyawspeed",
	"bg_shock_lookControl_mousesensitivityscale", "bg_shock_lookControl_fadeTime", "bg_shock_movement",
	"bg_shock_animation", "bg_shock_visionset_name", "bg_shock_visionset_inTime", "bg_shock_visionset_outTime",
};

// 0093D8A0  bg_misc.cpp:2909 (140621E40): a HUD element's colour while it fades
void BG_LerpHudColors(const hudelem_s *elem, int time, hudelem_color_t *toColor)
{
	const int fadeTime = elem->fadeTime;
	int elapsed = time - elem->fadeStartTime;
	if (fadeTime <= 0 || elapsed >= fadeTime)
	{
		*toColor = elem->color;
		return;
	}
	if (elapsed < 0)
		elapsed = 0;
	const float lerp = (float)elapsed / (float)fadeTime;
	toColor->r = (unsigned char)(int)((float)(elem->color.r - elem->fromColor.r) * lerp + (float)elem->fromColor.r);
	toColor->g = (unsigned char)(int)((float)(elem->color.g - elem->fromColor.g) * lerp + (float)elem->fromColor.g);
	toColor->b = (unsigned char)(int)((float)(elem->color.b - elem->fromColor.b) * lerp + (float)elem->fromColor.b);
	toColor->a = (unsigned char)(int)((float)(elem->color.a - elem->fromColor.a) * lerp + (float)elem->fromColor.a);
}

// 0093D9E0  bg_misc.cpp:2935 (140621F30): reads a shellshock's settings, or the default ones. The server says so when
// a file is missing.
int BG_LoadShellShockDvars(const char *name)
{
	char fullpath[64];
	Com_sprintf(fullpath, sizeof(fullpath), "shock/%s.shock", name);
	const char *buffer = Com_LoadRawTextFile(fullpath);
	if (!buffer)
	{
		buffer = Com_LoadRawTextFile("shock/default.shock");
		if (!buffer)
			return 0;
	}
	const char *bg_shock_dvar_names[32];  // the server's is static
	for (int i = 0; i < 32; ++i)
		bg_shock_dvar_names[i] = bgShockDvarNames[i];
	return Com_LoadDvarsFromBufferOptional(bg_shock_dvar_names, nullptr, 32, buffer, fullpath);
}
#endif
