// qcommon/graph.cpp (CoDMPServer_PC: graph.obj), the Store build's functions: curves from text files.
#ifdef T6_STORE
#define T6_SOURCE "qcommon/graph.cpp"

#include <string.h>

#include "database/db_registry.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/q_shared.h"

struct GraphFloat
{
	char name[64];
	vec2_t knots[32];
	unsigned short knotCount;
	float scale;
};
static_assert(sizeof(GraphFloat) == 0x148, "GraphFloat (Store)");
static_assert(__builtin_offsetof(GraphFloat, scale) == 0x144, "GraphFloat (Store)");

enum { MAX_GRAPHS = 8 };
extern GraphFloat gGraphs[MAX_GRAPHS];
extern int gGraphsCount;
void GraphFloat_ParseBuffer(GraphFloat *graph, const char *buffer, const char *fileName);

// qcommon/graph.cpp (1403ABD90): a file's knots
void GraphFloat_Load(GraphFloat *graph, const char *fileName)
{
	const char *fileType = "graph";
	memset(graph, 0, sizeof(*graph));
	const RawFile *file = DB_FindXAssetHeader(ASSET_TYPE_RAWFILE, fileName, true, -1).rawfile;
	if (!file)
		Com_Error(ERR_DROP, "\x15" "Could not load %s file [%s]\n", fileType, fileName);
	const char *buffer = file->buffer;
	const char *identifier = "GRAPH_FLOAT_FILE";
	const int length = 16;
	if (strncmp(buffer, identifier, length))
		Com_Error(ERR_DROP, "\x15" "File [%s] is not a %s file\n", fileName, fileType);
	buffer += length;
	if (strchr(buffer, '"') || strchr(buffer, ';'))
		Com_Error(ERR_DROP, "\x15" "File [%s] is not a valid %s\n", fileName, fileType);
	GraphFloat_ParseBuffer(graph, buffer, fileName);
	graph->scale = 1.0f;
}

// 006C6B20  qcommon/graph.cpp:106 (1403ABE90): the graph of a file, loaded once; none when eight others are
GraphFloat *GraphFloat_Load(const char *fileName)
{
	if (!fileName || !*fileName)
		return nullptr;
	int i = 0;
	for (; i < gGraphsCount; ++i)
	{
		if (!I_stricmp(gGraphs[i].name, fileName))
			return &gGraphs[i];
	}
	if (i == MAX_GRAPHS)
		return nullptr;
	GraphFloat *graph = &gGraphs[gGraphsCount++];
	GraphFloat_Load(graph, fileName);
	return graph;
}
#endif
