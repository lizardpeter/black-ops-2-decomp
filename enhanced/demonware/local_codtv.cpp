// enhanced/demonware/local_codtv.cpp: the COD TV menu tree the local Demonware service puts in the online WADs it
// generates (codtv-mp.json, codtv-zm.json), as the Store client's parser (1403EDE00, called from
// LiveStorage_ProcessOnlineWAD) reads it. Without it Engine.GetCodtvRoot finds nothing, and every menu built on the
// tree (Theater's Select Film, COD TV, a player's channel, the emblem and custom game browsers) closes with "An error
// occured while accessing the File Manager".
//
// - {"version":7,"menus":[items]}: version must be 7.
// - An item, its keys in this order: "ref" (optional, up to 15 characters: the name a menu opens it by, its
//   CoD.perController[controller].codtvRoot), "name" (an object: the language's prefix key, "en_", "fr_"..., or
//   "noloc", whose string is shown as written), "type" (folder, dwfolder, videofolder, custombutton), optionally
//   "imgCategory" ("material") and "imgName", then by type: "content" (folder, videofolder: an array of items),
//   "filters" (dwfolder), "action" (custombutton).
// - A dwfolder lists Demonware files. Its filters are words, each setting one field of the query (the handlers at
//   140A6ABA0): where the files are (user: user storage, the player's fileshare; pooled: pooled storage), what they
//   are (films, clips, screenshots, customgames, emblems), whose (all, self, otherplayer, friends, staffpick, clan,
//   leagueteam), and an order (bookmarked, victories, highestrated, trending). It needs a where and a what.
// - A custombutton is a card in a folder of its own; codtv.lua's actions are newemblem (the emblem editor, in the
//   first free slot: the only way to it), filemanager and buystorage.
// - At most 70 items, 64 dwfolders, 32 dwfolders in one folder.
//
// The roots are the refs the menus open: recents (Theater's Select Film), community (COD TV), playerchannel,
// customgames, emblems, combatrecord, leagueidentity. Names are shown as written (noloc).
#if defined(T6_STORE) || defined(T6_HOST_TEST)
#include "enhanced/local_service.h"

namespace LocalService
{
extern const char codtv[] = R"({"version":7,"menus":[
 {"ref":"recents","name":{"noloc":"Recent Games"},"type":"folder","content":[
  {"name":{"noloc":"Recent Games"},"type":"dwfolder","filters":["pooled","films","self"]},
  {"name":{"noloc":"My Films"},"type":"dwfolder","filters":["user","films","self"]},
  {"name":{"noloc":"My Clips"},"type":"dwfolder","filters":["user","clips","self"]}
 ]},
 {"ref":"community","name":{"noloc":"COD TV"},"type":"folder","content":[
  {"name":{"noloc":"Recent Games"},"type":"dwfolder","filters":["pooled","films","all"]},
  {"name":{"noloc":"Films"},"type":"dwfolder","filters":["user","films","all"]},
  {"name":{"noloc":"Clips"},"type":"dwfolder","filters":["user","clips","all"]},
  {"name":{"noloc":"Screenshots"},"type":"dwfolder","filters":["user","screenshots","all"]},
  {"name":{"noloc":"Custom Games"},"type":"dwfolder","filters":["user","customgames","all"]}
 ]},
 {"ref":"playerchannel","name":{"noloc":"Player Channel"},"type":"folder","content":[
  {"name":{"noloc":"Films"},"type":"dwfolder","filters":["user","films","otherplayer"]},
  {"name":{"noloc":"Clips"},"type":"dwfolder","filters":["user","clips","otherplayer"]},
  {"name":{"noloc":"Screenshots"},"type":"dwfolder","filters":["user","screenshots","otherplayer"]},
  {"name":{"noloc":"Custom Games"},"type":"dwfolder","filters":["user","customgames","otherplayer"]}
 ]},
 {"ref":"customgames","name":{"noloc":"Custom Games"},"type":"folder","content":[
  {"name":{"noloc":"My Custom Games"},"type":"dwfolder","filters":["user","customgames","self"]},
  {"name":{"noloc":"All Custom Games"},"type":"dwfolder","filters":["user","customgames","all"]}
 ]},
 {"ref":"emblems","name":{"noloc":"Emblems"},"type":"folder","content":[
  {"name":{"noloc":"Create"},"type":"folder","content":[
   {"name":{"noloc":"New Emblem"},"type":"custombutton","imgCategory":"material","imgName":"codtv_add","action":"newemblem"}
  ]},
  {"name":{"noloc":"My Emblems"},"type":"dwfolder","filters":["user","emblems","self"]},
  {"name":{"noloc":"All Emblems"},"type":"dwfolder","filters":["user","emblems","all"]}
 ]},
 {"ref":"combatrecord","name":{"noloc":"Combat Record"},"type":"folder","content":[
  {"name":{"noloc":"Films"},"type":"dwfolder","filters":["user","films","otherplayer"]}
 ]},
 {"ref":"leagueidentity","name":{"noloc":"League Emblems"},"type":"folder","content":[
  {"name":{"noloc":"My Emblems"},"type":"dwfolder","filters":["user","emblems","self"]}
 ]}
]}
)";
}  // namespace LocalService
#endif
