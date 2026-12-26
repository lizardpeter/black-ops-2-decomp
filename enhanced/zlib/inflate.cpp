// zlib/inflate.cpp, enhanced (P0100, B0190): the game's inflate, zlib 1.2.3 with no gzip, is zlib 1.4's.
//
// Every caller in the exe has inflateInit2_ and inflateEnd inlined: it allocates 1.2.3's inflate_state itself (0x2548
// bytes), sets wrap, wbits and window in it, calls inflateReset, and at the end frees window (read from the state) and
// the state. So the state keeps 1.2.3's first fields where the callers use them, and zlib 1.4's own, smaller state
// lives in the same allocation behind them:
//
//   0x0000  1.2.3's fields up to window: the callers' view
//   0x0040  zlib 1.4's inflate_state
//
// The window is allocated by the stream's own zalloc, as before, and copied to the callers' view after every call.
#ifdef T6_STORE
#include "enhanced/frame_timing.h"
#include <stddef.h>
#include <string.h>

extern "C" {
#define Z_PREFIX
#define Z_SOLO
#define NO_GZIP
#include "../../external/zlib-1.4/zutil.h"
#include "../../external/zlib-1.4/inftrees.h"
#include "../../external/zlib-1.4/inflate.h"
#undef inflate
#undef inflateReset
}

namespace {

// zlib 1.2.3's inflate_state, as far as the game's inlined inflateInit2_ and inflateEnd use it
struct inflate_state_123
{
	int mode;
	int last;
	int wrap;               // 0 raw deflate, 1 zlib header
	int havedict;
	int flags;
	unsigned int dmax;
	unsigned long check;
	unsigned long total;
	void *head;
	unsigned int wbits;
	unsigned int wsize;
	unsigned int whave;
	unsigned int write;
	unsigned char *window;  // null until the first call that needs it
};
static_assert(offsetof(inflate_state_123, wrap) == 0x8 && offsetof(inflate_state_123, wbits) == 0x28 &&
              offsetof(inflate_state_123, window) == 0x38 && sizeof(inflate_state_123) == 0x40, "inflate_state 1.2.3");

struct GameInflateState
{
	inflate_state_123 callers;
	inflate_state current;
};
static_assert(sizeof(GameInflateState) <= 0x2548, "zlib 1.4's state must fit the callers' allocation");

// the z_stream the exe's code fills in: unchanged since 1.2.3
static_assert(offsetof(z_stream, next_out) == 0x10 && offsetof(z_stream, msg) == 0x20 &&
              offsetof(z_stream, state) == 0x28 && offsetof(z_stream, zalloc) == 0x30 &&
              offsetof(z_stream, opaque) == 0x40 && offsetof(z_stream, adler) == 0x4C && sizeof(z_stream) == 0x58,
              "z_stream");

GameInflateState *StateOf(z_streamp strm)
{
	return strm ? reinterpret_cast<GameInflateState *>(strm->state) : nullptr;
}

// zlib checks that the state belongs to this stream; 1.2.3 let a caller move the z_stream between calls
void Enter(z_streamp strm, GameInflateState *state)
{
	state->current.strm = strm;
	strm->state = reinterpret_cast<internal_state *>(&state->current);
}

void Leave(z_streamp strm, GameInflateState *state)
{
	state->callers.window = state->current.window;
	strm->state = reinterpret_cast<internal_state *>(state);
}

}  // namespace

extern "C" int inflateReset(z_streamp strm)
{
	GameInflateState *const state = StateOf(strm);
	if (!state)
		return Z_STREAM_ERROR;
	if (!state->callers.window)  // new, or nothing to keep: the allocation's old contents are not zlib 1.4's
	{
		memset(&state->current, 0, sizeof(state->current));
		state->current.mode = HEAD;
	}
	Enter(strm, state);
	const int bits = static_cast<int>(state->callers.wbits);
	const int result = z_inflateReset2(strm, state->callers.wrap ? bits : -bits);
	strm->adler = 1;  // 1.2.3's, for raw streams too; zlib 1.4 leaves those alone
	Leave(strm, state);
	return result;
}

extern "C" int inflate(z_streamp strm, int flush)
{
	GameInflateState *const state = StateOf(strm);
	if (!state)
		return Z_STREAM_ERROR;
	Enter(strm, state);
	const unsigned before = strm->avail_out;
	const long long start = FrameTiming_Now();
	const int result = z_inflate(strm, flush);
	if (start)
		FrameTiming_RecordLoad(LOAD_TIMING_INFLATE, start, before - strm->avail_out);
	Leave(strm, state);
	return result;
}
#endif
