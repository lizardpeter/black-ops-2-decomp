// Exercise the optional means of death with an absent, undefined or supplied fifth argument.
#include "game_mp_script_probe.h"

void GScr_GlassRadiusDamage();

enum meansOfDeath_t : int;
static int supplied;
struct Call
{
	vec3_t origin;
	float radius;
	float angle;
	vec3_t *direction;
	float inner;
	float outer;
	int mod;
	int index;
	unsigned long long reads;
};
static Call call, expected;

meansOfDeath_t G_MeansOfDeathFromScriptParam(int index)
{
	call.index = index;
	return static_cast<meansOfDeath_t>(supplied);
}
void GlassSv_RadiusDamage(const vec3_t &origin, float radius, float angle, vec3_t *direction,
                          float inner, float outer, int mod)
{
	call.origin = origin;
	call.radius = radius;
	call.angle = angle;
	call.direction = direction;
	call.inner = inner;
	call.outer = outer;
	call.mod = mod;
	call.reads = result.reads;
}
extern "C" MS meansOfDeath_t Means(int index) { return G_MeansOfDeathFromScriptParam(index); }
extern "C" MS void Damage(const vec3_t &origin, float radius, float angle, vec3_t *direction,
                           float inner, float outer, int mod)
{
	GlassSv_RadiusDamage(origin, radius, angle, direction, inner, outer, mod);
}

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	for (int seed = 0; seed < 168; ++seed)
	{
		args.vector = {{2.5f, -9.125f, seed * 7.0f}};
		args.numbers[1] = seed * 4.9f;
		args.numbers[2] = seed * 0.25f - 12;
		args.numbers[3] = seed * -0.3f;
		supplied = seed % 21;
		for (int pass = 0; pass < 2; ++pass)
		{
			auto &vm = *Context(pass ? nullptr : image, offsets).vm;
			vm.top = vm.stack + 4;
			vm.stack[0].type = seed & 1 ? VAR_STRING : VAR_UNDEFINED;
			vm.outparamcount = 4 + (seed / 2) % 4;
			result = {};
			memset(&call, 0, sizeof(call));
			if (pass)
			{
				GScr_GlassRadiusDamage();
				if (memcmp(&call, &expected, sizeof(call)))
					return 1000 + seed;
			}
			else
			{
				reinterpret_cast<void (MS *)()>(image + rvas[0])();
				memcpy(&expected, &call, sizeof(call));
			}
		}
	}
	return 0;
}
