// botlib/l_script.cpp, Store build: reading a menu file's tokens. Each comment gives the server's address and the Store
// MP's.
#define T6_SOURCE "botlib/l_script.cpp"
#ifdef T6_STORE
#include "botlib/l_precomp_store.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// 00415670  botlib/l_script.cpp:142 (1400B8910): the text is made and thrown away; the server prints it
void ScriptError(script_s *script, const char *str, ...)
{
	if (script->flags & SCFL_NOERRORS)
		return;
	char text[1024];
	va_list ap;
	va_start(ap, str);
	_vsnprintf(text, sizeof(text), str, ap);
	va_end(ap);
}

// 004156D0  botlib/l_script.cpp:164 (1400B8980): as ScriptError
void ScriptWarning(script_s *script, const char *str, ...)
{
	if (script->flags & SCFL_NOWARNINGS)
		return;
	char text[1024];
	va_list ap;
	va_start(ap, str);
	_vsnprintf(text, sizeof(text), str, ap);
	va_end(ap);
}

// 00415730  botlib/l_script.cpp:200 (1400B8B40): past white space and comments, 0 at the script's end. A byte from 0x80
// on is negative, so white space too.
int PS_ReadWhiteSpace(script_s *script)
{
	for (;;)
	{
		while (*script->script_p <= ' ')
		{
			if (!*script->script_p)
				return 0;
			if (*script->script_p == '\n')
				++script->line;
			++script->script_p;
		}
		if (*script->script_p != '/')
			return 1;
		if (script->script_p[1] == '/')
		{
			++script->script_p;
			do
			{
				++script->script_p;
				if (!*script->script_p)
					return 0;
			} while (*script->script_p != '\n');
			++script->line;
		}
		else if (script->script_p[1] == '*')
		{
			++script->script_p;
			do
			{
				++script->script_p;
				if (!*script->script_p)
					return 0;
				if (*script->script_p == '\n')
					++script->line;
			} while (*script->script_p != '*' || script->script_p[1] != '/');
			++script->script_p;
			if (!*script->script_p)
				return 0;
		}
		else
			return 1;
		++script->script_p;
		if (!*script->script_p)
			return 0;
	}
}

// 004157E0  botlib/l_script.cpp:269 (1400B8C20): the character after a backslash. Hexadecimal digits go up to Z.
int PS_ReadEscapeCharacter(script_s *script, char *ch)
{
	int c;
	++script->script_p;
	switch (*script->script_p)
	{
	case '\\':
		c = '\\';
		break;
	case 'n':
		c = '\n';
		break;
	case 'r':
		c = '\r';
		break;
	case 't':
		c = '\t';
		break;
	case 'v':
		c = '\v';
		break;
	case 'b':
		c = '\b';
		break;
	case 'f':
		c = '\f';
		break;
	case 'a':
		c = '\a';
		break;
	case '\'':
		c = '\'';
		break;
	case '"':
		c = '"';
		break;
	case '?':
		c = '?';
		break;
	case 'x':
	{
		int value = 0;
		for (++script->script_p;; ++script->script_p)
		{
			c = *script->script_p;
			if (c >= '0' && c <= '9')
				c = c - '0';
			else if (c >= 'A' && c <= 'Z')
				c = c - 'A' + 10;
			else if (c >= 'a' && c <= 'z')
				c = c - 'a' + 10;
			else
				break;
			value = (value << 4) + c;
		}
		--script->script_p;
		if (value > 0xFF)
		{
			ScriptWarning(script, "too large value in escape character");
			value = 0xFF;
		}
		c = value;
		break;
	}
	default:  // a decimal number
	{
		if (*script->script_p < '0' || *script->script_p > '9')
			ScriptError(script, "unknown escape char");
		int value = 0;
		for (;; ++script->script_p)
		{
			c = *script->script_p;
			if (c < '0' || c > '9')
				break;
			value = value * 10 + c - '0';
		}
		--script->script_p;
		if (value > 0xFF)
		{
			ScriptWarning(script, "too large value in escape character");
			value = 0xFF;
		}
		c = value;
		break;
	}
	}
	++script->script_p;
	*ch = static_cast<char>(c);
	return 1;
}

// 00415A70  botlib/l_script.cpp:378 (1400B8E40): the quotes included; strings one after the other are one
int PS_ReadString(script_s *script, token_s *token, int quote)
{
	if (quote == '"')
		token->type = TT_STRING;
	else if (quote == '\'')
		token->type = TT_LITERAL;
	else if (quote == '#')
	{
		token->type = TT_WIDESTRING;
		quote = '"';
		++script->script_p;
	}
	int len = 0;
	token->string[len++] = token->type == TT_WIDESTRING ? '\xFF' : *script->script_p;
	++script->script_p;
	for (;;)
	{
		if (*script->script_p == '\\' && !(script->flags & SCFL_NOSTRINGESCAPECHARS))
		{
			if (!PS_ReadEscapeCharacter(script, &token->string[len]))
			{
				token->string[len] = '\0';
				return 0;
			}
			++len;
		}
		else if (*script->script_p == quote)
		{
			++script->script_p;
			if (script->flags & SCFL_NOSTRINGWHITESPACES)
				break;
			char *const afterString = script->script_p;
			const int line = script->line;
			if (!PS_ReadWhiteSpace(script) || *script->script_p != quote)
			{
				script->script_p = afterString;
				script->line = line;
				break;
			}
			++script->script_p;
		}
		else
		{
			if (!*script->script_p)
			{
				token->string[len] = '\0';
				ScriptError(script, "missing trailing quote");
				return 0;
			}
			if (*script->script_p == '\n')
			{
				token->string[len] = '\0';
				ScriptError(script, "newline inside string %s", token->string);
				return 0;
			}
			token->string[len++] = *script->script_p++;
		}
		if (len >= MAX_TOKEN - 2)
		{
			ScriptError(script, "string longer than MAX_TOKEN = %d", MAX_TOKEN);
			return 0;
		}
	}
	token->string[len++] = token->type == TT_WIDESTRING ? '\xFF' : static_cast<char>(quote);
	token->string[len] = '\0';
	token->subtype = len;
	return 1;
}

// 00415CA0  botlib/l_script.cpp:523 (1400B9000): what a number token says. Nothing checks that a digit follows a point:
// "1." takes its end for one, so it is 1 - 48 / 10, and goes on reading what is behind the end. With a second point the
// integer stays 0.
void NumberValue(char *string, int subtype, tokenInt *intvalue, tokenFloat *floatvalue)
{
	*intvalue = 0;
	*floatvalue = 0.0;
	if (subtype & TT_FLOAT)
	{
		tokenInt dotfound = 0;
		while (*string)
		{
			if (*string == '.')
			{
				if (dotfound)
					return;
				dotfound = 10;
				++string;
			}
			if (dotfound)
			{
				*floatvalue = *floatvalue + static_cast<tokenFloat>(*string - '0') / static_cast<tokenFloat>(dotfound);
				dotfound *= 10;
			}
			else
				*floatvalue = *floatvalue * 10.0 + static_cast<tokenFloat>(*string - '0');
			++string;
		}
		*intvalue = static_cast<tokenInt>(static_cast<long long>(*floatvalue));
	}
	else if (subtype & TT_DECIMAL)
	{
		while (*string)
			*intvalue = *intvalue * 10 + (*string++ - '0');
		*floatvalue = *intvalue;
	}
	else if (subtype & TT_HEX)
	{
		string += 2;
		while (*string)
		{
			*intvalue <<= 4;
			if (*string >= 'a' && *string <= 'f')
				*intvalue += *string - 'a' + 10;
			else if (*string >= 'A' && *string <= 'F')
				*intvalue += *string - 'A' + 10;
			else
				*intvalue += *string - '0';
			++string;
		}
		*floatvalue = *intvalue;
	}
	else if (subtype & TT_OCTAL)
	{
		string += 1;
		while (*string)
			*intvalue = (*intvalue << 3) + (*string++ - '0');
		*floatvalue = *intvalue;
	}
	else if (subtype & TT_BINARY)
	{
		string += 2;
		while (*string)
			*intvalue = (*intvalue << 1) + (*string++ - '0');
		*floatvalue = *intvalue;
	}
}

// 00415E70  botlib/l_script.cpp:602 (1400B91E0): of the capital hexadecimal digits only A is one here
int PS_ReadNumber(script_s *script, token_s *token)
{
	int len = 0;
	token->type = TT_NUMBER;
	if (*script->script_p == '0' && (script->script_p[1] == 'x' || script->script_p[1] == 'X'))
	{
		token->string[len++] = '0';
		++script->script_p;
		token->string[len++] = *script->script_p++;
		for (char c = *script->script_p; (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || c == 'A'; c = *script->script_p)
		{
			token->string[len++] = *script->script_p++;
			if (len >= MAX_TOKEN)
			{
				ScriptError(script, "hexadecimal number longer than MAX_TOKEN = %d", MAX_TOKEN);
				return 0;
			}
		}
		token->subtype |= TT_HEX;
	}
	else if (*script->script_p == '0' && (script->script_p[1] == 'b' || script->script_p[1] == 'B'))
	{
		token->string[len++] = '0';
		++script->script_p;
		token->string[len++] = *script->script_p++;
		for (char c = *script->script_p; c == '0' || c == '1'; c = *script->script_p)
		{
			token->string[len++] = *script->script_p++;
			if (len >= MAX_TOKEN)
			{
				ScriptError(script, "binary number longer than MAX_TOKEN = %d", MAX_TOKEN);
				return 0;
			}
		}
		token->subtype |= TT_BINARY;
	}
	else
	{
		bool octal = *script->script_p == '0';
		bool dot = false;
		for (;;)
		{
			const char c = *script->script_p;
			if (c == '.')
				dot = true;
			else if (c == '8' || c == '9')
				octal = false;
			else if (c < '0' || c > '9')
				break;
			token->string[len++] = *script->script_p++;
			if (len >= MAX_TOKEN - 1)
			{
				ScriptError(script, "number longer than MAX_TOKEN = %d", MAX_TOKEN);
				return 0;
			}
		}
		token->subtype |= octal ? TT_OCTAL : TT_DECIMAL;
		if (dot)
			token->subtype |= TT_FLOAT;
	}
	for (int i = 0; i < 2; ++i)
	{
		const char c = *script->script_p;
		if ((c == 'l' || c == 'L') && !(token->subtype & TT_LONG))
		{
			++script->script_p;
			token->subtype |= TT_LONG;
		}
		else if ((c == 'u' || c == 'U') && !(token->subtype & (TT_UNSIGNED | TT_FLOAT)))
		{
			++script->script_p;
			token->subtype |= TT_UNSIGNED;
		}
	}
	token->string[len] = '\0';
	NumberValue(token->string, token->subtype, &token->intvalue, &token->floatvalue);
	if (!(token->subtype & TT_FLOAT))
		token->subtype |= TT_INTEGER;
	return 1;
}

// 004160F0  botlib/l_script.cpp:758 (inlined)
static int PS_ReadPunctuation(script_s *script, token_s *token)
{
	for (punctuation_s *p = script->punctuationtable[(unsigned char)*script->script_p]; p; p = p->next)
	{
		const int length = (int)strlen(p->p);
		if (script->script_p + length <= script->end_p && !strncmp(script->script_p, p->p, length))
		{
			strncpy(token->string, p->p, MAX_TOKEN);
			script->script_p += length;
			token->type = TT_PUNCTUATION;
			token->subtype = p->n;
			return 1;
		}
	}
	ScriptError(script, "can't read token");
	return 0;
}

static bool NameStart(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

// 00416200  botlib/l_script.cpp:821 (1400B94C0)
int PS_ReadToken(script_s *script, token_s *token)
{
	if (script->tokenavailable)
	{
		script->tokenavailable = 0;
		*token = script->token;
		return 1;
	}
	script->lastscript_p = script->script_p;
	script->lastline = script->line;
	memset(token, 0, sizeof(*token));
	token->whitespace_p = script->whitespace_p = script->script_p;
	if (!PS_ReadWhiteSpace(script))
		return 0;
	token->endwhitespace_p = script->endwhitespace_p = script->script_p;
	token->line = script->line;
	token->linescrossed = script->line - script->lastline;

	const char c = *script->script_p;
	if (c == '"' || c == '\'' || (c == '#' && script->script_p[1] == '"'))
	{
		if (!PS_ReadString(script, token, c))
			return 0;
	}
	else if ((c >= '0' && c <= '9') || (c == '.' && script->script_p[1] >= '0' && script->script_p[1] <= '9'))
	{
		if (!PS_ReadNumber(script, token))
			return 0;
	}
	else if (script->flags & SCFL_PRIMITIVE)
	{
		// 00416190 (inlined). B0443: a semicolon gives a successful empty token without advancing.
		int len = 0;
		while (*script->script_p > ' ' && *script->script_p != ';')
		{
			if (len >= MAX_TOKEN)
			{
				ScriptError(script, "primitive token longer than MAX_TOKEN = %d", MAX_TOKEN);
				return 0;
			}
			token->string[len++] = *script->script_p++;
		}
		// At exactly MAX_TOKEN the terminating byte is the first byte of the already cleared type.
		if (len < MAX_TOKEN)
			token->string[len] = 0;
	}
	else if (NameStart(c))
	{
		token->type = TT_NAME;
		int len = 0;
		do
		{
			token->string[len++] = *script->script_p++;
			if (len >= MAX_TOKEN)
			{
				ScriptError(script, "name longer than MAX_TOKEN = %d", MAX_TOKEN);
				return 0;
			}
		} while (NameStart(*script->script_p) || (*script->script_p >= '0' && *script->script_p <= '9'));
		token->string[len] = 0;
		token->subtype = len;
	}
	else if (!PS_ReadPunctuation(script, token))
		return 0;
	script->token = *token;
	return 1;
}
#endif
