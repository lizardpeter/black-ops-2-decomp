// enhanced/qcommon/frame_timing.cpp: one frame on the CPU at a time (P0009) and the frame's stage timing.
//
// The original lets the main thread run a frame ahead of the render thread: it reads input and builds frame N+1 while
// the render thread submits frame N, and waits for the render thread only when it hands N+1 over (R_ToggleSmpFrameCmd).
// That's two frames on the CPU, and input read up to a frame earlier than it needs to be when the render thread is
// the slower of the two. With r_renderOverlap 0 (the default) the frame waits for the render thread before it reads
// input (enhanced/qcommon/common.cpp), so a frame's input, simulation and submission run back to back and only the
// GPU overlaps them, as in Forge (Rust-test). r_renderOverlap 1 is the original's pipelining: a higher frame-rate
// ceiling when the CPU is the limit, up to a frame more latency.
//
// com_frameTiming 1 times the stages on the performance counter and writes, once a second, each stage's average and
// maximum in milliseconds to t6_frame_timing.log next to t6_enhanced.dll (the Store build has no console printing:
// Com_Printf is compiled out). Off, the timing costs a branch per stage. Store build only.
#ifdef T6_STORE
#include "enhanced/frame_timing.h"
#include "client/client.h"
#include "enhanced/enhanced_files.h"

#include "universal/dvar.h"

#include <windows.h>
#ifdef T6_EXPLICIT
#include "enhanced/gfx_vk/vk_pass.h"
#endif

static const dvar_t *r_renderOverlap;
static const dvar_t *com_frameTiming;

bool R_RenderOverlap()
{
	if (!r_renderOverlap)
		r_renderOverlap = _Dvar_RegisterBool("r_renderOverlap", false, 1,
		                                     "Let the main thread build the next frame while the render thread "
		                                     "submits the last: a higher frame-rate ceiling when the CPU is the "
		                                     "limit, up to a frame more input latency");
	return Dvar_GetBool(r_renderOverlap);
}

// Each stage's total and count (one thread adds to each), and its maximum since the last line (the reporting main
// thread takes it with an exchange)
struct FrameTimingTotals
{
	volatile long long ticks;
	volatile long long count;
	volatile long long max;
};

static volatile bool s_timingOn;  // com_frameTiming, as the main thread last read it
static FrameTimingTotals s_totals[FRAME_TIMING_COUNT];
static long long s_reported[FRAME_TIMING_COUNT][2];  // ticks and count at the last line
static long long s_frequency;
static long long s_lastLine;      // the counter at the last line (0: none yet)
static long long s_firstLine;
static HANDLE s_log = INVALID_HANDLE_VALUE;
static bool s_logFailed;

#ifdef T6_EXPLICIT
// Only the render thread submits, including completed secondary command lists. Sample at presentation, never per draw.
static unsigned long long s_drawCounts[9];
static const char *const s_drawLabels[] = {"frames", "attempts", "pipelines", "samplers", "dynamic", "vertex", "index", "model batches", "batched models"};
void FrameTiming_SubmitDrawStats(const gfx::DrawStats &stats)
{
	if (!__atomic_load_n(&s_timingOn, __ATOMIC_RELAXED))
		return;
	const unsigned values[] = {1, stats.attempts, stats.pipelineLookups, stats.samplerLookups,
	                           stats.dynamicWrites, stats.vertexBinds, stats.indexBinds, stats.modelBatches, stats.batchedModels};
	for (unsigned i = 0; i < 9; ++i)
		__atomic_fetch_add(&s_drawCounts[i], values[i], __ATOMIC_RELAXED);
}
#endif

static long long FrameTiming_Counter()
{
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return now.QuadPart;
}

long long FrameTiming_Now()
{
	return __atomic_load_n(&s_timingOn, __ATOMIC_RELAXED) ? FrameTiming_Counter() : 0;
}

void FrameTiming_Add(FrameTimingStage stage, long long start)
{
	if (!start)
		return;
	long long ticks = FrameTiming_Counter() - start;
	FrameTimingTotals &t = s_totals[stage];
	t.ticks = t.ticks + ticks;
	t.count = t.count + 1;
	for (long long max = t.max; ticks > max;)
	{
		long long seen = InterlockedCompareExchange64(&t.max, ticks, max);
		if (seen == max)
			break;
		max = seen;
	}
}

// ---- the log line ---------------------------------------------------------------------------------------------------
struct FrameTimingLine
{
	char text[2048];
	int length;

	void Add(const char *s)
	{
		while (*s && length < (int)sizeof(text) - 1)
			text[length++] = *s++;
	}
	void AddNumber(long long hundredths)  // a value in hundredths, written with two decimals
	{
		if (hundredths < 0)
			hundredths = 0;
		char digits[24];
		int n = 0;
		long long whole = hundredths / 100;
		do
			digits[n++] = (char)('0' + whole % 10);
		while ((whole /= 10) && n < 20);
		while (n)
		{
			char c[2] = {digits[--n], 0};
			Add(c);
		}
		char fraction[4] = {'.', (char)('0' + hundredths / 10 % 10), (char)('0' + hundredths % 10), 0};
		Add(fraction);
	}
};

struct LoadTotals
{
	long long ticks, calls, bytes;
};
static LoadTotals s_loadTotals[LOAD_TIMING_COUNT];

void FrameTiming_RecordLoad(LoadTimingStage stage, long long start, unsigned outputBytes)
{
	if (!start)
		return;
	const long long elapsed = FrameTiming_Counter() - start;
	LoadTotals &t = s_loadTotals[stage];
	__atomic_fetch_add(&t.ticks, elapsed, __ATOMIC_RELAXED);
	__atomic_fetch_add(&t.calls, 1, __ATOMIC_RELAXED);
	if (outputBytes)
		__atomic_fetch_add(&t.bytes, outputBytes, __ATOMIC_RELAXED);
}

// Each counter drains independently. An event straddling the report boundary may span two lines.
static void FrameTiming_DrainLoads(FrameTimingLine *line)
{
	static const char *const names[] = {"inflate", "asset retry", "pipeline creation"};
	for (int i = 0; i < LOAD_TIMING_COUNT; ++i)
	{
		LoadTotals &t = s_loadTotals[i];
		long long ticks = __atomic_exchange_n(&t.ticks, 0, __ATOMIC_RELAXED);
		long long calls = __atomic_exchange_n(&t.calls, 0, __ATOMIC_RELAXED);
		long long bytes = __atomic_exchange_n(&t.bytes, 0, __ATOMIC_RELAXED);
		if (!line || (!ticks && !calls && !bytes))
			continue;
		line->Add(" | ");
		line->Add(names[i]);
		line->Add(" ms ");
		line->AddNumber(ticks * 100000 / s_frequency);
		line->Add(" calls ");
		line->AddNumber(calls * 100);
		if (i == LOAD_TIMING_INFLATE)
		{
			line->Add(" out KiB ");
			line->AddNumber(bytes * 100 / 1024);
		}
	}
}

// t6_frame_timing.log next to t6_enhanced.dll, created on the first line (once: a failure isn't retried)
static bool FrameTiming_OpenLog()
{
	if (s_log != INVALID_HANDLE_VALUE)
		return true;
	if (s_logFailed)
		return false;
	s_logFailed = true;
	wchar_t path[600];
	DWORD n = GetModuleFileNameW(GetModuleHandleW(T6_ENHANCED_DLL), path, 520);
	if (!n || n >= 520)
		return false;
	while (n && path[n - 1] != L'\\' && path[n - 1] != L'/')
		n--;
	const wchar_t *name = T6_FRAME_TIMING_LOG;
	for (int i = 0; name[i]; i++)
		path[n++] = name[i];
	path[n] = 0;
	s_log = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
	if (s_log == INVALID_HANDLE_VALUE)
		return false;
	s_logFailed = false;
	FrameTimingLine head = {};
	head.Add("t6_enhanced frame timing (ms, average and maximum per frame; com_frameTiming 0 stops it)\r\n");
	DWORD written;
	WriteFile(s_log, head.text, (DWORD)head.length, &written, 0);
	return true;
}

static const char *const s_stageNames[FRAME_TIMING_COUNT] = {"main", "wait renderer", "wait display", "wait jobs",
                                                             "render frame", "render idle",
#ifdef T6_EXPLICIT
                                                             "vk present", "vk lighting",
#endif
};

// End-to-end CPU frame intervals include the limiter and both queue waits. Main thread only.
// Nearest ranks, rounded up to 10 us through 5 ms, 100 us through 55 ms and 1 ms through
// 555 ms. Keep long stalls visible. No additional clock reads, sorting or allocation.
struct FrameIntervals
{
	unsigned bins[1502];
	unsigned samples;
	long long previous;

	void Record(long long now)
	{
		long long elapsed = now - previous;
		previous = now;
		if (elapsed < 0)
			return;
		long long h = elapsed > s_frequency ? 100000 : (elapsed * 100000 + s_frequency - 1) / s_frequency;
		unsigned i = h <= 500 ? (unsigned)h : h <= 5500 ? 500 + (unsigned)(h - 500 + 9) / 10 :
		             h <= 55500 ? 1000 + (unsigned)(h - 5500 + 99) / 100 : 1501;
		++bins[i];
		++samples;
	}

	void Finish(FrameTimingLine *line)
	{
		const unsigned ranks[] = {(samples * 50 + 99) / 100, (samples * 95 + 99) / 100,
		                          (samples * 99 + 99) / 100, (samples * 999 + 999) / 1000};
		unsigned cumulative = 0, next = 0;
		if (line && samples)
			line->Add(" | cpu interval ms p50/p95/p99/p99.9");
		for (unsigned i = 0; i <= 1501 && cumulative < samples; ++i)
		{
			cumulative += bins[i];
			bins[i] = 0;
			while (line && next < 4 && cumulative >= ranks[next])
			{
				if (i == 1501)
					line->Add(" >555");
				else
				{
					line->Add(" ");
					line->AddNumber(i <= 500 ? i : i <= 1000 ? 500 + (i - 500) * 10 : 5500 + (i - 1000) * 100);
				}
				++next;
			}
		}
		samples = 0;
	}
};
static FrameIntervals s_intervals;

// Sample the primary client's state at main-frame boundaries. This measures only the
// observed loading-to-active interval, including any network waits, not FastFile I/O.
extern int store_140E61798;
static long long s_loadingStart;
static long long s_completedLoad;

#ifdef T6_STORE_ZM
bool PMem_SampleUsage(unsigned &low, unsigned &high);
static unsigned s_lastWeapon;
static unsigned s_weaponChanges;

// Observe the primary client's confirmed weapon, outside input and prediction.
// A holster can insert a zero weapon between two valid weapons.
static void FrameTiming_Weapon(int state)
{
	if (state != CA_ACTIVE || cl_maxLocalClients <= 0 || !clients || !clients[0].snap.valid)
	{
		s_lastWeapon = 0;
		return;
	}
	const unsigned weapon = clients[0].snap.ps.weapon.weaponIdx;
	if (weapon)
	{
		if (s_lastWeapon && weapon != s_lastWeapon)
			++s_weaponChanges;
		s_lastWeapon = weapon;
	}
}

static void FrameTiming_MapUsage(FrameTimingLine &line)
{
	unsigned low, high;
	if (PMem_SampleUsage(low, high))
	{
		line.Add(" | PMem low/high KiB ");
		line.AddNumber((long long)low * 100 / 1024);
		line.Add("/");
		line.AddNumber((long long)high * 100 / 1024);
	}
	if (s_lastWeapon || s_weaponChanges)
	{
		line.Add(" | snapshot weapon changes ");
		line.AddNumber((long long)s_weaponChanges * 100);
	}
	s_weaponChanges = 0;
}
#endif

static void FrameTiming_Load(int state, long long now)
{
	if (state == CA_LOADING)
	{
		if (!s_loadingStart)
			s_loadingStart = now;
	}
	else if (state != CA_PRIMED)
	{
		if (state == CA_ACTIVE && s_loadingStart && now > s_loadingStart)
			s_completedLoad = now - s_loadingStart;
		s_loadingStart = 0;  // disconnect or return to menus abandons the measurement
	}
}

static void FrameTiming_WriteLine(long long now)
{
	long long counts[FRAME_TIMING_COUNT], ticks[FRAME_TIMING_COUNT], max[FRAME_TIMING_COUNT];
	for (int i = 0; i < FRAME_TIMING_COUNT; i++)
	{
		long long total = s_totals[i].ticks, count = s_totals[i].count;
		ticks[i] = total - s_reported[i][0];
		counts[i] = count - s_reported[i][1];
		s_reported[i][0] = total;
		s_reported[i][1] = count;
		max[i] = InterlockedExchange64(&s_totals[i].max, 0);
	}
	long long mainFrames = counts[FRAME_TIMING_MAIN_FRAME], renderFrames = counts[FRAME_TIMING_RENDER_FRAME];
	long long toHundredthsMs = 100000;  // ticks * 100000 / frequency = hundredths of a millisecond
	FrameTimingLine line = {};
	line.AddNumber((now - s_firstLine) * 100 / s_frequency);
	line.Add(" s: ");
	line.AddNumber(mainFrames * 100 * s_frequency / (now - s_lastLine));
	line.Add(" fps");
	for (int i = 0; i < FRAME_TIMING_COUNT; i++)
	{
		long long frames = i < FRAME_TIMING_RENDER_FRAME ? mainFrames : renderFrames;
		long long sum = ticks[i];
		if (i == FRAME_TIMING_MAIN_FRAME)  // the main thread's own work: its frame less its waits
			sum -= ticks[FRAME_TIMING_WAIT_RENDERER] + ticks[FRAME_TIMING_WAIT_DISPLAY] + ticks[FRAME_TIMING_WAIT_JOBS];
		line.Add(" | ");
		line.Add(i == FRAME_TIMING_MAIN_FRAME ? "main work" : s_stageNames[i]);
		line.Add(" ");
		line.AddNumber(frames ? sum * toHundredthsMs / s_frequency / frames : 0);
		line.Add(i == FRAME_TIMING_MAIN_FRAME ? " (frame max " : " (max ");
		line.AddNumber(max[i] * toHundredthsMs / s_frequency);
		line.Add(")");
	}
#ifdef T6_EXPLICIT
	const auto frames = __atomic_exchange_n(&s_drawCounts[0], 0, __ATOMIC_RELAXED);
	line.Add(" | vk per present");
	for (unsigned i = 1; i < 9; ++i)
	{
		const auto count = __atomic_exchange_n(&s_drawCounts[i], 0, __ATOMIC_RELAXED);
		line.Add(" ");
		line.Add(s_drawLabels[i]);
		line.Add(" ");
		line.AddNumber(frames ? count * 100 / frames : 0);
	}
#endif
	s_intervals.Finish(&line);
	if (s_completedLoad)
	{
		line.Add(" | loading to active ms ");
		line.AddNumber(s_completedLoad * toHundredthsMs / s_frequency);
		s_completedLoad = 0;
	}
	FrameTiming_DrainLoads(&line);
#ifdef T6_STORE_ZM
	FrameTiming_MapUsage(line);
#endif
	line.Add("\r\n");
	DWORD written;
	WriteFile(s_log, line.text, (DWORD)line.length, &written, 0);
}

void FrameTiming_EndFrame()
{
	if (!com_frameTiming)
		com_frameTiming = _Dvar_RegisterBool("com_frameTiming", false, 0,
		                                     "Write the frame's stage times to t6_frame_timing.log once a second");
	bool on = Dvar_GetBool(com_frameTiming);
	if (!on)
	{
		__atomic_store_n(&s_timingOn, false, __ATOMIC_RELAXED);
		s_lastLine = 0;
		return;
	}
	if (!s_frequency)
	{
		LARGE_INTEGER f;
		QueryPerformanceFrequency(&f);
		s_frequency = f.QuadPart;
	}
	long long now = FrameTiming_Counter();
	if (!__atomic_load_n(&s_timingOn, __ATOMIC_RELAXED) || !s_lastLine)
	{
		// starting: the totals so far don't count
#ifdef T6_EXPLICIT
		for (auto &counter : s_drawCounts)
			__atomic_store_n(&counter, 0, __ATOMIC_RELAXED);
#endif
		FrameTiming_DrainLoads(nullptr);
#ifdef T6_STORE_ZM
		s_weaponChanges = s_lastWeapon = 0;
#endif
		__atomic_store_n(&s_timingOn, true, __ATOMIC_RELAXED);
		for (int i = 0; i < FRAME_TIMING_COUNT; i++)
		{
			s_reported[i][0] = s_totals[i].ticks;
			s_reported[i][1] = s_totals[i].count;
			InterlockedExchange64(&s_totals[i].max, 0);
		}
		s_intervals.Finish(nullptr);
		s_intervals.previous = now;
		s_loadingStart = s_completedLoad = 0;  // discard previous timing sessions
		s_lastLine = now;
		if (!s_firstLine)
			s_firstLine = now;
		return;
	}
	FrameTiming_Load(store_140E61798, now);
#ifdef T6_STORE_ZM
	FrameTiming_Weapon(store_140E61798);
#endif
	s_intervals.Record(now);
	if (now - s_lastLine < s_frequency)
		return;
	if (FrameTiming_OpenLog())
		FrameTiming_WriteLine(now);
	else
		s_intervals.Finish(nullptr);
	s_lastLine = now;
}
#endif
