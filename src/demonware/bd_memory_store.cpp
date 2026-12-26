// bdMemory callback slots and bdString's reference-counted character data.
#ifdef T6_STORE
#include <string.h>

using Size = __SIZE_TYPE__;
using Allocate = void *(*)(Size);
using Deallocate = void (*)(void *);
using Reallocate = void *(*)(void *, Size);
using AlignedAllocate = void *(*)(Size, Size);
using AlignedReallocate = void *(*)(void *, Size, Size);

extern "C" void DebugBreak();
extern "C" Allocate BdAllocateFunc;
extern "C" Deallocate BdDeallocateFunc;
extern "C" Reallocate BdReallocateFunc;
extern "C" AlignedAllocate BdAlignedAllocateFunc;
extern "C" Deallocate BdAlignedDeallocateFunc;
extern "C" AlignedReallocate BdAlignedReallocateFunc;

extern "C" void BdSetAllocate(Allocate fn)
{
	BdAllocateFunc = fn;
}

extern "C" void BdSetDeallocate(Deallocate fn)
{
	BdDeallocateFunc = fn;
}

extern "C" void BdSetReallocate(Reallocate fn)
{
	BdReallocateFunc = fn;
}

extern "C" void BdSetAlignedAllocate(AlignedAllocate fn)
{
	BdAlignedAllocateFunc = fn;
}

extern "C" void BdSetAlignedDeallocate(Deallocate fn)
{
	BdAlignedDeallocateFunc = fn;
}

extern "C" void BdSetAlignedReallocate(AlignedReallocate fn)
{
	BdAlignedReallocateFunc = fn;
}

extern "C" void *BdAllocate(Size size)
{
	if (!BdAllocateFunc)
		return nullptr;
	void *data = BdAllocateFunc(size);
	if (!data)
		DebugBreak();
	return data;
}

extern "C" void BdFree(void *object)
{
	if (BdDeallocateFunc)
		BdDeallocateFunc(object);
}

extern "C" void *BdReallocate(void *object, Size size)
{
	if (!BdReallocateFunc)
		return nullptr;
	void *data = BdReallocateFunc(object, size);
	if (!data)
		DebugBreak();
	return data;
}

extern "C" void *BdCalloc(Size count, Size size)
{
	const Size bytes = count * size;
	void *data = BdAllocate(bytes);
	if (data)
		memset(data, 0, bytes);
	return data;
}

extern "C" char *BdStringEmptyPointer;
extern "C" char BdStringEmptyData[];
extern "C" unsigned BdStringEmptyReferences;

namespace
{
struct StringHeader
{
	unsigned references;
	Size length;
	Size capacity;
};
static_assert(sizeof(StringHeader) == 0x18);

StringHeader *Header(char *text)
{
	return reinterpret_cast<StringHeader *>(text) - 1;
}

char *NewString(Size length)
{
	Size capacity = (length + 64) & ~Size(63);
	auto *header = static_cast<StringHeader *>(BdAllocate(sizeof(StringHeader) + capacity));
	header->references = 1;
	header->capacity = capacity;
	header->length = length;
	return reinterpret_cast<char *>(header + 1);
}

void Release(StringHeader *header)
{
	if (!--header->references)
		BdFree(header);
}
}

extern "C" void **BdInitEmptyString(void **self)
{
	*BdStringEmptyPointer = 0;
	*self = BdStringEmptyData;
	++BdStringEmptyReferences;
	return self;
}

extern "C" void **BdInitStringFromBytes(void **self, const char *text, Size length)
{
	if (!length)
		return BdInitEmptyString(self);
	*self = NewString(length);
	memcpy(*self, text, length);
	static_cast<char *>(*self)[length] = 0;
	return self;
}

extern "C" void **BdInitStringFromCString(void **self, const char *text)
{
	const Size length = strlen(text);
	if (!length)
		return BdInitEmptyString(self);
	*self = NewString(length);
	memcpy(*self, text, length + 1);
	return self;
}

extern "C" char **BdStringAssign(char **self, char *const *other)
{
	if (*self != *other)
	{
		Release(Header(*self));
		*self = *other;
		++Header(*self)->references;
	}
	return self;
}

extern "C" char **BdStringAssignCString(char **self, const char *text)
{
	const Size length = strlen(text);
	StringHeader *header = Header(*self);
	if (header->references <= 1 && header->capacity >= length + 1)
		header->length = length;
	else
	{
		Release(header);
		*self = NewString(length);
	}
	memcpy(*self, text, length + 1);
	return self;
}

extern "C" bool BdStringEquals(char *const *lhs, char *const *rhs)
{
	return strcmp(*lhs, *rhs) == 0;
}

extern "C" Size BdStringLength(char *const *self)
{
	return Header(*self)->length;
}
#endif
