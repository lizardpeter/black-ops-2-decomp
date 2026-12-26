#pragma once
#include "demonware/bd_result_store.h"

struct bdChannelInfo
{
	TaskResult base;
	unsigned long long m_channelID;
	unsigned m_numSubscribers;
	unsigned m_maxSubscribers;
	unsigned long long m_adminID;
	bool m_isPasswordRequired;
	bool m_isPublicChannel;
	unsigned m_dataVersion;
};
static_assert(sizeof(bdChannelInfo) == 0x28);

struct bdChannelMember
{
	TaskResult base;
	unsigned long long m_userID;
	char m_userName[64];
	unsigned m_subscribedTimestamp;
};
static_assert(sizeof(bdChannelMember) == 0x58);
