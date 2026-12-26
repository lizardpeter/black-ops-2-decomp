#pragma once

struct BdConnectionStoreConfig
{
	unsigned m_maxReceiveIterations;
	float m_maxShutdownDuration;
	unsigned m_maxFlushIterations;
};

static_assert(sizeof(BdConnectionStoreConfig) == 12);
extern "C" BdConnectionStoreConfig *BdConstructConnectionStoreConfig(BdConnectionStoreConfig *);
