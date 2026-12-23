# The online server

The enhanced build's Demonware service runs inside the game and knows one player
([enhanced-build.md](enhanced-build.md), "Local Demonware service"). `server/` is a server of ours, in Rust, for what
needs others. So far that is matchmaking (which lobbies are open, and how to reach them) and introducing players behind
routers to each other. The players' games then connect to each other, with the game's own peer-to-peer code.

It is off unless the setting `online_server` names a server (P0167). Without one, or when it doesn't answer as the
game starts its networking, the game is as it is without a server: it sends nothing to anyone.

## Running it

```
cd server
cargo run --release -- --listen 0.0.0.0:3080
```

Each player adds a line to `t6_enhanced_zm.cfg` (Zombies) or `t6_enhanced.cfg` next to the game:

```
seta online_server "http://<the server's address>:3080"
```

The server uses TCP port 3080 and UDP ports 3080 to 3082 (`--listen` and `--udp-port` choose others). They have to be
reachable for the players:

- **On a rented server with an address of its own,** open those ports in its firewall. Where the provider translates
  addresses (most clouds: the machine's own address is a private one), add `--public-ip <its public address>`.
- **At home,** forward those ports in the router to the server's machine and add `--public-ip <the home's public
  address>`. Players on the same network can use the server's local address or the public one.
- **Over the internet** put the TCP side behind HTTPS (`https://` in the setting): a lobby's encryption key goes through
  it. Behind a proxy the server sees the proxy's address, so it takes the player's from the header the proxy sets,
  which `--address-header` names (`cf-connecting-ip` for Cloudflare). Use that only when nothing else can reach the
  server: anyone can send a header. A proxy passes no UDP on, so `--udp-host` names where that goes: the server itself.

**Players need to change nothing on their routers** (P0168). The lobby shows what the game found out about the router
as NAT type: Open, Moderate or Strict. Two players whose routers are both strict (a different port for every
destination, as with some mobile and shared connections) can't be introduced; one of them has to forward UDP port 3074,
or play over a VPN such as Tailscale.

`GET /` says how many games are on and how many lobbies are open. `--verbose` prints each request.

## How a match comes about

1. Before it starts its networking the game asks the server for its own public address and the server's UDP port
   (`GET /v1/address`: four bytes, a UInt16, and the name for UDP if it isn't the same), and whether that port answers.
   Then bdNet does what it did with Demonware's own servers: it finds out its public address and port and its NAT type
   ("Through routers", below), and keeps the way open. If UDP doesn't get through, bdNet is given the address from the
   first answer as the public-address override (127.0.0.1 without a server, P0015), and only players that no router
   keeps apart can connect.
2. Public Match searches (bdMatchMaking's findSessions). The local service hands every matchmaking task on
   (`POST /v1/task`) and gives the game the server's reply.
3. If there is no lobby the game makes one (createSession): its addresses, and the ID and key its connections are
   encrypted with, which the game makes up for each lobby. It updates it as players come and go, and takes it off the
   list while a match runs.
4. The next player's search finds it. Its game probes the host (QoS), has itself introduced if need be, connects (bdSocketRouter: a DTLS-like handshake
   with that key) and joins the lobby. From there it is the game's own netcode.

Each game says that it is still there every 30 seconds (`POST /v1/alive`); the server forgets one that hasn't for 100,
with its lobbies.

## The requests

A request is `T6S1`, the title (UInt32: 2405 Multiplayer, 2410 Zombies), a secret of 16 random bytes the game makes at
each start, the service and the task (a byte each), then the task's payload as the game wrote it. The reply is a
UInt32 status, a UInt32 count and the results, as the game's lobby connection has them. Only the secret that made a
session can change or end it, and its public address is one the server has just heard that game's socket from, or else
the one the request came from.

The payloads are bdByteBuffers (a type byte before every value; a blob is 19, then its size as a typed UInt32).

| Task | Payload | Results |
|---|---|---|
| 1 createSession | the session's info | its ID, a blob of 8 bytes |
| 2 updateSession | its ID, the info | |
| 3 deleteSession | its ID | |
| 5 findSessions | below | for each: the host's address, the ID, game type, most players, players, the info's rest |

**A session's info:** the host's address (blob of 37: five local addresses and the public one, 4 bytes and a port
each, and the NAT type), game type and most players (UInt32), security ID (UInt64), security key (blob of 16), then
Int32s: server type (1001 Zombies, 2000 Multiplayer), whether it is listed, netcode version, map packs, playlist
version, playlist (1000 more than its number), whether it is empty, the largest party there is room for; the skill
(Float), and four Int32s of where it is. The names are the reference server's `MatchMakingInfo`.

**A search:** a query number, offset and most results (UInt32), then Int32s: listed (1), netcode version, map packs,
playlist version, playlist, 0, the size of the party; then what isn't used here: skill and location ranges. A session is
found when it is listed, has room for the party, and its netcode version, playlist version and playlist are the
search's.

## Through routers

A home router sends a machine's packets on from its own address, and lets in only answers. The game's networking has
Demonware's way around that (bdSocket/bdNAT), and `server/src/introducer.rs` is the server for it. All packets start
with a type (a byte) and the version (UInt16, 2); an address is 4 bytes and a port (UInt16, low byte first).

| Type | From, to | After the version |
|---|---|---|
| 30 | game, server | |
| 31 | server, game | the address it sees the game at |
| 20 | game, server | a byte: 0, answer from the same port; 3, answer from the third port; 2, sent to the second port, from there |
| 21 | server, game | the address it sees the game at, the address of the server's second port |
| 10 | game, server | an introduction: code (10 bytes), identifier (UInt32), the game's address, the host's address |
| 11 | server, host | the same |
| 12 | host, game | the same: the host's first packet, which opens its router for the game |
| 13 | game, host | the same, sent straight to all of the host's addresses first |
| 14 | game, server | the same form, empty: every 15 seconds, to keep the game's router open for the server |

A game that gets an answer to 3 has an open connection, one that gets the same address from two ports a moderate one,
any other a strict one. Demonware asked from a second IP address too; ours has one, so a router that only looks at the
address and not at the port counts as open.

The server sends only answers, and introductions to games it has heard from in the last minute, for the address the
request really came from: nobody can have it send packets to others.

## Not there yet

- **Accounts, friends, parties, invitations and stats** stay with the local service.
- **The player counts** in the menus are the local service's.
- Restarting the server ends its list: open lobbies are found again once their hosts make new ones.

## Tested

`cargo test` in `server/` covers the server with the game's own payloads, and
`tests/enhanced/test_online_service.py` the game's side. Under Wine, two Zombies clients on two networks (network
namespaces joined by a bridge, with the server on a third address) met in Public Match on Shi No Numa: the second found
the first's lobby, both saw both names, the match started and both were in it.

The same with each client behind a router of its own (Linux address translation that drops everything but answers): NAT
type Moderate, the direct packets were dropped, and one introduction from the server connected each client.

- **Zombies, three players** on Shi No Numa in Public Match: a third joined the lobby between two matches; all three
  fought to round 4 with the same scores on every screen. One player was downed and revived by another. After Game Over
  the lobby stays together and starts the next match.
- **Multiplayer, two players:** both searched for Team Deathmatch and met in one lobby, or their two lobbies merged; in
  the match they were on opposing sides, the client killed the host and the score, kill feed and respawn followed.
  Multiplayer's search leaves out hosts with a high ping: with both games drawn in software, at a frame a second, they
  saw each other's lobbies and stayed apart.

Not tested: four players, real routers, players far apart, and a match over HTTPS.
