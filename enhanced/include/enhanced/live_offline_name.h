// enhanced/live/live_offline_name.cpp: the offline player's name, from the `name` setting (P0025).
#pragma once

// Registers `name` (before the startup configs run, so t6_enhanced.cfg sets it).
void OfflinePlayerName_Register();

// Copies `name` into controller 0's live user record when no Xbox user is signed in (after the startup configs, and
// once a frame).
void OfflinePlayerName_Update();
