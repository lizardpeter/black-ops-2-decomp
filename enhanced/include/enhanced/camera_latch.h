// enhanced/include/enhanced/camera_latch.h: the late latch's arithmetic (P0165; docs/late-latch.md): what turning the
// camera by the mouse counts that arrived after a frame read the mouse does to the frame's matrices.
//
// The turn is about the eye, so it is a matrix on clip space alone: a point's clip position with the turned camera is
// its clip position with the frame's camera times `clip`, whatever world or view-projection matrix it came from. The
// vertex shaders apply it as they read a matrix that ends in clip space (enhanced/gfx_vk/dxbc_spirv.cpp).
//
// The same arithmetic is in tools/shaders/camera_latch.comp, which the GPU runs (tests/vulkan/test_device.py compares
// the two). Sines and cosines are series, exact to the last bits of a float over the turns allowed (CAMERA_LATCH_MAX_TURN),
// because Vulkan lets a GPU's own be wrong by half a thousandth.
//
// Freestanding: no C library.
#pragma once

struct CameraLatchParams  // std430 in camera_latch.comp
{
	int baseX, baseY;            // the mouse's running totals the frame's view already has (IN_RawMouseTotals' low 32 bits)
	float yawPerCount;           // radians to the left a count to the right turns (negative)
	float pitchPerCount;         // radians down a count toward the player turns
	float up[3];                 // the world's up in view space (right, up, forward)
	float maxTurn;               // the most either angle turns (radians): what the culling allowed for
	float minPitch, maxPitch;    // how far the view may still turn up (negative) and down before the game's limit
	float scaleX, scaleY;        // the projection's 1 / tan(half the field of view)
	int fallbackX, fallbackY;    // the totals when the frame was submitted, for a GPU that reads a torn record
	unsigned pad[2];
};
static_assert(sizeof(CameraLatchParams) == 64, "camera_latch.comp Params");

struct CameraLatchMatrices  // std140 in the vertex shaders
{
	float clip[4][4];         // column j of the matrix after the clip position (a row vector): clip'[j] = dot(clip, clip[j])
	float inverseClip[4][4];  // row k of its inverse, for a matrix that starts from clip space
};
static_assert(sizeof(CameraLatchMatrices) == 128, "dxbc_spirv.cpp's camera block");

// The mouse's totals as the GPU reads them: one 16-byte store, checked, so half of one is never used.
struct alignas(16) CameraLatchLive  // (the store wants the alignment)
{
	int x, y;
	unsigned sequence, check;
};
static_assert(sizeof(CameraLatchLive) == 16, "camera_latch.comp Live");

constexpr unsigned CAMERA_LATCH_CHECK = 0x9E3779B9u;
constexpr float CAMERA_LATCH_MAX_TURN = 0.21f;  // 12 degrees

inline unsigned CameraLatch_Check(int x, int y, unsigned sequence)
{
	const unsigned uy = static_cast<unsigned>(y);
	return static_cast<unsigned>(x) ^ (uy << 16 | uy >> 16) ^ sequence ^ CAMERA_LATCH_CHECK;
}

inline float CameraLatch_Clamp(float v, float low, float high)
{
	return v < low ? low : v > high ? high : v;
}

inline void CameraLatch_SinCos(float a, float *s, float *c)
{
	const float q = a * a;
	*s = a * (1.0f - q * (1.0f / 6.0f - q * (1.0f / 120.0f - q * (1.0f / 5040.0f))));
	*c = 1.0f - q * (0.5f - q * (1.0f / 24.0f - q * (1.0f / 720.0f)));
}

// The two angles for the mouse's totals: yaw to the left, pitch down.
inline void CameraLatch_Turn(const CameraLatchParams &p, int x, int y, float *yaw, float *pitch)
{
	const int dx = static_cast<int>(static_cast<unsigned>(x) - static_cast<unsigned>(p.baseX));
	const int dy = static_cast<int>(static_cast<unsigned>(y) - static_cast<unsigned>(p.baseY));
	*yaw = CameraLatch_Clamp(static_cast<float>(dx) * p.yawPerCount, -p.maxTurn, p.maxTurn);
	*pitch = CameraLatch_Clamp(CameraLatch_Clamp(static_cast<float>(dy) * p.pitchPerCount, -p.maxTurn, p.maxTurn), p.minPitch, p.maxPitch);
}

// The turned camera's right, up and forward (columns j) in the frame's view space (rows i): pitch about its right, then
// yaw about the world's up. View space is left-handed, so the cross product's sign is the world's reversed.
inline void CameraLatch_Rotation(const float up[3], float yaw, float pitch, float r[3][3])
{
	float sy, cy, sp, cp;
	CameraLatch_SinCos(yaw, &sy, &cy);
	CameraLatch_SinCos(pitch, &sp, &cp);
	const float turned[3][3] = {{1.0f, 0.0f, 0.0f}, {0.0f, cp, sp}, {0.0f, -sp, cp}};
	for (int j = 0; j < 3; ++j)
	{
		const float *q = turned[j];
		const float along = (up[0] * q[0] + up[1] * q[1] + up[2] * q[2]) * (1.0f - cy);
		r[0][j] = q[0] * cy - (up[1] * q[2] - up[2] * q[1]) * sy + up[0] * along;
		r[1][j] = q[1] * cy - (up[2] * q[0] - up[0] * q[2]) * sy + up[1] * along;
		r[2][j] = q[2] * cy - (up[0] * q[1] - up[1] * q[0]) * sy + up[2] * along;
	}
}

inline void CameraLatch_Identity(CameraLatchMatrices *out)
{
	for (int i = 0; i < 4; ++i)
		for (int j = 0; j < 4; ++j)
			out->clip[i][j] = out->inverseClip[i][j] = i == j ? 1.0f : 0.0f;
}

// The projection is the game's (R_SetViewParmsForScene): x and y scaled, w the depth, z a constant. A turn then leaves
// clip z as it is.
inline void CameraLatch_Matrices(const CameraLatchParams &p, int x, int y, CameraLatchMatrices *out)
{
	float yaw, pitch, r[3][3];
	CameraLatch_Turn(p, x, y, &yaw, &pitch);
	CameraLatch_Rotation(p.up, yaw, pitch, r);
	const float sx = p.scaleX, sy = p.scaleY;
	const float clip[4][4] = {
		{r[0][0], r[1][0] * (sx / sy), 0.0f, r[2][0] * sx},
		{r[0][1] * (sy / sx), r[1][1], 0.0f, r[2][1] * sy},
		{0.0f, 0.0f, 1.0f, 0.0f},
		{r[0][2] / sx, r[1][2] / sy, 0.0f, r[2][2]},
	};
	const float inverseClip[4][4] = {
		{r[0][0], r[1][0] * (sy / sx), 0.0f, r[2][0] / sx},
		{r[0][1] * (sx / sy), r[1][1], 0.0f, r[2][1] / sy},
		{0.0f, 0.0f, 1.0f, 0.0f},
		{r[0][2] * sx, r[1][2] * sy, 0.0f, r[2][2]},
	};
	for (int i = 0; i < 4; ++i)
		for (int j = 0; j < 4; ++j)
		{
			out->clip[i][j] = clip[i][j];
			out->inverseClip[i][j] = inverseClip[i][j];
		}
}

// The four rows of a matrix a shader takes dot products with, turned: of one that ends in clip space (row j gives clip j)
// or, `fromClip`, of one that starts there. For a renderer that turns what the shaders read (enhanced/gfx_dx12/dx_latch.cpp).
inline void CameraLatch_TurnRows(const CameraLatchMatrices &turn, bool fromClip, const float rows[4][4], float out[4][4])
{
	for (int j = 0; j < 4; ++j)
		for (int c = 0; c < 4; ++c)
		{
			float sum = 0.0f;
			for (int k = 0; k < 4; ++k)
				sum += fromClip ? turn.inverseClip[c][k] * rows[j][k] : turn.clip[j][k] * rows[k][c];
			out[j][c] = sum;
		}
}

// The projection scales a culling frustum needs to hold every view the latch can turn to (at most p.maxTurn each way):
// the corners of the turned views, seen from the frame's.
inline void CameraLatch_WidenedScales(const CameraLatchParams &p, float *scaleX, float *scaleY)
{
	float tanX = 1.0f / p.scaleX, tanY = 1.0f / p.scaleY;
	for (int turn = 0; turn < 9; ++turn)
	{
		float r[3][3];
		CameraLatch_Rotation(p.up, static_cast<float>(turn % 3 - 1) * p.maxTurn, static_cast<float>(turn / 3 - 1) * p.maxTurn, r);
		for (int corner = 0; corner < 4; ++corner)
		{
			const float x = (corner & 1 ? 1.0f : -1.0f) / p.scaleX, y = (corner & 2 ? 1.0f : -1.0f) / p.scaleY;
			const float vx = x * r[0][0] + y * r[0][1] + r[0][2];
			const float vy = x * r[1][0] + y * r[1][1] + r[1][2];
			float vz = x * r[2][0] + y * r[2][1] + r[2][2];
			if (vz < 0.05f)
				vz = 0.05f;
			const float ax = (vx < 0.0f ? -vx : vx) / vz, ay = (vy < 0.0f ? -vy : vy) / vz;
			tanX = ax > tanX ? ax : tanX;
			tanY = ay > tanY ? ay : tanY;
		}
	}
	*scaleX = 1.0f / (tanX * 1.01f);
	*scaleY = 1.0f / (tanY * 1.01f);
}

// ---- the game's side (enhanced/client/camera_latch.cpp) ----------------------------------------------------------------

enum CameraLatchMode : unsigned
{
	CAMERA_LATCH_OFF = 0,
	CAMERA_LATCH_CPU = 1,  // the camera turned as the frame is submitted
	CAMERA_LATCH_GPU = 2,  // the camera turned by the GPU as it reaches the frame's view
};

struct GfxViewParms;
struct GfxBackEndData;

// Main thread, once per CL_MouseMove that took the frame's counts. `follows`: the mouse alone turns the view, by
// yawPerCount and pitchPerCount radians a count; `turn`: the most either angle turned this frame (radians).
void CameraLatch_MouseTurned(bool follows, float yawPerCount, float pitchPerCount, float turn);
// How a scene's view parms say what their camera is: the CameraLatchMode behind a tag, in the end of GfxViewParms the
// game doesn't use. The marks go wherever the engine copies the view parms.
constexpr unsigned CAMERA_LATCH_TAG = 0x4843544Cu;  // "LTCH"
template <class ViewParms> inline void CameraLatch_Mark(ViewParms *viewParms, unsigned mode)
{
	const unsigned mark[2] = {CAMERA_LATCH_TAG, mode};
	static_assert(sizeof(viewParms->pad) >= sizeof(mark), "GfxViewParms' unused end");
	__builtin_memcpy(viewParms->pad, mark, sizeof(mark));
}
template <class ViewParms> inline unsigned CameraLatch_Marked(const ViewParms *viewParms)
{
	unsigned mark[2];
	__builtin_memcpy(mark, viewParms->pad, sizeof(mark));
	return mark[0] == CAMERA_LATCH_TAG && mark[1] <= CAMERA_LATCH_GPU ? mark[1] : static_cast<unsigned>(CAMERA_LATCH_OFF);
}

// Main thread, a frame that left its counts for the next one: the view it draws has the last frame's.
void CameraLatch_MouseHeld();

// Main thread, before a scene is culled: decides whether and how the scene's camera is latched, marks its view parms and gives the view to cull with, wide enough for the latest turn.
const GfxViewParms *CameraLatch_BeginScene(GfxViewParms *viewParms);

// Render thread: the marked view's parameters, and the mouse's totals now.
const CameraLatchParams *CameraLatch_SceneParams(const GfxBackEndData *data);
void CameraLatch_MouseNow(int *x, int *y);

// The renderer's record for the GPU to read, written on every mouse report from now on; null takes it back (and returns
// once no write is under way).
void CameraLatch_SetLive(CameraLatchLive *record);
// The raw input thread, after a report was added to the totals.
void CameraLatch_MouseReported(int x, int y);
