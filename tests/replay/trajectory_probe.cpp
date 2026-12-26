// Exercise every trajectory type, including the unsupported ones that take the error path.
#include "game_mp/g_local_mp.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"
#include <cmath>
#include <cstdarg>
#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))
void BG_EvaluateTrajectory(const trajectory_t *tr, int atTime, vec3_t &result);
void BG_EvaluateTrajectoryDelta(const trajectory_t *tr, int atTime, vec3_t &result);
bool BG_ValidateOrigin(const vec3_t &pos, const vec3_t &center);

const dvar_t *bg_gravity, *bg_lowGravity, *bg_moonGravity;
static int error;

void Com_Error(errorParm_t code, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	int type = va_arg(args, int);
	va_end(args);
	int which = !strcmp(format, "\x15" "BG_EvaluateTrajectory: unknown trType: %i") ? 1
	          : !strcmp(format, "\x15" "BG_EvaluateTrajectoryDelta: unknown trType: %i") ? 2 : 0;
	error = code == ERR_DROP && which ? which * 256 + type : -1;
}

extern "C" void MS ErrorHook(errorParm_t code, const char *format, int type)
{
	Com_Error(code, format, type);
}
extern "C" float MS HostSin(float value) { return sinf(value); }
extern "C" float MS HostCos(float value) { return cosf(value); }
extern "C" double MS HostAtof(const char *value) { return atof(value); }

extern "C" int CheckTrajectory(unsigned char *image, const unsigned *rva, unsigned seed)
{
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	auto value = [&]() { return (float)(int(next() % 20001) - 10000) / 31.0f; };
	dvar_t vars[3] = {};
	const dvar_t **gravity[] = {&bg_gravity, &bg_lowGravity, &bg_moonGravity};
	for (int i = 0; i < 3; ++i)
	{
		dvar_t &var = vars[i];
		switch (next() % 4)
		{
		case 0: break;
		case 1: var.type = DVAR_TYPE_FLOAT; var.current.value = value(); break;
		case 2: var.type = DVAR_TYPE_INT; var.current.integer = next() % 1200; break;
		case 3: var.type = DVAR_TYPE_STRING; var.current.string = "-341.25"; break;
		}
		*gravity[i] = var.type == DVAR_TYPE_INVALID ? nullptr : &var;
		*reinterpret_cast<const dvar_t **>(image + rva[i + 3]) = *gravity[i];
	}

	trajectory_t tr = {};
	tr.trType = seed % 17;
	tr.trTime = next() % 100000;
	tr.trDuration = seed % 7 ? int(next() % 6000) - 100 : 0;
	int atTime = tr.trTime + int(next() % 8000) - 1000;
	if (!(seed % 11))
		atTime = tr.trTime + tr.trDuration;
	if (!(seed % 13))
		atTime = tr.trTime;
	for (int i = 0; i < 3; ++i)
	{
		tr.trBase[i] = value();
		tr.trDelta[i] = seed % 23 ? value() : 0.0f;
	}
	using Eval = void (MS *)(const trajectory_t *, int, vec3_t &);
	for (int i = 0; i < 2; ++i)
	{
		vec3_t original = tr.trBase, rebuilt = tr.trBase;
		error = 0;
		reinterpret_cast<Eval>(image + rva[i])(&tr, atTime, original);
		const int origError = error;
		error = 0;
		(i ? BG_EvaluateTrajectoryDelta : BG_EvaluateTrajectory)(&tr, atTime, rebuilt);
		if (error < 0 || error != origError || memcmp(&original, &rebuilt, sizeof(original)))
			return i + 1;
	}
	vec3_t pos = tr.trBase;
	const int axis = seed % 3;
	pos[axis] += (axis == 2 ? 65536.0f : 32768.0f) * (seed & 1 ? 1 : -1) + value() / 128.0f;
	if (!(seed % 31))
		pos[axis] = __builtin_nanf("");
	if (!(seed % 37))
		pos[axis] = 1e30f;
	using Validate = bool (MS *)(const vec3_t &, const vec3_t &);
	return reinterpret_cast<Validate>(image + rva[2])(pos, tr.trBase) == BG_ValidateOrigin(pos, tr.trBase) ? 0 : 3;
}
