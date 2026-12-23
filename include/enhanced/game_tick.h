// The game world in 10 ms ticks (P0163, enhanced/server_mp/game_tick.cpp).
#pragma once

#define GAME_TICK_MSEC 10

// At startup, once: the host's game frame goes through that file from now on (Store ZM; nothing in other builds).
void SV_GameTick_Install();

// On the server thread between game frames: the ticks up to `msec` after the frame, those not done yet.
void SV_GameTick_Run(int msec);
