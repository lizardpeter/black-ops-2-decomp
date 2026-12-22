// enhanced/demonware/local_playlists.cpp: the playlists the local Demonware service puts in the online WADs it
// generates (playlists_mp.info, playlists_zm.info), in the grammar Playlist_ParsePlaylists reads (the server's 0071AF00,
// ui/ui_playlists.cpp):
//
// - version N: the playlists' version; every player in a lobby must have the same one (XBOXLIVE_PLAYLISTISNEW/OLD).
// - settings: `setdvar <name> <value>` lines, the service's online settings. The game marks those dvars (flag 0x20000)
//   and refuses to change them from its main thread but while it reads this file (LiveStorage_ProcessOnlineWAD,
//   1405AF5FC, sets s_canSetConfigDvars around it). tu8_mtx_enabled, 0 by default, switches on the store items:
//   without it none can be used, owned or not (1403A7400).
//   probation_*_enabled 0: no lockout from Public Match for leaving matches early (or a crash in one), since there
//   are no other players here to leave.
// - gametype <id>: a mode, with `name english "<name>"` and `script <maps/mp/gametypes script>`; its `rule`
//   lines are dvar settings run with it.
// - maplist <id>: map names, one a line.
// - category <id>: a group the menus show, with name, description and `filter`, the kind of match it is listed
//   for (playermatch: Public Match; the Lua also knows leaguematch, wagermatch and solomatch).
// - playlist <n>: name, description, `category <id>`, its rules and flags (ranked, maxparty, minparty), then its
//   entries: CSV lines of map or maplist, gametype and weight.
//
// Zombies (playlistsZm) reads the same grammar its own way: a supercategory is a map (its id is the map's name) and a
// category a start location on it (its id the location's, as in zm/gametypestable.csv); Solo and Public Match list those
// whose filter is solomatch or playermatch, the solo ones with ids ending in _solo, which the menus take off. The
// playlist's entries have one more column, the start location: map, gametype, location, weight. All supercategories
// come before the first category: after one, the word names the category's own. TranZit's name is known to the lobby
// (publicgamelobby.lua compares it). The solo ones have `rule party_minplayers 1`: the default is two players, and
// a solo lobby waiting for the second stays at "Creating lobby..." (1401CC8E0).
//
// Names and descriptions are shown as written (the menus mark them localized already), so they are English text,
// quoted: the game's own English strings for these modes. The maps are the base game's 14 (the Season Pass's
// maps need its `dlc` entries: not yet). The file is a contract with every player's client: change `version`
// whenever the playlists change.
#if defined(T6_STORE) || defined(T6_HOST_TEST)
#include "enhanced/local_service.h"

namespace LocalService
{
extern const char playlistsMp[] = R"(version 2

settings
setdvar tu8_mtx_enabled 1
setdvar probation_public_enabled 0
setdvar probation_league_enabled 0

gametype tdm
name english "Team Deathmatch"
script tdm

gametype dm
name english "Free-For-All"
script dm

gametype dom
name english "Domination"
script dom

gametype conf
name english "Kill Confirmed"
script conf

gametype koth
name english "Hardpoint"
script koth

gametype dem
name english "Demolition"
script dem

gametype ctf
name english "Capture the Flag"
script ctf

gametype sd
name english "Search & Destroy"
script sd

gametype hq
name english "Headquarters"
script hq

gametype hctdm
name english "Hardcore Team Deathmatch"
script tdm
rule scr_hardcore 1

gametype hcdm
name english "Hardcore Free-For-All"
script dm
rule scr_hardcore 1

gametype hcdom
name english "Hardcore Domination"
script dom
rule scr_hardcore 1

gametype hcconf
name english "Hardcore Kill Confirmed"
script conf
rule scr_hardcore 1

gametype hckoth
name english "Hardcore Hardpoint"
script koth
rule scr_hardcore 1

gametype hcsd
name english "Hardcore Search & Destroy"
script sd
rule scr_hardcore 1

gametype gun
name english "Gun Game"
script gun

gametype oic
name english "One in the Chamber"
script oic

gametype sas
name english "Sticks and Stones"
script sas

gametype shrp
name english "Sharpshooter"
script shrp

maplist base
mp_la
mp_dockside
mp_carrier
mp_drone
mp_express
mp_hijacked
mp_meltdown
mp_overflow
mp_nightclub
mp_raid
mp_slums
mp_village
mp_turbine
mp_socotra

supercategory public
name english "Public Playlists"
description english "Public Playlists"

category standard
supercategory public
filter playermatch
name english "Standard"
description english "Choose from the base set of Black Ops II game modes."

category hardcore
supercategory public
filter playermatch
name english "Hardcore"
description english "No HUD. Limited health. Friendly fire enabled."

category bots
supercategory public
filter playermatch
name english "Combat Training"
description english "Play against bots. The match starts without other players."

category party
supercategory public
filter playermatch
name english "Party"
description english "Choose from a wide variety of fun game modes. Best played with friends."

playlist 1
name english "Team Deathmatch"
description english "Gain points by eliminating enemy players."
category standard
ranked
maxparty 6
base,tdm,1

playlist 2
name english "Domination"
description english "Capture and defend the flags."
category standard
ranked
maxparty 6
base,dom,1

playlist 3
name english "Kill Confirmed"
description english "Recover Dog Tags to score for your team and deny enemy scores."
category standard
ranked
maxparty 6
base,conf,1

playlist 4
name english "Hardpoint"
description english "Capture the Hardpoint and hold it to score points."
category standard
ranked
maxparty 6
base,koth,1

playlist 5
name english "Free-For-All"
description english "Gain points by eliminating other players."
category standard
ranked
maxparty 1
base,dm,1

playlist 6
name english "Search & Destroy"
description english "Destroy target A or B by planting explosives at its location."
category standard
ranked
maxparty 6
base,sd,1

playlist 7
name english "Demolition"
description english "Destroy targets A and B by planting explosives at their locations."
category standard
ranked
maxparty 6
base,dem,1

playlist 8
name english "Capture the Flag"
description english "Gain points by stealing the enemy flag and then touching your flag at your base."
category standard
ranked
maxparty 6
base,ctf,1

playlist 9
name english "Headquarters"
description english "Capture the HQ and hold it to score points."
category standard
ranked
maxparty 6
base,hq,1

playlist 20
name english "Hardcore Team Deathmatch"
description english "No HUD. Limited health. Friendly fire enabled."
category hardcore
ranked
maxparty 6
base,hctdm,1

playlist 21
name english "Hardcore Domination"
description english "No HUD. Limited health. Friendly fire enabled."
category hardcore
ranked
maxparty 6
base,hcdom,1

playlist 22
name english "Hardcore Kill Confirmed"
description english "No HUD. Limited health. Friendly fire enabled."
category hardcore
ranked
maxparty 6
base,hcconf,1

playlist 23
name english "Hardcore Hardpoint"
description english "No HUD. Limited health. Friendly fire enabled."
category hardcore
ranked
maxparty 6
base,hckoth,1

playlist 24
name english "Hardcore Free-For-All"
description english "No HUD. Limited health. Friendly fire enabled."
category hardcore
ranked
maxparty 1
base,hcdm,1

playlist 25
name english "Hardcore Search & Destroy"
description english "No HUD. Limited health. Friendly fire enabled."
category hardcore
ranked
maxparty 6
base,hcsd,1

playlist 40
name english "Gun Game"
description english "Kill players with your weapon to advance to the next weapon. First to get a kill with each weapon wins."
category party
ranked
maxparty 1
base,gun,1

playlist 41
name english "One in the Chamber"
description english "One bullet in the chamber, a knife, three lives, and instant kills. Players receive a bullet after each kill."
category party
ranked
maxparty 1
base,oic,1

playlist 42
name english "Sticks and Stones"
description english "You get a Crossbow, a Ballistic Knife, and a Combat Axe. Kill players to score points. Combat Axe kills will reset enemy scores to zero. Good luck."
category party
ranked
maxparty 1
base,sas,1

playlist 43
name english "Sharpshooter"
description english "Weapons cycle every 45 seconds. Kill players to score points. Gain Perks for getting multiple kills in a row without dying."
category party
ranked
maxparty 1
base,shrp,1

playlist 60
name english "Team Deathmatch"
description english "Gain points by eliminating enemy players."
category bots
ranked
maxparty 6
rule party_minplayers 1
rule bot_friends 5
rule bot_enemies 6
rule bot_difficulty 1
base,tdm,1

playlist 61
name english "Domination"
description english "Capture and defend the flags."
category bots
ranked
maxparty 6
rule party_minplayers 1
rule bot_friends 5
rule bot_enemies 6
rule bot_difficulty 1
base,dom,1

playlist 62
name english "Kill Confirmed"
description english "Recover Dog Tags to score for your team and deny enemy scores."
category bots
ranked
maxparty 6
rule party_minplayers 1
rule bot_friends 5
rule bot_enemies 6
rule bot_difficulty 1
base,conf,1

playlist 63
name english "Hardpoint"
description english "Capture the Hardpoint and hold it to score points."
category bots
ranked
maxparty 6
rule party_minplayers 1
rule bot_friends 5
rule bot_enemies 6
rule bot_difficulty 1
base,koth,1

playlist 64
name english "Free-For-All"
description english "Gain points by eliminating other players."
category bots
ranked
maxparty 1
rule party_minplayers 1
rule bot_friends 0
rule bot_enemies 7
rule bot_difficulty 1
base,dm,1

)";

extern const char playlistsZm[] = R"(version 1

settings
setdvar tu8_mtx_enabled 1

gametype zclassic
name english "TranZit"
script zclassic

gametype zstandard
name english "Survival"
script zstandard

gametype zgrief
name english "Grief"
script zgrief

supercategory zm_transit
filter playermatch
name english "Green Run"
description english "Green Run"

supercategory zm_transit_solo
filter solomatch
name english "Green Run"
description english "Green Run"

category transit
supercategory zm_transit
filter playermatch
name english "Bus Depot"
description english "Survive with limited weapons and without the Pack-a-Punch or any perks."

category town
supercategory zm_transit
filter playermatch
name english "Town"
description english "Survive in Town with various perks, wall weapons, and the Pack-a-Punch."

category farm
supercategory zm_transit
filter playermatch
name english "Farm"
description english "Survive in the Farm with limited wall weapons, perks, and the Mystery Box."

category transit_solo
supercategory zm_transit_solo
filter solomatch
name english "Bus Depot"
description english "Survive with limited weapons and without the Pack-a-Punch or any perks."

category town_solo
supercategory zm_transit_solo
filter solomatch
name english "Town"
description english "Survive in Town with various perks, wall weapons, and the Pack-a-Punch."

category farm_solo
supercategory zm_transit_solo
filter solomatch
name english "Farm"
description english "Survive in the Farm with limited wall weapons, perks, and the Mystery Box."

playlist 1
name english "TranZit"
description english "Continue the fight against the undead and search for clues to the truth of what lies ahead..."
category transit
ranked
maxparty 4
rule party_maxplayers 4
zm_transit,zclassic,transit,1

playlist 2
name english "Survival"
description english "Survive with limited weapons and without the Pack-a-Punch or any perks."
category transit
ranked
maxparty 4
rule party_maxplayers 4
zm_transit,zstandard,transit,1

playlist 3
name english "Survival"
description english "Survive in Town with various perks, wall weapons, and the Pack-a-Punch."
category town
ranked
maxparty 4
rule party_maxplayers 4
zm_transit,zstandard,town,1

playlist 4
name english "Survival"
description english "Survive in the Farm with limited wall weapons, perks, and the Mystery Box."
category farm
ranked
maxparty 4
rule party_maxplayers 4
zm_transit,zstandard,farm,1

playlist 5
name english "Grief"
description english "Fight the undead WITH or AGAINST the other team. But in the end, only one team survives..."
category town
ranked
maxparty 4
rule party_maxplayers 8
zm_transit,zgrief,town,1

playlist 6
name english "Grief"
description english "Fight the undead WITH or AGAINST the other team. But in the end, only one team survives..."
category farm
ranked
maxparty 4
rule party_maxplayers 8
zm_transit,zgrief,farm,1

playlist 20
name english "TranZit"
description english "Continue the fight against the undead and search for clues to the truth of what lies ahead..."
category transit_solo
ranked
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_transit,zclassic,transit,1

playlist 21
name english "Survival"
description english "Survive with limited weapons and without the Pack-a-Punch or any perks."
category transit_solo
ranked
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_transit,zstandard,transit,1

playlist 22
name english "Survival"
description english "Survive in Town with various perks, wall weapons, and the Pack-a-Punch."
category town_solo
ranked
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_transit,zstandard,town,1

playlist 23
name english "Survival"
description english "Survive in the Farm with limited wall weapons, perks, and the Mystery Box."
category farm_solo
ranked
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_transit,zstandard,farm,1
)";
}  // namespace LocalService
#endif
