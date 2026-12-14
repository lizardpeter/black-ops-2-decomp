# Security: remote-code-execution survey and fixes

Scope: the Microsoft Store target (`t6mp_msstore`), the build people run. Findings are confirmed against the
reconstruction and the reference server (`CoDMPServer_PC`, PDB + MAP). Each gets a row in `records/bugs.tsv`
(`kind = security`); fixes land in `enhanced/` with a `records/patches.tsv` row and an enhanced test. This file is the
public-facing summary (CVEs, what community clients fix, our status).

## The recurring class: asserts compiled out

Black Ops II validates most network-reachable buffer writes with `Assert_MyHandler(...)` only. Release builds define
`T6_NO_ASSERTS`, so every one of those checks compiles to nothing. The Store build has no asserts, so wherever the
original relied on an assert to bound a copy, the Store build copies unchecked. This is the root of the known
Call of Duty RCEs, and of most of the findings below. A faithful reconstruction keeps the quirk (bugs included); the
enhanced build turns the assert into a real runtime check.

The Store build also strips `Com_Printf` and its format strings, so the reject/log paths that followed these asserts
are gone too — there is nothing between a bad length and the write.

## Public CVEs

| CVE | Function | Applies to the Store target? |
|---|---|---|
| CVE-2018-20817 | `SV_SteamAuthClient` / `SV_AuthClient` — `authBlobSize` (a sign-extended `short`) copied into a 2048-byte `authBlob` behind an assert | **No.** `t6mp_msstore` has no Steam auth path (no `authBlob` / `LiveSteam_Server_ClientSteamAuthentication` symbols or strings; the Store build is non-Steam). Recorded as **B0121** (`keep`) so the survey is complete. |
| CVE-2019-20893 | `PartyHost_HandleJoinPartyRequest` — a party-join buffer overflow (MW2 lineage) | **Yes, same class.** B0120, fixed by P0032. |

The 2025 Game Pass / Microsoft Store Call of Duty RCE incidents (WWII, and older titles ported to the Store) are the
same story: unpatched retail builds with these assert-only bounds, shipped onto P2P matchmaking. Community clients
(Plutonium for the Black Ops titles, t7patch for BO3) exist specifically to add the missing bounds; recent t7patch
builds, for example, drop overflowed instant messages instead of handling them.

## Findings

### Fixed in the enhanced build

The fixes below are in both Store builds' enhanced DLLs (multiplayer and Zombies, whose code here is the same: the
functions pair by identical bodies). The addresses given are Store MP's; `records/patches.tsv` has Zombies'.

- **B0004 — info-string off-by-one (`Info_SetValueForKey`, `Info_SetValueForKey_Big`).** The append was refused only
  when `strlen(newi) + strlen(s) > buffer size`, so the result could reach exactly the buffer size and place its
  terminator one byte past a `MAX_INFO_STRING` (1024) or `BIG_INFO_STRING` (20480) buffer. Quake III, the shared
  ancestor, refuses at `>=`. Store addresses: `Info_SetValueForKey` 1404724D0 (`< 0x401`), `Info_SetValueForKey_Big`
  140472750 (`< 0x5001`). **Fixed by P0027** (reject at `>=`).
- **B0005 — `Info_RemoveKey_Big` key-buffer overflow.** The info string may be up to `BIG_INFO_STRING` (20480)
  characters, but each key is copied into an 8192-byte (`BIG_INFO_KEY`) stack buffer with no length check, so a key
  longer than the buffer overruns the stack. Store address 1404723A0. **Fixed by P0027** (the key copy is bounded to
  the buffer; an over-long key can't match a real key, so the excess is skipped).

Info strings carry userinfo, server info, and party/lobby key-value blobs, all of which can originate from a remote
peer, so these three functions are network-reachable. (Until the redirect fix in the same series, only
`Info_RemoveKey_Big` actually replaced the game's copy: the other two overrides were identified under a mistyped
decorated name, so the runtime never redirected them while their tests, which call the overrides directly, passed.
`tools/build_recon.py` now refuses an enhanced function whose plain name an identified original has but whose decorated
name doesn't match, and each patch's enhanced test checks the runtime's redirect table.)

- **B0120 — `PartyHost_HandleJoinPartyRequest` stack overflow (CVE-2019-20893 class).** The lobby host's handler for a
  join request (Store 1401E7820, reached through the party message dispatch, so from any player who can reach the
  host) reads `newSubPartyCount` as a byte from the message and writes that many subparty entries into an 18-entry
  stack array (`MAX_PARTY_MEMBERS`, 0x1E0 bytes each in the Store). The server guards it only with
  `Assert_MyHandler("(unsigned)(newSubPartyCount) < (unsigned)(18)")`; the Store has no asserts, so a count of 19 to
  255 writes up to 237 entries, about 111 KB of bytes the sender chooses, over the host's stack. **Fixed by P0032**:
  a count outside `[0, MAX_PARTY_MEMBERS)` drops the request before a subparty is read (the original's own bound, so
  18, which would just fit, is dropped too, and so is -1, an overrun message's answer).
- **B0134 — `PartyHost_HandleJoinPartyRequest` hang on a truncated request.** After the subparties the handler loops
  `while (MSG_ReadBit(msg))`, one xuid per bit, against the lobby's bans. Once the message runs out `MSG_ReadBit`
  answers -1 for good, which the loop takes as another xuid, so one cut-short join request holds the host's main
  thread forever (a remote denial of service). The server asserts `!msg->overflowed` after each xuid; the Store has no
  asserts. When a leftover byte happens to give the loop a 0 bit instead, the cut request is handled as a whole one.
  **Fixed by P0032**: a request whose message has overrun, inside the ban loop or by its end, is dropped.

The handler was reconstructed for both builds first (`src/client_mp/partyhost.cpp`, with the helpers the Store inlines
into it), and matches the server and the Store on every well-formed request (`tests/differential/test_partyhost.py`;
a deliberately wrong argument order or a single-sent accept fails it). The override is that body with the asserts made
checks; `tests/enhanced/test_partyhost.py` shows the original overrunning, hanging or taking the bad requests and the
override dropping them, and every well-formed request handled the same.

## The wider audit

The network readers in the Store build were enumerated from the reference server by walking every caller of
`MSG_Read*` / `LobbyMsg_Read*` / `bdByteBuffer::read*` (≈80 functions across `cl_parse`, `party*`, `partymigrate`,
`partyprober`, `sv_*`, `cl_voice`, `netchan`, the DemonWare lobby code, and the gamestate readers). The ones above are
the confirmed, exploitable cases so far. The audit is not finished: the remaining readers (party state parsing, the
connectionless/lobby dispatchers, voice, the DemonWare blobs) follow the same assert-only pattern and are being worked
through; each confirmed case gets a `bugs.tsv` row and, once its handler is reconstructed, an `enhanced/` fix with a
test. Until then, treat public P2P lobbies on the Store build as unsafe, exactly as the community guidance for these
titles does.
