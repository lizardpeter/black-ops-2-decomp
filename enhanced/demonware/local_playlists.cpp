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
//   sv_rateBoostingEnabled, 0 by default: a match's host sends its players 20 updates a second, not 10, while its
//   frames keep up and there is upload to spare (SV_SnapshotRateHeuristic; the speed is BandwidthTest's, in
//   local_service.cpp).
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
// quoted: the game's own English strings where it has one. The file is a contract with every player's client: change
// `version` whenever the playlists change.
//
// The Season Pass's maps: the exe has its own table of maps with each one's pack (140913060; 4 Nuketown 2025, 8
// Nuketown Zombies, 16 Revolution, 32 Uprising, 64 Vengeance, 128 Apocalypse). When a lobby picks its map the packs
// some member lacks are passed over (1404115C0, 1404116E0), so in multiplayer they are in the one map list, and a
// lobby without them plays the 14 launch maps. In Zombies a map is a menu item: `dlc N` asks for the pack 2 << N, and
// `hideifmissingdlc` leaves out what the player doesn't have.
//
// The unreleased Zombies maps (docs/enhanced-build.md) are pack 256, `dlc 7`. With them there are 37 categories, more
// than the original has room for (32, B0215): enhanced/ui/ui_playlists.cpp makes it 64, and 32 supercategories. Their
// Public Match playlists start with one player too (`rule party_minplayers 1`): this service knows no other sessions,
// so a lobby that needs a second player never starts.
//
// Zombies' last playlists are for up to eight players (P0185): a second entry, "..., 8 Players", behind each map's
// own, which stays at four (the two longest names are cut: the menu would wrap them into the description). `rule
// party_maxplayers 8` is all that asks for it; the game takes the match's room from it. A search names its playlist,
// and players on another version of this file don't match, so everyone in a match has the same number. They keep the
// default of two players at least. Mob of the Dead and Origins have none: their scripts count more than the others'
// to four, and have not been checked.
#if defined(T6_STORE) || defined(T6_HOST_TEST)
#include "enhanced/local_service.h"

namespace LocalService
{
extern const char playlistsMp[] = R"(version 4

settings
setdvar tu8_mtx_enabled 1
setdvar sv_rateBoostingEnabled 1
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
mp_nuketown_2020
mp_downhill
mp_hydro
mp_mirage
mp_skate
mp_concert
mp_magma
mp_studio
mp_vertigo
mp_bridge
mp_castaway
mp_paintball
mp_uplink
mp_dig
mp_frostbite
mp_pod
mp_takeoff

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

extern const char playlistsZm[] = R"(version 6

settings
setdvar tu8_mtx_enabled 1
setdvar sv_rateBoostingEnabled 1

gametype zclassic
name english "TranZit"
script zclassic

gametype zstandard
name english "Survival"
script zstandard

gametype zgrief
name english "Grief"
script zgrief

gametype zcleansed
name english "Turned"
script zcleansed

supercategory zm_transit
filter playermatch
name english "Green Run"
description english "Green Run"

supercategory zm_transit_solo
filter solomatch
name english "Green Run"
description english "Green Run"

supercategory zm_nuked
filter playermatch
dlc 2
hideifmissingdlc
name english "Nevada, U.S.A."
description english "Nevada, U.S.A."

supercategory zm_nuked_solo
filter solomatch
dlc 2
hideifmissingdlc
name english "Nevada, U.S.A."
description english "Nevada, U.S.A."

supercategory zm_highrise
filter playermatch
dlc 3
hideifmissingdlc
name english "Great Leap Forward"
description english "Great Leap Forward"

supercategory zm_highrise_solo
filter solomatch
dlc 3
hideifmissingdlc
name english "Great Leap Forward"
description english "Great Leap Forward"

supercategory zm_prison
filter playermatch
dlc 4
hideifmissingdlc
name english "Alcatraz Island"
description english "Alcatraz Island"

supercategory zm_prison_solo
filter solomatch
dlc 4
hideifmissingdlc
name english "Alcatraz Island"
description english "Alcatraz Island"

supercategory zm_buried
filter playermatch
dlc 5
hideifmissingdlc
name english "Resolution 1295"
description english "Resolution 1295"

supercategory zm_buried_solo
filter solomatch
dlc 5
hideifmissingdlc
name english "Resolution 1295"
description english "Resolution 1295"

supercategory zm_tomb
filter playermatch
dlc 6
hideifmissingdlc
name english "Excavation Site 64"
description english "Excavation Site 64"

supercategory zm_tomb_solo
filter solomatch
dlc 6
hideifmissingdlc
name english "Excavation Site 64"
description english "Excavation Site 64"

supercategory zm_prototype
filter playermatch
dlc 7
hideifmissingdlc
name english "Berlin, Germany"
description english "Berlin, Germany"

supercategory zm_prototype_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Berlin, Germany"
description english "Berlin, Germany"

supercategory zm_asylum
filter playermatch
dlc 7
hideifmissingdlc
name english "Berlin, Germany"
description english "Berlin, Germany"

supercategory zm_asylum_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Berlin, Germany"
description english "Berlin, Germany"

supercategory zm_sumpf
filter playermatch
dlc 7
hideifmissingdlc
name english "Pacific"
description english "Pacific"

supercategory zm_sumpf_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Pacific"
description english "Pacific"

supercategory zm_factory
filter playermatch
dlc 7
hideifmissingdlc
name english "Breslau"
description english "Breslau"

supercategory zm_factory_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Breslau"
description english "Breslau"

supercategory zm_theater
filter playermatch
dlc 7
hideifmissingdlc
name english "Berlin, Germany"
description english "Berlin, Germany"

supercategory zm_theater_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Berlin, Germany"
description english "Berlin, Germany"

supercategory zm_pentagon
filter playermatch
dlc 7
hideifmissingdlc
name english "Washington, D.C."
description english "Washington, D.C."

supercategory zm_pentagon_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Washington, D.C."
description english "Washington, D.C."

supercategory zm_cosmodrome
filter playermatch
dlc 7
hideifmissingdlc
name english "Kazakhstan"
description english "Kazakhstan"

supercategory zm_cosmodrome_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Kazakhstan"
description english "Kazakhstan"

supercategory zm_temple
filter playermatch
dlc 7
hideifmissingdlc
name english "Himalayas"
description english "Himalayas"

supercategory zm_temple_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Himalayas"
description english "Himalayas"

supercategory zm_moon
filter playermatch
dlc 7
hideifmissingdlc
name english "Area 51 and the Moon"
description english "Area 51 and the Moon"

supercategory zm_moon_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Area 51 and the Moon"
description english "Area 51 and the Moon"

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

category diner
supercategory zm_transit
filter playermatch
dlc 3
hideifmissingdlc
name english "Diner"
description english "Play as a human or a zombie at the Diner."

category nuked
supercategory zm_nuked
filter playermatch
dlc 2
hideifmissingdlc
name english "Nuketown"
description english "Survive in Nuketown as perks and the Pack-a-Punch fall from the sky."

category nuked_solo
supercategory zm_nuked_solo
filter solomatch
dlc 2
hideifmissingdlc
name english "Nuketown"
description english "Survive in Nuketown as perks and the Pack-a-Punch fall from the sky."

category rooftop
supercategory zm_highrise
filter playermatch
dlc 3
hideifmissingdlc
name english "Die Rise"
description english "Survive the crumbling skyscrapers of Shanghai."

category rooftop_solo
supercategory zm_highrise_solo
filter solomatch
dlc 3
hideifmissingdlc
name english "Die Rise"
description english "Survive the crumbling skyscrapers of Shanghai."

category prison
supercategory zm_prison
filter playermatch
dlc 4
hideifmissingdlc
name english "Mob of the Dead"
description english "Four mobsters try to escape Alcatraz, and the undead in it."

category prison_solo
supercategory zm_prison_solo
filter solomatch
dlc 4
hideifmissingdlc
name english "Mob of the Dead"
description english "Four mobsters try to escape Alcatraz, and the undead in it."

category cellblock
supercategory zm_prison
filter playermatch
dlc 4
hideifmissingdlc
name english "Cell Block"
description english "Fight the undead in the cell block."

category processing
supercategory zm_buried
filter playermatch
dlc 5
hideifmissingdlc
name english "Buried"
description english "Survive in a frontier town under the ground."

category processing_solo
supercategory zm_buried_solo
filter solomatch
dlc 5
hideifmissingdlc
name english "Buried"
description english "Survive in a frontier town under the ground."

category street
supercategory zm_buried
filter playermatch
dlc 5
hideifmissingdlc
name english "Borough"
description english "Fight the undead in the streets of the buried town."

category tomb
supercategory zm_tomb
filter playermatch
dlc 6
hideifmissingdlc
name english "Origins"
description english "Four soldiers meet the undead at the Excavation Site in 1918."

category tomb_solo
supercategory zm_tomb_solo
filter solomatch
dlc 6
hideifmissingdlc
name english "Origins"
description english "Four soldiers meet the undead at the Excavation Site in 1918."

category default
supercategory zm_prototype
filter playermatch
dlc 7
hideifmissingdlc
name english "Nacht der Untoten"
description english "A lone bunker, four windows and no way out."

category default_solo
supercategory zm_prototype_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Nacht der Untoten"
description english "A lone bunker, four windows and no way out."

category asylum
supercategory zm_asylum
filter playermatch
dlc 7
hideifmissingdlc
name english "Verruckt"
description english "Two halves of an asylum, and the power to join them."

category asylum_solo
supercategory zm_asylum_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Verruckt"
description english "Two halves of an asylum, and the power to join them."

category sumpf
supercategory zm_sumpf
filter playermatch
dlc 7
hideifmissingdlc
name english "Shi No Numa"
description english "Four huts in a Japanese swamp, and the hounds that hunt in it."

category sumpf_solo
supercategory zm_sumpf_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Shi No Numa"
description english "Four huts in a Japanese swamp, and the hounds that hunt in it."

category factory
supercategory zm_factory
filter playermatch
dlc 7
hideifmissingdlc
name english "Der Riese"
description english "The factory where the teleporters and the Pack-a-Punch were built."

category factory_solo
supercategory zm_factory_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Der Riese"
description english "The factory where the teleporters and the Pack-a-Punch were built."

category theater
supercategory zm_theater
filter playermatch
dlc 7
hideifmissingdlc
name english "Kino der Toten"
description english "An abandoned theater with a teleporter behind the screen."

category theater_solo
supercategory zm_theater_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Kino der Toten"
description english "An abandoned theater with a teleporter behind the screen."

category pentagon
supercategory zm_pentagon
filter playermatch
dlc 7
hideifmissingdlc
name english "Five"
description english "The undead reach the war room under the Pentagon."

category pentagon_solo
supercategory zm_pentagon_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Five"
description english "The undead reach the war room under the Pentagon."

category cosmodrome
supercategory zm_cosmodrome
filter playermatch
dlc 7
hideifmissingdlc
name english "Ascension"
description english "A Soviet launch site, its landers and its gravity."

category cosmodrome_solo
supercategory zm_cosmodrome_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Ascension"
description english "A Soviet launch site, its landers and its gravity."

category temple
supercategory zm_temple
filter playermatch
dlc 7
hideifmissingdlc
name english "Shangri-La"
description english "A shrine in the jungle, full of traps, and not only for the undead."

category temple_solo
supercategory zm_temple_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Shangri-La"
description english "A shrine in the jungle, full of traps, and not only for the undead."

category moon
supercategory zm_moon
filter playermatch
dlc 7
hideifmissingdlc
name english "Moon"
description english "From Area 51 to a base without air."

category moon_solo
supercategory zm_moon_solo
filter solomatch
dlc 7
hideifmissingdlc
name english "Moon"
description english "From Area 51 to a base without air."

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

playlist 7
name english "Survival"
description english "Survive in Nuketown as perks and the Pack-a-Punch fall from the sky."
category nuked
ranked
dlc 2
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
zm_nuked,zstandard,nuked,1

playlist 8
name english "Die Rise"
description english "Survive the crumbling skyscrapers of Shanghai."
category rooftop
ranked
dlc 3
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
zm_highrise,zclassic,rooftop,1

playlist 9
name english "Mob of the Dead"
description english "Four mobsters try to escape Alcatraz, and the undead in it."
category prison
ranked
dlc 4
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
zm_prison,zclassic,prison,1

playlist 10
name english "Buried"
description english "Survive in a frontier town under the ground."
category processing
ranked
dlc 5
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
zm_buried,zclassic,processing,1

playlist 11
name english "Origins"
description english "Four soldiers meet the undead at the Excavation Site in 1918."
category tomb
ranked
dlc 6
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
zm_tomb,zclassic,tomb,1

playlist 12
name english "Grief"
description english "Fight the undead WITH or AGAINST the other team. But in the end, only one team survives..."
category cellblock
ranked
dlc 4
hideifmissingdlc
maxparty 4
rule party_maxplayers 8
zm_prison,zgrief,cellblock,1

playlist 13
name english "Grief"
description english "Fight the undead WITH or AGAINST the other team. But in the end, only one team survives..."
category street
ranked
dlc 5
hideifmissingdlc
maxparty 4
rule party_maxplayers 8
zm_buried,zgrief,street,1

playlist 14
name english "Turned"
description english "One player is human, the others are zombies. Kill the human to take their place."
category diner
ranked
dlc 3
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
zm_transit_dr,zcleansed,diner,1

playlist 15
name english "Turned"
description english "One player is human, the others are zombies. Kill the human to take their place."
category street
ranked
dlc 5
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
zm_buried,zcleansed,street,1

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

playlist 24
name english "Survival"
description english "Survive in Nuketown as perks and the Pack-a-Punch fall from the sky."
category nuked_solo
ranked
dlc 2
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_nuked,zstandard,nuked,1

playlist 25
name english "Die Rise"
description english "Survive the crumbling skyscrapers of Shanghai."
category rooftop_solo
ranked
dlc 3
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_highrise,zclassic,rooftop,1

playlist 26
name english "Mob of the Dead"
description english "Four mobsters try to escape Alcatraz, and the undead in it."
category prison_solo
ranked
dlc 4
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_prison,zclassic,prison,1

playlist 27
name english "Buried"
description english "Survive in a frontier town under the ground."
category processing_solo
ranked
dlc 5
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_buried,zclassic,processing,1

playlist 28
name english "Origins"
description english "Four soldiers meet the undead at the Excavation Site in 1918."
category tomb_solo
ranked
dlc 6
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_tomb,zclassic,tomb,1

playlist 29
name english "Nacht der Untoten"
description english "A lone bunker, four windows and no way out."
category default_solo
ranked
dlc 7
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_prototype,zclassic,default,1

playlist 30
name english "Verruckt"
description english "Two halves of an asylum, and the power to join them."
category asylum_solo
ranked
dlc 7
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_asylum,zclassic,asylum,1

playlist 31
name english "Shi No Numa"
description english "Four huts in a Japanese swamp, and the hounds that hunt in it."
category sumpf_solo
ranked
dlc 7
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_sumpf,zclassic,sumpf,1

playlist 32
name english "Der Riese"
description english "The factory where the teleporters and the Pack-a-Punch were built."
category factory_solo
ranked
dlc 7
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_factory,zclassic,factory,1

playlist 33
name english "Kino der Toten"
description english "An abandoned theater with a teleporter behind the screen."
category theater_solo
ranked
dlc 7
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_theater,zclassic,theater,1

playlist 34
name english "Five"
description english "The undead reach the war room under the Pentagon."
category pentagon_solo
ranked
dlc 7
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_pentagon,zclassic,pentagon,1

playlist 35
name english "Ascension"
description english "A Soviet launch site, its landers and its gravity."
category cosmodrome_solo
ranked
dlc 7
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_cosmodrome,zclassic,cosmodrome,1

playlist 36
name english "Shangri-La"
description english "A shrine in the jungle, full of traps, and not only for the undead."
category temple_solo
ranked
dlc 7
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_temple,zclassic,temple,1

playlist 37
name english "Moon"
description english "From Area 51 to a base without air."
category moon_solo
ranked
dlc 7
hideifmissingdlc
maxparty 1
rule party_maxplayers 1
rule party_minplayers 1
zm_moon,zclassic,moon,1

playlist 40
name english "Nacht der Untoten"
description english "A lone bunker, four windows and no way out."
category default
ranked
dlc 7
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
rule party_minplayers 1
zm_prototype,zclassic,default,1

playlist 41
name english "Verruckt"
description english "Two halves of an asylum, and the power to join them."
category asylum
ranked
dlc 7
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
rule party_minplayers 1
zm_asylum,zclassic,asylum,1

playlist 42
name english "Shi No Numa"
description english "Four huts in a Japanese swamp, and the hounds that hunt in it."
category sumpf
ranked
dlc 7
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
rule party_minplayers 1
zm_sumpf,zclassic,sumpf,1

playlist 43
name english "Der Riese"
description english "The factory where the teleporters and the Pack-a-Punch were built."
category factory
ranked
dlc 7
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
rule party_minplayers 1
zm_factory,zclassic,factory,1

playlist 44
name english "Kino der Toten"
description english "An abandoned theater with a teleporter behind the screen."
category theater
ranked
dlc 7
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
rule party_minplayers 1
zm_theater,zclassic,theater,1

playlist 45
name english "Five"
description english "The undead reach the war room under the Pentagon."
category pentagon
ranked
dlc 7
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
rule party_minplayers 1
zm_pentagon,zclassic,pentagon,1

playlist 46
name english "Ascension"
description english "A Soviet launch site, its landers and its gravity."
category cosmodrome
ranked
dlc 7
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
rule party_minplayers 1
zm_cosmodrome,zclassic,cosmodrome,1

playlist 47
name english "Shangri-La"
description english "A shrine in the jungle, full of traps, and not only for the undead."
category temple
ranked
dlc 7
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
rule party_minplayers 1
zm_temple,zclassic,temple,1

playlist 48
name english "Moon"
description english "From Area 51 to a base without air."
category moon
ranked
dlc 7
hideifmissingdlc
maxparty 4
rule party_maxplayers 4
rule party_minplayers 1
zm_moon,zclassic,moon,1

playlist 60
name english "TranZit, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category transit
ranked
maxparty 8
rule party_maxplayers 8
zm_transit,zclassic,transit,1

playlist 61
name english "Survival, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category transit
ranked
maxparty 8
rule party_maxplayers 8
zm_transit,zstandard,transit,1

playlist 62
name english "Survival, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category town
ranked
maxparty 8
rule party_maxplayers 8
zm_transit,zstandard,town,1

playlist 63
name english "Survival, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category farm
ranked
maxparty 8
rule party_maxplayers 8
zm_transit,zstandard,farm,1

playlist 64
name english "Survival, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category nuked
ranked
dlc 2
hideifmissingdlc
maxparty 8
rule party_maxplayers 8
zm_nuked,zstandard,nuked,1

playlist 65
name english "Die Rise, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category rooftop
ranked
dlc 3
hideifmissingdlc
maxparty 8
rule party_maxplayers 8
zm_highrise,zclassic,rooftop,1

playlist 66
name english "Buried, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category processing
ranked
dlc 5
hideifmissingdlc
maxparty 8
rule party_maxplayers 8
zm_buried,zclassic,processing,1

playlist 67
name english "Nacht, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category default
ranked
dlc 7
hideifmissingdlc
maxparty 8
rule party_maxplayers 8
zm_prototype,zclassic,default,1

playlist 68
name english "Verruckt, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category asylum
ranked
dlc 7
hideifmissingdlc
maxparty 8
rule party_maxplayers 8
zm_asylum,zclassic,asylum,1

playlist 69
name english "Shi No Numa, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category sumpf
ranked
dlc 7
hideifmissingdlc
maxparty 8
rule party_maxplayers 8
zm_sumpf,zclassic,sumpf,1

playlist 70
name english "Der Riese, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category factory
ranked
dlc 7
hideifmissingdlc
maxparty 8
rule party_maxplayers 8
zm_factory,zclassic,factory,1

playlist 71
name english "Kino, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category theater
ranked
dlc 7
hideifmissingdlc
maxparty 8
rule party_maxplayers 8
zm_theater,zclassic,theater,1

playlist 72
name english "Five, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category pentagon
ranked
dlc 7
hideifmissingdlc
maxparty 8
rule party_maxplayers 8
zm_pentagon,zclassic,pentagon,1

playlist 73
name english "Ascension, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category cosmodrome
ranked
dlc 7
hideifmissingdlc
maxparty 8
rule party_maxplayers 8
zm_cosmodrome,zclassic,cosmodrome,1

playlist 74
name english "Shangri-La, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category temple
ranked
dlc 7
hideifmissingdlc
maxparty 8
rule party_maxplayers 8
zm_temple,zclassic,temple,1

playlist 75
name english "Moon, 8 Players"
description english "Up to eight players in one team. Characters appear twice."
category moon
ranked
dlc 7
hideifmissingdlc
maxparty 8
rule party_maxplayers 8
zm_moon,zclassic,moon,1
)";
}  // namespace LocalService
#endif
