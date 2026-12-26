// bdContentStreaming and bdPooledStorage use the same per-file results.
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include "demonware/bd_result_store.h"
#include "demonware/bd_byte_buffer_store.h"
#include <string.h>

extern "C" void BdFree(void *);
extern "C" TaskResult *BdConstructTaskResult(TaskResult *);
extern "C" void BdDestroyTaskResult(TaskResult *);
extern "C" bdTag *BdConstructTag(bdTag *);
extern "C" void BdDestroyTag(TaskResult *);
extern "C" TaskResult::Methods BdFileMetaDataVtable;
extern "C" TaskResult::Methods BdSummaryMetaHandlerVtable;

namespace
{
struct FileMetaData
{
	TaskResult base;
	unsigned long long m_fileID;
	unsigned m_createTime;
	unsigned m_modifedTime;
	unsigned m_fileSize;
	unsigned long long m_ownerID;
	char m_ownerName[64];
	unsigned short m_fileSlot;
	char m_fileName[128];
	char m_url[384];
	unsigned short m_category;
	unsigned m_numTags;
	unsigned char m_metaData[512];
	unsigned m_metaDataSize;
	unsigned m_summaryFileSize;
	bdTag m_tags[60];
	unsigned m_numCopiesMade;
	unsigned long long m_originID;
};
static_assert(__builtin_offsetof(FileMetaData, m_url) == 0xea);
static_assert(__builtin_offsetof(FileMetaData, m_tags) == 0x478);
static_assert(sizeof(FileMetaData) == 0xa28);

void ResetFile(FileMetaData *file)
{
	file->m_fileID = 0;
	file->m_fileSlot = 0;
	file->m_createTime = 0;
	file->m_modifedTime = 0;
	file->m_fileSize = 0;
	file->m_ownerID = 0;
	file->m_numTags = 0;
	file->m_metaDataSize = 0;
	file->m_summaryFileSize = 0;
	file->m_numCopiesMade = 0;
	file->m_originID = 0;
	memset(file->m_fileName, 0, sizeof(file->m_fileName));
	memset(file->m_url, 0, sizeof(file->m_url));
	memset(file->m_ownerName, 0, sizeof(file->m_ownerName));
	memset(file->m_metaData, 0, sizeof(file->m_metaData));
	// The tag count was reset before the original tag-clearing loop.
}
}

extern "C" FileMetaData *BdConstructFileMetaData(FileMetaData *file)
{
	BdConstructTaskResult(&file->base);
	file->base.vtable = &BdFileMetaDataVtable;
	ResetFile(file);
	for (bdTag &tag : file->m_tags)
		BdConstructTag(&tag);
	return file;
}

extern "C" void BdDestroyFileMetaData(FileMetaData *file)
{
	file->base.vtable = &BdFileMetaDataVtable;
	for (unsigned i = 60; i; --i)
		BdDestroyTag(&file->m_tags[i - 1].base);
	BdDestroyTaskResult(&file->base);
}

extern "C" FileMetaData *BdDeleteFileMetaData(FileMetaData *file, unsigned flags)
{
	BdDestroyFileMetaData(file);
	if ((flags & 1) && !(flags & 4))
		BdFree(file);
	return file;
}

extern "C" void BdFileMetaDataReset(FileMetaData *file)
{
	ResetFile(file);
}

extern "C" bool BdFileMetaDataDeserialize(FileMetaData *file, ByteBuffer **input)
{
	ResetFile(file);
	bool ok = BdByteBufferReadUInt64(*input, &file->m_fileID) &&
	          BdByteBufferReadUInt32(*input, &file->m_createTime) &&
	          BdByteBufferReadUInt32(*input, &file->m_modifedTime) &&
	          BdByteBufferReadUInt32(*input, &file->m_fileSize) &&
	          BdByteBufferReadUInt64(*input, &file->m_ownerID) &&
	          BdByteBufferReadString(*input, file->m_ownerName, sizeof(file->m_ownerName)) &&
	          BdByteBufferReadUInt16(*input, &file->m_fileSlot) &&
	          BdByteBufferReadString(*input, file->m_fileName, sizeof(file->m_fileName)) &&
	          BdByteBufferReadString(*input, file->m_url, sizeof(file->m_url)) &&
	          BdByteBufferReadUInt16(*input, &file->m_category);
	file->m_metaDataSize = sizeof(file->m_metaData);
	ok = ok && BdByteBufferReadBlob(*input, file->m_metaData, &file->m_metaDataSize) &&
	     BdByteBufferReadUInt32(*input, &file->m_summaryFileSize) &&
	     BdByteBufferReadArrayStart(*input, 10, &file->m_numTags);
	file->m_numTags /= 2;
	for (unsigned i = 0; ok && i < file->m_numTags; ++i)
	{
		TaskResult *tag = &file->m_tags[i].base;
		auto *copy = reinterpret_cast<BdReferencable *>(*input);
		if (copy)
			++copy->count;
		ok = tag->vtable->deserialize(tag, &copy);
	}
	BdByteBufferArrayEnd(&(*input)->reference);
	return FinishResultRead(input, ok &&
		BdByteBufferReadUInt32(*input, &file->m_numCopiesMade) &&
		BdByteBufferReadUInt64(*input, &file->m_originID));
}

extern "C" FileMetaData *BdConstructSummaryMetaHandler(FileMetaData *file)
{
	BdConstructFileMetaData(file);
	file->base.vtable = &BdSummaryMetaHandlerVtable;
	return file;
}

extern "C" void BdDestroySummaryMetaHandler(FileMetaData *file)
{
	file->base.vtable = &BdSummaryMetaHandlerVtable;
	BdDestroyFileMetaData(file);
}

extern "C" FileMetaData *BdDeleteSummaryMetaHandler(FileMetaData *file, unsigned flags)
{
	BdDestroySummaryMetaHandler(file);
	if ((flags & 1) && !(flags & 4))
		BdFree(file);
	return file;
}

extern "C" unsigned BdSummaryMetaHandlerSizeOf(const FileMetaData *)
{
	return 0x184;
}

extern "C" bool BdSummaryMetaHandlerDeserialize(FileMetaData *file, ByteBuffer **input)
{
	return FinishResultRead(input,
		BdByteBufferReadString(*input, file->m_url, sizeof(file->m_url)) &&
		BdByteBufferReadUInt32(*input, &file->m_fileSize));
}

namespace
{
struct ContentStreaming
{
	void **vtable;
	unsigned m_operation;
	unsigned m_state;
	void *m_uploadHandler;
	FileMetaData m_taskData;
	unsigned char beforeHttp[0x2018 - 0x18 - sizeof(FileMetaData)];
	struct Http
	{
		void **vtable;
	} m_http;
	unsigned char tail[0x2060 - 0x2020];
};

struct PooledStorage
{
	ContentStreaming base;
	unsigned long long m_pooledStoragefileID;
	bool m_fileIDReady;
};

static_assert(__builtin_offsetof(ContentStreaming, m_http) == 0x2018);
static_assert(__builtin_offsetof(PooledStorage, m_pooledStoragefileID) == 0x2060);
static_assert(sizeof(PooledStorage) == 0x2070);
}

extern "C" void *BdContentStreamingVtable[];
extern "C" void *BdPooledStorageVtable[];
extern "C" void BdDestroyContentStreamingBase(ContentStreaming *);
extern "C" void BdContentStreamingBaseHandlePreHTTPComplete(ContentStreaming *);

extern "C" ContentStreaming *BdDeleteContentStreaming(ContentStreaming *self, unsigned flags)
{
	self->vtable = BdContentStreamingVtable;
	BdDestroyContentStreamingBase(self);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" PooledStorage *BdDeletePooledStorage(PooledStorage *self, unsigned flags)
{
	self->base.vtable = BdPooledStorageVtable;
	BdDestroyContentStreamingBase(&self->base);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" unsigned BdContentStreamingGetMaxMetaDataSize(const ContentStreaming *)
{
	return 255;
}

extern "C" unsigned BdPooledStorageGetMaxMetaDataSize(const PooledStorage *)
{
	return 512;
}

extern "C" RemoteTask **BdContentStreamingBaseEmptyTask(ContentStreaming *, RemoteTask **out)
{
	*out = nullptr;
	return out;
}

extern "C" void BdContentStreamingCheckProgress(ContentStreaming *self, unsigned *bytes, float *speed)
{
	auto *http = &self->m_http;
	*bytes = reinterpret_cast<unsigned (*)(ContentStreaming::Http *)>(http->vtable[11])(http);
	*speed = reinterpret_cast<float (*)(ContentStreaming::Http *)>(http->vtable[12])(http);
}

extern "C" int BdContentStreamingGetLastHTTPError(ContentStreaming *self)
{
	auto *http = &self->m_http;
	return reinterpret_cast<int (*)(ContentStreaming::Http *)>(http->vtable[14])(http);
}

extern "C" bool BdContentStreamingReady(ContentStreaming *self)
{
	auto *http = &self->m_http;
	return reinterpret_cast<bool (*)(ContentStreaming::Http *)>(http->vtable[5])(http) && !self->m_operation;
}

extern "C" void BdPooledStorageHandlePreHTTPComplete(PooledStorage *self)
{
	BdContentStreamingBaseHandlePreHTTPComplete(&self->base);
	self->m_pooledStoragefileID = self->base.m_taskData.m_fileID;
	self->m_fileIDReady = true;
}

extern "C" bool BdPooledStorageIsFileIDReady(const PooledStorage *self)
{
	return self->m_fileIDReady;
}

extern "C" unsigned long long BdPooledStorageGetFileID(const PooledStorage *self)
{
	return self->m_fileIDReady ? self->m_pooledStoragefileID : 0;
}
#endif
