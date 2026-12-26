// Native comparison for the Store menu tokenizer and preprocessor. The two runs reuse all input addresses.
#include "botlib/l_precomp_store.h"
#include "universal/q_shared.h"
#include "ui/ui_shared.h"
#include <cstring>

#define MS __attribute__((ms_abi))
int numtokens;
source_s *sourceFiles[MAX_SOURCEFILES];
int PC_ReadLineHandle(int, pc_token_s *);

namespace
{
struct Result
{
	script_s script;
	token_s token, last, pushed;
	pc_token_s out;
	int read, calls, count;
	void *freed[10];
	define_s *found;
	char error[128];
};
Result *result;
source_s source;
token_s copy, expansion;
define_s *table[DEFINEHASHSIZE], collision, match;
char input[2048], word[] = "FOO", other[] = "foo", dollar[] = "evalint", condition[] = "if";
char equal[] = "=", same[] = "==", semi[] = ";", hash[] = "#", cash[] = "$", slash[] = "\\";
punctuation_s *punct[256];
punctuation_s eq = {equal, 1, nullptr}, both = {same, 2, &eq}, stop = {semi, 3, nullptr}, sharp = {hash, 4, nullptr}, money = {cash, 5, nullptr}, cont = {slash, 6, nullptr};
int expandMode;

int Directive(source_s *s)
{
	++result->calls;
	s->skip = 0;
	return 1;
}
int MS OriginalDirective(source_s *s) { return Directive(s); }

void MS Free(void *p) { result->freed[result->calls++] = p; }
void *MS Fill(void *p, int c, unsigned long n) { return std::memset(p, c, n); }
int MS Compare(const char *a, const char *b, unsigned long n) { return std::strncmp(a, b, n); }
char *MS Copy(char *a, const char *b, unsigned long n) { return std::strncpy(a, b, n); }
void MS Error(source_s *, const char *message) { std::strcpy(result->error, message); }
token_s *MS Save(token_s *t)
{
	++result->calls;
	copy = *t;
	copy.next = nullptr;
	return &copy;
}
}

extern const directive_s directives[] = {{condition, Directive}, {}};
directive_s dollardirectives[] = {{dollar, Directive}, {}};
extern "C" void BotFree(void *p) { Free(p); }
void SourceError(source_s *s, char *message, ...) { Error(s, message); }
token_s *PC_CopyToken(token_s *t) { return Save(t); }

int PC_ExpandDefine(source_s *, token_s *t, define_s *d, token_s **first, token_s **last)
{
	++result->calls;
	expansion = {};
	expansion.type = TT_NUMBER;
	std::strcpy(expansion.string, "7");
	*first = *last = expandMode == 1 ? &expansion : nullptr;
	return d == &match && !std::strcmp(t->string, word) && expandMode != 2;
}
static int MS Expand(source_s *s, token_s *t, define_s *d, token_s **a, token_s **b)
{
	return PC_ExpandDefine(s, t, d, a, b);
}

extern "C" void *PrecompHook(int i)
{
	static void *hooks[] = {(void *)Free, (void *)Fill, (void *)Compare, (void *)Copy, (void *)Error,
	                        (void *)Save, (void *)Expand, (void *)OriginalDirective};
	return hooks[i];
}

template <class T> struct Block
{
	int align, marker;
	T item;
};
static Block<token_s> tokens[8];
static Block<define_s> def;

static void Run(unsigned char *image, const unsigned *rva, unsigned op, unsigned seed, Result *out)
{
	result = out;
	std::memset(out, 0, sizeof(*out));
	source = {};
	punct['='] = &both;
	punct[';'] = &stop;
	punct['#'] = &sharp;
	punct['$'] = &money;
	punct['\\'] = &cont;
	static script_s shared;
	shared = {};
	source.scriptstack = &shared;
	source.definehash = table;
	for (auto &e : table)
		e = nullptr;
	match.name = word;
	collision.name = other;
	collision.hashnext = &match;
	char *key = seed % 3 == 0 ? other : word;
	const int bucket = ((seed >> 2) & 1023);
	table[bucket] = &collision;
	const int h = 'F' * 119 + 'O' * 120 + 'O' * 121;
	if (seed % 4)
		table[(h ^ (h >> 10)) & 1023] = &collision;
	expandMode = seed / 32 % 3;
	if (op == 0)
	{
		out->found = image ? reinterpret_cast<define_s *(MS *)(define_s **, char *)>(image + rva[op])(table, key)
		                   : PC_FindHashedDefine(table, key);
		return;
	}
	if (op == 1)
	{
		int &n = image ? *reinterpret_cast<int *>(image + rva[6]) : numtokens;
		n = 123;
		def.marker = seed & 1 ? 0x12345678 : 0;
		def.item = {};
		for (unsigned i = 0; i < 8; ++i)
		{
			auto &head = i < 4 ? def.item.parms : def.item.tokens;
			tokens[i].marker = seed & (2 << i) ? 0x12345678 : 0;
			if (seed & (512 << (i % 3)))
			{
				tokens[i].item.next = head;
				head = &tokens[i].item;
			}
		}
		if (image)
			reinterpret_cast<void(MS *)(define_s *)>(image + rva[op])(&def.item);
		else
			PC_FreeDefine(&def.item);
		out->count = n;
		return;
	}
	script_s &script = shared;
	script.flags = SCFL_NOERRORS | SCFL_NOWARNINGS | ((seed >> 5) & 12);
	script.line = seed + 1;
	script.punctuationtable = punct;
	script.script_p = script.buffer = input;
	script.end_p = input + std::strlen(input);
	if (op == 2)
	{
		source.tokens = seed & 1 ? &expansion : nullptr;
		if (image)
			reinterpret_cast<void(MS *)(source_s *)>(image + rva[op])(&source);
		else
			UnreadSignToken(&source);
		// Only the punctuation fields are initialized by UnreadSignToken.
		token_s &s = *source.tokens;
		out->pushed.type = s.type;
		out->pushed.subtype = s.subtype;
		std::memcpy(out->pushed.string, s.string, 2);
		out->pushed.line = s.line;
		out->pushed.linescrossed = s.linescrossed;
		out->pushed.whitespace_p = s.whitespace_p;
		out->pushed.endwhitespace_p = s.endwhitespace_p;
		out->pushed.next = s.next;
		return;
	}
	if (op == 3)
	{
		script.flags |= (seed >> 6) & SCFL_PRIMITIVE;
		script.tokenavailable = seed % 11 == 0;
		script.token.type = TT_LITERAL;
		out->read = image ? reinterpret_cast<int(MS *)(script_s *, token_s *)>(image + rva[op])(&script, &out->token)
		                  : PS_ReadToken(&script, &out->token);
	}
	else if (op == 4)
	{
		source.skip = seed % 7 == 0;
		out->read = image ? reinterpret_cast<int(MS *)(source_s *, token_s *)>(image + rva[op])(&source, &out->token)
		                  : PC_ReadToken(&source, &out->token);
	}
	else
	{
		sourceFiles[1] = &source;
		const int handle = seed % 11 == 0 ? (seed % 3 == 0 ? 64 : 0) : 1;
		if (image)
			reinterpret_cast<source_s **>(image + rva[7])[1] = &source;
		out->read = image ? reinterpret_cast<int(MS *)(int, pc_token_s *)>(image + rva[op])(handle, &out->out)
		                  : PC_ReadLineHandle(handle, &out->out);
	}
	out->script = shared;
	out->last = source.token;
	if (source.tokens)
		out->pushed = *source.tokens;
}

extern "C" int PrecompRun(unsigned char *image, const unsigned *rva, unsigned op, unsigned seed, const char *text)
{
	static Result a, b;
	std::strcpy(input, text);
	Run(image, rva, op, seed, &a);
	Run(nullptr, rva, op, seed, &b);
	for (unsigned i = 0; i < sizeof(a); ++i)
		if (((unsigned char *)&a)[i] != ((unsigned char *)&b)[i])
			return i + 1;
	return 0;
}
