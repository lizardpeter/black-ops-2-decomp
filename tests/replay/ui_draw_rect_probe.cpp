#include "universal/q_shared.h"
#include "ui/ui.h"
#include "gfx_d3d/r_draw_commands_store.h"
#include <cstring>
#define MS __attribute__((ms_abi))

using Border = void(const ScreenPlacement *, float, float, float, float, int, int, float, const vec4_t &);
Border UI_DrawSides, UI_DrawTopBottom, UI_DrawRect;
void UI_DrawHighlightRect(const ScreenPlacement *, float, float, float, float, int, int, float,
                          const vec4_t &, const vec4_t &);

sharedUiInfo_t sharedUiInfo;
struct Draw
{
	const ScreenPlacement *screen;
	int horizontal, vertical;
	float data[8], scale;
	int reserved;
	const vec4_t *color;
	Material *material;
};
struct Trace
{
	int used;
	Draw commands[6];
};
static Trace trace;

// The Store callers keep size in xmm5 across both drawing callees. Avoid using it in these hooks.
extern "C" __attribute__((optnone)) void MS Stretch(const ScreenPlacement *s, float x, float y, float w, float h, int ha, int va, float s0,
                           float t0, float s1, float t1, const vec4_t &c, Material *m)
{
	Draw &d = trace.commands[trace.used++];
	d.screen = s;
	d.horizontal = ha;
	d.vertical = va;
	d.data[0] = x;
	d.data[1] = y;
	d.data[2] = w;
	d.data[3] = h;
	d.data[4] = s0;
	d.data[5] = t0;
	d.data[6] = s1;
	d.data[7] = t1;
	d.color = &c;
	d.material = m;
}
void CL_DrawStretchPicInternal(const ScreenPlacement *s, float x, float y, float w, float h, int ha, int va, float s0,
                               float t0, float s1, float t1, const vec4_t &c, Material *m)
{
	Stretch(s, x, y, w, h, ha, va, s0, t0, s1, t1, c, m);
}
extern "C" void MS Place(const ScreenPlacement *s, float *x, float *y, float *w, float *h, int ha, int va)
{
	trace.commands[trace.used++] = {s, ha, va, {*x, *y, *w, *h}, 0, 0, nullptr, nullptr};
	*x = *x * 1.25f + ha;
	*y = *y * 1.75f + va;
	*w *= 1.25f;
	*h *= 1.75f;
}
void ScrPlace_ApplyRect(const ScreenPlacement *s, float *x, float *y, float *w, float *h, int ha, int va)
{
	Place(s, x, y, w, h, ha, va);
}
extern "C" __attribute__((optnone)) void MS Quad(const vec2_t *verts, float scale, const vec4_t &c, Material *m)
{
	Draw &d = trace.commands[trace.used++];
	d.scale = scale;
	d.color = &c;
	d.material = m;
	for (int i = 0; i < 4; ++i)
	{
		d.data[i * 2] = verts[i].x;
		d.data[i * 2 + 1] = verts[i].y;
	}
}
void R_AddCmdDrawQuadPicWInternal(const vec2_t *v, float scale, const vec4_t &c, Material *m)
{
	Quad(v, scale, c, m);
}

extern "C" int CheckBorder(void *original, Material **white, unsigned op, unsigned seed)
{
	unsigned rng = seed;
	auto next = [&]() { rng = rng * 1664525u + 1013904223u; return rng >> 8; };
	auto value = [&]() { return (int(next()) - 0x800000) / 7301.0f; };
	float x = value(), y = value(), w = value(), h = value(), size = seed % 11 ? value() / 50.0f : 0;
	int ha = next() % 8, va = next() % 8;
	vec4_t color = {}, shadow = {};
	ScreenPlacement screen = {};
	*white = sharedUiInfo.assets.whiteMaterial = reinterpret_cast<Material *>(&screen);
	trace = {};
	if (op == 3)
		((void (MS *)(const ScreenPlacement *, float, float, float, float, int, int, float, const vec4_t &,
		              const vec4_t &))original)(&screen, x, y, w, h, ha, va, size, color, shadow);
	else
		((void (MS *)(const ScreenPlacement *, float, float, float, float, int, int, float,
		              const vec4_t &))original)(&screen, x, y, w, h, ha, va, size, color);
	const auto expected = trace;
	trace = {};
	Border *handlers[] = {UI_DrawSides, UI_DrawTopBottom, UI_DrawRect};
	if (op == 3)
		UI_DrawHighlightRect(&screen, x, y, w, h, ha, va, size, color, shadow);
	else
		handlers[op](&screen, x, y, w, h, ha, va, size, color);
	return std::memcmp(&expected, &trace, sizeof(trace));
}
