// universal/com_files.cpp (CoDMPServer_PC: com_files.obj)
//
// The file system. So far the list of a directory's files with an extension.
#define T6_SOURCE "universal/com_files.cpp"

#include "t6_assert.h"
#include "t6_static.h"

struct searchpath_s;
enum FsListBehavior_e
{
	FS_LIST_PURE_ONLY = 0,
	FS_LIST_ALL = 1,
};

extern searchpath_s *fs_searchpaths;
const char **FS_ListFilteredFiles(searchpath_s *searchPath, const char *path, const char *extension,
                                  const char *filter, FsListBehavior_e behavior, int *numfiles, int allocTrackType);

// 0075EB20  universal/com_files.cpp:4513 (C linkage; inlined in the Store build)
// path's files with extension (in every search path), unfiltered.
extern "C" const char **FS_ListFiles(const char *path, const char *extension, FsListBehavior_e behavior,
                                     int *numfiles, int allocTrackType)
{
	return FS_ListFilteredFiles(fs_searchpaths, path, extension, nullptr, behavior, numfiles, allocTrackType);
}
