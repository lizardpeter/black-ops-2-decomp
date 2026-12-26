#pragma once

#include "demonware/bd_remote_task.h"

unsigned bdRemoteTask_getErrorCode(const RemoteTask *task);
unsigned bdRemoteTask_getNumResults(const RemoteTask *task);
unsigned bdRemoteTask_getTotalNumResults(const RemoteTask *task);
unsigned long long bdRemoteTask_getTransactionID(const RemoteTask *task);
unsigned bdRemoteTask_getStatus(RemoteTask *task);

// The server PDB's bdBandwidthTestResults. Live_RunBandwidthTest uses the first of the two results in the client.
struct bdBandwidthTestResults
{
	unsigned m_bytesReceived;
	unsigned m_receivePeriodMs;
	unsigned m_avgSeqNumber;
	unsigned m_minSeqNumber;
	unsigned m_maxSeqNumber;
};
static_assert(sizeof(bdBandwidthTestResults) == 0x14);
static_assert(__builtin_offsetof(bdBandwidthTestResults, m_receivePeriodMs) == 4);

struct bdBandwidthTestClient
{
	unsigned char beforeStatus[0x7c];
	int m_testStatus;
	bdBandwidthTestResults m_uploadResults;
	bdBandwidthTestResults m_downloadResults;
	int m_error;
};
static_assert(__builtin_offsetof(bdBandwidthTestClient, m_testStatus) == 0x7c);
static_assert(__builtin_offsetof(bdBandwidthTestClient, m_uploadResults) == 0x80);
static_assert(__builtin_offsetof(bdBandwidthTestClient, m_error) == 0xa8);

int bdBandwidthTestClient_getErrorCode(const bdBandwidthTestClient *client);
int bdBandwidthTestClient_getStatus(const bdBandwidthTestClient *client);
const bdBandwidthTestResults *bdBandwidthTestClient_getUploadResults(const bdBandwidthTestClient *client);
float bdBandwidthTestResults_getBandwidth(const bdBandwidthTestResults *results);
