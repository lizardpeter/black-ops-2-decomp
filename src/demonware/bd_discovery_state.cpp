// bdSocket/bdNAT. The two clients have similar settings but different
// widths for their retry limits. Neither config check changes the values.
#ifdef T6_STORE
#include "demonware/bd_net_start.h"
#include "demonware/bd_remote_task.h"
#include <string.h>

extern "C" BdNetAddress *BdInitAddress(BdNetAddress *);
extern "C" void BdDestroyLobbyAddress(void *);

namespace
{
struct NatConfig
{
	unsigned maxResends;
	float sendTimeout;
};

struct IpConfig
{
	unsigned char maxResends;
	float sendTimeout;
};

struct NatClient
{
	void *socket;
	BdNetAddress server1, server2, mapped;
	unsigned natType, state;
	unsigned char resends;
	unsigned long long timer;
	NatConfig config;
};

struct IpClient
{
	void *socket;
	BdNetAddress server, publicAddr;
	unsigned long long timer;
	unsigned status;
	IpConfig config;
	unsigned retries;
};

struct Packet
{
	unsigned char type;
	unsigned short version;
};

struct NatRequest
{
	Packet packet;
	unsigned test;
};

struct NatReply
{
	Packet packet;
	BdNetAddress mapped, secondary;
};

struct IpReply
{
	Packet packet;
	BdNetAddress address;
};

static_assert(__builtin_offsetof(NatClient, state) == 0x1a4);
static_assert(__builtin_offsetof(IpClient, status) == 0x120);
static_assert(__builtin_offsetof(NatReply, secondary) == 0x8c);

constexpr auto natSource =
	R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdSocket\bdNAT\bdNATTypeDiscoveryClient.cpp)";

void CheckConfig(unsigned retries, float timeout, const char *group, const char *file, const char *method, int line)
{
	if (retries < 2 || retries > 10)
		BdPlatformLog(1, "warn/", group, file, method, line,
		              "Max resends configured to %u. This is outside the normal recommended range", retries);
	if (timeout > 2.0f || timeout < 0.05f)
		BdPlatformLog(1, "warn/", group, file, method, line + 6,
		              "Send timeout configured to %f. This is outside the normal recommended range", timeout);
}
}

extern "C" NatConfig *BdConstructNatConfig(NatConfig *self)
{
	self->maxResends = 5;
	self->sendTimeout = 0.5f;
	return self;
}

extern "C" IpConfig *BdConstructIpConfig(IpConfig *self)
{
	self->maxResends = 5;
	self->sendTimeout = 0.5f;
	return self;
}

extern "C" void BdCheckNatConfig(const NatConfig *config)
{
	CheckConfig(config->maxResends, config->sendTimeout, "NATTypeDiscoveryConfig",
	            R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdSocket\bdNAT\bdNATTypeDiscoveryConfig.cpp)",
	            "bdNATTypeDiscoveryConfig::sanityCheckConfig", 41);
}

extern "C" void BdCheckIpConfig(const IpConfig *config)
{
	CheckConfig(config->maxResends, config->sendTimeout, "IPDiscoveryConfig",
	            R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdSocket\bdNAT\bdIPDiscoveryConfig.cpp)",
	            "bdIPDiscoveryConfig::sanityCheckConfig", 43);
}

extern "C" NatClient *BdConstructNatClient(NatClient *self)
{
	BdInitAddress(&self->server1);
	BdInitAddress(&self->server2);
	BdInitAddress(&self->mapped);
	self->natType = self->state = 0;
	self->resends = 0;
	self->timer = 0;
	BdConstructNatConfig(&self->config);
	return self;
}

extern "C" void BdDestroyNatClient(NatClient *self)
{
	BdDestroyLobbyAddress(&self->mapped);
	BdDestroyLobbyAddress(&self->server2);
	BdDestroyLobbyAddress(&self->server1);
}

extern "C" unsigned BdNatClientGetType(const NatClient *self)
{
	if (self->state == 4)
		return self->natType;
	BdPlatformLog(1, "warn/", "bdSocket/nat", natSource, "bdNATTypeDiscoveryClient::getNATType", 175,
	              "Can only return a meaningful result once NAT type detection is complete");
	return 0;
}

extern "C" unsigned BdNatClientGetStatus(const NatClient *self)
{
	return self->state;
}

extern "C" bool BdNatClientIsRunning(const NatClient *self)
{
	return self->state >= 1 && self->state <= 3;
}

extern "C" bool BdNatClientQuit(NatClient *self)
{
	if (self->state)
	{
		BdPlatformLog(0, "info/", "bdSocket/nat", natSource, "bdNATTypeDiscoveryClient::quit",
		              142, "NAT discovery client quit");
		self->socket = nullptr;
		self->state = 0;
		return true;
	}
	BdPlatformLog(1, "warn/", "bdSocket/nat", natSource, "bdNATTypeDiscoveryClient::quit",
	              149, "Cannot quit uninitialized class.");
	return false;
}

extern "C" IpClient *BdConstructIpClient(IpClient *self)
{
	self->socket = nullptr;
	BdInitAddress(&self->server);
	BdInitAddress(&self->publicAddr);
	self->timer = 0;
	self->status = 0;
	BdConstructIpConfig(&self->config);
	self->retries = 0;
	return self;
}

extern "C" void BdDestroyIpClient(IpClient *self)
{
	self->status = 0;
	self->socket = nullptr;
	BdDestroyLobbyAddress(&self->publicAddr);
	BdDestroyLobbyAddress(&self->server);
}

extern "C" const BdNetAddress *BdIpClientGetPublicAddress(const IpClient *self)
{
	if (self->status != 2)
		BdPlatformLog(1, "warn/", "bdSocket/nat",
		              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdSocket\bdNAT\bdIPDiscoveryClient.cpp)",
		              "bdIPDiscoveryClient::getPublicAddress", 67,
		              "bdIPDiscoveryClient::getPublicAddress() called, but ip discovery was not successful (or not yet finished).");
	return &self->publicAddr;
}

extern "C" unsigned BdIpClientGetStatus(const IpClient *self)
{
	return self->status;
}

extern "C" NatRequest *BdConstructNatRequest(NatRequest *self, unsigned test)
{
	self->packet.type = 20;
	self->packet.version = 2;
	self->test = test;
	return self;
}

extern "C" Packet *BdConstructIpRequest(Packet *self)
{
	self->type = 30;
	self->version = 2;
	return self;
}

extern "C" NatReply *BdConstructNatReply(NatReply *self)
{
	self->packet.type = 0;
	self->packet.version = 0;
	BdInitAddress(&self->mapped);
	BdInitAddress(&self->secondary);
	return self;
}

extern "C" void BdDestroyNatReply(NatReply *self)
{
	BdDestroyLobbyAddress(&self->secondary);
	BdDestroyLobbyAddress(&self->mapped);
}

extern "C" const BdNetAddress *BdNatReplyGetAddress(const NatReply *self)
{
	return &self->secondary;
}

extern "C" IpReply *BdConstructIpReply(IpReply *self)
{
	self->packet.type = 0;
	self->packet.version = 0;
	BdInitAddress(&self->address);
	return self;
}

extern "C" void BdIpClientQuit(IpClient *self)
{
	self->socket = nullptr;
	BdNetAddress address;
	memcpy(&self->server, BdInitAddress(&address), sizeof(address));
	BdDestroyLobbyAddress(&address);
	memcpy(&self->publicAddr, BdInitAddress(&address), sizeof(address));
	BdDestroyLobbyAddress(&address);
	self->timer = 0;
	self->status = 0;
	self->retries = 0;
}
#endif
