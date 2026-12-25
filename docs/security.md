# Security: remote-code-execution survey and fixes

Scope: the Microsoft Store targets (`t6mp_msstore` multiplayer and `t6zm_msstore` Zombies), the builds people run,
and the reference server (`CoDMPServer_PC`, PDB + MAP). Findings are confirmed against the reconstruction and the
reference server. Each gets a row in `records/bugs.tsv` (`kind = security`); fixes land in `enhanced/` with a
`records/patches.tsv` row and an enhanced test. This file is the public-facing summary (CVEs, what community clients
fix, our status).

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

Most of the fixes below are in both Store builds' enhanced DLLs (multiplayer and Zombies, whose code here is the
same: the functions pair by identical bodies or a masked body match). The addresses given are Store MP's;
`records/names.tsv` and `records/patches.tsv` have the Zombies addresses and each patch's enhanced test runs against
both Store builds (plus the reference server where the same function exists there).

- **B0004 — info-string off-by-one (`Info_SetValueForKey`, `Info_SetValueForKey_Big`).** The append was refused only
  when `strlen(newi) + strlen(s) > buffer size`, so the result could reach exactly the buffer size and place its
  terminator one byte past a `MAX_INFO_STRING` (1024) or `BIG_INFO_STRING` (20480) buffer. Quake III, the shared
  ancestor, refuses at `>=`. Store addresses: `Info_SetValueForKey` 1404724D0 (`< 0x401`), `Info_SetValueForKey_Big`
  140472750 (`< 0x5001`). **Fixed by P0027** (reject at `>=`).
- **B0005 — `Info_RemoveKey_Big` key-buffer overflow.** The info string may be up to `BIG_INFO_STRING` (20480)
  characters, but each key is copied into an 8192-byte (`BIG_INFO_KEY`) stack buffer with no length check, so a key
  longer than the buffer overruns the stack. Store address 1404723A0. **Fixed by P0027** (the key copy is bounded to
  the buffer; an over-long key can't match a real key, so the excess is skipped).

- **B0174-B0177 — the server-command dispatcher (`CG_DeployServerCommand`, Store MP 140155C50, ZM 140158DB0).**
  Every reliable command a server sends a client runs through this one-letter dispatcher, and the host's script
  decides what it sends, so each of these indices is attacker-controlled. The Store inlines the handlers with the
  server's range asserts gone:
  - `7` (dynent destroyed, inlined `DynEntCl_DestroyEvent`) reads `cm.dynEntDefList[drawType][dynEntId]`,
    `cm.dynEntClientList[drawType][dynEntId]` and `cm.dynEntPoseList[drawType][dynEntId]` with the id
    (`(ushort)atoi(argv 1)`, up to 0xFFFF) and the draw type (`atoi(argv 2)`) from the command, neither checked:
    an out-of-range value indexes the lists far out of bounds, reads the def and pose there and writes a 2-byte
    flag clear (`clientList[id].flags &= ~2`) at an attacker-chosen offset (**B0174**, security). The override
    bounds the draw type to {0, 1} and the id below `cm.dynEntCount[drawType]`, as the server's assert required.
  - `0` (inlined `CG_ParseClientSystemStateChange`) passes `atoi(argv 1) + 1000` to the inlined `CL_GetConfigString`,
    which in the Store has no `MAX_CONFIGSTRINGS` bound (B0187): a negative or large index reads
    `cls.gameState.stringOffsets` out of bounds (**B0175**, security). The override rejects an index whose config
    string is out of range.
  - `\` (inlined `BG_GetWeaponDef` into the `CG_SetEquippedOffHand` path) reads
    `bg_weaponVariantDefs[(u8)weapon]->weapDef->offhandClass` with no check the index names a loaded weapon: an
    unloaded index gives a null variant def and dereferences it (**B0176**, crash). The 256-entry table is zeroed,
    so a null check on the variant def and its `weapDef` rejects exactly the indices past the last loaded weapon.
  - `i` (inlined `CG_SetTeamScore`) writes `cgArray->teamScores[atoi(argv 1)]` with no team range check
    (**B0177**, security). The override bounds the team to [0, `TEAM_NUM_TEAMS` = 10).
  **Fixed by P0087.** The whole dispatcher is reconstructed for both Store builds with a differential test that
  reaches every reachable branch (`tests/differential/test_cg_servercmds_mp.py`, 209 commands), and the four bounds
  are checked against both builds (`tests/enhanced/test_cg_servercmds_mp.py`).

Info strings carry userinfo, server info, and party/lobby key-value blobs, all of which can originate from a remote
peer, so these three functions are network-reachable. (Until the redirect fix in the same series, only
`Info_RemoveKey_Big` actually replaced the game's copy: the other two overrides were identified under a mistyped
decorated name, so the runtime never redirected them while their tests, which call the overrides directly, passed.
`tools/build_recon.py` now refuses an enhanced function whose plain name an identified original has but whose decorated
name doesn't match, and each patch's enhanced test checks the runtime's redirect table.)

- **B0106 - WebM URL download buffer overflow (`Url_Load_Work`).** A download is read whole into the loader's 1 MB
  buffer with the URL's own content length as the size, and nothing here bounds it at the buffer: a picture over 1 MB
  from the server runs into the decoder's memory pool and on through the loader state (the server's copy of the same
  loader behaves the same). Store address 140482C20 (`Url_Load_Work`), with the read at 140483092 and the buffer at
  140492160; B0105 is the Direct3D plane-map copy in the same loader. **Fixed by P0039** (MP and Zombies): a content
  length over the buffer is refused unread, an unknown one is read only to the buffer's size and refused when it
  fills, and decoded planes are copied/released only around a successful Map/Unmap.
- **B0010 - voice decode/playback indexes its per-client arrays before the talker range check (`Voice_IncomingVoiceData_Platform`).** The original reads `s_clientSamples[talker]` and then writes `s_clientTalkTime[talker]` before its assert that `0 <= talker < 18`; retail and both Store builds compile the assert out, and the Store MP (14049EFE0) and Zombies (14049FC70) copies have the same unchecked index. An out-of-range talker therefore reads and writes past the 18-entry arrays. **Fixed by P0065**: the talker is bounds-checked before either array is touched (an invalid talker returns 0 without side effects); in-range talkers keep the original decode, `Sound_UpdateSample` and `voice.wav` save path. The server 0079DF90, Store MP and Zombies copies all match 40 differential cases and the enhanced test shows the original writing past the arrays for talkers -1/18/100 while the override returns 0 without a write.
- **B0120 - `PartyHost_HandleJoinPartyRequest` stack overflow (CVE-2019-20893 class).** The lobby host's handler for a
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

- **B0143 - compressed-message reader size and output overflow (`MSG_ReadBitsCompress`, Store MP and Zombies).** The Store's
  three-argument reader (1403AC490) takes a compressed length left in the message and uses `size - 1` before any check:
  at size 0 or below, mode 0 hands `memcpy` a `(size_t)-1` or larger length, so a host can overwrite a client's
  0x10000-byte `cl_serverMessageBuffer` through `CL_ParseServerMessage` (1401BAF00) or a client can do the same to a
  host through `SV_ExecuteClientMessage` (1403D0110), neither of which checks the lower bound. Mode 1 (Huffman) also
  writes one byte per decoded symbol with no 0x10000-byte cap on the output, so a large compressed block overruns the
  caller's buffer. **Fixed by P0061**: size below 1 returns -1 without reading or writing; copy and Huffman input are
  capped at 0x10000 and Huffman stops with -1 before writing past 0x10000; zlib keeps its existing output bound.
  Reconstructed faithfully first (`src/qcommon/msg.cpp`, `records/functions.tsv`), with 33 differential cases and an
  enhanced test showing the original's huge copy and 0x10008-byte Huffman write and the enhanced refusal.
- **B0144 - migration nominee list overflow and truncation hang (`PartyMigrate_ClientRead`, Store MP and Zombies).** The
  party-state/heartbeat handler (1401EF000, called from `PartyClient_ParsePartyStateHeaderData` 1401CC160 and
  `PartyClient_HandleHeartbeat` 1401CEBB0) stores every set bit's 64-bit XUID into `nominees[count]` (0x90 bytes, 18
  entries) with no compare on the count: a host or migrating peer sending 19 or more nominees writes past `nominees`
  into `clientState` and following globals. A packet cut short makes `MSG_ReadBit` answer -1 forever, so the loop keeps
  writing and freezes. The server's 0052FB30 has the same shape behind asserts. **Fixed by P0062**: the list is read
  into a temporary 18-entry array; a 19th nominee, or an overrun before/during/after a nominee or its next bit, drops
  the list without committing it; 0..18 nominees are committed byte-for-byte as the original (18 skips the local XUID
  append). The Store and server reconstructions match 27 differential cases; the enhanced test shows the original
  overrunning at 19/20/25 and hanging on cut packets while the override drops them.
- **B0323, B0324, B0325 - lobby messages from anyone (`PartyClient_HandleReconnect`, `PartyClient_HandleProfilesMsg`,
  `Party_HandleVoiceFailMsg`, `PartyClient_HandleLocalJoinFailed`, Store MP and Zombies).** A player's game acts on
  "rejoin", "profiles", "voicefail" and "localJoinFailed" without looking at who sent them, so anyone who could reach the
  player could end their lobby and move them to a session of the sender's choice, overwrite the members' profiles, stop
  voice to a member, or take a local player out. **Fixed by P0189**: the sender has to be the lobby's host or the host of
  the party being joined, the test the original makes for "partyprivacy". A host sends "rejoin" only to answer a
  "memberJoin", which players only send to the host they are joining, so rejoining works as before. The enhanced test
  gives the four handlers every differential input: from a host they do what the original does, from anyone else nothing.
- **B0145 - gamestate destructible list overflow and truncation hang (`CL_ParseGamestate`, Store MP and Zombies).** The
  `svc_destructiblestate` reader inlined into the Store's gamestate parser (1401BA390) resets
  `s_num_destructible_gamestates[localClientNum]` to 0 and increments it for every non-terminator entity id, writing
  `s_destructible_gamestates[localClientNum][count]` (32 entries per local client, 0x44 bytes each, `health[32]`): a
  33rd entry writes past the table. The piece-count byte (0..255) indexes `health[0..255]`, so a count above 32
  overruns the entry and the following entries/table. The loop never checks `msg->overflowed`, and a cut message makes
  `MSG_ReadShort` answer -1 (not the 0x3ff terminator) forever, so it writes entries until the client crashes or the
  main thread is stuck. The server's `Destructible_ReadGameState` (007C75D0) has the same unbounded write shape.
  **Fixed by P0063**: the list is parsed into a temporary 32-entry array; a 33rd entry, a piece count above 32, an
  invalid local client, or any overrun byte/short read drops the whole list (count stays 0, no table bytes written),
  sets `msg->overflowed` and returns before the rope/glass/System Link/gametype/faction tail. A complete in-range list
  is committed field by field exactly as the original writes it. `src/client/cl_parse.cpp` matches 95 differential
  cases; `tests/enhanced/test_cl_parse_gamestate.py` shows the original writing entry [0][32], overrunning `health` at
  33/255 pieces, and hanging/writing on five cut messages, while the enhanced build drops them.

- **B0146 - server destructible list overflow and truncation hang (`Destructible_ReadGameState`, 007C75D0).** The
  server-side reader that corresponds to the inlined destructible reader in B0145 resets
  `s_num_destructible_gamestates[localClientNum]` and writes `s_destructible_gamestates[localClientNum][count]` (32
  entries, 0x44 bytes each, `health[32]`) with no bound on the entry or piece count and no overflow check; a 33rd
  entry or a piece count above 32 writes past the table, and a cut message loops on `MSG_ReadShort`'s -1 forever.
  **Fixed by P0064**: the list is parsed into a temporary 32-entry array; a 33rd entry, a piece count above 32, an
  invalid local client or any overrun drops the list (count 0, no table writes), sets `msg->overflowed` and returns.
  The server reconstruction matches 11 differential cases, and the enhanced test shows the original writing past the
  table/health or hanging while the override drops the malformed list.
- **B0147 - dynamic-entity gamestate id overflow (`DynEnt_ReadGameState`, Store MP 140233D40, Zombies 140232510).**
  The Store inlines the `DynEnt_Get*` helpers and removes their asserts. The short id read from the
  `svc_dynent` gamestate record indexes `cm.dynEntPoseList`, `cm.dynEntClientList` and `cm.dynEntDefList` with no
  check against `cm.dynEntCount[drawType]`, so a model id above `dynEntCount[0]` or a brush id above
  `dynEntCount[1]` writes the decoded pose (quaternion and origin) and, when `inPhysics` is set, the velocity
  fields outside the arrays. **Fixed by P0066**: the id is decoded and validated against `cm.dynEntCount` before any
  pointer is formed; an out-of-range id drops the rest of the list and marks `msg->overflowed`. In-range records
  match the faithful Store MP/Zombies reconstruction (13 differential cases), and the enhanced test covers both the
  model and brush out-of-range cases.

## The wider audit

The network readers are listed by `tools/inventory/net_readers.py` (`analysis/CoDMPServer_PC/netread/`): every
server function that calls `MSG_Read*`, `LobbyMsg_Read*`, `bdByteBuffer::read*` or `bdBitBuffer::read*` (185 besides
the primitives), with its assert-only bounds, copies, read-driven indexes and loops, its Store pair and any patch. They
were first enumerated by walking every caller of
`MSG_Read*` / `LobbyMsg_Read*` / `bdByteBuffer::read*` (about 80 functions across `cl_parse`, `party*`,
`partymigrate`, `partyprober`, `sv_*`, `cl_voice`, `netchan`, the DemonWare lobby code, and the gamestate readers).
The Store Zombies copies of the MP readers in this report are mapped and covered as well (see the addresses above and
`records/names.tsv`). Confirmed exploitable cases fixed in this pass are B0146 (P0064), B0010 (P0065), B0147 (P0066),
the Zombies copies of B0143/P0061, B0144/P0062 and B0145/P0063, plus the earlier B0106 (P0039), B0120/B0134/P0032,
and B0004/B0005 (P0027).

The audit also checked the Store `Netchan_Process` fragment path: the Store revision (MP and Zombies) has explicit
checks for a negative or out-of-buffer fragment offset and `fragmentLength` against `fragmentBufferSize` before its
`memcpy`, so the Store code reviewed here is not affected by the unbounded-fragment shape the older reference server
carries; the Store `Com_GametypeSettings_Read` length check is an unsigned comparison that rejects an overflowed short
before `MSG_ReadData`. Remaining readers not covered by a fix here (for example the party-state member/header readers
behind the party packet dispatchers and the DemonWare lobby/blob readers) rely on fixed-size protocol limits or
compiled-out asserts in the original source and need the same handler-by-handler reconstruction before a fix can be
written; see `records/bugs.tsv` for planned entries.

Continuing the audit from `net_readers.py` (the host-to-client party path and the stat/migration/voice readers):

- **Reviewed, bound in the Store:** `PartyClient_PreParsePartyState` / `PartyClient_ParsePartyStateMsg` (segment < 6,
  size <= 0x4B0, offset+size <= totalSize <= 0x1C20 are all real `cmp` checks in the Store, 1401CF740), `HandleSaveDataMsg`
  (block >= 0, blockSize in [1, 0x4B0], end <= buffer size), and `SV_ReceiveStats` (packet size clamped to the
  `statPacket_t` body). These keep their checks in the Store even though the originals phrase some as asserts.
- **B0148 (fixed, P0067):** `LiveStats_SetStatChangedInternal` (Store MP 140591C60, ZM 140592E40) reads a one-byte
  field size each iteration and copies that many bytes into a fixed 0x3D-byte stack buffer, checking the size only
  against the bytes left in the message, never against the buffer. A field size of 0x3E..0xFF overruns the stack. Same
  assert-free class as B0143-B0147; reachable from a peer's stat-sync message. The fix bounds the copy to the buffer
  (drop or ignore an over-long field) once the reader is reconstructed.

Audit pass 2 (this session) swept the party, migration, voice, stats and snapshot readers down `net_readers.py`'s
ranking. Reviewed and found still-bounded in the Store build (the originals phrase some bounds as asserts, but the
Store keeps the `cmp`/clamp):

- `Party_ReadMemberField` — `field->size`/`field->offset` are the static schema's, not the wire's; the value read is a
  fixed-width field write.
- `CL_VoicePacket` — a 260-byte `voicePacket` with a one-byte (<= 255) size and a corrupt-packet reject.
- `bdByteBuffer::readBlob` (all the DemonWare `deserialize` readers) — clamps the read to `min(wireLength, *capacity)`
  and only logs when the wire length is larger; the DemonWare blobs are backend-facing, not P2P.
- `CL_ParsePacketEntities` — the delta path is modulo-bounded by `numParseEntities`. (Its no-delta path was taken
  here for bounded too; it is not: see B0164 below.)
- `CL_ParseServerMessage` (byte command index < 255), `SV_UserMove` / `SV_ExecuteClientMessage` /
  `SV_ProcessClientCommands` (client found by address, so the index is bounded by the lookup), and the
  `PartyClient_ParsePartyStateHeaderData` slot counts (they reach `Dvar_SetInt(party_maxplayers)`, which clamps to the
  dvar domain, and `Com_SetPrivateClients`, not a fixed array) are bounded or non-indexing.

The one confirmed network-reachable memory-safety bug this pass found that was not already fixed, B0148
(`LiveStats_SetStatChangedInternal`), is now fixed (P0067, Store MP). The reader copied a one-byte field size into a
0x3D-byte stack buffer, checking it only against the bytes left in the message; a peer's stat-sync field of size
0x3E..0xFF overran the stack. The enhanced override rejects an over-long field as corruption before the copy, the way
the original already treats a field longer than the remaining message. The whole handler was reconstructed first
(`src/live/live_stats.cpp`, matching the Store across 60 differential cases) together with the DDL bit/byte writers it
uses (`src/ddl/`); the anti-cheat tail calls `DDL_GetValue`, `LiveStats_SecurityErrorDetected` and
`LiveStats_StoreOriginalValues` as the Store does. The same fix covers Store ZM (140592E40), which inlines a different session-mode flag gate.

Audit pass 3 (this session) finished the sweep: every remaining network-reachable reader in `net_readers.py` with a
copy, index or loop driven by message data was read and checked against the Store build. All are bounded there, by one
of the patterns the Store compiles even where the reference server used a compiled-out assert:

- **Unsigned comparison.** `HandlePingAckMsg` reads `clientNum` from the message; the server's signed-looking
  `clientNum < 18` is an unsigned `cmp/ja` in the Store (MP 1401B6DF0), so a negative index is rejected before
  `clientPings[]` / `Session_IsUserRegistered`'s `users[]`.
- **Modulo ring buffers.** The snapshot parsers (`CL_ParsePacketClients`, `CL_ParsePacketActors`, `CL_ParseSnapshot`)
  write through `% numParseClients` / `% numParseActors` / `packetBackupMask` and stop on `msg->overflowed`, so a
  malicious host can't drive a write past the ring or hang the loop.
- **Fixed-size copies.** `PartyMigrate_HandleSessionInfoMsg`, `PartyClient_HandleNewLobby/HandleReconnect`,
  `PartyProber_HandleMasterRequest/Reply` (0x3D), `HandleHeaderMsg` (0x480), `PartyHost_HandleClientDisconnect`,
  `Party_DispatchInstantMessage`, `Com_ClientVoiceEvent`, the connectionless string readers (0x400), `validateAndGetCmd`,
  `SVC_Perf` — all read a constant byte count into a buffer at least that size.
- **Address- or caller-validated indices.** `PartyHost_HandleProfileMsg` indexes `memberLeagueData` by
  `Party_FindMember(from)` (the sender's own slot, rejected when < 0); `HandleRatingMsg`, `SV_UserMove`,
  `SV_ExecuteClientMessage`, `SV_ProcessClientCommands` index `svs.clients` by the caller's validated client number.
- **Fixed loop counts.** `League_MSGReadStats` reads exactly 8 ints and 3 floats into fixed-size fields.
- **Not an untrusted reader.** `SV_GetCachedSnapshotInternal` re-reads the server's own archived snapshot cache, not
  peer input; `SV_AuthClient` (CVE-2018-20817 / B0121) and its Steam-auth path are absent from both Store builds
  (no `authBlob` / `SteamAuth` strings).

The demo/theater readers (`demo/*`, `Demo_Destructible_ReadGameState`) parse local theater files, a separate
file-parsing surface, not live network input; the DemonWare `deserialize` readers are backend-facing and bounded by
`readBlob`'s `min(wireLen, capacity)` clamp. With B0143-B0148 fixed, no confirmed network-reachable memory-safety bug
remains open in the readers swept (but see B0160 in pass 4 below, in the delta codec they call). A reader kept below full reconstruction is verified bounded by reading, not by a
differential test; the confirmed holes (B0120/B0134, B0143-B0148, B0106, B0004/B0005) are the ones reconstructed and
fixed.

Treat public P2P lobbies on the Store build as hardened against the known reader bugs, but not audited beyond the
readers in `net_readers.py` (the asset, script and menu-input paths are separate surfaces).

Audit pass 4 went one level down, into the delta codec those snapshot readers call, and found the one hole pass 3's
reading missed:

- **B0160 (fixed, P0076):** `MSG_ReadDeltaEntity` (Store MP 1403B0B20, ZM 1403B0E60; the server's
  `MSG_ReadDeltaEntityStruct`, inlined) reads, for every entity of a host snapshot and every gamestate baseline, a
  baseline row index and a run of changed-field indices, both Rice-Golomb coded, and uses them unchecked. Each
  changed-field index toggles a bit of a 128-bit set on the client's stack, so a host could flip bits anywhere around
  it; the row index copies from past the row table; an eType byte read past the end of the message is -1, which the
  field-list getter clamps only from above; and a message that runs out inside an entity loops for ever (MSG_ReadBit
  answers -1). The server bounds only the row index, and only by an assert. The function was reconstructed
  (`src/qcommon/msg.cpp`, 77 differential cases per build with the exe's own bit readers, including split messages)
  and the override rejects any out-of-range index, a negative eType or a read past the end by marking the message
  overflowed, which `CL_ParseSnapshot` already drops (`tests/enhanced/test_msg_read_delta_entity.py`).
- **B0161 (fixed, P0077):** `MSG_ReadDeltaFields` (Store MP 1403AE030, ZM 1403AE370), which decodes the match,
  client, actor and player states of every snapshot, reads the last changed field's index and a skip count per changed
  field. It accepts an index equal to the field count and never checks that the skips land on it (the server's two
  bounds are asserts), so a skip past it walks `MSG_ReadDeltaField` through the bytes after the field array, writing
  the decoded value wherever they point, and a message that runs out keeps it walking. Reconstructed
  (`src/qcommon/msg.cpp`, 56 differential cases per build, every branch) and bounded: an index outside the array or a
  skip past it marks the message overflowed (`tests/enhanced/test_msg_read_delta_fields.py`).

- **B0163 (fixed, P0078):** `MSG_ReadDeltaHudElems` (Store MP 1403B0EF0, ZM 1403B1230) reads each HUD element's last
  changed field (6 bits) and skips with no check against the HUD element field list, the same walk past the field
  array as B0161; an in-use count read past the end of the message (-1) starts the clear of unused elements one
  element before the array. Reconstructed (`src/qcommon/msg_mp.cpp`, 44 cases per build, every branch) and bounded
  the same way (`tests/enhanced/test_msg_read_delta_hudelems.py`).
- **B0162 (fixed, P0079):** the player-state reader `MSG_ReadDeltaPlayerstate` (Store MP 1403B1150, ZM 1403B1490)
  has B0160's unbounded changed-field toggle on its stack set and B0161's unchecked last-changed index (up to
  numFields + 1) and skips, plus 4-bit ammo indices into 15-entry arrays and toggle, unary and ammo loops that never
  end once the message runs out. Reconstructed whole (`src/qcommon/msg_mp.cpp`, with the inlined field copies, skip
  reader, archive lookups for the predicted origin and vehicle, stats, weapons, ammo, objectives and HUD calls; 58
  cases per build reaching every branch the test can take) and bounded
  (`tests/enhanced/test_msg_read_delta_playerstate.py`).

- **B0164 (fixed, P0080):** `CL_ParsePacketEntities` (Store MP 1401BB1D0, ZM 1401BC620). A snapshot whose
  snapFlags has 0x10 (no delta base; the host sets the flags) puts its entities in
  `cls.noDeltaEntities[cls.nextNoDeltaEntity++]` with no bound on the 1024 entries, and entity numbers, which the
  full 10-bit index form can repeat, are not kept in [0, 0x3FF): a host can write entity states past the array into
  the rest of `cls`. Reconstructed (`src/client_mp/cl_parse_mp.cpp`, 44 cases per build) and bounded: the 1025th
  entity of such a frame or a number outside [0, 0x3FF] marks the message overflowed
  (`tests/enhanced/test_cl_parse_packet_entities.py`).

`MSG_ReadDeltaField` itself (Store MP 1403AFD60) is bounded: every decoder writes a fixed 1-, 2-, 4- or 8-byte value
at the offset of the field it is given, and its quantised-float helpers index only constant tables. The match, client
and actor readers (1403AE1F0, 1403AE300, 1403AE3E0) only pick a fixed field list (`MSG_GetNetFieldList` with a
constant type) before calling `MSG_ReadDeltaFields`.

## The demo/theater surface

Theater files are shared through the file-share / CoD TV system, so a crafted `.demo` played back is a real
file-parsing attack surface, distinct from live network input. A first look at the theater-playback readers
(`demo/demo_playback.cpp`) found the same compiled-out-assert pattern as the reference server, but here the Store
keeps fewer of the bounds than the live-network readers do:

- **B0149 (fixed, P0082):** `Demo_ParseSnapshot` (Store MP 1405ED3D0, ZM 1405ED2E0) reads `spawnDebugBufferPos`
  as a 16-bit file value and copies that many bytes into the 16384-byte `demo.spawnDebugBuffer` with no bound, so a
  field in 0x4001..0x7FFF overruns it by up to ~16 KB into the demo globals after it, and a file that ends inside the
  field makes it -1, a copy of `(size_t)-1` bytes. Reconstructed (`src/demo/demo_playback.cpp`, with the inlined
  snapshot commit, clip writes and profile data; 105 cases per build reaching every branch) and bounded: a length
  outside [0, 16384] drops the film as corrupt (`tests/enhanced/test_demo_parse_snapshot.py`).
- **B0165 (fixed, P0082):** in the same reader each list of the extra network profile data continues while
  `MSG_ReadBit` is non-zero, and past the end of the message it returns -1, so a film cut short there hangs the
  client. The enhanced reader ends a list when its bit is not 1.
- **B0167 (fixed, P0083):** `Demo_Load` (Store MP 1405DF380, ZM 1405DE9F0), the loader for each block of a film,
  copies the block's compressed size from the file into the 64 KB `demo.memBlock.compressedMsgBuf` (overwriting
  `demo.playback` right after it), passes the expanded size as the decompressor's room in the 64 KB `msgBuf0`, and
  reads past the end of the film in memory. The enhanced loader drops a film whose block doesn't fit.
- **B0168 (fixed, P0084):** `Demo_ReadFooter` (MP 1405EE2A0, ZM 1405EE1B0) takes the footer's size from the end of
  the film with no bound, has the same block problem as `Demo_Load`, and fills the tagged players (30), connected
  players (50), bookmarks (2500) and helicopter patches (32, copied on into `heli_height_lock_patches`) for any
  count. The enhanced reader treats such a footer as an invalid film.
- **B0169 (fixed, P0084):** the film's header (read inline in `Demo_ProcessPlayback`, MP 1405E9510) gives a player
  count of up to 255, which every snapshot then uses as the bound over the 18 player states (`Demo_ReadPlayerStates`
  writes 0x2A08 bytes per player). The enhanced `Demo_ReadFooter`, which `Demo_ProcessPlayback` calls right after
  the header and stops on, refuses a count over 18 or a default client outside the players.
- **B0170, B0171 (fixed, P0085, P0086):** `Demo_ReadPacketClients` and `Demo_ReadPacketActors` (MP 1405EC1F0,
  1405ECB80) take client and actor numbers from the film unchecked (five bits, or the last number plus one with no
  end, or -1 past the end of the message) and copy states into `demo.snapshot.client[18]` and `actor[32]`. The
  enhanced readers end the frame's list on a number outside the array.

All six readers are reconstructed for both Store builds, with differential tests that reach every reachable branch
(`tests/differential/test_demo_load.py`, `_read_footer.py`, `_read_packet_clients.py`, `_read_packet_actors.py`).
- **B0150 (fixed, P0081):** `Demo_ReadPacketEntities` (Store MP 1405EB2A0, ZM 1405EB1B0) indexes
  `demo.snapshot.ent[1024]` (written with the decoded entity state), `demo.snapshot.entClientMask[1024]` (written with
  an 18-bit mask from the file) and `cl->entityBaselines[1024]` with an entity number that +1 and +4-bit steps carry
  past the 0x3FF terminator, and that a read past the end makes -1. Reconstructed (`src/demo/demo_playback.cpp`, with
  the inlined clip-recording writes; 67 cases per build reaching every branch) and bounded: a number outside
  [0, 0x3FF] stops the frame as a bad message (`tests/enhanced/test_demo_read_packet_entities.py`).

The rest of the demo readers (`Demo_ReadFooter`, `Demo_ParseClipCommand`, `Demo_ParseServerCommands`,
`Demo_ReadPlayerStates`) use fixed-size copies and masked (`& 0x7f`) or modulo indices and are bounded. The two
findings above need the same treatment as the network bugs (reconstruct `Demo_ParseSnapshot` / `Demo_ReadPacketEntities`,
then bound), which is a sizable demo-subsystem reconstruction; until then, do not play untrusted theater files on the
enhanced build.
