#pragma once

// The online server (server/, docs/online-server.md): what the local Demonware service hands on to it, and what the
// game needs to know to reach other players. Off unless online_server names one.

// Registers online_server: "http://host[:port]" or "https://host[:port]", empty for none.
void OnlineService_Register();
// Whether the server is set and answered with this machine's public address (IPv4, network order). Asked once, when
// the game starts its connections to other players.
bool OnlineService_PublicAddress(unsigned &address);
// Where the server helps players through their routers (P0168): its UDP address (network order) and port, when it
// answered there. Only after OnlineService_PublicAddress; false without one.
bool OnlineService_Introducer(unsigned &address, unsigned short &port);
// Whether the game may send to other players: once OnlineService_PublicAddress had an answer.
bool OnlineService_Active();
