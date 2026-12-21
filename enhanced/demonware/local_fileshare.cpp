// enhanced/demonware/local_fileshare.cpp: the local Demonware service's content streaming (service 0x32), the
// player's File Share: what Theater, COD TV, a player's channel, custom games, screenshots and emblems save and list.
//
// Demonware splits each transfer between a lobby task and HTTP: a task asks for a URL (bdURL), the client moves the
// bytes to it over HTTP, and another task records what was moved. Here the URLs are the service's own
// (fileshareUrl), and the Store hook answers them in process (FileshareHttp, through bdHTTPRequest::start).
//
// - preUpload (5): name, slot, size, category, a 32-byte hash, a string. A pending upload for the slot, and one
//   bdURL: put/<slot>. The client PUTs the file there, then postUpload (6): name, slot, the bdURL's server type and
//   index, size, category, [metadata], tags, a string; the file is recorded and its bdFileID returned.
// - preUploadSummary (0x11): file ID, size, tags, hash, then a PUT to summary/<slot>; postUploadSummary (0x12): file
//   ID, size. The summary is the file's thumbnail and description.
// - listFilesByOwners (0x0E): owners, start date, max, offset, category (0: any); getFileMetaDataByID (1): file IDs.
//   Each file a bdFileMetaData.
// - preDownload (9): file ID, size: its bdFileMetaData with get/<slot>. preDownloadSummary (0x13): file ID: one
//   with summary-get/<slot> and the summary's size.
// - preDelete (8): slot: a bdURL, delete/<slot>; the DELETE removes the file and its summary.
// - listAllPublisherFiles (3): start date, max, offset, category. The publisher's files, here the message of the
//   day's image (local_motd_image.cpp, or motdImageName + ".png" from the publisher folder), each a bdFileMetaData
//   with publisher/<n>. preDownloadPublisherFile (0x0A): file ID, the client's buffer size: the same, with its URL.
//
// Files are kept by the platform (ReadFileshareFile...): file<slot>, summary<slot>, and index, the records. One
// owner: the local player (IsLocalUser); a file ID is fileIdPrefix | slot.
#if defined(T6_STORE) || defined(T6_HOST_TEST)
#include "enhanced/local_service_core.h"

namespace LocalService
{
namespace core
{
namespace
{
constexpr u64 fileIdPrefix = 0x5436460000000000ull;  // "T6F"
constexpr unsigned maxRecords = 128, maxPending = 8, maxTags = 16, maxMetadata = 512, maxName = 128;

// A recorded file, as kept in index
struct Record
{
	u16 slot, category;
	unsigned size, created, modified, summarySize;
	char name[maxName + 1];
	u8 metadata[maxMetadata];
	u16 metadataSize;
	u8 tagCount;
	u64 tags[2 * maxTags];
};

struct Index
{
	char magic[4];  // T6FS
	unsigned version, count;
	Record records[maxRecords];
};

// An upload between its preUpload and its postUpload
struct PendingUpload
{
	bool used, received;
	u16 slot, category;
	unsigned size;
	char name[maxName + 1];
};

// under Lock()
Index s_index;
bool s_loaded;
PendingUpload s_uploads[maxPending];

void FileName(char out[32], const char *kind, unsigned slot)
{
	unsigned k = 0;
	while (*kind)
		out[k++] = *kind++;
	char digits[8];
	unsigned d = 0;
	do
		digits[d++] = char('0' + slot % 10);
	while (slot /= 10);
	while (d)
		out[k++] = digits[--d];
	out[k] = 0;
}

void Load()
{
	if (s_loaded)
		return;
	s_loaded = true;
	const int size = ReadFileshareFile("index", reinterpret_cast<u8 *>(&s_index), sizeof(s_index));
	const unsigned header = unsigned(__builtin_offsetof(Index, records));
	if (size < int(header) || memcmp(s_index.magic, "T6FS", 4) || s_index.version != 1 ||
	    s_index.count > maxRecords || unsigned(size) != header + s_index.count * sizeof(Record))
	{
		memset(&s_index, 0, sizeof(s_index));
		memcpy(s_index.magic, "T6FS", 4);
		s_index.version = 1;
	}
}

bool Save()
{
	return WriteFileshareFile("index", reinterpret_cast<const u8 *>(&s_index),
	                          unsigned(__builtin_offsetof(Index, records)) + s_index.count * unsigned(sizeof(Record)));
}

Record *FindSlot(unsigned slot)
{
	for (unsigned i = 0; i < s_index.count; ++i)
		if (s_index.records[i].slot == slot)
			return &s_index.records[i];
	return nullptr;
}

Record *FindId(u64 id) { return (id & ~u64(0xFFFF)) == fileIdPrefix ? FindSlot(unsigned(id & 0xFFFF)) : nullptr; }

void Remove(Record *record)
{
	const unsigned i = unsigned(record - s_index.records);
	memmove(record, record + 1, (s_index.count - i - 1) * sizeof(Record));
	--s_index.count;
}

PendingUpload *FindUpload(unsigned slot)
{
	for (PendingUpload &u : s_uploads)
		if (u.used && u.slot == slot)
			return &u;
	return nullptr;
}

void Url(char out[96], const char *kind, unsigned slot)
{
	char tail[32];
	FileName(tail, kind, slot);
	const unsigned base = unsigned(sizeof(fileshareUrl)) - 1;
	memcpy(out, fileshareUrl, base);
	memcpy(out + base, tail, strlen(tail) + 1);
}

// bdURL: the URL, a server type, a server index, the file ID
void PutUrl(Reply &r, const char *kind, unsigned slot)
{
	char url[96];
	Url(url, kind, slot);
	PutString(r.results, url);
	PutUInt16(r.results, 0);
	PutString(r.results, "");
	PutUInt64(r.results, fileIdPrefix | slot);
	++r.count;
}

u64 Owner()
{
	const u64 xuid = LocalPlayerXuid();
	return xuid ? xuid : localUserID;
}

// bdFileMetaData, as bdFileMetaData::deserialize reads it; url names where the bytes are, size their size
void PutMetaData(Reply &r, const Record &record, const char *kind, unsigned size)
{
	char url[96];
	Url(url, kind, record.slot);
	Out &o = r.results;
	PutUInt64(o, fileIdPrefix | record.slot);
	PutUInt32(o, record.created);
	PutUInt32(o, record.modified);
	PutUInt32(o, size);
	PutUInt64(o, Owner());
	PutString(o, "Local Player");
	PutUInt16(o, record.slot);
	PutString(o, record.name);
	PutString(o, url);
	PutUInt16(o, record.category);
	PutBlob(o, record.metadata, record.metadataSize);
	PutUInt32(o, record.summarySize);
	PutUInt64s(o, record.tags, 2u * record.tagCount);
	PutUInt32(o, 0);  // copies made
	PutUInt64(o, 0);  // origin
	++r.count;
}

// the room one bdFileMetaData can take (with a full metadata blob)
constexpr unsigned metaDataRoom = 1200;

void PreUpload(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	char name[maxName + 1];
	in.String(name, sizeof(name));
	const unsigned slot = in.UInt16(), size = in.UInt32(), category = in.UInt16();
	const u8 *hash;
	unsigned hashSize;
	in.Blob(hash, hashSize);
	if (!in.ok || !name[0])
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	if (size > maxFileshareFile)
	{
		r.status = BD_CONTENTSTREAMING_STORAGE_SPACE_EXCEEDED;
		return;
	}
	Lock();
	Load();
	PendingUpload *u = FindUpload(slot);
	for (unsigned i = 0; !u && i < maxPending; ++i)
		if (!s_uploads[i].used)
			u = &s_uploads[i];
	const bool room = u && (FindSlot(slot) || s_index.count < maxRecords);
	if (room)
	{
		*u = PendingUpload{true, false, u16(slot), u16(category), size, {}};
		memcpy(u->name, name, strlen(name) + 1);
	}
	Unlock();
	if (!room)
	{
		r.status = BD_CONTENTSTREAMING_NUM_FILES_EXCEEDED;
		return;
	}
	PutUrl(r, "put/", slot);
}

void PostUpload(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	char name[maxName + 1];
	in.String(name, sizeof(name));
	// the slot, then the bdURL preUpload gave it (its server type and index), which here say nothing
	const unsigned slot = in.UInt16();
	char serverIndex[64];
	in.UInt16();
	in.String(serverIndex, sizeof(serverIndex));
	const unsigned size = in.UInt32(), category = in.UInt16();
	const u8 *metadata = nullptr;
	unsigned metadataSize = 0;
	if (in.ok && in.n && *in.p == typeBlob)
		in.Blob(metadata, metadataSize);
	u64 tags[2 * maxTags];
	unsigned tagCount = 0;
	in.UInt64s(tags, 2 * maxTags, tagCount);
	if (!in.ok || metadataSize > maxMetadata || tagCount % 2)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	Load();
	PendingUpload *u = FindUpload(slot);
	unsigned status = BD_NO_ERROR;
	if (!u || !u->received || u->size != size)
		status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
	else
	{
		Record *record = FindSlot(slot);
		const unsigned now = unsigned(UnixTime());
		const unsigned created = record ? record->created : now;
		if (!record)
			record = &s_index.records[s_index.count++];
		*record = Record{};
		record->slot = u16(slot);
		record->category = u16(category);
		record->size = size;
		record->created = created;
		record->modified = now;
		memcpy(record->name, name, strlen(name) + 1);
		if (metadataSize)
			memcpy(record->metadata, metadata, metadataSize);
		record->metadataSize = u16(metadataSize);
		record->tagCount = u8(tagCount / 2);
		memcpy(record->tags, tags, tagCount * sizeof(u64));
		if (!Save())
			status = BD_HANDLE_TASK_FAILED;
		*u = PendingUpload{};
	}
	Unlock();
	r.status = status;
	if (status == BD_NO_ERROR)
	{
		PutUInt64(r.results, fileIdPrefix | slot);
		r.count = 1;
	}
}

void ListFilesByOwners(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	u64 owners[64];
	unsigned ownerCount = 0;
	in.UInt64s(owners, 64, ownerCount);
	in.UInt32();  // the start date
	const unsigned max = in.UInt16(), offset = in.UInt16(), category = in.UInt16();
	if (!in.ok)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	bool local = false;
	for (unsigned i = 0; i < ownerCount; ++i)
		local |= IsLocalUser(owners[i]);
	if (!local)
		return;
	Lock();
	Load();
	unsigned skipped = 0;
	for (unsigned i = 0; i < s_index.count && r.count < max; ++i)
	{
		const Record &record = s_index.records[i];
		if (category && record.category != category)
			continue;
		if (skipped++ < offset)
			continue;
		if (r.results.capacity - r.results.size < metaDataRoom)
			break;
		PutMetaData(r, record, "get/", record.size);
	}
	Unlock();
}

void GetFileMetaDataById(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	u64 ids[64];
	unsigned count = 0;
	in.UInt64s(ids, 64, count);
	if (!in.ok)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	Load();
	for (unsigned i = 0; i < count; ++i)
		if (const Record *record = FindId(ids[i]))
		{
			if (r.results.capacity - r.results.size < metaDataRoom)
				break;
			PutMetaData(r, *record, "get/", record->size);
		}
	Unlock();
}

// preDownload (the file) and preDownloadSummary (its summary): the bdFileMetaData that says where the bytes are
void PreDownload(const u8 *p, unsigned n, Reply &r, bool summary)
{
	In in{p, n};
	const u64 id = in.UInt64();
	if (!in.ok)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	Load();
	const Record *record = FindId(id);
	if (record && (!summary || record->summarySize))
		PutMetaData(r, *record, summary ? "summary-get/" : "get/", summary ? record->summarySize : record->size);
	else
		r.status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
	Unlock();
}

void PreDelete(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	const unsigned slot = in.UInt16();
	if (!in.ok)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	Load();
	const bool found = FindSlot(slot) != nullptr;
	Unlock();
	if (!found)
	{
		r.status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
		return;
	}
	PutUrl(r, "delete/", slot);
}

void PreUploadSummary(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	const u64 id = in.UInt64();
	const unsigned size = in.UInt32();
	if (!in.ok || size > maxFileshareFile)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	Load();
	const Record *record = FindId(id);
	const unsigned slot = record ? record->slot : 0;
	Unlock();
	if (!record)
	{
		r.status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
		return;
	}
	PutUrl(r, "summary-put/", slot);
}

void PostUploadSummary(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	const u64 id = in.UInt64();
	const unsigned size = in.UInt32();
	if (!in.ok)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	Load();
	Record *record = FindId(id);
	if (!record)
		r.status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
	else
	{
		record->summarySize = size;
		if (!Save())
			r.status = BD_HANDLE_TASK_FAILED;
	}
	Unlock();
}

// "put/400" and the like: the kind (with its slash) and the slot
// The publisher's files: one, the message of the day's image, made (or read) once
constexpr u64 publisherIdPrefix = 0x5436465000000000ull;  // "T6FP"
constexpr unsigned motdImageIndex = 1, maxPublisherFile = 128u << 10;  // the thumbnail viewer's download buffer
u8 *s_motdImage;
unsigned s_motdImageSize, s_motdImageTime;

bool MotdImageReady()
{
	if (s_motdImage)
		return s_motdImageSize != 0;
	s_motdImage = static_cast<u8 *>(Allocate(maxPublisherFile));
	if (!s_motdImage)
		return false;
	int size = -1;
	if (HasPublisherFolder())
	{
		char name[64];
		const unsigned n = unsigned(strlen(motdImageName));
		memcpy(name, motdImageName, n);
		memcpy(name + n, ".png", 5);
		size = ReadPublisherFile(name, s_motdImage, maxPublisherFile);
	}
	s_motdImageSize = size > 0 && unsigned(size) <= maxPublisherFile ? unsigned(size)
	                                                                  : MotdImage(s_motdImage, maxPublisherFile);
	s_motdImageTime = unsigned(UnixTime());
	return s_motdImageSize != 0;
}

void PutPublisherMetaData(Reply &r)
{
	char url[96];
	const unsigned base = unsigned(sizeof(fileshareUrl)) - 1;
	memcpy(url, fileshareUrl, base);
	memcpy(url + base, "publisher/1", 12);
	Out &o = r.results;
	PutUInt64(o, publisherIdPrefix | motdImageIndex);
	PutUInt32(o, s_motdImageTime);
	PutUInt32(o, s_motdImageTime);
	PutUInt32(o, s_motdImageSize);
	PutUInt64(o, 0);  // the publisher owns it
	PutString(o, "");
	PutUInt16(o, 0);
	PutString(o, motdImageName);
	PutString(o, url);
	PutUInt16(o, motdImageCategory);
	static const u8 noMetadata = 0;
	static const u64 noTags = 0;
	PutBlob(o, &noMetadata, 0);
	PutUInt32(o, 0);  // no summary
	PutUInt64s(o, &noTags, 0);
	PutUInt32(o, 0);  // copies made
	PutUInt64(o, 0);  // origin
	++r.count;
}

void ListAllPublisherFiles(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	in.UInt32();  // the start date
	const unsigned max = in.UInt16(), offset = in.UInt16(), category = in.UInt16();
	if (!in.ok)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	if (max && !offset && (!category || category == motdImageCategory) && MotdImageReady())
		PutPublisherMetaData(r);
	Unlock();
}

void PreDownloadPublisherFile(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	const u64 id = in.UInt64();
	in.UInt32();  // the client's buffer size
	if (!in.ok)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	if (id == (publisherIdPrefix | motdImageIndex) && MotdImageReady())
		PutPublisherMetaData(r);
	else
		r.status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
	Unlock();
}

bool ParsePath(const char *path, const char *kind, unsigned &slot)
{
	if (!StartsWith(path, kind))
		return false;
	const char *d = path + strlen(kind);
	if (!*d)
		return false;
	slot = 0;
	for (; *d; ++d)
	{
		if (*d < '0' || *d > '9' || slot > 0xFFFF)
			return false;
		slot = slot * 10 + unsigned(*d - '0');
	}
	return slot <= 0xFFFF;
}
}  // namespace

void FileshareTask(u8 task, const u8 *p, unsigned n, Reply &r)
{
	switch (task)
	{
	case 1: GetFileMetaDataById(p, n, r); break;
	case 3: ListAllPublisherFiles(p, n, r); break;
	case 0x0a: PreDownloadPublisherFile(p, n, r); break;
	case 5: PreUpload(p, n, r); break;
	case 6: PostUpload(p, n, r); break;
	case 8: PreDelete(p, n, r); break;
	case 9: PreDownload(p, n, r, false); break;
	case 14: ListFilesByOwners(p, n, r); break;
	case 0x11: PreUploadSummary(p, n, r); break;
	case 0x12: PostUploadSummary(p, n, r); break;
	case 0x13: PreDownload(p, n, r, true); break;
	default: r.status = BD_SERVICE_NOT_AVAILABLE; break;
	}
}
}  // namespace core

unsigned FileshareHttp(const char *url, const u8 *body, unsigned bodySize, u8 *out, unsigned capacity,
                       unsigned &outSize)
{
	using namespace core;
	outSize = 0;
	if (!StartsWith(url, fileshareUrl))
		return 0;
	const char *path = url + sizeof(fileshareUrl) - 1;
	unsigned slot;
	char name[32];
	unsigned status = 404;
	Lock();
	Load();
	if (ParsePath(path, "put/", slot))
	{
		PendingUpload *u = FindUpload(slot);
		FileName(name, "file", slot);
		if (u && body && bodySize == u->size && WriteFileshareFile(name, body, bodySize))
		{
			u->received = true;
			status = 200;
		}
		else if (u)
			status = 400;
	}
	else if (ParsePath(path, "summary-put/", slot))
	{
		FileName(name, "summary", slot);
		if (FindSlot(slot))
			status = body && WriteFileshareFile(name, body, bodySize) ? 200 : 400;
	}
	else if (ParsePath(path, "get/", slot) || ParsePath(path, "summary-get/", slot))
	{
		const bool summary = path[0] == 's';
		const Record *record = FindSlot(slot);
		FileName(name, summary ? "summary" : "file", slot);
		const unsigned size = record ? (summary ? record->summarySize : record->size) : 0;
		if (record && size > capacity)
			status = 413;
		else if (record)
		{
			const int read = ReadFileshareFile(name, out, capacity);
			if (read == int(size))
			{
				outSize = size;
				status = 200;
			}
			else
				status = 500;
		}
	}
	else if (ParsePath(path, "publisher/", slot))
	{
		if (slot == motdImageIndex && MotdImageReady() && s_motdImageSize <= capacity)
		{
			memcpy(out, s_motdImage, s_motdImageSize);
			outSize = s_motdImageSize;
			status = 200;
		}
		else if (slot == motdImageIndex && s_motdImageSize)
			status = 413;
	}
	else if (ParsePath(path, "delete/", slot))
	{
		if (Record *record = FindSlot(slot))
		{
			FileName(name, "file", slot);
			DeleteFileshareFile(name);
			FileName(name, "summary", slot);
			DeleteFileshareFile(name);
			Remove(record);
			status = Save() ? 200 : 500;
		}
	}
	Unlock();
	return status;
}
}  // namespace LocalService
#endif
