// Post-match events. Store MP, corresponding to live/live_elite.cpp in the PC server PDB.
#define T6_SOURCE "live/live_eventaccumulator.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_ZM) && !defined(T6_STORE_SP)
#include "live/live_eventaccumulator_store.h"
#include "live/live_stats_store.h"
#include "json/json.h"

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
#endif
