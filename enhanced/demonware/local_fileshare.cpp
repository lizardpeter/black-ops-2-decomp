// enhanced/demonware/local_fileshare.cpp: the local Demonware service's content streaming (service 0x32), the
// player's File Share: what Theater, COD TV, a player's channel, custom games, screenshots and emblems save and list.
//
// Demonware splits each transfer between a lobby task and HTTP: a task asks for a URL (bdURL), the client moves the
// bytes to it over HTTP, and another task records what was moved. Here the URLs are the service's own
// (fileshareUrl), and the Store hook answers them in process (FileshareHttp, through bdHTTPRequest::start).
//
// - preUpload (5): name, slot, size, category, a 32-byte hash, a string. A pending upload for the slot, and one
//   bdURL: put/<slot>. The client PUTs the file there, then postUpload (6): name, slot, the bdURL's server type and
//   index, size, category, [metadata], tags, a string; the file is recorded and its bdFileID returned. An edited film
//   from Theater has no size at preUpload (0) and is streamed as a match's is (FilmUpload).
// - preUploadSummary (0x11): file ID, size, tags, hash, then a PUT to summary/<slot>; postUploadSummary (0x12): file
//   ID, size. The summary is the file's thumbnail and description.
// - listFilesByOwners (0x0E): owners, start date, max, offset, category (0: any); getFileMetaDataByID (1): how many, file
//   IDs. Each file a bdFileMetaData.
// - preDownload (9): file ID, size: its bdFileMetaData with get/<slot>. preDownloadSummary (0x13): file ID: one
//   with summary-get/<slot> and the summary's size.
// - preCopy (0x0F from pooled storage, 0x14 from the fileshare) and postCopy (0x10): a file to a slot, as Theater saves
//   a match's film and the emblems' Create a Copy one of the player's own; between them an HTTP COPY
//   from get/<n> or pool-get/<n> to copy/<slot>, and one for the summary (FileshareCopy).
// - preDelete (8): slot: a bdURL, delete/<slot>; the DELETE removes the file and its summary.
// - listAllPublisherFiles (3): start date, max, offset, category. The publisher's files, here the message of the
//   day's image (local_motd_image.cpp's, the online server's, or motdImageName + ".png" from the publisher folder),
//   each a bdFileMetaData
//   with publisher/<n>. preDownloadPublisherFile (0x0A): file ID, the client's buffer size: the same, with its URL.
//
// Pooled storage (service 0x3A, bdPooledStorage) keeps the films of matches the same way, by file ID, not slot:
//
// - preUpload (5): name, category, tags, a server cluster's name: a bdURL, pool-put/<n>, whose file ID is the film's.
//   The host starts it as the match starts, and streams the film while it records (FilmUpload); its size is known at
//   the end. postUpload (6): file ID, the bdURL's server type and index, the size: the file ID.
// - preUploadSummary (0x11): file ID, size, metadata, tags, which the film's record keeps; postUploadSummary (0x12),
//   preDownload (9), preDownloadSummary (0x13) and getPooledMetaDataByID (1) are the fileshare's.
// - The newest maxFilms are kept.
//
// Files are kept by the platform (ReadFileshareFile...): file<slot>, summary<slot>, and index, the records; film<n>,
// filmsummary<n> and filmindex. One owner: the local player (IsLocalUser); a file ID is its store's prefix | slot.
#if defined(T6_STORE) || defined(T6_HOST_TEST)
#include "enhanced/local_service_core.h"

namespace LocalService
{
namespace core
{
namespace
{
// The two stores: the fileshare's slots and the pooled films
enum Store : u8
{
	slots,
	films,
	storeCount,
};
constexpr u64 idPrefix[storeCount] = {0x5436460000000000ull, 0x5436464600000000ull};  // "T6F", "T6FF"
const char *const indexNames[storeCount] = {"index", "filmindex"};
const char *const fileNames[storeCount] = {"file", "film"};
const char *const summaryNames[storeCount] = {"summary", "filmsummary"};
constexpr unsigned maxFilms = 50;
constexpr unsigned categoryVideo = 0x8000;  // and 0x8001 in Zombies
constexpr u64 tagWinner = 4, tagLoser = 8, tagPlayer = 9;  // a film's tags whose values are its players' IDs
constexpr unsigned maxRecords = 128, maxPending = 8, maxTags = 60, maxMetadata = 512, maxName = 128;

// A recorded file, as kept in index (as many tags as bdFileMetaData holds: a film has one for each player)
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

constexpr unsigned indexVersion = 2;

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
	Store store;
	u16 slot, category;
	unsigned size;
	char name[maxName + 1];
	u8 tagCount;
	u64 tags[2 * maxTags];
};

// under Lock()
Index s_indexes[storeCount];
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
	for (unsigned store = 0; store < storeCount; ++store)
	{
		Index &index = s_indexes[store];
		const int size = ReadFileshareFile(indexNames[store], reinterpret_cast<u8 *>(&index), sizeof(index));
		const unsigned header = unsigned(__builtin_offsetof(Index, records));
		if (size < int(header) || memcmp(index.magic, "T6FS", 4) || index.version != indexVersion || index.count > maxRecords ||
		    unsigned(size) != header + index.count * sizeof(Record))
		{
			memset(&index, 0, sizeof(index));
			memcpy(index.magic, "T6FS", 4);
			index.version = indexVersion;
		}
	}
}

bool Save(Store store)
{
	const Index &index = s_indexes[store];
	return WriteFileshareFile(indexNames[store], reinterpret_cast<const u8 *>(&index),
	                          unsigned(__builtin_offsetof(Index, records)) + index.count * unsigned(sizeof(Record)));
}

Record *FindSlot(Store store, unsigned slot)
{
	Index &index = s_indexes[store];
	for (unsigned i = 0; i < index.count; ++i)
		if (index.records[i].slot == slot)
			return &index.records[i];
	return nullptr;
}

// A file by its ID, and which store it is in
Record *FindId(u64 id, Store &store)
{
	for (unsigned k = 0; k < storeCount; ++k)
		if ((id & ~u64(0xFFFF)) == idPrefix[k])
			return FindSlot(store = Store(k), unsigned(id & 0xFFFF));
	return nullptr;
}

// Deletes a file, its summary and its record
bool Remove(Store store, Record *record)
{
	char name[32];
	FileName(name, fileNames[store], record->slot);
	DeleteFileshareFile(name);
	FileName(name, summaryNames[store], record->slot);
	DeleteFileshareFile(name);
	Index &index = s_indexes[store];
	ForgetVote(idPrefix[store] | record->slot);
	const unsigned i = unsigned(record - index.records);
	memmove(record, record + 1, (index.count - i - 1) * sizeof(Record));
	--index.count;
	return Save(store);
}

PendingUpload *FindUpload(Store store, unsigned slot)
{
	for (PendingUpload &u : s_uploads)
		if (u.used && u.store == store && u.slot == slot)
			return &u;
	return nullptr;
}

PendingUpload *NewUpload(Store store, unsigned slot)
{
	PendingUpload *u = FindUpload(store, slot);
	for (unsigned i = 0; !u && i < maxPending; ++i)
		if (!s_uploads[i].used)
			u = &s_uploads[i];
	if (u)
	{
		*u = PendingUpload{};
		u->used = true;
		u->store = store;
		u->slot = u16(slot);
	}
	return u;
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
void PutUrl(Reply &r, const char *kind, Store store, unsigned slot)
{
	char url[96];
	Url(url, kind, slot);
	PutString(r.results, url);
	PutUInt16(r.results, 0);
	PutString(r.results, "");
	PutUInt64(r.results, idPrefix[store] | slot);
	++r.count;
}

u64 Owner() { return AccountUserId(); }

// bdFileMetaData, as bdFileMetaData::deserialize reads it; url names where the bytes are, size their size
void PutMetaData(Reply &r, Store store, const Record &record, const char *kind, unsigned size)
{
	char url[96];
	Url(url, kind, record.slot);
	Out &o = r.results;
	PutUInt64(o, idPrefix[store] | record.slot);
	PutUInt32(o, record.created);
	PutUInt32(o, record.modified);
	PutUInt32(o, size);
	PutUInt64(o, Owner());
	char name[accountNameSize];
	AccountName(name);
	PutString(o, name);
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
constexpr unsigned metaDataRoom = 2200;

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
	const bool space = FindSlot(slots, slot) || s_indexes[slots].count < maxRecords;
	PendingUpload *u = space ? NewUpload(slots, slot) : nullptr;
	const bool room = u != nullptr;
	if (room)
	{
		u->category = u16(category);
		u->size = size;
		memcpy(u->name, name, strlen(name) + 1);
	}
	Unlock();
	if (!room)
	{
		r.status = BD_CONTENTSTREAMING_NUM_FILES_EXCEEDED;
		return;
	}
	PutUrl(r, "put/", slots, slot);
}

// Records a received upload, in place of the slot's file before; the upload is done with
bool RecordUpload(PendingUpload *u, const u8 *metadata, unsigned metadataSize, unsigned summarySize = 0)
{
	Index &index = s_indexes[u->store];
	Record *record = FindSlot(u->store, u->slot);
	if (record)
		ForgetVote(idPrefix[u->store] | u->slot);  // the votes were for the file that was here
	const unsigned now = unsigned(UnixTime());
	const unsigned created = record ? record->created : now;
	if (!record)
		record = &index.records[index.count++];
	*record = Record{};
	record->slot = u->slot;
	record->category = u->category;
	record->size = u->size;
	record->created = created;
	record->modified = now;
	memcpy(record->name, u->name, sizeof(record->name));
	if (metadataSize)
		memcpy(record->metadata, metadata, metadataSize);
	record->metadataSize = u16(metadataSize);
	record->summarySize = summarySize;
	record->tagCount = u->tagCount;
	memcpy(record->tags, u->tags, sizeof(record->tags));
	const Store store = u->store;
	*u = PendingUpload{};
	return Save(store);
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
	PendingUpload *u = FindUpload(slots, slot);
	unsigned status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
	if (u && u->received && u->size == size)
	{
		memcpy(u->name, name, strlen(name) + 1);
		u->category = u16(category);
		u->tagCount = u8(tagCount / 2);
		memcpy(u->tags, tags, tagCount * sizeof(u64));
		status = RecordUpload(u, metadata, metadataSize) ? BD_NO_ERROR : BD_HANDLE_TASK_FAILED;
	}
	Unlock();
	r.status = status;
	if (status == BD_NO_ERROR)
	{
		PutUInt64(r.results, idPrefix[slots] | slot);
		r.count = 1;
	}
}

// A video's title, as the menu saved it: ddl_mp/file_share.ddl's fields are packed by the bit, the name's 64
// characters from bit 769 of the metadata. Only what a file name can hold; "Video" when there is nothing of it.
void VideoTitle(const Record &record, char (&title)[65])
{
	constexpr unsigned firstBit = 769;
	unsigned n = 0;
	for (unsigned i = 0; i < 64 && (firstBit + 8 * i) / 8 + 1 < record.metadataSize; ++i)
	{
		const u8 *at = record.metadata + (firstBit + 8 * i) / 8;
		const char c = char((at[0] | at[1] << 8) >> firstBit % 8);
		if (!c)
			break;
		const bool allowed = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
		                     c == '_' || c == '\'' || c == '!' || c == ',' || c == '(' || c == ')';
		if (allowed || (c == ' ' && n))
			title[n++] = c;
	}
	while (n && title[n - 1] == ' ')
		--n;
	title[n] = 0;
	if (!n)
		memcpy(title, "Video", 6);
}

// Pooled storage's preUpload: the next film number, after making room for it
void PreUploadFilm(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	char name[maxName + 1], cluster[64];
	in.String(name, sizeof(name));
	const unsigned category = in.UInt16();
	u64 tags[2 * maxTags];
	unsigned tagCount = 0;
	in.UInt64s(tags, 2 * maxTags, tagCount);
	in.String(cluster, sizeof(cluster));
	if (!in.ok || !name[0] || tagCount % 2)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	Load();
	Index &index = s_indexes[films];
	while (index.count >= maxFilms)
	{
		Record *oldest = &index.records[0];
		for (unsigned i = 1; i < index.count; ++i)
			if (index.records[i].created < oldest->created)
				oldest = &index.records[i];
		Remove(films, oldest);
	}
	unsigned number = 0;
	for (unsigned i = 0; i < index.count; ++i)
		number = index.records[i].slot > number ? index.records[i].slot : number;
	do
		number = number % 0xFFFF + 1;
	while (FindSlot(films, number) || FindUpload(films, number));
	PendingUpload *u = NewUpload(films, number);
	if (u)
	{
		u->category = u16(category);
		memcpy(u->name, name, strlen(name) + 1);
		u->tagCount = u8(tagCount / 2);
		memcpy(u->tags, tags, tagCount * sizeof(u64));
	}
	Unlock();
	if (!u)
		r.status = BD_CONTENTSTREAMING_NUM_FILES_EXCEEDED;
	else
		PutUrl(r, "pool-put/", films, number);
}

void PostUploadFilm(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	const u64 id = in.UInt64();
	char serverIndex[maxName + 1];
	in.UInt16();
	in.String(serverIndex, sizeof(serverIndex));
	const unsigned size = in.UInt32();
	if (!in.ok)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	Load();
	PendingUpload *u = (id & ~u64(0xFFFF)) == idPrefix[films] ? FindUpload(films, unsigned(id & 0xFFFF)) : nullptr;
	if (!u || !u->received || u->size != size)
		r.status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
	else if (!RecordUpload(u, nullptr, 0))
		r.status = BD_HANDLE_TASK_FAILED;
	Unlock();
	if (r.status == BD_NO_ERROR)
	{
		PutUInt64(r.results, id);
		r.count = 1;
	}
}

// preCopy: a file ID and the slot it is to be copied to. For the file and for its summary: a bdURL to copy from, the
// URL to copy to (the client sends an HTTP COPY for each, FileshareCopy) and the size.
void PreCopy(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	const u64 id = in.UInt64();
	const unsigned slot = in.UInt16();
	if (!in.ok)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	Load();
	Store store;
	const Record *record = FindId(id, store);
	if (!record)
		r.status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
	else if ((!FindSlot(slots, slot) && s_indexes[slots].count >= maxRecords) || !NewUpload(slots, slot))
		r.status = BD_CONTENTSTREAMING_NUM_FILES_EXCEEDED;
	else
	{
		char url[96];
		PutUrl(r, store == films ? "pool-get/" : "get/", store, record->slot);
		Url(url, "copy/", slot);
		PutString(r.results, url);
		PutUInt32(r.results, record->size);
		if (record->summarySize)
		{
			PutUrl(r, store == films ? "pool-summary-get/" : "summary-get/", store, record->slot);
			Url(url, "summary-copy/", slot);
			PutString(r.results, url);
			PutUInt32(r.results, record->summarySize);
		}
	}
	Unlock();
}

// postCopy: name, slot, the first bdURL's server type and index, size, category, the summary's size, metadata, tags,
// whether the file came from another (true) and its ID. The copies become the slot's file and summary.
void PostCopy(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	char name[maxName + 1], serverIndex[maxName + 1];
	in.String(name, sizeof(name));
	const unsigned slot = in.UInt16();
	in.UInt16();
	in.String(serverIndex, sizeof(serverIndex));
	const unsigned size = in.UInt32(), category = in.UInt16(), summarySize = in.UInt32();
	const u8 *metadata = nullptr;
	unsigned metadataSize = 0, tagCount = 0;
	in.Blob(metadata, metadataSize);
	u64 tags[2 * maxTags];
	in.UInt64s(tags, 2 * maxTags, tagCount);
	if (!in.ok || !name[0] || metadataSize > maxMetadata || tagCount % 2)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	char copy[32], file[32];
	Lock();
	Load();
	PendingUpload *u = FindUpload(slots, slot);
	FileName(copy, "upload", slot);
	FileName(file, fileNames[slots], slot);
	if (!u || !u->received || u->size != size || !RenameFileshareFile(copy, file))
		r.status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
	else
	{
		FileName(copy, "summaryupload", slot);
		FileName(file, summaryNames[slots], slot);
		const bool summary = summarySize && RenameFileshareFile(copy, file);
		memcpy(u->name, name, sizeof(name));
		u->category = u16(category);
		u->tagCount = u8(tagCount / 2);
		memcpy(u->tags, tags, tagCount * sizeof(u64));
		if (!RecordUpload(u, metadata, metadataSize, summary ? summarySize : 0))
			r.status = BD_HANDLE_TASK_FAILED;
	}
	Unlock();
	if (r.status == BD_NO_ERROR)
	{
		PutUInt64(r.results, idPrefix[slots] | slot);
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
	for (unsigned i = 0; i < s_indexes[slots].count && r.count < max; ++i)
	{
		const Record &record = s_indexes[slots].records[i];
		if (category && record.category != category)
			continue;
		if (skipped++ < offset)
			continue;
		if (r.results.capacity - r.results.size < metaDataRoom)
			break;
		PutMetaData(r, slots, record, "get/", record.size);
	}
	Unlock();
}

void GetFileMetaDataById(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	u64 ids[64];
	unsigned count = 0;
	if (in.n && *in.p == typeUInt32)  // the fileshare's; pooled storage sends an array
	{
		count = in.UInt32();
		if (count > 64)
			in.ok = false;
		for (unsigned i = 0; in.ok && i < count; ++i)
			ids[i] = in.UInt64();
	}
	else
		in.UInt64s(ids, 64, count);
	if (!in.ok)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	Load();
	for (unsigned i = 0; i < count; ++i)
	{
		Store store;
		if (const Record *record = FindId(ids[i], store))
		{
			if (r.results.capacity - r.results.size < metaDataRoom)
				break;
			PutMetaData(r, store, *record, store == films ? "pool-get/" : "get/", record->size);
		}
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
	Store store;
	const Record *record = FindId(id, store);
	const char *const kinds[storeCount][2] = {{"get/", "summary-get/"}, {"pool-get/", "pool-summary-get/"}};
	if (record && (!summary || record->summarySize))
		PutMetaData(r, store, *record, kinds[store][summary], summary ? record->summarySize : record->size);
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
	const bool found = FindSlot(slots, slot) != nullptr;
	Unlock();
	if (!found)
	{
		r.status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
		return;
	}
	PutUrl(r, "delete/", slots, slot);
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
	Store store = slots;
	Record *record = FindId(id, store);
	const unsigned slot = record ? record->slot : 0;
	if (record && store == films)
	{
		// a film's metadata comes with its summary, not its upload
		const u8 *metadata = nullptr;
		unsigned metadataSize = 0, tagCount = 0;
		u64 tags[2 * maxTags];
		in.Blob(metadata, metadataSize);
		in.UInt64s(tags, 2 * maxTags, tagCount);
		if (!in.ok || metadataSize > maxMetadata || tagCount % 2)
			r.status = BD_HANDLE_TASK_FAILED;
		else
		{
			memcpy(record->metadata, metadata, metadataSize);
			record->metadataSize = u16(metadataSize);
			record->tagCount = u8(tagCount / 2);
			memcpy(record->tags, tags, tagCount * sizeof(u64));
			if (!Save(films))
				r.status = BD_HANDLE_TASK_FAILED;
		}
	}
	Unlock();
	if (r.status != BD_NO_ERROR)
		return;
	if (!record)
	{
		r.status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
		return;
	}
	PutUrl(r, store == films ? "pool-summary-put/" : "summary-put/", store, slot);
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
	Store store;
	Record *record = FindId(id, store);
	if (!record)
		r.status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
	else
	{
		record->summarySize = size;
		if (!Save(store))
			r.status = BD_HANDLE_TASK_FAILED;
	}
	Unlock();
}

// bdTags' search: the store, an offset, the most to return, newest first (or not), and tags as pairs of a kind and a
// value. A player's ID is asked for under each kind a player has in a film (the winners, the losers and the others),
// so one of those is enough; every other tag has to match.
void SearchByTags(const u8 *p, unsigned n, Reply &r)
{
	In in{p, n};
	const unsigned where = in.UInt32(), offset = in.UInt32(), max = in.UInt32();
	in.Bool();
	u64 tags[2 * maxTags];
	unsigned count = 0;
	in.UInt64s(tags, 2 * maxTags, count);
	if (!in.ok || count % 2 || where < 1 || where > storeCount)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	Load();
	const Index &index = s_indexes[where - 1];  // 1: user storage, 2: pooled storage
	unsigned skipped = 0;
	for (unsigned i = index.count; i-- > 0 && r.count < max && r.results.capacity - r.results.size > 16;)
	{
		const Record &record = index.records[i];
		bool others = true, player = false, asked = false;
		for (unsigned k = 0; k < count; k += 2)
		{
			bool has = false;
			for (unsigned t = 0; t < 2u * record.tagCount; t += 2)
				has |= record.tags[t] == tags[k] && record.tags[t + 1] == tags[k + 1];
			const bool role = tags[k] == tagWinner || tags[k] == tagLoser || tags[k] == tagPlayer;
			asked |= role;
			player |= role && has;
			others &= role || has;
		}
		if (!others || (asked && !player) || skipped++ < offset)
			continue;
		PutUInt64(r.results, idPrefix[where - 1] | record.slot);
		++r.count;
	}
	Unlock();
}

// "put/400" and the like: the kind (with its slash) and the slot
// The publisher's files: one, the message of the day's image, made (or read, or asked the online server for) once
constexpr u64 publisherIdPrefix = 0x5436465000000000ull;  // "T6FP"
constexpr unsigned motdImageIndex = 1, maxPublisherFile = 128u << 10;  // the thumbnail viewer's download buffer
u8 *s_motdImage;
// (with a publisher folder the message is its own, which can name that one)
const char *MotdImageName() { return HasPublisherFolder() ? motdImageName : MessageImageName(); }
unsigned s_motdImageSize, s_motdImageTime;

bool MotdImageReady()
{
	if (s_motdImage)
		return s_motdImageSize != 0;
	s_motdImage = static_cast<u8 *>(Allocate(maxPublisherFile));
	if (!s_motdImage)
		return false;
	const char *const wanted = MotdImageName();
	int size = -1;
	if (HasPublisherFolder())
	{
		char name[64];
		const unsigned n = unsigned(strlen(wanted));
		memcpy(name, wanted, n);
		memcpy(name + n, ".png", 5);
		size = ReadPublisherFile(name, s_motdImage, maxPublisherFile);
	}
	if ((size <= 0 || unsigned(size) > maxPublisherFile) && *wanted)
		size = !strcmp(wanted, motdImageName) ? int(MotdImage(s_motdImage, maxPublisherFile))
		                                      : OnlineMotdImage(wanted, s_motdImage, maxPublisherFile);
	s_motdImageSize = size > 0 && unsigned(size) <= maxPublisherFile ? unsigned(size) : 0;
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
	PutString(o, MotdImageName());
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

unsigned FileCategory(u64 id)
{
	Load();
	Store store;
	const Record *record = FindId(id, store);
	return record ? record->category : 0;
}

// An EBML element's ID (its marker bits kept) or size at `at`, which moves past it; false when there is none. A size
// of all ones is an unknown one: ~0.
bool EbmlNumber(const u8 *data, unsigned size, unsigned &at, bool id, u64 &value)
{
	if (at >= size || !data[at])
		return false;
	unsigned length = 1;
	while (!(data[at] & 0x80 >> (length - 1)))
		++length;
	if (size - at < length)
		return false;
	const u64 mask = (u64(1) << 7 * length) - 1;
	value = 0;
	for (unsigned i = 0; i < length; ++i)
		value = value << 8 | data[at++];
	if (!id)
		value = (value & mask) == mask ? ~u64(0) : value & mask;
	return true;
}

// The game writes its video as a stream: nothing in the file says how long it is, so players show no length or a
// wrong one. This adds the missing Duration to the segment's Info, from the last block's time and the step to it.
// Anything unexpected leaves the file as it is.
void AddVideoDuration(const char *name, unsigned size)
{
	constexpr unsigned added = 7;
	constexpr u64 segment = 0x18538067, info = 0x1549A966, duration = 0x4489, timecodeScale = 0x2AD7B1,
	              cluster = 0x1F43B675, timecode = 0xE7, simpleBlock = 0xA3, blockGroup = 0xA0, block = 0xA1;
	u8 *const buffer = static_cast<u8 *>(Allocate(size + added));
	if (!buffer)
		return;
	u8 *const data = buffer + added;
	unsigned at = 0, infoSizeAt = 0, infoAt = 0, clusterTime = 0, last = 0, previous = 0;
	u64 infoSize = 0;
	bool known = ReadFileshareFile(name, data, size) == int(size);
	while (known && at < size)
	{
		u64 id, length;
		if (!EbmlNumber(data, size, at, true, id))
			break;
		const unsigned sizeAt = at;
		if (!EbmlNumber(data, size, at, false, length))
			break;
		if (id == info)
			infoSizeAt = sizeAt, infoAt = at, infoSize = length;
		if (id == segment || id == info || id == cluster || id == blockGroup)
			continue;  // what is in it comes next
		if (length > size - at)
			break;  // cut off
		if (id == duration || id == timecodeScale)
			known = false;  // it has one, or doesn't count in milliseconds
		else if (id == timecode)
		{
			clusterTime = 0;
			for (unsigned i = 0; i < length; ++i)
				clusterTime = clusterTime << 8 | data[at + i];
		}
		else if ((id == simpleBlock || id == block) && length > 4)
		{
			const unsigned time = clusterTime + (data[at + 1] << 8 | data[at + 2]);
			if (time > last)
				previous = last, last = time;
		}
		at += unsigned(length);
	}
	// the Info's size keeps its width (4 bytes in the game's files), so it must have room
	const unsigned width = infoAt - infoSizeAt;
	if (known && last && width && infoSize < 0x10000 && infoSize + added < (u64(1) << 7 * width) - 1)
	{
		const float length = float(last + (last - previous));
		u8 element[added] = {0x44, 0x89, 0x84};
		for (unsigned i = 0; i < 4; ++i)
			element[3 + i] = reinterpret_cast<const u8 *>(&length)[3 - i];
		u64 encoded = u64(1) << 7 * width | (infoSize + added);
		for (unsigned i = width; i--; encoded >>= 8)
			data[infoSizeAt + i] = u8(encoded);
		memmove(buffer, data, infoAt);
		memcpy(buffer + infoAt, element, added);
		WriteFileshareFile(name, buffer, size + added);
	}
	Free(buffer);
}

// bdYouTube (P0139). Theater's Render Video saves its film in one of the fileshare's three video slots, then has it
// published (uploadVideo: file ID, bool, a count, strings). Here a video is published to the player's own videos
// folder, as a .webm file with its title, and its slot is free again. An account counts as registered, and its token
// is only text: nothing is sent anywhere.
void YouTubeTask(u8 task, const u8 *p, unsigned n, Reply &r)
{
	if (task == 2)  // isRegistered
	{
		r.results.Byte(typeBool);
		r.results.Byte(1);
		r.count = 1;
	}
	else if (task == 6)  // getUserToken: four strings, two times
	{
		for (unsigned i = 0; i < 4; ++i)
			PutString(r.results, "local");
		PutUInt32(r.results, 3600);
		PutUInt32(r.results, 3600);
		r.count = 1;
	}
	else if (task == 4)  // uploadVideo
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
		Store store;
		Record *record = FindId(id, store);
		unsigned status = BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE;
		if (record && store == slots && (record->category & ~1u) == categoryVideo)
		{
			char name[32], title[65];
			FileName(name, fileNames[slots], record->slot);
			VideoTitle(*record, title);
			AddVideoDuration(name, record->size);
			// not kept: it stays in its slot
			status = KeepVideo(name, title) && Remove(slots, record) ? BD_NO_ERROR : BD_HANDLE_TASK_FAILED;
		}
		Unlock();
		r.status = status;
	}
	else
		r.status = BD_SERVICE_NOT_AVAILABLE;
}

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
	case 0x0f:
	case 0x14: PreCopy(p, n, r); break;
	case 0x10: PostCopy(p, n, r); break;
	case 0x11: PreUploadSummary(p, n, r); break;
	case 0x12: PostUploadSummary(p, n, r); break;
	case 0x13: PreDownload(p, n, r, true); break;
	default: r.status = BD_SERVICE_NOT_AVAILABLE; break;
	}
}

void TagsTask(u8 task, const u8 *p, unsigned n, Reply &r)
{
	if (task == 5)
		SearchByTags(p, n, r);
	else
		r.status = BD_SERVICE_NOT_AVAILABLE;
}

void PooledStorageTask(u8 task, const u8 *p, unsigned n, Reply &r)
{
	switch (task)
	{
	case 1: GetFileMetaDataById(p, n, r); break;
	case 5: PreUploadFilm(p, n, r); break;
	case 6: PostUploadFilm(p, n, r); break;
	case 9: PreDownload(p, n, r, false); break;
	case 0x11: PreUploadSummary(p, n, r); break;
	case 0x12: PostUploadSummary(p, n, r); break;
	case 0x13: PreDownload(p, n, r, true); break;
	default: r.status = BD_SERVICE_NOT_AVAILABLE; break;
	}
}
}  // namespace core

bool FilmUpload(const char *url, const u8 *data, unsigned size, unsigned total, bool last)
{
	using namespace core;
	if (!StartsWith(url, fileshareUrl))
		return false;
	const char *path = url + sizeof(fileshareUrl) - 1;
	unsigned number;
	const Store store = StartsWith(path, "pool-") ? films : slots;
	if (!ParsePath(path, store == films ? "pool-put/" : "put/", number))
		return false;
	// a slot can hold a file already, which stays until the new one is whole
	char name[32], file[32];
	FileName(name, store == films ? fileNames[films] : "upload", number);
	FileName(file, fileNames[store], number);
	Lock();
	PendingUpload *u = FindUpload(store, number);
	const bool open = u && !u->received, ok = open && total <= maxFileshareFile;
	Unlock();
	if (!open)
		return false;  // already ended
	// (outside the lock: a film is written for as long as the match lasts)
	bool written = ok && (!size || AppendFileshareFile(name, data, size, total == size));
	if (!last && written)
		return true;
	Lock();
	u = FindUpload(store, number);
	written = written && total && (store == films || (u && RenameFileshareFile(name, file)));
	if (u && written)
	{
		u->received = true;
		u->size = total;
	}
	else if (u)
	{
		*u = PendingUpload{};
		DeleteFileshareFile(name);
	}
	Unlock();
	return written;
}

unsigned FileshareRead(const char *url, unsigned offset, u8 *out, unsigned capacity, unsigned &outSize,
                       unsigned &total)
{
	using namespace core;
	outSize = total = 0;
	if (!StartsWith(url, fileshareUrl))
		return 404;
	const char *path = url + sizeof(fileshareUrl) - 1;
	const Store store = StartsWith(path, "pool-") ? films : slots;
	if (store == films)
		path += 5;
	const bool summary = path[0] == 's';
	unsigned slot;
	if (!ParsePath(path, summary ? "summary-get/" : "get/", slot))
		return 404;
	Lock();
	Load();
	const Record *record = FindSlot(store, slot);
	total = record ? (summary ? record->summarySize : record->size) : 0;
	Unlock();
	if (!record)
		return 404;
	if (offset >= total)
		return 416;
	char name[32];
	FileName(name, summary ? summaryNames[store] : fileNames[store], slot);
	const unsigned want = total - offset < capacity ? total - offset : capacity;
	const int read = ReadFileshareFilePart(name, offset, out, want);
	outSize = read > 0 ? unsigned(read) : 0;
	return outSize == want ? 200 : 404;
}

unsigned FileshareCopy(const char *url, const char *destination)
{
	using namespace core;
	if (!StartsWith(destination, fileshareUrl))
		return 404;
	const char *path = destination + sizeof(fileshareUrl) - 1;
	const bool summary = path[0] == 's';
	unsigned slot;
	if (!ParsePath(path, summary ? "summary-copy/" : "copy/", slot))
		return 404;
	Lock();
	const bool asked = FindUpload(slots, slot) != nullptr;
	Unlock();
	if (!asked)
		return 404;
	char name[32];
	FileName(name, summary ? "summaryupload" : "upload", slot);
	u8 piece[0x1000];
	unsigned offset = 0, size, total;
	do
	{
		const unsigned status = FileshareRead(url, offset, piece, sizeof(piece), size, total);
		if (status != 200 || !AppendFileshareFile(name, piece, size, offset == 0))
			return status == 200 ? 500 : status;
		offset += size;
	} while (offset < total);
	Lock();
	PendingUpload *u = FindUpload(slots, slot);
	if (u && !summary)
	{
		u->received = true;
		u->size = total;
	}
	Unlock();
	return u ? 201 : 404;
}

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
	const Store store = StartsWith(path, "pool-") ? films : slots;
	if (store == films)
		path += 5;
	Lock();
	Load();
	if (store == slots && ParsePath(path, "put/", slot))
	{
		PendingUpload *u = FindUpload(slots, slot);
		FileName(name, fileNames[slots], slot);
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
		FileName(name, summaryNames[store], slot);
		if (FindSlot(store, slot))
			status = body && WriteFileshareFile(name, body, bodySize) ? 200 : 400;
	}
	else if (ParsePath(path, "get/", slot) || ParsePath(path, "summary-get/", slot))
	{
		const bool summary = path[0] == 's';
		const Record *record = FindSlot(store, slot);
		FileName(name, summary ? summaryNames[store] : fileNames[store], slot);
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
		if (Record *record = FindSlot(store, slot))
			status = Remove(store, record) ? 200 : 500;
	}
	Unlock();
	return status;
}
}  // namespace LocalService
#endif
