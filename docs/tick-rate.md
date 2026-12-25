# Server tick and snapshot rate

What the host's 20 Hz frame is tied to, measured on the server PDB build (CoDMPServer_PC), and the two ways to give
players a modern update rate. The counts come from `tools/inventory/tick_constants.py` (tables in
`analysis/CoDMPServer_PC/tick/`); every claim about a function below was read in its pseudocode.

## How the host runs today

- **The game frame is 50 ms, hard-coded.** `SV_FrameInternal` (006F2FA0) adds the frame's milliseconds to
  `sv.timeResidual` and steps `sv.levelTime` by 50 (0x32) while 50 or more are left; `SV_RunFrame` (006F2080) steps
  `svs.time` by 50 and calls `G_RunFrame(svs.time)`. There is no `sv_fps` dvar in the Store exes.
- **`G_RunFrame` measures the frame:** `level.frametime = levelTime - level.previousTime` (and `level_bgs.frametime`).
  Code that uses `level.frametime` follows any tick; code that writes 50, 0.05 or 20 itself does not.
- **Players are simulated per command, not per frame.** `ClientThink_real` (game_mp/g_active_mp.cpp) runs `Pmove`
  and updates the player's entity state for each command when its packet arrives, clamped to 200 ms ahead of
  `level.time`. With P0058/P0059 that is a command a millisecond, sent every 8 ms.
- **Snapshots go out once a frame.** `SV_SendClientMessages` (006FDBE0) sends to every client whose
  `nextSnapshotTime` has come, each frame: 20 a second. The `snaps 20` and `rate 5000` every client puts in its connect
  string do nothing: `SV_RateMsec` (006FD7F0) returns -1. The only limit is a total byte budget a frame,
  `Live_GetNecessaryBandwidth(com_maxclients) / 160` (bits a second over 8 bits and 20 frames).
  (That is a dedicated server's code, the PDB build's. The Store's `SV_RateMsec`, 1403E0CA0, does limit the players of
  an online session who aren't the host: see P0170 below.)
- **The client adapts to the snapshot interval.** `CL_AdjustTimeDelta` (client_mp/cl_cgame_mp.cpp) renders other
  players behind the newest snapshot by the measured interval between the last two snapshots plus
  `unpausedTimeBehind` (40 ms in MP; Zombies lowers it to 5). Faster snapshots shorten that delay with no client
  change, provided each snapshot's server time is later than the last (it is checked).
- **Hit registration rewinds players from archived snapshot frames.** `G_AntiLagRewindClientPos` (0066C0D0) asks
  `SV_GetClientPositionsAtTime` for the shooter's view time (at most 400 ms back, only when more than 50 ms back).
  The frames are archived once a server frame, so the rewind's resolution is the snapshot interval. Actors' and
  vehicles' antilag keeps its own ring of 20 frames at 50 ms (`G_GetActorAntilagFrame`, `G_GetVehicleAntilagFrame`).
- **Script time counts frames.** The VM's `wait` (opcode 0x2B, clientscript/cscr_vm.cpp) converts seconds to frames,
  times 20 on the server and 60 on the client, and script time advances one a server frame. `wait 0.05` is one frame
  now; if the conversion uses the tick rate, it stays 50 ms at any tick, so scripts keep their real-time meaning
  without being edited.

## What else assumes 50 ms

`tick_constants.py` finds 421 lines in 189 functions holding 50 / 0x32 or 20 / 0x14 next to a time word, a 0.05
float, a division by 0xA0, or a frame counter. 17 functions are outside the engine (Speex, DemonWare) or devgui and
not frame time, leaving **381 lines in 172 engine functions**; 2 of them are reconstructed today.

| Where | Functions | What it is |
|---|---|---|
| game/ (vehicles, helicopters, missiles, turrets, AI actors, paths) | 99 | Physics integrated with a fixed 0.05 s step (`vel += accel * 0.05`, `VEH_SlideMove(..., 0.05)`, `LinearTrackAngle(..., 0.05)`), antilag rings of 20 frames |
| game_mp/ (main, bots) | 15 | Frame counters (`level.framenum`), bot navigation steps |
| server_mp/ | 7 | The 50 ms step, the per-frame byte budget, the 20-entry bandwidth window, fragment retries at 50 ms a send |
| cgame, cgame_mp, client, bgame, gfx_d3d, EffectsCore, ui and others | 51 | Client-side lerps and effects at 0.05 s, the client's 60-a-second script frames, animation helpers |

The heaviest: `VEH_UpdateClientPlane` (15 lines), `MissileTrajectory` (13), `VEH_UpdateMoveToGoalAircraft` (11),
`VEH_UpdateClientChopper` (10), `VEH_UpdateMoveToGoalBoat` (10), `HELI_CalcAccel` (9), `VEH_UpdateClient` (8). Each
line is a lead: the tables list them all, and a function counts as dependent only once it has been read.

## Two ways to a modern update rate

**A. Snapshots faster than the game frame (recommended first).** Keep the 20 Hz game frame (scripts, AI,
vehicles, missiles unchanged) and send snapshots, and archive the frames antilag rewinds from, at 60, 64 or 128 Hz
between game frames. Players already move on every command, so each snapshot carries their newest positions; other
entities move in 50 ms steps as now. What it changes:
- the host's loop: send (and archive) on its own schedule, with snapshot server times between game frames that only
  increase, and the byte budget per send instead of per 50 ms frame;
- the snapshot rings sized for the rate (the client keeps `packetBackupCount` snapshots for delta compression: 32 is
  250 ms at 128 Hz, so round trips longer than that fall back to full snapshots);
- nothing on the client to work (it measures the interval), and an enhanced client can lower its 40 ms margin.

What players get: at 128 Hz, other players shown about 42 ms closer to the present (the client's delay, the snapshot
interval plus 40 ms, goes from 90 ms to 48) and news of them reaching the client up to 42 ms sooner, and hits checked
against positions 8 ms apart instead of 50.
That is most of what Valorant's and CS2's tick rates are for. The reconstruction needed first: `SV_FrameInternal`,
`SV_RunFrame`, `SV_SendClientMessages`, `SV_BuildClientSnapshot` and the snapshot caching and archiving
(`server_mp/sv_snapshot_*_mp.cpp`), in the Store builds.

**B. A real tick rate.** Run `G_RunFrame` at 60 or 128 Hz: every one of the 172 functions read and, where it
assumes 50 ms, changed to the frame's time (and reconstructed first, faithful then enhanced), the VM's frame
conversion and script clock, the antilag rings, the bandwidth window. It also makes vehicles, AI and effects
smoother. It is the larger job by far, and it multiplies the host's game work: the host is a player's own game, so
at 128 Hz it runs 6.4 times the simulation while rendering, and Zombies' AI is the heaviest case.

Either way the rate should be the host's setting (20 keeps the original), and both need the host on the enhanced
build: a host that isn't sends 20 snapshots a second, which enhanced clients handle as now. The host's upload grows
with the rate (6.4 times today's at 128 Hz, a rough estimate of 10 Mbit/s for 17 clients, to be measured); 60 or 64
is the practical default, 128 for hosts with the upload.

## In the Store build (MP; ZM to follow)

- `SV_Frame` (1403D8DA0) has `SV_FrameInternal` inlined: 50 ms steps of `sv.levelTime` (sv 14210A6C0: timeResidual
  at +8, levelTime at +0xC), and the server-behind scaling (`msec * 50 / (sv.levelTime - svs.time)`).
- `SV_ServerThread` (1403D80B0) has `SV_RunFrame` inlined: `svs.time` (142FFE104) += 50, `G_RunFrame` (1402A0510),
  `SV_PostFrame` (1403D7D20), then `SV_SendClientMessages` (1403E0DB0). Between frames the thread runs the network
  every `1000 / sv_network_fps` ms: `sv_network_fps` defaults to 100 (20 to 200), so players' commands, and so their
  positions, are processed every 10 ms.
- `SV_SendClientMessages` archives the frame antilag rewinds from itself (`SV_ArchiveSnapshot` 1403C5770, from its
  chunk 1403E1500), and `SV_BuildClientSnapshot` takes the entities from a cache keyed by `svs.time` (16 slots,
  `svs.serverSnapshotTimes`), building it from the live entities the first time a time is asked for.

So a send at a new `svs.time` between game frames carries the players' latest positions. But
`SV_SendClientMessages` does more than send, once a call, and not all of it may run faster:

- `sv.clientsPositionArchive` (100 entries), the player positions antilag rewinds through: one a call. At 128 Hz
  100 entries are 0.78 s, more than antilag's 400 ms limit: it can run at the snapshot rate, and should.
- `SV_ArchiveSnapshot`, the archive killcams and theater replay from: one frame a call, and its readers count frames
  at 20 a second (`SV_GetArchivedSnapshot...`: `archivedFrame = next - archiveTime * 20 / 1000`, a ring of 1200
  frames, 60 s; keyframes every `svsHeader.fps` frames). It must stay on the game frame, or killcams would start from
  the wrong time and keep a sixth of their history.
- `Demo_BuildDemoSnapshot` (theater recording): stays on the game frame too.
- The byte budget is per call (`Live_GetNecessaryBandwidth / 160`): per snapshot round, right as it is. The 20-entry
  `sv.bpsWindow` is only read here (stats and demo streaming).

The design: `svs.time` becomes a finer clock; game frames stay on 50 ms boundaries (`G_RunFrame` is still called with
the boundary time) and send as now, archive and demo included; between them, at boundary + k * interval and always
increasing, the server thread's network loop (`SV_RunEventLoop`, every `1000 / sv_network_fps` ms, where packets are
already processed beside the main thread) runs a send-only round: snapshots and the antilag positions, no archive, no
demo snapshot. `sv_network_fps` rises with the snapshot rate. This needs `SV_SendClientMessages` reconstructed
(Store MP 1403E0DB0), so the enhanced build can run it with or without its once-a-frame parts.

All of this was read in the server PDB build; each function is checked again in the Store builds as it is
reconstructed (the `snaps 20`/`rate 5000` connect string is the Store's, at MP 14096BCF0).

## Way A in the enhanced build (P0060)

`sv_snapshotRate` (20 to 125; 20, the default, is the original) is the host's snapshot rate. The server thread's
network loop (`SV_RunEventLoop`), after processing packets and only once the frame's `svs.time` has caught up with
`sv.levelTime`, sends a round at frame + k * 1000 / rate for each k the time since the frame has passed. That time is
`sv.timeResidual` plus the real milliseconds since `com_frameTime`, at most 49: the main thread counts the residual
only when it runs `SV_Frame`, at its own frame rate, so the residual alone would tie the snapshot rate to the host's
FPS (and give no rounds at all on a slow host). A round sets `svs.time` to its time, runs `SV_SendSnapshotRound` (the
send part of `SV_SendClientMessages`: snapshots within the per-call byte budget in the same client order, then the
antilag position record) and puts `svs.time` back, so game frames, scripts, the killcam/theater archive, demo
snapshots and stats keep the 50 ms frame. The main thread waits for the network loop before every game frame, so
rounds never overlap a frame.

For rates above 100, set `sv_network_fps 200` too (it is read when the server thread starts, so in the config). The
round is checked against the original's send (`tests/enhanced/test_snapshot_round.py`) and the schedule against the
rule above (`tests/enhanced/test_snapshot_rate.py`). In a custom match at 125 the host sent 6 rounds every frame (the
8 ms slots of the 50 ms frame) and played normally. Still to measure on a real connection: the client's snapshot
interval and interpolation delay, killcams, and the upload per client. ZM has the same functions (paired by body, so the same
layout) and the same tests; it isn't measured in game yet (Solo Play, which stopped at "UI Error 26466", works in the Wine test
setup now that the local service has Zombies playlists). An enhanced client can then lower its 40 ms interpolation margin.

## One 10 ms tick for the whole game (P0163)

A client shows everything but itself between its last two snapshots. With faster snapshots alone (way A), what moves
only in game frames stands still for most snapshots and makes its whole way in one: smooth at 20 a second, jerky at
100 (B0247). So this is way B: `G_RunFrame`, all of it, every 10 ms. `enhanced/server_mp/game_tick.cpp` calls it at frame
+ 10, 20, 30 and 40 ms from the network loop, just before the snapshot round, and then in the frame. A frame first runs
the ticks the network loop didn't get to. Zombies, vehicles, missiles, movers, triggers, scripts and players' end of
frame are all on that tick; players' own movement still goes with each of their commands.

What counted frames now counts time:

- **Numbers in the code.** It never asks how long a frame is; it has 0.05, 20 or 50 in its instructions, or a product of
  them (0.015 for 0.3 a second). `records/tick-sites.tsv` lists every one in both Store builds with a rule for what it
  becomes, and `tools/recon/tick_edits.py` makes the edits from it. Left alone on purpose: limits that aren't the frame
  (the 400 ms of antilag), forecasts that step through a path or a throw at once, and a hurt trigger's own 50 ms.
- **A script's `wait`.** 20 frames a second in the original, rounded, at least one. Now five times that many ticks: the
  same time, but it can start and end on any tick, so a script answers up to 40 ms sooner.
- **Triggers and touches.** The original tells a script about them on every frame, and scripts are written for that pace.
  Now the first is told on the next tick, and the same two again every 50 ms.

Why 10 ms: 50 divides by it, so a `wait 0.05` is exact. That makes **100 the rate to use**: at 125, snapshots come every
8 ms and some carry the same tick as the one before.

Whether a map runs this way is settled when its game starts (`SV_InitGameVM`'s call of `G_InitGame`), by
`sv_snapshotRate`, before any script has asked for a wait. Changing the rate during a match changes the snapshots only.

- **Dogs' momentum (Multiplayer).** On every think a dog keeps a share of the way it was going
  (`Path_UpdateMovementDelta`). Thinking five times as often, it keeps the fifth root of that share, so it turns as
  slowly as before.

- **What players ride.** A player's command is judged with the bus and every other mover put where it was at the command's
  time, then put back. The list of what moved is emptied by `SV_ServerThread` before its 50 ms frame, so it is emptied
  before every tick now; with a mover on it twice, the bus was left where the command saw it, up to 100 ms behind, until
  the next tick. Each mover's history holds 32 places, 1.55 s of frames; its older ones are kept 50 ms apart, so it still
  reaches back 1.45 s, and its two newest a tick apart, since riders are carried by their difference.

What stays outside the tick, after each 50 ms frame: bots' thinking, the archives behind killcams and antilag's rewind
(which works between its entries), and the client's own scripts, 60 a second.

In Zombies matches under Wine at 100: the script clock was at 4,599 ticks when the game's time was at 46.00 s, zombies
walked at 20 to 42 units a second in moves of 0.2 to 0.5, an idle player was hit once for 60 and healed, and a match
ran from its first round to its game over screen. No access violations.

TranZit's bus, traced from its start to its stop at the depot, 2,300 units with two corners: the same road and end, 211
units a second in both, every point reached within 5 ms of the original's timing until it brakes and 35 ms at the stop.
It sets off 0.3 s sooner after the map starts; why wasn't looked into.

Riding it, in a match where the depot's door was bought and the player boarded: he stands on it the whole way at both
rates, and the zombies that climb on move against it by no more than their own steps (1.5 units a tick).

Scorestreaks called in by a test script in Multiplayer, in place of `_emp.gsc` in a copy of the zone, at 20 and at 100:

| | 20 | 100 |
|---|---|---|
| K9 dogs: speed, 90% of the time at most | 320 | 320 |
| K9 dogs: fastest turn they keep up, degrees a second | 300 | 300 |
| Stealth Chopper and Escort Drone: fastest | 2,640 | 2,640 |
| Escort Drone: speed, 90% of the time at most | 1,329 | 1,326 |
| Warthog: usual and fastest speed | 3,520, 4,928 | 3,520, 4,928 |

That comparison found flight wrong at first: its acceleration is written as 17.6 * 0.05 of a lead that is itself a frame's,
and only the 0.05 had been changed, so a helicopter braked with a fifth of its strength and flew thousands of units past
its goal.

**The host's cost.** At round 20 with 25 zombies up, the server thread used 138 ms of processor time per second of game at
100, 53 at 20, on a slow test machine: 1.4 ms of each 10. With 11 up, 90 and 41.

**What the client keeps (P0171).** It held 8 snapshots, 60 ms of them at 100 on TranZit. The round 20 match ended itself
after 180 s for that (B0289). With 128 it was still running at 879 s.

Still to do before 100 can be the default:

- **People playing it.** The matches above were played by scripts and bots, on a software renderer at a few frames a
  second. How it feels, and two machines over the internet, are untested.

The whole list is in [roadmap.md](roadmap.md#100-ticks-a-second-as-the-default-p0163-still-to-do).

## The other players of an online session (P0170)

P0060's rounds skip a player whose `nextSnapshotTime` hasn't come. For anyone but the host of an online session, three
limits put that at least 50 ms away (B0248); LAN sessions have none of them:

- `SV_SnapshotRateHeuristic`: 100 ms, or 50 with `sv_rateBoostingEnabled` and upload to spare;
- the Store's `SV_RateMsec`: 5000 bytes a second;
- 50 ms for each message past five the player hasn't answered.

With `sv_snapshotRate` above 20 (`enhanced/server_mp/sv_snapshot_send.cpp`) the first two don't apply, and the third
counts time instead of messages: past 250 ms of unanswered ones, each costs one snapshot's time, up to a second. While
the host's frames run late, most players have bad pings, or `sv_rateBoostingRecoverTime` since either hasn't passed,
players are sent to as in the original. The byte budget is per round, so the host's upload grows with the rate.

Measured in a hosted match under Wine at 100, on the host's own player with a remote one's limits
(`sv_onlineHostSnapshotRateThrottled`): 40 to 42 snapshots a second of game time, against 41 without the limits (the
software renderer's few frames a second leave no time for more), and 10 while the host counted as struggling. Not
measured with a second machine. The server keeps each player's last 32 snapshots to base the next on, 320 ms of
them at 100 a second: a player with a longer round trip gets full snapshots instead of changes. The original's client
keeps only 16, 160 ms (B0289); the enhanced one 128.
