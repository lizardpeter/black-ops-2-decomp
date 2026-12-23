// enhanced/live/live_offline_name.cpp: the offline player's name, from the `name` setting (P0025).
#pragma once

// The offline player's name: the `name` setting, or "Player" while it's empty or not registered yet. It is also the
// offline player's gamertag (enhanced/win32/win_gdk.cpp, P0035).
const char *OfflinePlayerName();

// The name as controller 0's live user record holds it (a fixed field, so another thread may read it while the name
// changes), copied into out and terminated; "Player" while the record has none.
void OfflinePlayerName_Copy(char *out, unsigned size);

// Registers `name` (before the startup configs run, so t6_enhanced.cfg sets it).
void OfflinePlayerName_Register();

// After the startup configs: copies `name` into controller 0's live user record when it isn't signed in.
void OfflinePlayerName_UpdateAtStartup();

// Each frame: copies `name` into the record when it isn't signed in, or when its name is empty or still the one
// this copied (the offline player, signed in with no gamertag); an Xbox user's gamertag stays.
void OfflinePlayerName_Update();
