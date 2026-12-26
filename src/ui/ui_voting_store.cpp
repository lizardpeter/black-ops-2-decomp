// ui/ui_voting.cpp: the Store MP and Zombies poll reader. Names from CoDMP_X360 ui_voting.obj (8265C830-8265D090).
#define T6_SOURCE "ui/ui_voting.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include <string.h>
#include "json/json.h"
#include "t6_static.h"
#include "ui/ui_codtv_store.h"
#include "ui/ui_voting_store.h"
#include "universal/dvar.h"
#include "universal/mem_largelocal.h"

T6_STATIC voting_t s_voting T6_AT("", "s_voting");
T6_STATIC int s_voteItemsCount T6_AT("", "s_voteItemsCount");
extern const dvar_t *loc_language;
#undef T6_SOURCE
#define T6_SOURCE "stringed/stringed_hooks.cpp"
T6_STATIC languageInfo_t g_languages[16] T6_AT("", "g_languages");
#undef T6_SOURCE
#define T6_SOURCE "ui/ui_voting.cpp"

// 1403F5B60: the value is a map from language abbreviations to strings.
bool Voting_SetStringRefAttribute(char *dest, const char *, int size)
{
	const unsigned language = Dvar_GetInt(loc_language);
	const char *value = JSMN_GetLocalizedString(g_languages[language < 16 ? language : 0].pszNameAbbr);
	if (!value)
		return false;
	I_strncpyz(dest, value, size);
	return true;
}

// 1403F5C30: the file format version, separate from the poll's own votingVersion.
bool Voting_ParseVersion()
{
	jsmntok_t *token = JSMN_GetToken();
	return token && token->type == JSMN_PRIMITIVE && token->val && token->val->intVal == 1;
}

static bool Voting_SetIntAttribute(int &dest)
{
	jsmntok_t *token = JSMN_GetToken();
	if (!token || token->type != JSMN_PRIMITIVE || !token->val || token->primType != JSMN_PRIMITIVE_TYPE_INT)
		return false;
	dest = token->val->intVal;
	return true;
}

bool Voting_ParseVotingVersion() { return Voting_SetIntAttribute(s_voting.votingVersion); }
bool Voting_ParseExpiration() { return Voting_SetIntAttribute(s_voting.expiration); }
bool Voting_ParseVotingInterval() { return Voting_SetIntAttribute(s_voting.votingInterval); }
bool Voting_ParseImageCategory() { return Voting_SetIntAttribute(s_voting.imageCategory); }
bool Voting_ParseViewCount() { return Voting_SetIntAttribute(s_voting.enableOptOutByViewCount); }

bool Voting_ParseTitle()
{
	return Voting_SetStringRefAttribute(s_voting.title, "title", sizeof(s_voting.title));
}
bool Voting_ParseSubtitle()
{
	return Voting_SetStringRefAttribute(s_voting.subtitle, "subtitle", sizeof(s_voting.subtitle));
}
bool Voting_ParseVoteForString()
{
	return Voting_SetStringRefAttribute(s_voting.voteForString, "voteforstring", sizeof(s_voting.voteForString));
}

// Each handler writes the current item's index even if the token turns out to be invalid.
static votingItem_t &Voting_CurrentItem()
{
	votingItem_t &item = s_voting.voteItems[s_voteItemsCount];
	item.index = s_voteItemsCount;
	return item;
}

template <int N> static bool Voting_SetStringAttribute(char (&dest)[N])
{
	jsmntok_t *token = JSMN_GetToken();
	if (!token || token->type != JSMN_STRING || !token->val)
		return false;
	I_strncpyz(dest, token->val->stringVal, N);
	return true;
}

bool Voting_ParseVotingItem_ImageName() { return Voting_SetStringAttribute(Voting_CurrentItem().imageName); }
bool Voting_ParseVotingItem_CounterName() { return Voting_SetStringAttribute(Voting_CurrentItem().counterName); }
bool Voting_ParseVotingItem_Position() { return Voting_SetStringAttribute(Voting_CurrentItem().votingItemPosition); }

bool Voting_ParseVotingItem_SelectStringRef()
{
	auto &dest = Voting_CurrentItem().votingItemString;
	return Voting_SetStringRefAttribute(dest, "votingitemstring", sizeof(dest));
}

bool Voting_ParseVotingItem_IsLocalImage()
{
	votingItem_t &item = Voting_CurrentItem();
	jsmntok_t *token = JSMN_GetToken();
	if (!token || token->type != JSMN_PRIMITIVE || !token->val || token->primType != JSMN_PRIMITIVE_TYPE_BOOL)
		return false;
	item.localImage = token->val->boolVal;
	return true;
}

struct votingHandler_t
{
	const char *key;
	bool (*handler)();
};

template <int N> static bool Voting_ParseKeys(int pairs, const votingHandler_t (&handlers)[N])
{
	for (int i = 0; i < pairs; ++i)
	{
		jsmntok_t *key = JSMN_GetToken();
		if (!key || key->type != JSMN_KEY || !key->val)
			return false;
		int j = 0;
		while (j < N && I_stricmp(handlers[j].key, key->val->stringVal))
			++j;
		if (j == N || !handlers[j].handler())
			return false;
	}
	return true;
}

// 1403F6200
bool Voting_ParseVoteItemsArray()
{
	static const votingHandler_t itemHandlers[] = {
		{"imageName", Voting_ParseVotingItem_ImageName}, {"localImage", Voting_ParseVotingItem_IsLocalImage},
		{"counterName", Voting_ParseVotingItem_CounterName}, {"votingitemposition", Voting_ParseVotingItem_Position},
		{"votingitemstring", Voting_ParseVotingItem_SelectStringRef},
	};
	jsmntok_t *array = JSMN_GetToken();
	if (!array || array->type != JSMN_ARRAY)
		return false;
	for (int i = 0; i < array->size; ++i)
	{
		jsmntok_t *item = JSMN_GetToken();
		if (!item || item->type != JSMN_OBJECT || s_voteItemsCount == 4)
			return false;
		if (!Voting_ParseKeys(item->size / 2, itemHandlers))
			return false;
		++s_voteItemsCount;
	}
	return true;
}

// 1403F67A0: six header pairs followed by the "voting" object.
bool Voting_Parse(const char *buffer)
{
	static const votingHandler_t header[] = {
		{"version", Voting_ParseVersion}, {"votingVersion", Voting_ParseVotingVersion},
		{"expiration", Voting_ParseExpiration}, {"imageCategory", Voting_ParseImageCategory},
		{"enableOptOutByViewCount", Voting_ParseViewCount}, {"votingInterval", Voting_ParseVotingInterval},
	};
	static const votingHandler_t body[] = {
		{"title", Voting_ParseTitle}, {"subtitle", Voting_ParseSubtitle},
		{"voteforstring", Voting_ParseVoteForString}, {"voteitems", Voting_ParseVoteItemsArray},
	};

	const int maxTokens = 96;
	LargeLocal storage(maxTokens * sizeof(jsmntok_t));
	auto *tokens = static_cast<jsmntok_t *>(storage.GetBuf());
	if (!tokens)
		return false;

	unsigned first4;
	unsigned short first2;
	memcpy(&first4, buffer, sizeof(first4));
	memcpy(&first2, buffer, sizeof(first2));
	int bom = 0;
	if (first4 == 0xFFFE0000 || first4 == 0xFEFF)
		bom = 4;
	else if (first2 == 0xFFFE || first2 == 0xFEFF)
		bom = 2;
	else if (first2 == 0xBBEF && (unsigned char)buffer[2] == 0xBF)
		bom = 3;
	JSMN_BeginParseSession(buffer + bom, tokens, maxTokens);
	// B1301: the poll is cleared, but the item count from an earlier parse survives.
	memset(&s_voting, 0, sizeof(s_voting));
	jsmntok_t *root = JSMN_GetToken();
	if (!root || root->type != JSMN_OBJECT || !Voting_ParseKeys(6, header))
		return false;
	jsmntok_t *key = JSMN_GetToken();
	if (!key || key->type != JSMN_KEY || !key->val || I_stricmp(key->val->stringVal, "voting"))
		return false;
	jsmntok_t *obj = JSMN_GetToken();
	if (!obj || obj->type != JSMN_OBJECT || !Voting_ParseKeys(obj->size / 2, body))
		return false;
	s_voting.isValid = true;
	return true;
}
#endif
