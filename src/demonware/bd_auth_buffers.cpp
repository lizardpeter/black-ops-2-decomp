#ifdef T6_STORE
#include "demonware/bd_http_auth.h"

extern "C" void BdFree(void *);

namespace
{
struct RequestBuffers
{
	unsigned char prefix[0x808];
	void *download;
	unsigned downloadSize;
	const void *upload;
	unsigned uploadSize;
};

static_assert(__builtin_offsetof(RequestBuffers, download) == 0x808);
static_assert(__builtin_offsetof(RequestBuffers, downloadSize) == 0x810);
static_assert(__builtin_offsetof(RequestBuffers, upload) == 0x818);
static_assert(__builtin_offsetof(RequestBuffers, uploadSize) == 0x820);

// A bdString points just past its allocation header, including empty strings.
struct StringHeader
{
	unsigned references;
	unsigned char rest[0x14];
};
static_assert(sizeof(StringHeader) == 0x18);

StringHeader *Header(void *data)
{
	return static_cast<StringHeader *>(data) - 1;
}
}

extern "C" bool BdHttpSetDownload(RequestBuffers *request, void *data, unsigned size)
{
	if (!data || !size)
		return false;
	request->download = data;
	request->downloadSize = size;
	return true;
}

extern "C" bool BdHttpSetUpload(RequestBuffers *request, const void *data, unsigned size)
{
	if (!data || !size)
		return false;
	request->upload = data;
	request->uploadSize = size;
	return true;
}

extern "C" const char *const *BdGdkAuthTaskError(void *task)
{
	return &static_cast<BdGdkAsyncAuthTask *>(task)->error;
}

extern "C" void *BdGdkAuthTaskUser(void *task)
{
	return static_cast<BdGdkAsyncAuthTask *>(task)->user;
}

extern "C" const void *BdGdkAuthTaskToken(void *task)
{
	return &static_cast<BdGdkAsyncAuthTask *>(task)->token;
}

extern "C" void **BdCopyAuthString(void **dest, const void *source)
{
	*dest = *static_cast<void *const *>(source);
	++Header(*dest)->references;
	return dest;
}

extern "C" void BdDestroyAuthString(void **value)
{
	auto *header = Header(*value);
	if (--header->references == 0)
		BdFree(header);
}
#endif
