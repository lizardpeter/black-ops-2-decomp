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
| CVE-2019-20893 | `PartyHost_HandleJoinPartyRequest` — a party-join buffer overflow (MW2 lineage) | **Yes, same class.** See B0120. |

The 2025 Game Pass / Microsoft Store Call of Duty RCE incidents (WWII, and older titles ported to the Store) are the
same story: unpatched retail builds with these assert-only bounds, shipped onto P2P matchmaking. Community clients
(Plutonium for the Black Ops titles, t7patch for BO3) exist specifically to add the missing bounds; recent t7patch
builds, for example, drop overflowed instant messages instead of handling them.

## Findings

### Fixed in the enhanced build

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
peer, so these three functions are network-reachable.

### Confirmed, fix pending a reconstruction

- **B0120 — `PartyHost_HandleJoinPartyRequest` stack overflow (CVE-2019-20893 class).** `newSubPartyCount` is read as
  a byte from a party-join message and then that many subparty entries are written into a fixed stack array with no
  bound. The server guards it only with `Assert_MyHandler("(unsigned)(newSubPartyCount) < (unsigned)(18)")`
  (`MAX_PARTY_MEMBERS`); the Store build (1401E7820) has no assert, so a join request with `newSubPartyCount > 17`
  (up to 255) overwrites the stack. The handler is dispatch-table-registered, so it is reachable from a remote peer.
  The fix (reject counts `>= MAX_PARTY_MEMBERS`) needs a faithful reconstruction of the handler first; tracked in
  `records/bugs.tsv` and `docs/roadmap.md`.

## The wider audit

The network readers in the Store build were enumerated from the reference server by walking every caller of
`MSG_Read*` / `LobbyMsg_Read*` / `bdByteBuffer::read*` (≈80 functions across `cl_parse`, `party*`, `partymigrate`,
`partyprober`, `sv_*`, `cl_voice`, `netchan`, the DemonWare lobby code, and the gamestate readers). The ones above are
the confirmed, exploitable cases so far. The audit is not finished: the remaining readers (party state parsing, the
connectionless/lobby dispatchers, voice, the DemonWare blobs) follow the same assert-only pattern and are being worked
through; each confirmed case gets a `bugs.tsv` row and, once its handler is reconstructed, an `enhanced/` fix with a
test. Until then, treat public P2P lobbies on the Store build as unsafe, exactly as the community guidance for these
titles does.
