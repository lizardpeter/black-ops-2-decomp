// bdLobby/bdLSGServices/bdBandwidthTest.cpp
#ifdef T6_STORE
#include "demonware/bd_task_results.h"
#include "demonware/bd_result_store.h"
#include "demonware/bd_byte_buffer_store.h"

extern "C" void BdFree(void *);
extern "C" void *BdSocketVtable[];
extern "C" bool BdPlatformCloseSocket(int *);

namespace
{
constexpr char source[] =
	R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdLSGServices\bdBandwidthTest.cpp)";

bool ReadWord(ByteBuffer *buffer, unsigned &out)
{
	unsigned value;
	const unsigned char code = BdByteBufferRead(buffer, &value, sizeof(value));
	if (code == 1)
		out = value;
	return code != 0;
}

bool WriteWord(unsigned char *data, unsigned size, unsigned &offset, unsigned value)
{
	return BdBytePackerAppendBuffer(data, size, offset, &offset, &value, sizeof(value));
}
}

extern "C" bdSocket *BdConstructSocket(bdSocket *self)
{
	self->vtable = BdSocketVtable;
	self->m_handle = -1;
	return self;
}

extern "C" void BdDestroySocket(bdSocket *self)
{
	self->vtable = BdSocketVtable;
	BdPlatformCloseSocket(&self->m_handle);
}

extern "C" bdSocket *BdDeleteSocket(bdSocket *self, unsigned flags)
{
	BdDestroySocket(self);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" void BdResetBandwidthResults(bdBandwidthTestResults *result)
{
	result->m_bytesReceived = 0;
	result->m_receivePeriodMs = 1;
	result->m_avgSeqNumber = 0;
	result->m_minSeqNumber = 0;
	result->m_maxSeqNumber = 0;
}

extern "C" bdBandwidthTestResults *BdConstructBandwidthResults(bdBandwidthTestResults *result)
{
	BdResetBandwidthResults(result);
	return result;
}

extern "C" bool BdBandwidthResultsSerialize(const bdBandwidthTestResults *result, unsigned char *data, unsigned size)
{
	unsigned offset = 0;
	return WriteWord(data, size, offset, result->m_bytesReceived) &&
	       WriteWord(data, size, offset, result->m_receivePeriodMs) &&
	       WriteWord(data, size, offset, result->m_avgSeqNumber) &&
	       WriteWord(data, size, offset, result->m_minSeqNumber) &&
	       WriteWord(data, size, offset, result->m_maxSeqNumber);
}

extern "C" bool BdBandwidthResultsDeserialize(bdBandwidthTestResults *result, ByteBuffer **input)
{
	return FinishResultRead(input,
		ReadWord(*input, result->m_bytesReceived) &&
		ReadWord(*input, result->m_receivePeriodMs) &&
		ReadWord(*input, result->m_avgSeqNumber) &&
		ReadWord(*input, result->m_minSeqNumber) &&
		ReadWord(*input, result->m_maxSeqNumber));
}

extern "C" bdBandwidthTestClient *BdConstructBandwidthTestClient(bdBandwidthTestClient *client)
{
	BdConstructSocket(&client->m_socket);
	client->m_remoteTask = nullptr;
	client->m_timer = 0;
	client->m_recvTimeoutTimer = 0;
	client->m_packetBuffer = nullptr;
	client->m_nextPacketNum = 0;
	client->m_actualNumSent = 0;
	client->m_initStatus = 0;
	client->m_testStatus = 0;
	BdConstructBandwidthResults(&client->m_uploadResults);
	BdConstructBandwidthResults(&client->m_downloadResults);
	client->m_error = 0;
	client->m_type = 0;
	return client;
}

extern "C" bool BdBandwidthTestInit(bdBandwidthTestClient *client, void *service)
{
	constexpr char method[] = "bdBandwidthTestClient::init";
	client->m_error = 0x715;
	if (client->m_initStatus)
	{
		BdPlatformLog(1, "warn/", "bdBandwidthTestClient", source, method, 56,
		              "bdBandwidthTestClient already initialized.");
		return false;
	}
	using Create = bool (*)(bdSocket *, bool, bool, bool);
	const bool ok = reinterpret_cast<Create>(client->m_socket.vtable[1])(&client->m_socket, false, false, true);
	if (ok)
	{
		client->m_error = 0;
		client->m_initStatus = 1;
		client->m_lobbyService = service;
		BdPlatformLog(0, "info/", "bdBandwidthTestClient", source, method, 71, "Initialised client.");
	}
	else
		BdPlatformLog(2, "err/", "bdBandwidthTestClient", source, method, 75,
		              "bdBandwidthTestClient failed to create UDP socket.");
	return ok;
}

void bdBandwidthTestClient_quit(bdBandwidthTestClient *client)
{
	constexpr char method[] = "bdBandwidthTestClient::quit";
	if (!client->m_initStatus)
	{
		BdPlatformLog(0, "info/", "bdBandwidthTestClient", source, method, 86,
		              "quit called on uninitialized bdBandwidthTestClient instance.");
		return;
	}
	using Close = bool (*)(bdSocket *);
	if (!reinterpret_cast<Close>(client->m_socket.vtable[6])(&client->m_socket))
		BdPlatformLog(2, "err/", "bdBandwidthTestClient", source, method, 93,
		              "bdBandwidthTestClient failed to close UDP socket.");
	client->m_initStatus = 0;
	BdPlatformLog(0, "info/", "bdBandwidthTestClient", source, method, 97, "Quit client.");
}

void bdBandwidthTestClient_stop(bdBandwidthTestClient *client)
{
	BdPlatformLog(0, "info/", "bdBandwidthTestClient", source, "bdBandwidthTestClient::stop", 169,
	              "Stopping bandwidth test of type: %u.", client->m_type);
	if (client->m_remoteTask)
	{
		client->m_remoteTask->release();
		client->m_remoteTask = nullptr;
	}
	if (client->m_packetBuffer)
	{
		BdFree(client->m_packetBuffer);
		client->m_packetBuffer = nullptr;
	}
	client->m_error = 0;
	client->m_testStatus = 0;
}
#endif
