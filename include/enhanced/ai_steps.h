// Zombies' AI between game frames (P0163, enhanced/server_mp/ai_steps.cpp).
#pragma once

#define AI_STEP_MSEC 10

// At startup, once: the host's game frame goes through this file from now on (Store ZM; nothing in other builds).
void SV_AiSteps_Install();

// On the server thread between game frames: the AI's steps up to `msec` after the frame, those not done yet.
void SV_AiSteps_Run(int msec);
