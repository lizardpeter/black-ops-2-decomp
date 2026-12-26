// ui/ui_voting.cpp: the menu poll sent as JSON. The field names follow the keys in the Store dispatch tables.
#pragma once
#include <cstddef>

struct votingItem_t
{
	int index;
	char imageName[64];
	bool localImage;
	char counterName[64];
	char votingItemPosition[8];
	char votingItemString[256];
};
static_assert(sizeof(votingItem_t) == 0x190 && offsetof(votingItem_t, localImage) == 0x44 &&
              offsetof(votingItem_t, counterName) == 0x45 && offsetof(votingItem_t, votingItemPosition) == 0x85 &&
              offsetof(votingItem_t, votingItemString) == 0x8D, "Store voting item");

struct voting_t
{
	int votingVersion;
	int expiration;
	int votingInterval;
	int imageCategory;
	int enableOptOutByViewCount;
	char title[256];
	char subtitle[512];
	char voteForString[256];
	votingItem_t voteItems[4];
	bool isValid;
};
static_assert(sizeof(voting_t) == 0xA58 && offsetof(voting_t, title) == 0x14 && offsetof(voting_t, subtitle) == 0x114 &&
              offsetof(voting_t, voteForString) == 0x314 && offsetof(voting_t, voteItems) == 0x414 &&
              offsetof(voting_t, isValid) == 0xA54, "Store voting poll");

bool Voting_Parse(const char *buffer);
