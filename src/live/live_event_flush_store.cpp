// live/live_elite.cpp in the PC server PDB: submission of accumulated post-match events.
#define T6_SOURCE "live/live_eventaccumulator.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_ZM) && !defined(T6_STORE_SP)
#include "live/live_eventaccumulator_store.h"
#include "live/live_stats_store.h"
#include "demonware/bd_event_log_store.h"
#include "zlib/z_stream_store.h"
#include <string.h>

extern const dvar_t *g_disablePostMatchEvents;
void *dwGetTwitchService(int controllerIndex);

// Store MP's zlib has the compression settings and Z_FINISH folded into these calls.
extern "C" int deflateInit_(z_stream_s *stream);
extern "C" int deflate(z_stream_s *stream);
extern "C" int deflateEnd(z_stream_s *stream);

// 008CCAE0  live/live_elite.cpp:4401  (inlined)
void eventAccumulator::reset()
{
	memset(writer.buffer, 0, writer.bufferLength);
	writer.currentPos = writer.buffer;
	writer.endPos = writer.buffer + writer.bufferLength - 5;
	writer.writeStatus = true;
	writer.terminateStatus = false;
	writer.emptyObject = false;
	writer.objectCounter = 0;
	writer.categoryObjectLevel = 0;
	category.clear();
	match.clear();
	numMatches = 0;
	fileID = 0;
}

namespace
{
bool submitEvent(bdEventLog *log, bdEventInfo &info, unsigned type, char *buffer, unsigned length)
{
	unsigned char compressed[4096] = {};  // B0554
	z_stream_s stream = {};
	stream.next_in = reinterpret_cast<unsigned char *>(buffer);
	stream.avail_in = length;
	stream.next_out = compressed;
	stream.avail_out = sizeof(compressed);
	if (deflateInit_(&stream) != 0)
		return false;
	const int result = deflate(&stream);
	const int cleanup = deflateEnd(&stream);
	if (result != 1 || cleanup || !stream.total_out)
		return false;

	info.m_isBinary = true;
	info.m_category = type;
	info.m_length = stream.total_out;
	info.m_eventDesc = compressed;
	RemoteTaskRef task = {};
	return BdRecordEventsMixed(log, &task, &info, 1, nullptr)->m_ptr != nullptr;
}
}  // namespace

// 008CD520  live/live_elite.cpp:4632  (14057BEC0)
bool eventAccumulator::flush()
{
	if (Store_DvarGetBool(g_disablePostMatchEvents) || numMatches <= 0)
		return false;
	writer.terminate(0);
	if (!writer.terminateStatus || writer.objectCounter)
		return false;
	const unsigned length = unsigned(writer.currentPos - writer.buffer);
	if (!length || unsigned(strlen(writer.buffer)) != length || !writer.checkJSON(writer.buffer))
	{
		reset();
		return false;
	}

	bdEventInfo info;
	BdConstructEventInfo(&info);
	bool sent = false;
	if (void *service = dwGetTwitchService(controllerIndex))
	{
		if (bdEventLog *log = BdLobbyGetEventLog(service))
			sent = submitEvent(log, info, eventType, writer.buffer, length);
	}
	// The original clears the log when the task is created, before its completion (B0555).
	if (sent)
		reset();
	BdDestroyEventInfo(&info);
	return sent;
}
#endif
