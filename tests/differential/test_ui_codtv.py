"""The dwfolder filters receive a partly filled codtvDWContent_t. Compare all four fields and a guard word."""
import struct

FILTERS = (
    "All", "Self", "OtherPlayer", "Friends", "Pooled", "User", "Films", "Clips", "Screenshots", "CustomGames",
    "Emblems", "Bookmarked", "Victories", "HighestRated", "Trending", "StaffPick", "Clan", "LeagueTeam", "IngameStore",
)

# Fresh folder, user and pooled content, store, and distinct sentinels to catch any unwanted resets.
INPUTS = [[struct.pack("<4iI", *fields, 0xABCDEFFF)] for fields in (
    (0, -1, -1, 0), (2, 3, 1, 2), (3, 51, 6, 4), (1, 100, 0, 5), (11, 22, 33, 44),
)]

CASES = [{"name": "UI_Codtv_Filter" + name, "ret": "void", "inputs": INPUTS,
          "builds": ["t6mp_msstore", "t6zm_msstore"]} for name in FILTERS]
