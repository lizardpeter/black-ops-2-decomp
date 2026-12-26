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

struct bdSocket
{
	void **vtable;
	int m_handle;
};

struct bdBandwidthTestClient
{
	bdSocket m_socket;
	BdReferencable *m_remoteTask;
	unsigned m_packetSize;
	unsigned m_numPackets;
	unsigned m_senderInitialWait;
	unsigned m_sendDuration;
	unsigned m_receiverInitialWait;
	unsigned m_receiveDuration;
	unsigned m_lingerDuration;
	unsigned short m_lsgPort;
	unsigned m_lsgAddr;
	unsigned char m_cookie[8];
	unsigned long long m_timer;
	unsigned long long m_recvTimeoutTimer;
	unsigned char *m_packetBuffer;
	unsigned m_nextPacketNum;
	unsigned m_actualNumSent;
	unsigned m_seqNumberTotal;
	void *m_lobbyService;
	int m_initStatus;
	int m_testStatus;
	bdBandwidthTestResults m_uploadResults;
	bdBandwidthTestResults m_downloadResults;
	int m_error;
	unsigned m_type;
};
static_assert(__builtin_offsetof(bdBandwidthTestClient, m_timer) == 0x48);
static_assert(__builtin_offsetof(bdBandwidthTestClient, m_packetBuffer) == 0x58);
static_assert(__builtin_offsetof(bdBandwidthTestClient, m_lobbyService) == 0x70);
static_assert(sizeof(bdBandwidthTestClient) == 0xb0);
static_assert(__builtin_offsetof(bdBandwidthTestClient, m_testStatus) == 0x7c);
static_assert(__builtin_offsetof(bdBandwidthTestClient, m_uploadResults) == 0x80);
static_assert(__builtin_offsetof(bdBandwidthTestClient, m_error) == 0xa8);

int bdBandwidthTestClient_getErrorCode(const bdBandwidthTestClient *client);
int bdBandwidthTestClient_getStatus(const bdBandwidthTestClient *client);
const bdBandwidthTestResults *bdBandwidthTestClient_getUploadResults(const bdBandwidthTestClient *client);
float bdBandwidthTestResults_getBandwidth(const bdBandwidthTestResults *results);
