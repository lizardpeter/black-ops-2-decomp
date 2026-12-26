// bdJSONValue owns a bdString for strings, numbers and booleans.
#ifdef T6_STORE
#include "demonware/bd_remote_task.h"
#include <string.h>

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" void BdFree(void *);
extern "C" unsigned BdRoundUpPowerOfTwo(unsigned);
extern "C" void BdDestroyAuthString(void **);
extern "C" void **BdInitStringFromCString(void **, const char *);
extern "C" int BdFormatAuthRequest(char *, __SIZE_TYPE__, const char *, ...);

namespace
{
struct Value
{
	unsigned type;
	void *payload;
};

struct Node
{
	Value value;
	char *key;
	Node *next;
};

struct Object
{
	unsigned size, capacity;
	float loadFactor;
	unsigned threshold;
	Node **buckets;
};

struct Array
{
	Value *data;
	unsigned capacity, size;
};

constexpr char source[] = R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdJSON\bdJSONValue.cpp)";

void **makeString(const char *text)
{
	auto **storage = static_cast<void **>(BdAllocate(sizeof(void *)));
	return storage ? BdInitStringFromCString(storage, text) : nullptr;
}
}

extern "C" bool BdJsonParseValue(const char *, const char **, Value *);
extern "C" void BdJsonCleanup(Value *);

extern "C" Object *BdJsonConstructObject(Object *self)
{
	self->size = 0;
	self->capacity = BdRoundUpPowerOfTwo(4);
	self->loadFactor = 0.75f;
	self->threshold = static_cast<unsigned>(self->capacity * self->loadFactor);
	self->buckets = static_cast<Node **>(BdAllocate(self->capacity * sizeof(Node *)));
	memset(self->buckets, 0, self->capacity * sizeof(Node *));
	return self;
}

extern "C" void BdJsonClearObject(Object *self)
{
	for (unsigned i = 0; i < self->capacity; ++i)
	{
		Node *node = self->buckets[i];
		while (node)
		{
			Node *next = node->next;
			BdDestroyAuthString(reinterpret_cast<void **>(&node->key));
			BdJsonCleanup(&node->value);
			BdFree(node);
			node = next;
		}
		self->buckets[i] = nullptr;
	}
	self->size = 0;
}

extern "C" void BdJsonDestroyMap(Object *self)
{
	BdJsonClearObject(self);
	BdFree(self->buckets);
}

extern "C" void BdJsonDestroyObject(Object *self)
{
	BdJsonClearObject(self);
	BdJsonDestroyMap(self);
}

extern "C" void BdJsonCleanup(Value *self)
{
	switch (self->type)
	{
	case 1:
	case 2:
	case 3:
		if (auto **text = static_cast<void **>(self->payload))
		{
			BdDestroyAuthString(text);
			BdFree(text);
		}
		break;
	case 4:
		if (auto *array = static_cast<Array *>(self->payload))
		{
			Value *value = array->data;
			for (unsigned i = array->size; i; --i)
				BdJsonCleanup(value++);
			BdFree(array->data);
			*array = {};
			BdFree(array);
		}
		break;
	case 5:
		if (auto *object = static_cast<Object *>(self->payload))
		{
			BdJsonDestroyObject(object);
			BdFree(object);
		}
		break;
	default:
		self->type = 0;
		return;
	}
	self->payload = nullptr;
	self->type = 0;
}

extern "C" void BdJsonDestroyValue(Value *self)
{
	BdJsonCleanup(self);
}

extern "C" Value *BdJsonAssignString(Value *self, const char *text)
{
	BdJsonCleanup(self);
	self->type = 1;
	self->payload = makeString(text);
	return self;
}

extern "C" bool BdJsonSetUInt64(Value *self, unsigned long long value)
{
	char text[32] = {};
	if (BdFormatAuthRequest(text, sizeof(text), "%llu", value) <= 0)
		return false;
	self->type = 2;
	self->payload = makeString(text);
	return true;
}

extern "C" Value *BdJsonAssignUInt64(Value *self, unsigned long long value)
{
	BdJsonCleanup(self);
	BdJsonSetUInt64(self, value);
	return self;
}

extern "C" bool BdJsonParse(Value *self, const char *text, const char **end)
{
	if (BdJsonParseValue(text, end, self))
		return true;
	BdJsonCleanup(self);
	return false;
}

extern "C" const char *BdJsonSkipWhitespace(const char *text)
{
	if (text)
		while (*text == ' ' || *text == '\t' || *text == '\n' || *text == '\r')
			++text;
	return text;
}

extern "C" void *BdJsonGetObject(const Value *self)
{
	if (self->type == 5 && self->payload)
		return self->payload;
	BdPlatformLog(2, "err/", "bdJSON/bdJSONValue", source, "bdJSONValue::getObject", 309,
	              "Error: getObject() called on bdJSONValue with m_type[%d]", self->type);
	return nullptr;
}

extern "C" void *BdJsonGetArray(const Value *self)
{
	if (self->type == 4 && self->payload)
		return self->payload;
	BdPlatformLog(2, "err/", "bdJSON/bdJSONValue", source, "bdJSONValue::getArray", 325,
	              "Error: getArray() called on bdJSONValue with m_type[%d]", self->type);
	return nullptr;
}

extern "C" void *BdJsonGetString(const Value *self)
{
	if (self->type >= 1 && self->type <= 3 && self->payload)
		return self->payload;
	BdPlatformLog(2, "err/", "bdJSON/bdJSONValue", source, "bdJSONValue::getString", 341,
	              "Error: getString() called on bdJSONValue with m_type[%d]", self->type);
	return nullptr;
}

extern "C" void **BdInitEmptyString(void **);
extern "C" __SIZE_TYPE__ BdStringLength(char *const *);
extern "C" bool BdJsonInsertNode(Object *, char *const *, const Value *);
extern "C" Array *BdJsonCopyArray(Array *, const Array *);

extern "C" Value *BdJsonConstructValue(Value *self, unsigned type)
{
	self->type = type;
	if (type == 5)
	{
		auto *object = static_cast<Object *>(BdAllocate(32));
		self->payload = object ? BdJsonConstructObject(object) : nullptr;
	}
	else if (type == 4)
	{
		auto *array = static_cast<Array *>(BdAllocate(sizeof(Array)));
		if (array)
			*array = {};
		self->payload = array;
	}
	else if (type >= 1 && type <= 3)
	{
		auto **text = static_cast<void **>(BdAllocate(sizeof(void *)));
		self->payload = text ? BdInitEmptyString(text) : nullptr;
	}
	return self;
}

static unsigned keyHash(char *const *key)
{
	unsigned hash = 0;
	const auto length = BdStringLength(key);
	for (unsigned i = 0; i < length; ++i)
		hash = hash * 0x1000193u ^ static_cast<signed char>((*key)[i]);
	return hash;
}

extern "C" void BdJsonNextNode(const Object *self, Node **iterator)
{
	Node *node = *iterator;
	if (node->next)
	{
		*iterator = node->next;
		return;
	}
	const unsigned hash = keyHash(&node->key);
	unsigned bucket = (hash & (self->capacity - 1)) + 1;
	while (bucket < self->capacity && !self->buckets[bucket])
		++bucket;
	*iterator = bucket < self->capacity ? self->buckets[bucket] : nullptr;
}

extern "C" Object *BdJsonCopyObject(Object *self, const Object *other)
{
	BdJsonConstructObject(self);
	BdJsonClearObject(self);
	if (other->size)
	{
		unsigned bucket = 0;
		while (bucket < other->capacity && !other->buckets[bucket])
			++bucket;
		for (Node *node = other->buckets[bucket]; node; BdJsonNextNode(other, &node))
			BdJsonInsertNode(self, &node->key, &node->value);
	}
	return self;
}

extern "C" Value *BdJsonCopyValue(Value *self, const Value *other)
{
	if (other->type == 5)
	{
		auto *object = static_cast<Object *>(BdAllocate(32));
		self->payload = object ? BdJsonCopyObject(object, static_cast<Object *>(BdJsonGetObject(other))) : nullptr;
	}
	else if (other->type == 4)
	{
		auto *array = static_cast<Array *>(BdAllocate(sizeof(Array)));
		self->payload = array ? BdJsonCopyArray(array, static_cast<Array *>(BdJsonGetArray(other))) : nullptr;
	}
	else if (other->type)
	{
		auto **text = static_cast<void **>(BdAllocate(sizeof(void *)));
		self->payload = text ? BdInitStringFromCString(text, *static_cast<const char **>(other->payload)) : nullptr;
	}
	self->type = other->type;
	return self;
}

extern "C" Value *BdJsonAssignValue(Value *self, const Value *other)
{
	// B1413: self-assignment clears the source before reading it.
	BdJsonCleanup(self);
	return BdJsonCopyValue(self, other);
}

extern "C" void BdJsonClearArray(Array *self)
{
	Value *item = self->data;
	for (unsigned i = self->size; i; --i)
		BdJsonDestroyValue(item++);
	BdFree(self->data);
	*self = {};
}

extern "C" void BdJsonDestroyArray(Array *self)
{
	BdJsonClearArray(self);
}

static Value *copyValues(unsigned capacity, const Array *from)
{
	if (!capacity)
		return nullptr;
	auto *data = static_cast<Value *>(BdAllocate(capacity * sizeof(Value)));
	for (unsigned i = 0; i < from->size; ++i)
		if (data || i)
			BdJsonCopyValue(data + i, from->data + i);
	return data;
}

extern "C" void BdJsonAssignArray(Array *self, const Array *other)
{
	if (self == other)
		return;
	const auto count = other->size;
	if (count > self->capacity)
	{
		BdJsonClearArray(self);
		self->data = copyValues(other->capacity, other);
		self->capacity = other->capacity;
		self->size = count;
		return;
	}
	const bool growing = count > self->size;
	for (unsigned i = 0; i < count; ++i)
	{
		if (i < self->size)
			BdJsonAssignValue(self->data + i, other->data + i);
		else
			BdJsonCopyValue(self->data + i, other->data + i);
	}
	for (unsigned i = count; i < self->size; ++i)
		BdJsonDestroyValue(self->data + i);
	self->size = count;
	if (!growing && self->capacity > count * 4)
	{
		self->capacity -= self->capacity / 2;
		Value *copy = copyValues(self->capacity, self);
		for (unsigned i = 0; i < count; ++i)
			BdJsonDestroyValue(self->data + i);
		BdFree(self->data);
		self->data = copy;
	}
}

extern "C" Array *BdJsonCopyArray(Array *self, const Array *other)
{
	*self = {};
	BdJsonAssignArray(self, other);
	return self;
}

extern "C" int BdJsonEscape(const char *, char *, unsigned);
extern "C" int BdJsonSerialize(const Value *, char *, unsigned);
extern "C" char **BdStringAssignCString(char **, const char *);

extern "C" int BdJsonSerializeArray(const Array *self, char *out, unsigned size)
{
	unsigned length = 2;
	for (unsigned i = 0; i < self->size; ++i)
		length += (i ? 2 : 0) + BdJsonSerialize(&self->data[i], nullptr, 0);
	if (!out)
		return length;
	if (size <= length)
		return -1;
	unsigned pos = 0;
	out[pos++] = '[';
	for (unsigned i = 0; i < self->size; ++i)
	{
		if (i)
		{
			out[pos++] = ',';
			out[pos++] = ' ';
		}
		pos += BdJsonSerialize(&self->data[i], out + pos, size - pos);
	}
	out[pos++] = ']';
	out[pos] = 0;
	return pos;
}

static Node *firstNode(const Object *object)
{
	if (!object->size)
		return nullptr;
	unsigned bucket = 0;
	while (bucket < object->capacity && !object->buckets[bucket])
		++bucket;
	return object->buckets[bucket];
}

extern "C" int BdJsonSerializeObject(const Object *self, char *out, unsigned size)
{
	unsigned length = 2;
	bool first = true;
	for (Node *node = firstNode(self); node; BdJsonNextNode(self, &node))
	{
		length += (first ? 4 : 6) + BdJsonEscape(node->key, nullptr, 0);
		length += BdJsonSerialize(&node->value, nullptr, 0);
		first = false;
	}
	if (!out)
		return length;
	if (size <= length)
		return -1;
	unsigned pos = 0;
	out[pos++] = '{';
	first = true;
	for (Node *node = firstNode(self); node; BdJsonNextNode(self, &node))
	{
		if (!first)
		{
			out[pos++] = ',';
			out[pos++] = ' ';
		}
		out[pos++] = '"';
		pos += BdJsonEscape(node->key, out + pos, size - pos);
		out[pos++] = '"';
		out[pos++] = ':';
		out[pos++] = ' ';
		pos += BdJsonSerialize(&node->value, out + pos, size - pos);
		first = false;
	}
	out[pos++] = '}';
	out[pos] = 0;
	return pos;
}

extern "C" int BdJsonSerialize(const Value *self, char *out, unsigned size)
{
	if (out && !size)
		return -1;
	switch (self->type)
	{
	case 0:
		if (!out)
			return 4;
		return size > 4 ? BdFormatAuthRequest(out, size, "null") : -1;
	case 1:
	{
		const char *text = *static_cast<char **>(self->payload);
		unsigned length = BdJsonEscape(text, nullptr, 0) + 2;
		if (!out)
			return length;
		if (size <= length)
			return -1;
		out[0] = '"';
		length = BdJsonEscape(text, out + 1, size - 1) + 2;
		out[length - 1] = '"';
		out[length] = 0;
		return length;
	}
	case 2:
	case 3:
	{
		auto **text = static_cast<char **>(self->payload);
		if (!out)
			return BdStringLength(text);
		return size > strlen(*text) ? BdFormatAuthRequest(out, size, "%s", *text) : -1;
	}
	case 4:
		return BdJsonSerializeArray(static_cast<Array *>(self->payload), out, out ? size : 0);
	case 5:
		return BdJsonSerializeObject(static_cast<Object *>(self->payload), out, out ? size : 0);
	default:
		BdPlatformLog(1, "warn/", "bdJSON/bdJSONValue", source, "bdJSONValue::serialize", out ? 420 : 373,
		              "Error: Unknown bdJSONType[%d] - cannot serialize", self->type);
		return -1;
	}
}

extern "C" void **BdJsonToString(const Value *self, void **result)
{
	BdInitEmptyString(result);
	int length = BdJsonSerialize(self, nullptr, 0);
	if (length > 0)
	{
		auto *text = static_cast<char *>(BdAllocate(length + 1));
		BdJsonSerialize(self, text, length + 1);
		BdStringAssignCString(reinterpret_cast<char **>(result), text);
		BdFree(text);
	}
	return result;
}

struct BdJsonCodePoint
{
	unsigned code, consumed, width;
};

extern "C" BdJsonCodePoint *BdJsonGetCodePoint(BdJsonCodePoint *result, const unsigned char *text)
{
	*result = {};
	unsigned lead = *text;
	unsigned length;
	unsigned code;
	// B1412: the two-byte branch checks the entire high nibble.
	if (lead < 128)
	{
		length = 1;
		code = lead;
	}
	else if ((lead & 0xf0) == 0xc0)
	{
		length = 2;
		code = lead & 31;
	}
	else if ((lead & 0xf0) == 0xe0)
	{
		length = 3;
		code = lead & 15;
	}
	else if ((lead & 0xf0) == 0xf0)
	{
		length = 4;
		code = lead & 7;
	}
	else
	{
		BdPlatformLog(1, "warn/", "bdJSON/bdJSONUtility",
		              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdJSON\bdJSONUtility.cpp)",
		              "bdJSONUtility::getCodePointFromUTF8", 351,
		              "Error: getCodePointFromUTF8() Invalid UTF8 - cannot get code point\n");
		return result;
	}
	for (unsigned i = 1; i < length; ++i)
		code = (code << 6) | (text[i] & 63);
	*result = {code, length, length};
	return result;
}

static char shortEscape(unsigned char c)
{
	switch (c)
	{
	case '"': return '"';
	case '\\': return '\\';
	case '\r': return 'r';
	case '\n': return 'n';
	case '\t': return 't';
	case '\f': return 'f';
	case '\b': return 'b';
	default: return 0;
	}
}

extern "C" int BdJsonEscape(const char *text, char *out, unsigned size)
{
	const auto *bytes = reinterpret_cast<const unsigned char *>(text);
	unsigned length = static_cast<unsigned>(strlen(text));
	unsigned extra = 0;
	for (unsigned i = 0; i < length; ++i)
	{
		if (shortEscape(bytes[i]))
			++extra;
		else if (bytes[i] < 32)
			extra += 5;
		else if (bytes[i] > 127)
		{
			BdJsonCodePoint point;
			BdJsonGetCodePoint(&point, bytes + i);
			extra += (point.code < 65536 ? 6 : 12) - point.width;
			i += point.width - 1;
		}
	}
	unsigned needed = length + extra;
	if (!out || !size || size <= needed)
		return needed;
	if (!extra)
		return BdFormatAuthRequest(out, size, text);
	out[needed] = 0;
	for (unsigned i = 0; i < length; ++i)
	{
		if (char escaped = shortEscape(bytes[i]))
		{
			*out++ = '\\';
			*out++ = escaped;
		}
		else if (bytes[i] >= 32 && bytes[i] <= 127)
			*out++ = text[i];
		else
		{
			BdJsonCodePoint point;
			BdJsonGetCodePoint(&point, bytes + i);
			i += point.consumed - 1;
			if (point.code < 65536)
				BdFormatAuthRequest(out, 7, "\\u%04x", point.code);
			else
			{
				unsigned value = point.code - 65536;
				BdFormatAuthRequest(out, 7, "\\u%04x", 0xd800 | ((value >> 10) & 1023));
				out += 6;
				BdFormatAuthRequest(out, 7, "\\u%04x", 0xdc00 | (value & 1023));
			}
			out += 6;
		}
	}
	return needed;
}

extern "C" bool BdStringEquals(char *const *, char *const *);
extern "C" void **BdCopyAuthString(void **, const void *);

extern "C" bool BdJsonInsertNode(Object *self, char *const *key, const Value *value)
{
	const unsigned hash = keyHash(key);
	unsigned bucket = hash & (self->capacity - 1);
	for (Node *node = self->buckets[bucket]; node; node = node->next)
		if (BdStringEquals(key, &node->key))
			return false;

	if (self->size + 1 > self->threshold)
	{
		Node **old = self->buckets;
		unsigned count = self->capacity;
		unsigned capacity = BdRoundUpPowerOfTwo(2 * count);
		if (capacity > self->capacity)
		{
			self->capacity = capacity;
			self->threshold = static_cast<unsigned>(capacity * self->loadFactor);
			self->buckets = static_cast<Node **>(BdAllocate(capacity * sizeof(Node *)));
			self->size = 0;
			memset(self->buckets, 0, self->capacity * sizeof(Node *));
			for (unsigned i = 0; i < count; ++i)
			{
				Node *node = old[i];
				while (node)
				{
					BdJsonInsertNode(self, &node->key, &node->value);
					Node *next = node->next;
					BdDestroyAuthString(reinterpret_cast<void **>(&node->key));
					BdJsonDestroyValue(&node->value);
					BdFree(node);
					node = next;
				}
			}
			BdFree(old);
		}
		bucket = hash & (self->capacity - 1);
	}

	// B1414: a failed node allocation still increments size and replaces the head.
	++self->size;
	auto *node = static_cast<Node *>(BdAllocate(sizeof(Node)));
	if (node)
	{
		Node *head = self->buckets[bucket];
		BdJsonCopyValue(&node->value, value);
		BdCopyAuthString(reinterpret_cast<void **>(&node->key), key);
		node->next = head;
	}
	self->buckets[bucket] = node;
	return true;
}

extern "C" Value *BdJsonInitNull(Value *self)
{
	self->type = 0;
	self->payload = nullptr;
	return self;
}

extern "C" Node *BdJsonFindNode(const Object *object, char *const *key)
{
	if (object->size)
	{
		unsigned bucket = keyHash(key) & (object->capacity - 1);
		for (Node *node = object->buckets[bucket]; node; node = node->next)
			if (BdStringEquals(key, &node->key))
				return node;
	}
	return nullptr;
}

extern "C" Value *BdJsonSubscript(Object *object, const char *text)
{
	void *key;
	auto **name = reinterpret_cast<char **>(&key);
	BdInitStringFromCString(&key, text);
	Node *node = BdJsonFindNode(object, name);
	BdDestroyAuthString(&key);
	if (!node)
	{
		Value value;
		BdJsonInitNull(&value);
		BdInitStringFromCString(&key, text);
		BdJsonInsertNode(object, name, &value);
		BdDestroyAuthString(&key);
		BdJsonDestroyValue(&value);
	}
	BdInitStringFromCString(&key, text);
	node = BdJsonFindNode(object, name);
	BdDestroyAuthString(&key);
	return node ? &node->value : nullptr;
}

extern "C" bool BdJsonParseLiteral(const char *text, const char **end, Value *result)
{
	const char *token = BdJsonSkipWhitespace(text);
	BdJsonCleanup(result);
	if (!token)
	{
		BdPlatformLog(1, "warn/", "bdJSON/bdJSONValue", source, "bdJSONValue::parseLiteral", 584,
		              "Error: unable to parse JSON literal - NULL string");
		return false;
	}
	unsigned length = 4;
	if (!strncmp(token, "true", 4))
	{
		result->type = 3;
		result->payload = makeString("true");
	}
	else if (!strncmp(token, "false", 5))
	{
		length = 5;
		result->type = 3;
		result->payload = makeString("false");
	}
	else if (!strncmp(token, "null", 4))
		result->type = 0;
	else
	{
		BdPlatformLog(1, "warn/", "bdJSON/bdJSONValue", source, "bdJSONValue::parseLiteral", 579,
		              "Error: unable to parse JSON literal [%s]", text);
		return false;
	}
	if (end)
		*end = token + length;
	return true;
}

static void appendValue(Array *self, const Value *value)
{
	if (self->size == self->capacity)
	{
		unsigned capacity = self->capacity ? self->capacity * 2 : 1;
		auto *data = copyValues(capacity, self);
		for (unsigned i = 0; i < self->size; ++i)
			BdJsonDestroyValue(self->data + i);
		BdFree(self->data);
		self->data = data;
		self->capacity = capacity;
	}
	if (self->data || self->size)
		BdJsonCopyValue(self->data + self->size, value);
	++self->size;
}

extern "C" bool BdJsonParseArray(Array *self, const char *text, const char **end)
{
	const char *current = BdJsonSkipWhitespace(text);
	if (*current == '[')
	{
		++current;
		while (*current)
		{
			const char c = *current;
			if (c == ']')
			{
				if (end)
					*end = current + 1;
				return true;
			}
			// B1415: commas are skipped just like whitespace.
			if (c == ',' || c == ' ' || c == '\t' || c == '\n' || c == '\r')
			{
				++current;
				continue;
			}
			if (c != '"' && c != '-' && (c < '0' || c > '9') && c != '[' &&
			    c != 'f' && c != 'n' && c != 't' && c != '{')
				break;
			Value value;
			BdJsonInitNull(&value);
			bool parsed = BdJsonParse(&value, current, &current);
			if (parsed)
				appendValue(self, &value);
			BdJsonDestroyValue(&value);
			if (!parsed)
				break;
		}
	}
	BdPlatformLog(1, "warn/", "bdJSON/bdJSONArray",
	              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdJSON\bdJSONArray.cpp)",
	              "bdJSONArray::parse", 161, "Error: Failed to parse JSON Array from[%s]\n", text);
	BdJsonClearArray(self);
	return false;
}

static constexpr char documentSource[] = R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdJSON\bdJSON.cpp)";

extern "C" Value *BdJsonConstructDocument(Value *self)
{
	BdJsonConstructValue(self, 5);
	return self;
}

extern "C" void BdJsonDestroyDocument(Value *self)
{
	BdJsonDestroyValue(self);
}

extern "C" bool BdJsonContainsKey(const Object *object, char *const *key)
{
	return BdJsonFindNode(object, key) != nullptr;
}

extern "C" bool BdJsonParseDocument(Value *self, const char *text)
{
	if (BdJsonParse(self, text, nullptr))
		return true;
	BdPlatformLog(2, "err/", "bdJSON", documentSource, "bdJSON::parse", 33, "Failed to parse JSON");
	return false;
}

extern "C" bool BdJsonSetFieldUInt64(Value *self, const char *key, unsigned long long value, unsigned char asString)
{
	if (self->type != 5)
	{
		BdPlatformLog(2, "err/", "bdJSON", documentSource, "bdJSON::setUInt64", 258,
		              "Cannot assign {key:value} as m_json is not a JSON dict object");
		return false;
	}
	if (asString == 1)
	{
		char text[32] = {};
		BdFormatAuthRequest(text, sizeof(text), "%llu", value);
		auto *object = static_cast<Object *>(BdJsonGetObject(self));
		BdJsonAssignString(BdJsonSubscript(object, key), text);
	}
	else
	{
		auto *object = static_cast<Object *>(BdJsonGetObject(self));
		BdJsonAssignUInt64(BdJsonSubscript(object, key), value);
	}
	return true;
}

extern "C" char **BdStringAssign(char **, char *const *);
extern "C" unsigned long strtoul(const char *, char **, int);

static Value *getField(Value *self, const char *key, const char *function, int line)
{
	if (self->type != 5)
	{
		BdPlatformLog(2, "err/", "bdJSON", documentSource, function, line + 10,
		              "Cannot get {key:value} as m_json is not a JSON dict object");
		return nullptr;
	}
	if (auto *object = static_cast<Object *>(BdJsonGetObject(self)))
	{
		void *name;
		BdInitStringFromCString(&name, key);
		bool found = BdJsonContainsKey(object, reinterpret_cast<char **>(&name));
		BdDestroyAuthString(&name);
		if (found)
			return BdJsonSubscript(static_cast<Object *>(BdJsonGetObject(self)), key);
	}
	BdPlatformLog(1, "warn/", "bdJSON", documentSource, function, line + 5,
	              "JSON value for key [%s] not found", key);
	return nullptr;
}

extern "C" bool BdJsonGetFieldString(Value *self, const char *key, char **out)
{
	auto *value = getField(self, key, "bdJSON::getString", 204);
	if (!value)
		return false;
	if (value->type != 1)
	{
		BdPlatformLog(1, "warn/", "bdJSON", documentSource, "bdJSON::getString", 204,
		              "JSON value has an unexpected type [%d] expected String", value->type);
		return false;
	}
	BdStringAssign(out, static_cast<char **>(BdJsonGetString(value)));
	return true;
}

extern "C" bool BdJsonGetFieldUInt64(Value *self, const char *key, unsigned long long *out)
{
	auto *value = getField(self, key, "bdJSON::getUInt64", 108);
	if (!value)
		return false;
	if (value->type != 1 && value->type != 2)
	{
		BdPlatformLog(1, "warn/", "bdJSON", documentSource, "bdJSON::getUInt64", 108,
		              "JSON value has an unexpected type [%u] expected Number/String", value->type);
		return false;
	}
	// B1416: the Store uses a 32-bit unsigned long even in this 64-bit getter.
	*out = static_cast<unsigned>(strtoul(*static_cast<char **>(BdJsonGetString(value)), nullptr, 0));
	return true;
}

extern "C" bool BdJsonSerializeDocument(Value *self, char **out)
{
	void *text;
	BdJsonToString(self, &text);
	bool success = text != nullptr;
	if (success)
		BdStringAssign(out, reinterpret_cast<char **>(&text));
	else
		BdPlatformLog(2, "err/", "bdJSON", documentSource, "bdJSON::serialize", 54, "Failed to serialize JSON");
	BdDestroyAuthString(&text);
	return success;
}
#endif
