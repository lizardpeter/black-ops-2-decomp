# The online server

The enhanced build's Demonware service runs inside the game and knows one player
([enhanced-build.md](enhanced-build.md), "Local Demonware service"). `server/` is a server of ours, in Rust, for what
needs others. So far that is matchmaking: which lobbies are open, and how to reach them. The players' games then
connect to each other, with the game's own peer-to-peer code.

It is off unless the setting `online_server` names a server (P0161). Without one, or when it doesn't answer as the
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

- **At home** or over a VPN such as Tailscale, plain HTTP will do.
- **Over the internet** put it behind HTTPS (`https://` in the setting): a lobby's encryption key goes through it.
  Behind a proxy the server sees the proxy's address, so it takes the player's from the header the proxy sets, which
  `--address-header` names (`cf-connecting-ip` for Cloudflare). Use that only when nothing else can reach the server:
  anyone can send a header.
- **A host's router** has to forward UDP port 3074 to its machine, unless the players are on one network. Nothing
  helps two players through their routers yet (below).

`GET /` says how many games are on and how many lobbies are open. `--verbose` prints each request.

## How a match comes about

1. Before it starts its networking the game asks the server for its own public address (`GET /v1/address`, four
   bytes) and gives it to bdNet as the public-address override, which was 127.0.0.1 before (P0015).
2. Public Match searches (bdMatchMaking's findSessions). The local service hands every matchmaking task on
   (`POST /v1/task`) and gives the game the server's reply.
3. If there is no lobby the game makes one (createSession): its addresses, and the ID and key its connections are
   encrypted with, which the game makes up for each lobby. It updates it as players come and go, and takes it off the
   list while a match runs.
4. The next player's search finds it. Its game probes the host (QoS), connects (bdSocketRouter: a DTLS-like handshake
   with that key) and joins the lobby. From there it is the game's own netcode.

Each game says that it is still there every 30 seconds (`POST /v1/alive`); the server forgets one that hasn't for 100,
with its lobbies.

## The requests

A request is `T6S1`, the title (UInt32: 2405 Multiplayer, 2410 Zombies), a secret of 16 random bytes the game makes at
each start, the service and the task (a byte each), then the task's payload as the game wrote it. The reply is a
UInt32 status, a UInt32 count and the results, as the game's lobby connection has them. Only the secret that made a
session can change or end it, and its public address is always the one the server sees the request come from.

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

## Not there yet

- **Through routers.** The game has Demonware's NAT traversal (bdNATTravClient), which needs a server both players
  can reach over UDP to introduce them. Until then the host forwards its port.
- **Accounts, friends, parties, invitations and stats** stay with the local service.
- **The player counts** in the menus are the local service's.
- Restarting the server ends its list: open lobbies are found again once their hosts make new ones.

## Tested

`cargo test` in `server/` covers the server with the game's own payloads, and
`tests/enhanced/test_online_service.py` the game's side. Under Wine, two Zombies clients on two networks (network
namespaces joined by a bridge, with the server on a third address) met in Public Match on Shi No Numa: the second found
the first's lobby, both saw both names, the match started and both were in it.
