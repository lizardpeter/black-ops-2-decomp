// botlib/l_precomp.cpp, Store build: a menu file's preprocessor. Each comment gives the server's address and the Store
// MP's.
#define T6_SOURCE "botlib/l_precomp.cpp"
#ifdef T6_STORE
#include "botlib/l_precomp_store.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/q_shared.h"
#include "ui/ui_shared.h"

// SourceError takes its text as a char *, as the server's
#pragma clang diagnostic ignored "-Wwritable-strings"

extern "C" void *malloc(unsigned long long size);
extern "C" void free(void *memory);
extern "C" [[noreturn]] void Store_ImageAllocFatal();  // universal/z_mem.cpp: out of memory

extern int numtokens;
extern source_s *sourceFiles[MAX_SOURCEFILES];

// 004110B0  botlib/l_memory.cpp:23, and FreeMemory (inlined): memory with a word in front that says it is GetMemory's
enum : int { MEM_ID = 0x12345678 };
static void *GetMemory(unsigned long size)
{
	int *memory = static_cast<int *>(malloc(size + sizeof(int)));
	if (!memory)
		Store_ImageAllocFatal();
	memset(memory + 1, 0, size);
	*memory = MEM_ID;
	return memory + 1;
}
static void FreeMemory(void *ptr)
{
	int *memory = static_cast<int *>(ptr) - 1;
	if (*memory == MEM_ID)
		free(memory);
}

// 00411150  botlib/l_precomp.cpp:48 (1400B4800): the text is made and thrown away; the server prints it
void SourceError(source_s *, char *str, ...)
{
	char text[1024];
	va_list ap;
	va_start(ap, str);
	_vsnprintf(text, sizeof(text), str, ap);
	va_end(ap);
}

// 00411270  botlib/l_precomp.cpp (1400B4860)
void PC_PushIndent(source_s *source, int type, parseSkip_t skip)
{
	indent_s *indent = static_cast<indent_s *>(GetMemory(sizeof(indent_s)));
	indent->type = type;
	indent->script = source->scriptstack;
	indent->skip = skip;
	source->skip += skip != SKIP_NO;
	indent->next = source->indentstack;
	source->indentstack = indent;
}

// PC_PopIndent (inlined, in the server too): 0 and nothing changed for one of another file
static void PC_PopIndent(source_s *source, int *type, parseSkip_t *skip)
{
	*type = 0;
	*skip = SKIP_NO;
	indent_s *indent = source->indentstack;
	if (!indent || indent->script != source->scriptstack)
		return;
	*type = indent->type;
	*skip = indent->skip;
	source->indentstack = indent->next;
	source->skip -= indent->skip != SKIP_NO;
	FreeMemory(indent);
}

// 00411310  botlib/l_precomp.cpp (1400B48F0)
token_s *PC_CopyToken(token_s *token)
{
	token_s *copy = static_cast<token_s *>(GetMemory(sizeof(token_s)));
	*copy = *token;
	copy->next = nullptr;
	++numtokens;
	return copy;
}

static void PC_FreeToken(token_s *token)
{
	FreeMemory(token);
	--numtokens;
}

// 00411360  botlib/l_precomp.cpp:195 (1400B4A00): the next token of the source, whatever file it comes from
int PC_ReadSourceToken(source_s *source, token_s *token)
{
	while (!source->tokens)
	{
		if (PS_ReadToken(source->scriptstack, token))
			return 1;
		if (source->scriptstack->script_p >= source->scriptstack->end_p)
		{
			while (source->indentstack && source->indentstack->script == source->scriptstack)
			{
				SourceError(source, "missing #endif");
				int type;
				parseSkip_t skip;
				PC_PopIndent(source, &type, &skip);
			}
		}
		script_s *script = source->scriptstack;
		if (!script->next)
			return 0;
		source->scriptstack = script->next;
		if (script->punctuationtable)  // FreeScript (inlined)
			FreeMemory(script->punctuationtable);
		FreeMemory(script);
	}
	*token = *source->tokens;
	token_s *read = source->tokens;
	source->tokens = read->next;
	PC_FreeToken(read);
	return 1;
}

// 00411490  botlib/l_precomp.cpp (inlined)
static void PC_UnreadSourceToken(source_s *source, token_s *token)
{
	token_s *copy = PC_CopyToken(token);
	copy->next = source->tokens;
	source->tokens = copy;
}

// 00412510  botlib/l_precomp.cpp's PC_ReadLine (inlined): the next token of the directive's line, which a \ continues
static int PC_ReadLine(source_s *source, token_s *token)
{
	int crossline = 0;
	do
	{
		if (!PC_ReadSourceToken(source, token))
			return 0;
		if (token->linescrossed > crossline)
		{
			PC_UnreadSourceToken(source, token);
			return 0;
		}
		crossline = 1;
	} while (!strcmp(token->string, "\\"));
	return 1;
}

// 00411A40  botlib/l_precomp.cpp's PC_NameHash (inlined)
static int PC_NameHash(const char *name)
{
	int hash = 0;
	for (int i = 0; name[i]; ++i)
		hash += name[i] * (119 + i);
	return (hash ^ hash >> 10 ^ hash >> 20) & (DEFINEHASHSIZE - 1);
}

// 00411AE0  botlib/l_precomp.cpp:454 (1400B4E70)
define_s *PC_FindHashedDefine(define_s **definehash, char *name)
{
	for (define_s *define = definehash[PC_NameHash(name)]; define; define = define->hashnext)
		if (!strcmp(define->name, name))
			return define;
	return nullptr;
}

// 00411BD0  botlib/l_precomp.cpp:517 (1400B4F10)
void PC_FreeDefine(define_s *define)
{
	token_s *lists[] = {define->parms, define->tokens};
	for (token_s *list : lists)
		while (list)
		{
			token_s *next = list->next;
			PC_FreeToken(list);
			list = next;
		}
	FreeMemory(define);
}

// 00412610  botlib/l_precomp.cpp:997 (1400B5B50)
int PC_Directive_undef(source_s *source)
{
	if (source->skip > 0)
		return 1;
	token_s token;
	if (!PC_ReadLine(source, &token))
	{
		SourceError(source, "undef without name");
		return 0;
	}
	if (token.type != TT_NAME)
	{
		PC_UnreadSourceToken(source, &token);
		SourceError(source, "expected name, found %s", token.string);
		return 0;
	}
	const int hash = PC_NameHash(token.string);
	define_s *last = nullptr;
	for (define_s *define = source->definehash[hash]; define; define = define->hashnext)
	{
		if (!strcmp(define->name, token.string))
		{
			if (define->flags & DEFINE_FIXED)
				SourceError(source, "can't undef %s", token.string);
			else
			{
				(last ? last->hashnext : source->definehash[hash]) = define->hashnext;
				PC_FreeDefine(define);
			}
			break;
		}
		last = define;
	}
	return 1;
}

// 00412960  botlib/l_precomp.cpp:1388 (1400B64C0)
int PC_Directive_if_def(source_s *source, int type)
{
	token_s token;
	if (!PC_ReadLine(source, &token))
	{
		SourceError(source, "#ifdef without name");
		return 0;
	}
	if (token.type != TT_NAME)
	{
		PC_UnreadSourceToken(source, &token);
		SourceError(source, "expected name after #ifdef, found %s", token.string);
		return 0;
	}
	const define_s *define = PC_FindHashedDefine(source->definehash, token.string);
	PC_PushIndent(source, type, static_cast<parseSkip_t>((type == INDENT_IFDEF) == (define == nullptr)));
	return 1;
}

// 00412AA0  botlib/l_precomp.cpp:1443 (1400B66A0)
int PC_Directive_else(source_s *source)
{
	int type;
	parseSkip_t skip;
	PC_PopIndent(source, &type, &skip);
	if (!type)
	{
		SourceError(source, "misplaced #else");
		return 0;
	}
	if (type == INDENT_ELSE)
	{
		SourceError(source, "#else after #else");
		return 0;
	}
	PC_PushIndent(source, INDENT_ELSE, static_cast<parseSkip_t>(skip != SKIP_YES));
	return 1;
}

// 00412B60  botlib/l_precomp.cpp:1470 (1400B6760)
int PC_Directive_endif(source_s *source)
{
	int type;
	parseSkip_t skip;
	PC_PopIndent(source, &type, &skip);
	if (!type)
	{
		SourceError(source, "misplaced #endif");
		return 0;
	}
	return 1;
}

// 00413DE0  botlib/l_precomp.cpp:2285 (1400B7AB0): after a branch that was taken no other is
int PC_Directive_elif(source_s *source)
{
	int type;
	parseSkip_t skip;
	PC_PopIndent(source, &type, &skip);
	if (!type || type == INDENT_ELSE)
	{
		SourceError(source, "misplaced #elif");
		return 0;
	}
	long value;
	if (!PC_Evaluate(source, &value, nullptr, 1))
		return 0;
	PC_PushIndent(source, INDENT_ELIF, skip == SKIP_YES ? static_cast<parseSkip_t>(value == 0) : SKIP_ALL_ELIFS);
	return 1;
}

// 00413EA0  botlib/l_precomp.cpp:2316 (1400B7BA0)
int PC_Directive_if(source_s *source)
{
	long value;
	if (!PC_Evaluate(source, &value, nullptr, 1))
		return 0;
	PC_PushIndent(source, INDENT_IF, static_cast<parseSkip_t>(value == 0));
	return 1;
}

// 00413F10  botlib/l_precomp.cpp:2335 (1400B7BF0)
int PC_Directive_line(source_s *source)
{
	SourceError(source, "#line directive not supported");
	return 0;
}

// 00413F30  botlib/l_precomp.cpp:2348 (1400B7C10): the server gives 0 for a skipped one too
int PC_Directive_error(source_s *source)
{
	token_s token;
	token.string[0] = '\0';
	PC_ReadSourceToken(source, &token);
	if (source->skip)
		return 1;
	SourceError(source, "#error directive: %s", token.string);
	return 0;
}

// 00413FB0  botlib/l_precomp.cpp:2367 (1400B7C70): the rest of the line is read
int PC_Directive_pragma(source_s *source)
{
	SourceError(source, "#pragma directive not supported");
	token_s token;
	while (PC_ReadLine(source, &token))
		;
	return 1;
}

// 004140C0  botlib/l_precomp.cpp:2383 (1400B7D10)
void UnreadSignToken(source_s *source)
{
	token_s sign;
	sign.line = source->scriptstack->line;
	sign.whitespace_p = sign.endwhitespace_p = source->scriptstack->script_p;
	sign.linescrossed = 0;
	strcpy(sign.string, "-");
	sign.type = TT_PUNCTUATION;
	sign.subtype = P_SUB;
	PC_UnreadSourceToken(source, &sign);
}

// name made up: a number the two below put in front of what is still to be read
static void SetNumberToken(source_s *source, token_s *token)
{
	token->line = source->scriptstack->line;
	token->whitespace_p = source->scriptstack->script_p;
	token->endwhitespace_p = source->scriptstack->script_p;
	token->linescrossed = 0;
	token->type = TT_NUMBER;
}

// 004143D0  botlib/l_precomp.cpp:2520 (1400B7F60)
int PC_DollarDirective_evalint(source_s *source)
{
	long value;
	if (!PC_DollarEvaluate(source, &value, nullptr, 1))
		return 0;
	token_s token;
	SetNumberToken(source, &token);
	const long sign = value >> 31;
	sprintf(token.string, "%d", static_cast<int>((value ^ sign) - sign));
	token.subtype = TT_INTEGER | TT_LONG | TT_DECIMAL;
	token.intvalue = value;
	token.floatvalue = value;
	PC_UnreadSourceToken(source, &token);
	if (value < 0)
		UnreadSignToken(source);
	return 1;
}

// 004144A0  botlib/l_precomp.cpp:2550 (1400B8060): two decimals
int PC_DollarDirective_evalfloat(source_s *source)
{
	long double value;
	if (!PC_DollarEvaluate(source, nullptr, &value, 0))
		return 0;
	token_s token;
	SetNumberToken(source, &token);
	sprintf(token.string, "%1.2f", static_cast<double>(__builtin_fabsf(static_cast<float>(value))));
	token.subtype = TT_FLOAT | TT_LONG | TT_DECIMAL;
	token.floatvalue = value;
	token.intvalue = static_cast<unsigned long>(static_cast<long long>(value));
	PC_UnreadSourceToken(source, &token);
	if (value < 0.0)
		UnreadSignToken(source);
	return 1;
}

// 00416380  botlib/l_script.cpp's StripDoubleQuotes (inlined): of an empty string it looks at the byte before
static void StripDoubleQuotes(char *string)
{
	if (*string == '"')
	{
		for (char *c = string; (*c = c[1]) != '\0'; ++c)
			;
	}
	char *last = string + strlen(string) - 1;
	if (*last == '"')
		*last = '\0';
}

static void CopyPublicToken(pc_token_s *pc_token, const token_s &token)
{
	for (int i = 0; (pc_token->string[i] = token.string[i]) != '\0'; ++i)
		;
	pc_token->type = token.type;
	pc_token->subtype = token.subtype;
	pc_token->intvalue = token.intvalue;
	pc_token->floatvalue = static_cast<float>(token.floatvalue);
	if (pc_token->type == TT_STRING)
		StripDoubleQuotes(pc_token->string);
}

// 00414D40  botlib/l_precomp.cpp:3114 (1400B85E0)
int PC_ReadTokenHandle(int handle, pc_token_s *pc_token)
{
	if (handle < 1 || handle >= MAX_SOURCEFILES || !sourceFiles[handle])
		return 0;
	token_s token;
	const int read = PC_ReadToken(sourceFiles[handle], &token);
	CopyPublicToken(pc_token, token);
	return read;
}

static int ExpandIntoSource(source_s *source, token_s *token, define_s *define)
{
	token_s *first, *last;
	if (!PC_ExpandDefine(source, token, define, &first, &last))
		return 0;
	if (first && last)
	{
		last->next = source->tokens;
		source->tokens = first;
	}
	return 1;
}

// 00414930  botlib/l_precomp.cpp:3143 (1400B86F0). PC_ReadLine with expansion enabled.
int PC_ReadLineHandle(int handle, pc_token_s *pc_token)
{
	if (handle < 1 || handle >= MAX_SOURCEFILES || !sourceFiles[handle])
		return 0;
	source_s *source = sourceFiles[handle];
	token_s token;
	int crossline = 0;
	int read = 0;
	while (PC_ReadSourceToken(source, &token))
	{
		if (token.linescrossed > crossline)
		{
			PC_UnreadSourceToken(source, &token);
			break;
		}
		if (token.type == TT_NAME)
		{
			if (define_s *define = PC_FindHashedDefine(source->definehash, token.string))
			{
				if (!ExpandIntoSource(source, &token, define))
					break;
				continue;
			}
		}
		if (strcmp(token.string, "\\"))
		{
			read = 1;
			break;
		}
		crossline = 1;
	}
	CopyPublicToken(pc_token, token);  // B0441: even the token pushed back for the next line
	return read;
}

T6_STATIC const directive_s directives[] T6_AT("", "directives");
extern directive_s dollardirectives[];

// 004142C0 and 004145C0, both inlined. Only the dollar form unreads an unknown directive.
static int ReadDirective(source_s *source, bool dollar)
{
	token_s token;
	if (!PC_ReadSourceToken(source, &token))
	{
		SourceError(source, const_cast<char *>(dollar ? "found $ without name" : "found # without name"));
		return 0;
	}
	if (token.linescrossed > 0)
	{
		PC_UnreadSourceToken(source, &token);
		SourceError(source, const_cast<char *>(dollar ? "found $ at end of line" : "found # at end of line"));
		return 0;
	}
	if (token.type == TT_NAME)
		for (const directive_s *d = dollar ? dollardirectives : directives; d->name; ++d)
			if (!strcmp(d->name, token.string))
				return d->func(source);
	if (dollar)
		PC_UnreadSourceToken(source, &token);
	SourceError(source, "unknown precompiler directive %s", token.string);
	return 0;
}

// 00414A80  botlib/l_precomp.cpp (1400B8170)
int PC_ReadToken(source_s *source, token_s *token)
{
	while (PC_ReadSourceToken(source, token))
	{
		if (token->type == TT_PUNCTUATION && (!strcmp(token->string, "#") || token->string[0] == '$'))
		{
			if (!ReadDirective(source, token->string[0] == '$'))
				return 0;
			continue;
		}
		if (source->skip)
			continue;
		if (token->type == TT_STRING)
		{
			token_s next;
			if (PC_ReadToken(source, &next))
			{
				if (next.type == TT_STRING)
				{
					token->string[strlen(token->string) - 1] = 0;
					if (strlen(token->string) + strlen(next.string + 1) + 1 >= MAX_TOKEN)
					{
						SourceError(source, "string longer than MAX_TOKEN %d\n", MAX_TOKEN);
						return 0;
					}
					strcat(token->string, next.string + 1);  // B0442: the subtype keeps the first length
				}
				else
					PC_UnreadSourceToken(source, &next);
			}
		}
		if (token->type == TT_NAME)
		{
			if (define_s *define = PC_FindHashedDefine(source->definehash, token->string))
			{
				if (!ExpandIntoSource(source, token, define))
					return 0;
				continue;
			}
		}
		source->token = *token;
		return 1;
	}
	return 0;
}
#endif
