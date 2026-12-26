// universal/com_files.cpp as the Store builds have it: the handles' reads and writes, and the files the game writes.
//
// A handle is an index into fsh. The Store's code takes it as a 64-bit number (FS_Read's type); the ones below keep the
// int their callers have been declared with, which is the same for every handle there is.
#define T6_SOURCE "universal/com_files.cpp"
#ifdef T6_STORE
#include "universal/com_files_store.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "qcommon/qcommon.h"
#include "qcommon/threads.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "universal/mem_userhunk.h"
#include "universal/q_shared.h"

extern "C" size_t fread(void *buffer, size_t size, size_t count, FILE *stream);
extern "C" int fflush(FILE *stream);
extern "C" int remove(const char *filename);
extern "C" int _mkdir(const char *dirname);
extern "C" void free(void *memory);
// minizip's
extern "C" int unzReadCurrentFile(void *file, void *buf, unsigned int len);
extern "C" int unzCloseCurrentFile(void *file);

// An open archive, as far as unzClose reads it
struct unz_s
{
	FILE *file;
	unsigned char unknown8[0x80 - 8];
	void *pfile_in_zip_read;
};
static_assert(__builtin_offsetof(unz_s, pfile_in_zip_read) == 0x80, "unz_s");  // 1404B717B

struct iwd_t
{
	char iwdFilename[0x100];
	char iwdBasename[0x100];
	char iwdGamename[0x100];
	unsigned char unknown300[0x310 - 0x300];  // handle, checksums
	int hasOpenFile;
};
static_assert(__builtin_offsetof(iwd_t, hasOpenFile) == 0x310, "iwd_t.hasOpenFile (Store)");  // 14045C5A2

extern const dvar_t *fs_debug;
extern const dvar_t *fs_homepath;
extern char fs_gamedir[256];

T6_GLOBAL T6_THREAD unsigned long g_currentThreadId;
T6_STATIC unsigned long threadId[] __asm__("t6s@qcommon/threads.cpp@@threadId");

int FS_Write(const void *buffer, int len, int h);
int FS_WriteFile(const char *qpath, const void *buffer, int size);
int FS_Delete(const char *filename);
void FS_Printf(int h, const char *fmt, ...);
int FS_FOpenFileWriteToDirForThread(const char *filename, const char *dir, const char *osbasepath, FsThread thread);
void FS_BuildOSPathForThread(const char *base, const char *game, const char *qpath, char *ospath, FsThread thread);
long long FS_GetHandleAndOpenFile(const char *filename, const char *ospath, FsThread thread);
int FS_PureIgnoreFiles(const char *filename);
int FS_AddFileToList(HunkUser *user, const char *name, const char **list, int nfiles);

namespace
{
// Dvar_GetString (universal/dvar.cpp), inlined
const char *GetString(const dvar_t *dvar)
{
	if (!dvar)
		return "";
	if (dvar->type != DVAR_TYPE_ENUM)
		return dvar->current.string;
	return dvar->domain.enumeration.stringCount ? dvar->domain.enumeration.strings[dvar->current.integer] : "";
}

// minizip's unzClose, inlined
void unzClose(unz_s *file)
{
	if (!file)
		return;
	if (file->pfile_in_zip_read)
		unzCloseCurrentFile(file);
	fclose(file->file);
	free(file);
}

// 0075D1E0  universal/com_files.cpp:1424, inlined: makes each directory of the path; false for one that climbs out
bool CreatePath(char *OSPath)
{
	if (strstr(OSPath, "..") || strstr(OSPath, "::"))
		return false;
	for (char *ofs = OSPath + 1; *ofs; ++ofs)
	{
		if (*ofs == '\\')
		{
			*ofs = 0;
			_mkdir(OSPath);
			*ofs = '\\';
		}
	}
	return true;
}

// qcommon/threads.cpp's, inlined: asked of Windows once in each thread
unsigned long Sys_GetCurrentThreadId()
{
	if (!g_currentThreadId)
		g_currentThreadId = GetCurrentThreadId();
	return g_currentThreadId;
}
}  // namespace

// 14045BF90  universal/com_files.cpp (name made up: the server's FS_HandleForFile and the open functions test for each
// thread themselves)
FsThread FS_GetCurrentThread()
{
	if (Sys_GetCurrentThreadId() == threadId[0])  // THREAD_CONTEXT_MAIN
		return FS_THREAD_MAIN;
	if (Sys_GetCurrentThreadId() == threadId[11])  // the database thread's
		return FS_THREAD_DATABASE;
	if (Sys_GetCurrentThreadId() == threadId[12])  // the stream thread's
		return FS_THREAD_STREAM;
	if (Sys_GetCurrentThreadId() == threadId[1])  // THREAD_CONTEXT_BACKEND
		return FS_THREAD_BACKEND;
	if (Sys_GetCurrentThreadId() == threadId[10])  // THREAD_CONTEXT_SERVER
		return FS_THREAD_SERVER;
	return FS_THREAD_INVALID;
}

// 0075D310  universal/com_files.cpp:1631 (14045C520)
void FS_FCloseFile(int h)
{
	Dvar_GetInt(fs_debug);  // for a print that is gone
	fileHandleData_t *handle = &fsh[h];
	if (handle->zipFile)
	{
		unzCloseCurrentFile(handle->handleFiles.file);
		if (handle->handleFiles.iwdIsClone)
			unzClose((unz_s *)handle->handleFiles.file);
		else
			handle->zipFile->hasOpenFile = 0;
	}
	else if (handle->handleFiles.file)
	{
		fclose((FILE *)handle->handleFiles.file);
	}
	memset(handle, 0, sizeof(*handle));
}

// 0075D500  universal/com_files.cpp:1741 (14045C6E0)
int FS_FOpenFileWriteToDirForThread(const char *filename, const char *dir, const char *, FsThread thread)
{
	char ospath[256];
	FS_BuildOSPathForThread(GetString(fs_homepath), dir, filename, ospath, FS_THREAD_MAIN);
	Dvar_GetInt(fs_debug);
	if (!CreatePath(ospath))
		return 0;
	return (int)FS_GetHandleAndOpenFile(filename, ospath, thread);
}

// 0075D980  universal/com_files.cpp:2084 (14045CA70): the files a pure server lets differ. The last extension is a
// macro's name the original never expanded.
int FS_PureIgnoreFiles(const char *filename)
{
	if (!I_stricmp(filename, "ban.txt"))
		return 1;
	const char *extension = Com_GetExtensionSubString(filename);
	if (*extension == '.')
		++extension;
	if (!I_stricmp(extension, "cfg"))
		return 1;
	return I_stricmp(extension, ".dm_NETWORK_PROTOCOL_VERSION") == 0;
}

// 0075DC30  universal/com_files.cpp:2905 (14045DD60)
int FS_Delete(const char *filename)
{
	char ospath[256];
	if (!*filename)
		return 0;
	FS_BuildOSPathForThread(GetString(fs_homepath), fs_gamedir, filename, ospath, FS_THREAD_MAIN);
	return remove(ospath) != -1;
}

// 0075DD00  universal/com_files.cpp:3000 (14045DDF0): one empty read is tried again; what was read before a second
int FS_Read(void *buffer, int len, long long h)
{
	if (!h)
		return 0;
	FILE *f = (FILE *)fsh[h].handleFiles.file;
	if (fsh[h].zipFile)
		return unzReadCurrentFile(f, buffer, (unsigned int)len);
	bool tries = false;
	int remaining = len;
	while (remaining)
	{
		const int read = (int)fread(buffer, 1, (size_t)(long long)remaining, f);
		if (read == 0)
		{
			if (tries)
				return len - remaining;
			tries = true;
		}
		else if (read == -1)
		{
			if (h >= 50 && h <= 60)  // the stream thread's handles
				return -1;
			Com_Error(ERR_FATAL, "\x15" "FS_Read: -1 bytes read");
		}
		buffer = (char *)buffer + read;
		remaining -= read;
	}
	return len;
}

// 0075DE00  universal/com_files.cpp:3086 (14045DEF0)
int FS_Write(const void *buffer, int len, int h)
{
	if (!h)
		return 0;
	FILE *f = (FILE *)fsh[h].handleFiles.file;
	bool tries = false;
	int remaining = len;
	while (remaining)
	{
		const int written = (int)fwrite(buffer, 1, (size_t)(long long)remaining, f);
		if (written == 0)
		{
			if (tries)
				return 0;
			tries = true;
		}
		else if (written == -1)
		{
			return 0;
		}
		remaining -= written;
		buffer = (const char *)buffer + written;
	}
	if (fsh[h].handleSync)
		fflush(f);
	return len;
}

// 0075DED0  universal/com_files.cpp:3600 (14045DFA0). A text of 4096 characters or more has no terminator, and its
// length is then taken from what follows it on the stack.
void FS_Printf(int h, const char *fmt, ...)
{
	char msg[4096];
	va_list argptr;
	va_start(argptr, fmt);
	_vsnprintf(msg, sizeof(msg), fmt, argptr);
	va_end(argptr);
	FS_Write(msg, (int)strlen(msg), h);
}

// 0075E210  universal/com_files.cpp:3944 (14045E030): what was written of a file that could not be finished is deleted
int FS_WriteFile(const char *qpath, const void *buffer, int size)
{
	const int f = FS_FOpenFileWriteToDirForThread(qpath, fs_gamedir, "", FS_THREAD_MAIN);
	if (!f)
		return 0;
	const int written = FS_Write(buffer, size, f);
	FS_FCloseFile(f);
	if (written == size)
		return 1;
	FS_Delete(qpath);
	return 0;
}

// 0075E580  universal/com_files.cpp:4290 (14045E2A0): the count after it, the same for a name that is there already
int FS_AddFileToList(HunkUser *user, const char *name, const char **list, int nfiles)
{
	if (nfiles == 0xFFFF)
		return nfiles;
	for (int i = 0; i < nfiles; ++i)
		if (!I_stricmp(name, list[i]))
			return nfiles;
	char *copy = (char *)Hunk_UserAlloc(user, (int)strlen(name) + 1, 1, nullptr);  // Hunk_CopyString
	strcpy(copy, name);
	list[nfiles] = copy;
	return nfiles + 1;
}

struct AddonMapDef
{
	const char *prefix;
	int prefixLen;
	int hasSuffix;  // name made up: an underscore comes after the prefix, and a name after it
};
extern const AddonMapDef g_addonMapDefs[2];

// 00760020  universal/com_files.cpp:6217 (140460790): a map with an addon's prefix, and its name without it
bool Com_IsAddonMap(const char *mapName, const char **pBaseMapName)
{
	for (const AddonMapDef &def : g_addonMapDefs)
	{
		if (I_strnicmp(mapName, def.prefix, def.prefixLen))
			continue;
		const char *string = mapName + def.prefixLen;
		const char *underscore = strchr(string, '_');
		if (def.hasSuffix && !underscore)
			continue;
		if (pBaseMapName)
		{
			*pBaseMapName = def.hasSuffix && I_strnicmp(string, "mp_", 3) && I_strnicmp(string, "zm_", 3)
				? underscore + 1 : string;
		}
		return true;
	}
	return false;
}
#endif
