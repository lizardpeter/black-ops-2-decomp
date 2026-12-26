// Post-match events. Store MP, corresponding to live/live_elite.cpp in the PC server PDB.
#define T6_SOURCE "live/live_eventaccumulator.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_ZM) && !defined(T6_STORE_SP)
#include "live/live_eventaccumulator_store.h"
#include "live/live_stats_store.h"
#include "json/json.h"
#include <string.h>

extern const dvar_t *g_disablePostMatchEvents;

// 008CD050  live/live_elite.cpp:4258  (14057B8F0)
void jsonWriter::beginObject()
{
	if (!writeStatus)
		return;
	writeStatus = objectCounter < 4 && write("{");  // B0550
	if (writeStatus)
	{
		++objectCounter;
		emptyObject = true;
	}
}

// 008CD180  live/live_elite.cpp:4353  (14057B960)
void jsonWriter::terminate(int minObjectCounter)
{
	while (objectCounter > minObjectCounter)
	{
		terminateStatus = write("}", true);
		// B0551: the loop is controlled by the last ordinary write, even if this brace failed.
		if (writeStatus || terminateStatus)
		{
			--objectCounter;
			emptyObject = false;
		}
		if (!writeStatus)
			break;
	}
}

// 008CCA50  live/live_elite.cpp:4361  (14057BA00)
bool jsonWriter::checkJSON(char *strJSON)
{
	if (!strJSON || !*strJSON)
		return false;
	jsmn_parser parser = {0, 0, -1};
	jsmntok_t tokens[1024];  // B0550
	int errorPos;
	return jsmn_parse(&parser, strJSON, tokens, 1024, errorPos) == JSMN_SUCCESS;
}

// 14057BA80
bool eventAccumulator::validConfig()
{
	return !Store_DvarGetBool(g_disablePostMatchEvents) && writer.buffer && writer.bufferLength > 0 &&
	       writer.endPos > writer.buffer && fileID && eventType > 0 && eventType <= 440;
}

// 008CD1F0  live/live_elite.cpp:4482  (14057BB00)
void eventAccumulator::writeCategoryValue(char *strValue, bool isNameValuePair, bool checkDvarAllowedWrite)
{
	if (!validConfig() || !writer.writeStatus || !checkDvarAllowedWrite || !strValue)
		return;
	writer.writeStatus = writer.write(writer.emptyObject ? strValue : va(",%s", strValue));
	if (writer.writeStatus)
	{
		writer.emptyObject = false;
		if (isNameValuePair)
			++category.numItems;
	}
}

extern const dvar_t *g_postMatchEvent_WriteEmptyMatch;

namespace
{
// 008CCBD0  live/live_elite.cpp:4501 (inlined)
int getSegmentJSON(segment &segmentData, char *outBuffer, int outBufferSize)
{
	memset(outBuffer, 0, outBufferSize);
	if (!segmentData.hasData() || segmentData.numItems <= 0)
		return 0;
	const int length = int(segmentData.endPos - segmentData.startPos);
	if (length + 1 >= outBufferSize)
		return 0;
	const char *text = segmentData.startPos;
	if (*text == ',' && length > 1)
		++text;  // B0552: skips the separator but still copies the full length
	else if (*text != '{')
		return 0;
	memcpy(outBuffer, text, length);
	return length;
}

void finishSegment(jsonWriter &writer, segment &part, int level, bool isMatch, int &count)
{
	writer.terminate(level);
	part.endPos = writer.currentPos;
	char text[4096];
	const int length = getSegmentJSON(part, text, sizeof(text));
	if (writer.terminateStatus &&
	    (length > 0 || (isMatch && Store_DvarGetBool(g_postMatchEvent_WriteEmptyMatch))) &&
	    writer.checkJSON(text))
	{
		++count;
	}
	else if (part.hasData())
	{
		writer.currentPos = part.startPos;
		memset(part.startPos, 0, part.endPos - part.startPos);
	}
	part.clear();
	if (writer.objectCounter > level)
		writer.objectCounter = level;
}
}  // namespace

// 008CD260  live/live_elite.cpp:4561  (14057BC20)
void eventAccumulator::endMatch()
{
	if (validConfig())
		finishSegment(writer, match, writer.matchObjectLevel, true, numMatches);
}

// 008CD3D0  live/live_elite.cpp:4596  (14057BD80)
void eventAccumulator::endCategory()
{
	if (validConfig())
		finishSegment(writer, category, writer.categoryObjectLevel, false, match.numItems);
}
#endif
