// universal/com_files.h: files on disk and in .iwd archives, Store x64 layout.
#pragma once

#ifdef T6_STORE

struct iwd_t;

enum FsThread
{
	FS_THREAD_MAIN = 0,
	FS_THREAD_STREAM = 1,
	FS_THREAD_DATABASE = 2,
	FS_THREAD_BACKEND = 3,
	FS_THREAD_SERVER = 4,
	FS_THREAD_COUNT = 5,
	FS_THREAD_INVALID = 6,
};

struct qfile_us
{
	void *file;  // qfile_gus: a FILE, or an open archive's
	int iwdIsClone;
};

struct fileHandleData_t
{
	qfile_us handleFiles;
	int handleSync;
	int fileSize;
	int zipFilePos;
	iwd_t *zipFile;
	int streamed;
	char name[256];
};
static_assert(sizeof(fileHandleData_t) == 0x130, "fileHandleData_t (Store)");
static_assert(__builtin_offsetof(fileHandleData_t, handleSync) == 0x10, "fileHandleData_t.handleSync (Store)");
static_assert(__builtin_offsetof(fileHandleData_t, fileSize) == 0x14, "fileHandleData_t.fileSize (Store)");
static_assert(__builtin_offsetof(fileHandleData_t, zipFile) == 0x20, "fileHandleData_t.zipFile (Store)");
static_assert(__builtin_offsetof(fileHandleData_t, streamed) == 0x28, "fileHandleData_t.streamed (Store)");

// A handle is an index into fsh, 0 for none; 64 bits wide in the Store.
extern fileHandleData_t fsh[70];
extern int store_142155E08;  // com_fileAccessed

FsThread FS_GetCurrentThread();
int FS_FOpenFileReadForThread(const char *filename, long long *file, FsThread thread);
int FS_Read(void *buffer, int len, long long h);
void FS_FCloseFile(int h);

#endif
