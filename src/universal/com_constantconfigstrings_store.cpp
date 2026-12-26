// universal/com_constantconfigstrings.cpp, com_utf.cpp, com_shared.cpp and curve.cpp (CoDMPServer_PC: ...), the Store
// build's functions: small ones.
#ifdef T6_STORE
#define T6_SOURCE "universal/com_constantconfigstrings.cpp"

#include <math.h>
#include <string.h>

#include "live/live_storage_store.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/com_stringtable_store.h"
#include "universal/q_shared.h"

extern "C" const StringTable *configStringTable;
extern "C" int configStringTableChecksum;
unsigned int LUI_ChecksumContinue(const char *data, int len, unsigned int crc);

// universal/com_constantconfigstrings.cpp (14043B320): the map kind's table of constant strings and its checksum, of
// the table's name and every cell, column by column
void CCS_LoadConstantConfigStrings(const char *mapName)
{
	char fileName[256];
	Com_sprintf(fileName, sizeof(fileName), "%s/configStrings/configStrings_%s.csv", "mp", mapName);
	StringTable_GetAsset(fileName, &configStringTable);
	unsigned int checksum = LUI_ChecksumContinue(configStringTable->name, strlen(configStringTable->name), 0);
	const StringTable *table = configStringTable;
	for (int column = 0; column < table->columnCount; ++column)
	{
		for (int row = 0; row < table->rowCount; ++row)
		{
			const char *string = table->values[row * table->columnCount + column].string;
			checksum = LUI_ChecksumContinue(string, strlen(string), checksum);
		}
	}
	configStringTableChecksum = checksum;
}

// 0076F5B0  universal/com_utf.cpp:409 (140468670): one letter of UTF-8 and where the next one is; 0 for a broken one
const char *utf8_to_utf32(const char *in, int len, int *result)
{
	int c = *in;
	int count;
	if ((c & 0xFE) == 0xFC)
	{
		count = 6;
		c &= 1;
	}
	else if ((c & 0xFC) == 0xF8)
	{
		count = 5;
		c &= 3;
	}
	else if ((c & 0xF8) == 0xF0)
	{
		count = 4;
		c &= 7;
	}
	else if ((c & 0xF0) == 0xE0)
	{
		count = 3;
		c &= 0xF;
	}
	else if ((c & 0xE0) == 0xC0)
	{
		count = 2;
		c &= 0x1F;
	}
	else if (c < 0)
	{
		*result = 0;
		return in;
	}
	else
	{
		count = 1;
	}
	if (count > len)
	{
		*result = 0;
		return in;
	}
	++in;
	for (; --count; ++in)
	{
		if ((*in & 0xC0) == 0x80)
			c = (c << 6) | (*in & 0x3F);
	}
	*result = c;
	return in;
}

// universal/curve.cpp: a line through points, and how long it is (0x2A78 bytes in the server PDB)
class cCurve
{
public:
	void AddNode(vec3_t &origin);

	enum { MAX_NODES = 300 };
	struct nodeData
	{
		vec3_t origin;
		unsigned char unknownC[0x18 - 0xC];
		float length;    // name made up: to the next one
		float distance;  // name made up: from the first one
		unsigned char unknown20[4];
	};
	nodeData mNodes[MAX_NODES];
	int mNotifyEntNum;
	int mCameraEntNum;
	bool mNotifyLevel;
	float mSpeed;
	int mNumNodes;
	bool mActive;
	int mCurveType;
	float mDistance;
	// ..
};

// universal/curve.cpp (140468E80). Nothing keeps it to the three hundred nodes there is room for.
void cCurve::AddNode(vec3_t &origin)
{
	mNodes[mNumNodes].origin.x = origin.x;
	mNodes[mNumNodes].origin.y = origin.y;
	mNodes[mNumNodes].origin.z = origin.z;
	if (mNumNodes == 0)
	{
		mDistance = 0.0f;
		mNumNodes = 1;
		return;
	}
	nodeData &previous = mNodes[mNumNodes - 1];
	const float x = previous.origin.x - origin.x;
	const float y = previous.origin.y - origin.y;
	const float z = previous.origin.z - origin.z;
	previous.length = sqrtf(y * y + x * x + z * z);
	mDistance = previous.length + mDistance;
	mNodes[mNumNodes].distance = mDistance;
	++mNumNodes;
}
#endif
