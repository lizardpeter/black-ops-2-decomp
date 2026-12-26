// The late latch's arithmetic (enhanced/include/enhanced/camera_latch.h) against the game's own way to make a view:
// axes from angles (AngleVectors), the view matrix (MatrixForViewer), the projection (R_SetViewParmsForScene). For random views, turns and
// points, a clip position times `clip` has to be the clip position in the view made from the turned angles.
#include "enhanced/camera_latch.h"
#include "enhanced/frame_pacer.h"

#include <cmath>
#include <cstdio>
#include <random>
#include <algorithm>
#include <vector>

namespace {

struct View
{
	double axis[3][3];  // forward, left, up
	double sx, sy, zNear;
};

const double RAD = 3.14159265358979323846 / 180.0;

View MakeView(double pitch, double yaw, double sx, double sy)
{
	View v;
	const double sp = std::sin(pitch), cp = std::cos(pitch), sny = std::sin(yaw), cy = std::cos(yaw);
	const double forward[3] = {cp * cy, cp * sny, -sp}, left[3] = {-sny, cy, 0}, up[3] = {sp * cy, sp * sny, cp};
	for (int i = 0; i < 3; ++i)
	{
		v.axis[0][i] = forward[i];
		v.axis[1][i] = left[i];
		v.axis[2][i] = up[i];
	}
	v.sx = sx;
	v.sy = sy;
	v.zNear = 4.0;
	return v;
}

void Clip(const View &v, const double p[3], double out[4])
{
	double e[3] = {};
	for (int i = 0; i < 3; ++i)
	{
		e[0] -= v.axis[1][i] * p[i];
		e[1] += v.axis[2][i] * p[i];
		e[2] += v.axis[0][i] * p[i];
	}
	out[0] = e[0] * v.sx;
	out[1] = e[1] * v.sy;
	out[2] = v.zNear;
	out[3] = e[2];
}

int s_failed, s_checks;

void Check(bool ok, const char *what, double a = 0, double b = 0)
{
	++s_checks;
	if (!ok && ++s_failed <= 20)
		std::printf("FAIL %s (%.9g %.9g)\n", what, a, b);
}

CameraLatchParams Params(const View &v, double pitch)
{
	CameraLatchParams p = {};
	p.up[0] = static_cast<float>(-v.axis[1][2]);
	p.up[1] = static_cast<float>(v.axis[2][2]);
	p.up[2] = static_cast<float>(v.axis[0][2]);
	p.maxTurn = CAMERA_LATCH_MAX_TURN;
	p.minPitch = static_cast<float>(-85 * RAD - pitch);
	p.maxPitch = static_cast<float>(85 * RAD - pitch);
	p.scaleX = static_cast<float>(v.sx);
	p.scaleY = static_cast<float>(v.sy);
	return p;
}

void TestMatrices()
{
	std::mt19937 rng(161);
	std::uniform_real_distribution<double> unit(-1, 1);
	for (int i = 0; i < 20000; ++i)
	{
		const double pitch = unit(rng) * 84 * RAD, yaw = unit(rng) * 180 * RAD;
		const double sx = 1.0 / std::tan((30 + 30 * std::fabs(unit(rng))) * RAD), sy = sx * (1.2 + 0.8 * std::fabs(unit(rng)));
		const View view = MakeView(pitch, yaw, sx, sy);
		CameraLatchParams p = Params(view, pitch);
		p.baseX = static_cast<int>(rng());
		p.baseY = static_cast<int>(rng());
		p.yawPerCount = static_cast<float>(-0.0066 * 1.5 * RAD);
		p.pitchPerCount = -p.yawPerCount * (i % 2 ? 1.0f : -1.0f);
		// also across the totals' wrap
		const int dx = static_cast<int>(unit(rng) * 900), dy = static_cast<int>(unit(rng) * 900);
		const int x = static_cast<int>(static_cast<unsigned>(p.baseX) + static_cast<unsigned>(dx));
		const int y = static_cast<int>(static_cast<unsigned>(p.baseY) + static_cast<unsigned>(dy));
		CameraLatchMatrices m;
		CameraLatch_Matrices(p, x, y, &m);
		double turnedPitch = pitch + dy * static_cast<double>(p.pitchPerCount);
		turnedPitch = std::fmin(std::fmax(turnedPitch, -85 * RAD), 85 * RAD);
		const View turned = MakeView(turnedPitch, yaw + dx * static_cast<double>(p.yawPerCount), sx, sy);
		for (int k = 0; k < 4; ++k)
		{
			const double point[3] = {unit(rng) * 2000, unit(rng) * 2000, unit(rng) * 500};
			double clip[4], want[4];
			Clip(view, point, clip);
			Clip(turned, point, want);
			double got[4], back[4] = {};
			for (int j = 0; j < 4; ++j)
				got[j] = clip[0] * m.clip[j][0] + clip[1] * m.clip[j][1] + clip[2] * m.clip[j][2] + clip[3] * m.clip[j][3];
			for (int j = 0; j < 4; ++j)
				Check(std::fabs(got[j] - want[j]) < 0.004, "clip position in the turned view", got[j], want[j]);
			// row vector times the inverse gives the frame's clip position back
			for (int j = 0; j < 4; ++j)
				for (int r = 0; r < 4; ++r)
					back[j] += got[r] * m.inverseClip[r][j];
			for (int j = 0; j < 4; ++j)
				Check(std::fabs(back[j] - clip[j]) < 0.004, "inverse", back[j], clip[j]);
		}
	}
	// no movement: the identity, exactly, so a frame with nothing to latch is the frame unlatched
	CameraLatchParams p = Params(MakeView(0.3, 1.1, 1.2, 2.1), 0.3);
	p.yawPerCount = p.pitchPerCount = 0.001f;
	p.baseX = p.baseY = 77;
	CameraLatchMatrices m, identity;
	CameraLatch_Matrices(p, 77, 77, &m);
	CameraLatch_Identity(&identity);
	for (int i = 0; i < 4; ++i)
		for (int j = 0; j < 4; ++j)
			Check(m.clip[i][j] == identity.clip[i][j] && m.inverseClip[i][j] == identity.inverseClip[i][j], "identity without movement");
}

// Every direction in a view turned by up to maxTurn each way is inside the widened culling view.
// Matrices turned as they are (the Direct3D 12 renderer) give what turning the shaders' result gives (the Vulkan one).
void TestTurnedRows()
{
	const CameraLatchParams p = {100, 200, -0.0004f, 0.0004f, {0.1f, 0.95f, 0.29580399f}, 0.2f, -1.0f, 1.0f, 1.1f, 1.9f, 0, 0, {}};
	CameraLatchMatrices m;
	CameraLatch_Matrices(p, 100 + 260, 200 - 170, &m);
	const float rows[4][4] = {{1.1f, 0.2f, -0.3f, 4.0f}, {-0.1f, 1.9f, 0.4f, -7.0f}, {0.01f, 0.02f, 0.03f, 2.0f}, {0.3f, -0.2f, 0.9f, 11.0f}};
	const float v[4] = {12.0f, -5.0f, 33.0f, 1.0f};
	float to[4][4], from[4][4];
	CameraLatch_TurnRows(m, false, rows, to);
	CameraLatch_TurnRows(m, true, rows, from);
	float clip[4], fromClip[4];
	for (int k = 0; k < 4; ++k)
	{
		clip[k] = fromClip[k] = 0;
		for (int c = 0; c < 4; ++c)
		{
			clip[k] += rows[k][c] * v[c];                    // the frame's clip position
			fromClip[k] += v[c] * m.inverseClip[c][k];       // a turned clip position taken back to the frame's
		}
	}
	for (int j = 0; j < 4; ++j)
	{
		float want = 0, got = 0, wantFrom = 0, gotFrom = 0;
		for (int k = 0; k < 4; ++k)
		{
			want += clip[k] * m.clip[j][k];
			got += to[j][k] * v[k];
			wantFrom += rows[j][k] * fromClip[k];
			gotFrom += from[j][k] * v[k];
		}
		Check(std::fabs(got - want) < 0.001, "turned rows, to clip space", got, want);
		Check(std::fabs(gotFrom - wantFrom) < 0.001, "turned rows, from clip space", gotFrom, wantFrom);
	}
}

void TestWidening()
{
	std::mt19937 rng(162);
	std::uniform_real_distribution<double> unit(-1, 1);
	for (int i = 0; i < 4000; ++i)
	{
		const double pitch = unit(rng) * 85 * RAD, yaw = unit(rng) * 180 * RAD;
		const double sx = 1.0 / std::tan((25 + 30 * std::fabs(unit(rng))) * RAD), sy = sx * 16 / 9;
		const View view = MakeView(pitch, yaw, sx, sy);
		CameraLatchParams p = Params(view, pitch);
		p.maxTurn = static_cast<float>((0.5 + 11.5 * std::fabs(unit(rng))) * RAD);
		float wx, wy;
		CameraLatch_WidenedScales(p, &wx, &wy);
		Check(wx <= p.scaleX && wy <= p.scaleY && wx > 0 && wy > 0, "never narrower", wx, wy);
		const double a = unit(rng) * p.maxTurn, b = unit(rng) * p.maxTurn;
		const View turned = MakeView(pitch + b, yaw + a, sx, sy);
		for (int corner = 0; corner < 4; ++corner)
		{
			const double x = (corner & 1 ? 1 : -1) / sx, y = (corner & 2 ? 1 : -1) / sy;
			double point[3], clip[4];
			for (int k = 0; k < 3; ++k)
				point[k] = turned.axis[0][k] - turned.axis[1][k] * x + turned.axis[2][k] * y;
			Clip(view, point, clip);
			Check(clip[3] > 0 && std::fabs(clip[0] / sx * wx) <= clip[3] && std::fabs(clip[1] / sy * wy) <= clip[3], "turned corner inside the culling view");
		}
	}
}

// The built-in pacer (enhanced/include/enhanced/frame_pacer.h) on a simulated game: a CPU part, then a GPU part that
// starts when the frame is submitted and the GPU has finished the last one.
struct Simulated
{
	double latency, period;  // averages, input to the GPU's finish and frame to frame
};

enum PresentKind { PRESENT_RETURNS, PRESENT_WAITS_FOR_THE_FRAME, PRESENT_WAITS_FOR_THE_DISPLAY };

// The game's frame as it is (docs/low-latency.md): the main thread starts frame i once the render thread has recorded i-1,
// works on it for `front` and hands it over, which waits for i-1's present call to return; the render thread waits for
// i-2 to leave the GPU, records for `back`, submits and presents.
Simulated Run(bool paced, double frontWork, double backWork, double gpuWork, double noise, PresentKind kind)
{
	std::mt19937 rng(7);
	std::uniform_real_distribution<double> unit(-1, 1);
	const auto vary = [&](double value) { return value * (1 + noise * unit(rng)); };
	FramePacer pacer = {};
	const int frames = 3000, warm = 500;
	const double refresh = 16667;
	// what happens on the render thread and the GPU, told to the pacer when its time has come
	struct Event { double at; int kind; double value; };
	std::vector<Event> events;
	size_t told = 0;
	const auto tell = [&](double now) {
		std::sort(events.begin() + told, events.end(), [](const Event &a, const Event &b) { return a.at < b.at; });
		for (; told < events.size() && events[told].at <= now; ++told)
		{
			const Event &e = events[told];
			if (e.kind == 0)
				pacer.Submitted(e.at, e.value), pacer.PresentStarts(e.at);
			else if (e.kind == 1)
				pacer.Finished(e.at);
			else
				pacer.PresentReturned(e.at);
		}
	};
	std::vector<double> finish(frames), shown(frames);
	double recorded = 1000, presented = 0, latency = 0;
	int submitted = 0;
	for (int i = 0; i < frames; ++i)
	{
		double now = recorded;
		tell(now);
		for (;;)
		{
			submitted = 0;
			for (size_t k = 0; k < told; ++k)
				submitted += events[k].kind == 0;
			const double start = pacer.NextStart(now, i > submitted ? 1 : 0);
			if (!paced || start <= now)
				break;
			now = start < now + 500 ? start : now + 500;  // looked at again every half millisecond, as the game does
			tell(now);
		}
		const double input = now, front = vary(frontWork), back = vary(backWork);
		pacer.HandedOver(front);
		const double handed = std::max(input + front, presented);
		recorded = std::max(handed, i >= 2 ? finish[i - 2] : 0.0) + back;
		const double sent = recorded + 30;
		finish[i] = std::max(sent, i != 0 ? finish[i - 1] : 0.0) + vary(gpuWork);
		// on the display at a refresh of its own, one a frame
		shown[i] = std::max((std::floor(finish[i] / refresh) + 1) * refresh, i != 0 ? shown[i - 1] + refresh : 0.0);
		presented = kind == PRESENT_RETURNS ? sent + 50 : kind == PRESENT_WAITS_FOR_THE_FRAME ? finish[i] + 50
		                                                                                     : std::max(sent, i != 0 ? shown[i - 1] : 0.0) + 50;
		events.push_back({sent, 0, front + back});
		events.push_back({finish[i], 1, 0});
		events.push_back({presented, 2, 0});
		if (i >= warm)
			latency += (kind == PRESENT_WAITS_FOR_THE_DISPLAY ? shown[i] : finish[i]) - input;
	}
	const std::vector<double> &last = kind == PRESENT_WAITS_FOR_THE_DISPLAY ? shown : finish;
	return {latency / (frames - warm), (last[frames - 1] - last[warm]) / (frames - 1 - warm)};
}

void TestPacer()
{
	const struct { double front, back, gpu; } loads[] = {{800, 1200, 8000}, {2000, 2000, 6900}, {500, 1000, 16000}, {2500, 2500, 5200},
	                                                     {4000, 2000, 2000}, {500, 500, 900}, {2000, 1000, 4000}};
	const char *const kinds[] = {"returns", "waits for the frame", "waits for the display"};
	for (int kind = 0; kind < 3; ++kind)
		for (const auto &load : loads)
			for (double noise : {0.0, 0.05, 0.15})
			{
				const Simulated free = Run(false, load.front, load.back, load.gpu, noise, PresentKind(kind));
				const Simulated paced = Run(true, load.front, load.back, load.gpu, noise, PresentKind(kind));
				std::printf("present %-21s cpu %4.0f+%4.0f gpu %5.0f noise %.2f: latency %6.0f -> %6.0f us, frame %6.0f -> %6.0f us\n", kinds[kind],
				            load.front, load.back, load.gpu, noise, free.latency, paced.latency, free.period, paced.period);
				Check(paced.latency <= free.latency * 1.01, "pacing never adds latency", paced.latency, free.latency);
				Check(paced.period <= free.period * 1.04, "pacing keeps the frame rate", paced.period, free.period);
				if (load.gpu > (load.front + load.back) * 1.5)
					Check(paced.latency < free.latency * 0.85, "pacing cuts the queue when the GPU is the limit", paced.latency, free.latency);
			}
}

}  // namespace

int main()
{
	TestMatrices();
	TestTurnedRows();
	TestWidening();
	TestPacer();
	std::printf("%d checks, %d failed\n", s_checks, s_failed);
	return s_failed != 0;
}
