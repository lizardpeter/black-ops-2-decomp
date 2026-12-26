// botlib/l_script.h and l_precomp.h, Store build: the C-like tokenizer and preprocessor the menu files are read with
// (Quake III Arena's, whose names the server keeps). Layout: the server PDB's at x64 offsets.
#pragma once
#ifdef T6_STORE
enum
{
	MAX_TOKEN = 1024,

	// token_s.type
	TT_STRING = 1,
	TT_LITERAL = 2,
	TT_NUMBER = 3,
	TT_NAME = 4,
	TT_PUNCTUATION = 5,
	TT_WIDESTRING = 6,  // name made up: #"...", kept between bytes 0xFF

	// token_s.subtype of a number
	TT_DECIMAL = 0x8,
	TT_HEX = 0x100,
	TT_OCTAL = 0x200,
	TT_BINARY = 0x400,
	TT_FLOAT = 0x800,
	TT_INTEGER = 0x1000,
	TT_LONG = 0x2000,
	TT_UNSIGNED = 0x4000,

	P_SUB = 0x1E,  // of a punctuation: -

	// script_s.flags
	SCFL_NOERRORS = 1,
	SCFL_NOWARNINGS = 2,
	SCFL_NOSTRINGWHITESPACES = 4,
	SCFL_NOSTRINGESCAPECHARS = 8,
	SCFL_PRIMITIVE = 16,

	// indent_s.type
	INDENT_IF = 1,
	INDENT_ELSE = 2,
	INDENT_ELIF = 4,
	INDENT_IFDEF = 8,
	INDENT_IFNDEF = 16,

	DEFINE_FIXED = 1,  // define_s.flags
	DEFINEHASHSIZE = 1024,
	MAX_SOURCEFILES = 64,
};

// MSVC gives these types 32 and 64 bits. Keep them so in the native replay too.
#ifdef T6_REPLAY
using tokenInt = unsigned int;
using tokenFloat = double;
#else
using tokenInt = unsigned long;
using tokenFloat = long double;
#endif

struct token_s
{
	char string[MAX_TOKEN];
	int type;
	int subtype;
	tokenInt intvalue;
	tokenFloat floatvalue;
	char *whitespace_p;
	char *endwhitespace_p;
	int line;
	int linescrossed;
	token_s *next;
};
static_assert(sizeof(token_s) == 0x438 && __builtin_offsetof(token_s, floatvalue) == 0x410 &&
              __builtin_offsetof(token_s, linescrossed) == 0x42C, "token_s");

struct punctuation_s
{
	char *p;
	int n;
	punctuation_s *next;
};

struct script_s
{
	char filename[64];
	char *buffer;
	char *script_p;
	char *end_p;
	char *lastscript_p;
	char *whitespace_p;
	char *endwhitespace_p;
	int length;
	int line;
	int lastline;
	int tokenavailable;
	int flags;
	punctuation_s *punctuations;
	punctuation_s **punctuationtable;
	token_s token;
	script_s *next;
};
static_assert(sizeof(script_s) == 0x4D8 && __builtin_offsetof(script_s, script_p) == 0x48 &&
              __builtin_offsetof(script_s, flags) == 0x80 && __builtin_offsetof(script_s, punctuationtable) == 0x90,
              "script_s");

struct define_s
{
	char *name;
	int flags;
	int builtin;
	int numparms;
	token_s *parms;
	token_s *tokens;
	define_s *next;
	define_s *hashnext;
};
static_assert(sizeof(define_s) == 0x38 && __builtin_offsetof(define_s, hashnext) == 0x30, "define_s");

enum parseSkip_t
{
	SKIP_NO = 0,
	SKIP_YES = 1,
	SKIP_ALL_ELIFS = 2,
};
struct indent_s
{
	int type;
	parseSkip_t skip;
	script_s *script;
	indent_s *next;
};
static_assert(sizeof(indent_s) == 0x18, "indent_s");

struct source_s
{
	char filename[64];
	char includepath[64];
	punctuation_s *punctuations;
	script_s *scriptstack;
	token_s *tokens;
	define_s *defines;
	define_s **definehash;
	indent_s *indentstack;
	int skip;
	token_s token;
};
static_assert(sizeof(source_s) == 0x4F0 && __builtin_offsetof(source_s, scriptstack) == 0x88 &&
              __builtin_offsetof(source_s, skip) == 0xB0, "source_s");

struct directive_s
{
	char *name;
	int (*func)(source_s *);
};
static_assert(sizeof(directive_s) == 0x10 && __builtin_offsetof(directive_s, func) == 8, "directive_s");

define_s *PC_FindHashedDefine(define_s **definehash, char *name);
int PC_ExpandDefine(source_s *source, token_s *token, define_s *define, token_s **first, token_s **last);
void ScriptError(script_s *script, const char *str, ...);
void ScriptWarning(script_s *script, const char *str, ...);
int PS_ReadToken(script_s *script, token_s *token);
void SourceError(source_s *source, char *str, ...);
int PC_ReadSourceToken(source_s *source, token_s *token);
token_s *PC_CopyToken(token_s *token);
void PC_PushIndent(source_s *source, int type, parseSkip_t skip);
int PC_Evaluate(source_s *source, long *intvalue, long double *floatvalue, int integer);
int PC_DollarEvaluate(source_s *source, long *intvalue, long double *floatvalue, int integer);
void PC_FreeDefine(define_s *define);
int PC_ReadToken(source_s *source, token_s *token);
void UnreadSignToken(source_s *source);
#endif
