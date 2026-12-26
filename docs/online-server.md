# The online server

The enhanced build's Demonware service runs inside the game and knows one player
([enhanced-build.md](enhanced-build.md), "Local Demonware service"). `server/` is a server of ours, in Rust, for what
needs others: matchmaking (which lobbies are open, and how to reach them), introducing players behind routers to each
other, and accounts, with the players' stats, public profiles, presence, the friends list and the player counts. In a
match the players' games connect to each other, with the game's own peer-to-peer code.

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

The accounts are in a SQLite file, `t6-accounts.db` in the folder the server is started from (`--accounts <path>`
chooses another): that is what to back up. `--forget <name>` removes the account with that name, and all it has there,
from the file and exits.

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

## Accounts

P0180 to P0183. Nothing is typed in, and there is no password.

**The account** is the one the game's own service already made on that PC, `demonware-account` in the save folder: a
user ID with 48 random bits. The first time the game meets a server it makes a key pair (ECDSA, P-256) and keeps it
beside that as `demonware-account-key`. The server binds the user ID to the first key that comes with it, and from then
on takes requests for that account only when they are signed with that key. The key itself never leaves the PC and is
never logged; the server only has the public half.

- **Another PC, or a new Windows:** copy `demonware-account` and `demonware-account-key` to the save folder there.
  Whoever has those two files has the account, so they are not for sharing.
- **The key is lost:** the server can't tell the player from anyone else then. Whoever runs it uses `--forget <name>`,
  and the next start makes a new key for the same user ID. The progress on the PC stays, and goes to the server again.
  A key file that is damaged is left as it is, and the game plays without an account until it is put back or removed.
- **The name** is the game's `name` setting, without color codes and at most 15 characters. No two accounts have the
  same one, whatever its capitals: the second Alpha is `Alpha 2` in friends lists and leaderboards. In a match the
  players see each other's own names, as before.

**How the stats meet.** The files in the save folder stay the ones the game plays with, with a server and without one,
and nothing from the server ever replaces them: progress is made on the PC and can't be lost to a server that is gone,
wiped or wrong. The server gets a copy of each file as it changes, so it also has what the player did before there was
an account. A PC that has no file of a name (a new one, with the account copied to it) starts with the server's newest
copy. Each PC's copies are kept apart, so when two PCs were both played without a server neither loses anything, but
their progress is not added up either: each keeps its own.

What the server keeps of an account: its files (the stats, the classes and their backups, the options), up to 160 files
of 100 KB and 4 MB for each of up to 4 PCs; its public profile (the player card); and its own rows of the leaderboards.

**What others get to see** is the name, the public profile, the leaderboard rows and the presence (what the menus call
"At the main menu", "In lobby" and so on, and whether the player is on). The other files are only for the account they
belong to. Only an account's own key can write anything of it.

**The friends list** (P0182). `online_friends` says who is in it: `*`, the default, is everyone who has an account on
the server, up to 100, those who are on first; names with commas between them (`seta online_friends "Alpha,Bravo"`) are
only those. There is no asking and accepting: it is meant for a server among friends. The list, the presence in it and
the player cards are the game's own.

**The leaderboards** show everyone on the server. The rows are what the players' games sent, and the server can't check
that they were really played for. Multiplayer's menus show them from P0190 on. The rows of a week, a month or a day end
with it: weeks start on Monday, all at midnight UTC.

## The message of the day

P0220. `server/motd/` is a library of messages, a text file each; `--motd <folder>` names another folder. The server
sees a change to it within seconds and needs no restart.

```
title: Happy Holidays!
every year: 12-17 to 01-02
image: holidays.png
source: Treyarch, December 2012

Let's talk Christmas Noobs. ...

A second paragraph.
```

The file's name is the message's (small letters, digits, `-` and `_`, up to 26). Settings come first, then an empty line,
then the message. A line that starts with `#` is a note.

| Setting | |
|---|---|
| `title` | up to 63 bytes. The only one a message needs |
| `from`, `until` | when it is shown: `2026-12-17` or `2026-12-17 18:30`, in UTC. A last day is shown to its end. Without `until` it stays |
| `every year` | instead of those: `12-17 to 01-02`, both days included |
| `games` | `mp`, `zm` or `mp zm`; both without it |
| `image` | a file in the folder's `images`: a PNG of 256 x 256, 8-bit RGBA, under 128 KB; or `globe`, the picture the game makes itself. Without it the place stays empty |
| `source` | where it is from, for whoever reads the file |

- **A message without dates is kept but not shown.** That is what Treyarch's other originals are here: give one dates to
  bring it back.
- When several could be shown, it is the one whose showing began last. Each showing is seen once by each player, also
  the welcome when it comes back after the holidays.
- The message has up to 1,023 bytes, and no double quotes or backslashes: the game takes text as it is written.
- `t6-server --list-motd` prints every message, when it is shown, which is on now, and what is wrong with a file it
  can't use. A running server keeps the last good version of a file with a mistake, and says so.

**A new message is seen at the next start of the game.** The game does ask now and then whether its online file has
changed, but when it has, it closes the player's lobby and party before it reads it again
(LiveStorage_GetOnlineWADTimestampSuccess), so the local service asks the server only once in a run.

`GET /v1/motd/mp` and `/v1/motd/zm` give the message as MOTD_Parse reads it, or 404: the game then has its own.
`GET /v1/motd/image/<name>` is the picture a message names. A message's version is the minute its showing began, counted
from 2025: the menu hands it back as text made from a 32-bit float (`%0.8g`, hks_obj_tolstring), which is exact up to
16,777,216. With a higher one the game never learned that the message had been seen, and opened it again at once.

The originals are Treyarch's text: the holiday one from a photo of the screen, the others from the online files in
[assets/server-files.md](assets/server-files.md). None has its picture; those weren't in the files.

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

**Player counts.** bdGroup (service 0x1C) also goes to `/v1/task`: setGroups (1) says which groups the game's player is
in, getGroupCounts (4) asks how many are in each. The server counts the games of that title it has heard from in the
last 100 seconds.

### Signed requests

`POST /v1/account` is for what belongs to an account:

| Bytes | |
|---|---|
| 4 | `T6S2` |
| 4 | the title (UInt32) |
| 16 | the secret this start of the game made |
| 1, 1 | service and task |
| 8 | the user ID |
| 16, 8 | the server's run and its time in milliseconds, as `GET /v1/time` gives them |
| | the task's payload |
| 64 | the ECDSA signature (r, s) of the SHA-256 of all of the above |

The run is 16 random bytes for each start of the server. The time has to be within two minutes of the server's, and
later than the last one of the same account and start of the game. So over plain HTTP too, someone who reads a request
can't make another or send it again. They can read it, though: over the internet, HTTPS.

The server answers 400 to what it can't read, 403 when the key isn't the account's, 409 when the run or time is old (the
game then asks for them and tries once more), 429 when there were too many, and 500 when the file can't be written. An
address can make 10 accounts an hour and send 600 requests a minute.

| Service, task | | Payload | Results |
|---|---|---|---|
| F0/1 | sign in | the public key (x, y: 64 bytes), the name | the name on the server |
| F0/2 | put a file | the PC's number (8), who can see it (1), name and a zero, the data | |
| F0/3 | get a file | the owner (UInt64, 0: one's own), name and a zero | the data |
| F0/4 | the friends list | the names with commas, or `*` | for each: user ID, whether on, name |
| 04/03, 04/04, 04/0B | bdStats, the leaderboards' reads | the game's | the game's |
| 08/01 | bdProfiles getPublicInfos, of others | the game's | the game's |
| 44/01, 44/02 | bdRichPresence set, get | the game's | the game's |
| 06/12 | bdMessaging sendGlobalInstantMessages | the game's: the message (a blob), the user IDs it is for | |
| F0/5 | the messages that wait for the player | | for each: the sender's user ID and name, the message |

`server/src/accounts.rs` is the server's side, `enhanced/demonware/online_account.cpp` the game's.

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

## Parties, invitations and Join Game

The game's own code does all of this, player to player, once one player's message reaches the other (P0184). Addresses
are the Store Multiplayer's.

1. **Sending.** The invitation, the request to join and the answer to it are messages of 0x60 bytes. 14021DD30 puts
   `1` and the kind of message (0x66) in front of one and sends it with bdMessaging sendGlobalInstantMessages. The local
   service signs that and hands it on; the server (`server/src/messages.rs`) keeps it a short while for the other
   account, a few at a time, and takes only messages of this kind.
2. **Getting it.** Demonware pushed messages down the lobby connection. The game's account thread asks the server for
   them every 1.5 seconds, and the local service pushes them the same way: an encrypted frame of type 2, with the kind
   0x15, the sender's user ID and name, and the message.
3. **Then the original's code goes on.** 1405B6F10 takes the message: a request to join (type 0) is answered with the
   session (type 1), and 1405B4450 joins it; an invitation (type 2) goes to the menus' Game Invites. That one asks
   Xbox whether the two may talk (14034E270), which was always no without an Xbox user; between players of the server it
   is yes (`enhanced/live/live_permission.cpp`). The same question decides over voice chat, which hasn't been tried.
4. **Routers.** The party's address in the message is the same 37 bytes as a lobby's, so the introducer works for it.

**Party Privacy has to be Open** on the side that is joined (P in the online menu; the game keeps it). The game's
default for a new profile is Closed. Then a friend's Join Game is turned down, or, when the host is in a public lobby,
let in and dropped again two seconds later (B0400).

## Not there yet

- **Films, emblems and custom games** of others, clans and leagues stay with the local service, and so does voting.
- A friend request that the other accepts, and blocking a player.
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

- **The message of the day:** in Multiplayer under Wine the holiday message came up with the photo's line breaks and a
  test picture, Enter closed it, the next start didn't show it, and one added since then did come up. In Zombies it came
  up without a picture.
- **Accounts:** `cargo test` has the signing, replayed and changed requests, another's key, names, limits, files of
  several PCs, leaderboards, profiles and presence; `tests/enhanced/test_online_account.py` the game's side. In the two
  Zombies clients both signed in and sent their stats and public profiles, and Alpha's friends list showed Bravo with
  emblem, "At the main menu", and the player card.

Not tested: four players, real routers, players far apart, and a match over HTTPS. Of the accounts: a player who moves
to another PC and leaderboards with rows, in the game itself; and the friends list in Multiplayer, which has only run in
the tests.

Parties, the same way: with two Multiplayer clients, Join Game into a party; with two Zombies clients, Join Game from
the friends list into a party and into a public lobby, an invitation sent, listed under Game Invites and accepted, and
a party of two going into Shi No Numa together, from its normal entry and from the one for eight players.
