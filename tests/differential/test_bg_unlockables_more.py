"""bgame/bg_unlockable_items.cpp and bg_unlockable_items_mp.cpp, Store MP: the rest of what is unlocked and bought, the
class sets and their commands, with test_bg_unlockables.py's parts and test_live_stats_store.py's."""
import random
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
from auto import POOL
from harness import OBJECTS
from test_bg_unlockables import (CHALLENGES, ITEM_INDEX, ITEMS, S, STRINGS, buffer_args, challenge, command, item, item_args,
                                 log, put, reg, seldom, state)
from test_live_stats_store import also, bools, controller, localized, stat, states, word
from test_live_storage_store import users

NET, USE_SETS, CLASS_SETS, STATS_TABLE = 0x144295D90, 0x1425A1F08, 0x1425A1BA8, 0x1421615B0
CACHED, PACKS, OWNED, FFOTD, GROUPS = 0x140D3AEA0, 0x140A53E38, 0x143F81E40, 0x1442DA6E4, 0x143ED0A10
CLASS_NAMES, LISTS, UNLOCKS, CHECKS = 0x140D2E850, ITEMS + 0x9D30, 0x143BFAF40, (0x14265D098, 0x14265D088)
CACS = (0x1425A1C78, 0x1425A1C00, 0x1425A1E68)
ROOT = OBJECTS + 0x100
KEEP = ("I_stricmp",)
NONE = {"stats": False, "strings": (None, "0", "CLASS_CUSTOM_SMG")}
some = lambda *values: lambda mu: S["rnd"].choice(values)
CLASSES = (b"CLASS_CUSTOM_ASSAULT", b"class_custom_smg", b"nothing", b"", None)
ITEM_NAMES = (b"m16", b"ak47", b"M16", b"none", b"", None)
name_arg = lambda names: lambda rnd: 0 if (n := rnd.choice(names)) is None else n + b"\0"
slot = lambda rnd: rnd.choice((-1, 0, 5, 39, 40, 43, 44, 45, 0x7FFFFFFF))


def class_names(w, rnd):
    U.name_tables(w, rnd)
    img = U._image(U.store_build())
    names = bytearray(img.mapped[CLASS_NAMES - img.base:CLASS_NAMES - img.base + 120])
    if rnd.random() < 0.3:
        names[8:16] = bytes(8)
    w.write(CLASS_NAMES, bytes(names))


def loadouts(w, rnd):
    """The default classes' items, and the default items for the slots they leave"""
    w.write(ITEMS + 0x9808, struct.pack("<660h", *(rnd.choice((-1, 3, i, 0x7FFF)) for i in range(660))))
    w.write(ITEMS + 0xA538, struct.pack("<44h", *(rnd.choice((-1, i, 0x7FFF, 0)) for i in range(44))))


def root(w, rnd):
    w.write(ROOT, struct.pack("<QQ", rnd.choice((0,) + (POOL,) * 6), rnd.choice((0,) + (POOL + 0x100,) * 9)))


def item_rows(w, rnd):
    """What item() leaves out: slots, groups, names, attachments and downloadable packs"""
    for i in {i for i in ITEM_INDEX if i < 256} - {-1}:
        at = ITEMS + 8 + 0x98 * i
        w.write(at + 2, struct.pack("<h", rnd.choice((-1, 7, 129, 129))))
        w.write(at + 6, struct.pack("<h", rnd.choice((-1, 0, 2, 4, 9))))
        w.write(at + 0xA, struct.pack("<b", rnd.choice((-1, 0, 1, 1))))
        w.write(at + 0xC, struct.pack("<bbB", rnd.choice((0, 0, 1, -1)), 0, rnd.choice((0, 1, 2, 10))))
        w.write(at + 0x14, struct.pack("<ii", rnd.choice((-1, 0, 5, 41, 43, 44)), rnd.choice((-1, 0, 3, 19, 20))))
        w.write(at + 0x34, bytes([rnd.choice((0, 2, 30))]) + bytes(5) + bytes(rnd.choice((0, 1, 0xFF)) for _ in range(30)))
        w.write(at + 0x58, struct.pack("<30H", *(rnd.randrange(8) for _ in range(30))))
    w.write(ITEMS + 0xA9EC, struct.pack("<8Q", *(rnd.choice((0, 1, 100, 0x8000, 0xFFFF)) for _ in range(8))))
    w.write(UNLOCKS, struct.pack("<20i", *(rnd.choice((-1, 0, 7, 10, 123)) for _ in range(20))))


items = item(item_rows)


def packs(w, rnd):
    for i in range(12):
        w.u32(PACKS + 0x98 * i, rnd.choice((0, 1, 2, 4, 0x8000)))
    w.write(OWNED, bytes(rnd.choice((0, 0, 0, 1)) for _ in range(33)))
    w.write(FFOTD, bytes([rnd.randrange(2)]))
    bools(0x1421214B8)(w, rnd)


def hashed(text):
    h = 0x1505
    for c in text.lower():
        h = 33 * h + c & 0xFFFFFFFF
    return h


def named_items(w, rnd):
    """Items by name and reference; some share a hash with the name but are called something else"""
    last = rnd.choice((-1, 0, 3, 12, 12))
    w.write(ITEMS, struct.pack("<i", last))
    for i in range(14):
        n = hashed(rnd.choice((b"m16", b"m16", b"ak47", b"none", b"x")))
        w.write(ITEMS + 8 + 0x98 * i, bytes(0xB) + bytes([rnd.choice((4, 4, 4, 5, 0))]) + bytes(0x1C) + struct.pack("<II", n, n))
    w.u32(CACHED, rnd.choice((0xFFFFFFFF, 0, 3, 9)))
    for i, t in enumerate((b"M16", b"ak47", b"x")):
        w.write(STRINGS + 0x10 * i, t + b"\0")


NAMED = {"BG_UnlockablesGetColStringForItemIndex": lambda mu: S["rnd"].choice((0, STRINGS, STRINGS, STRINGS + 0x10, STRINGS + 0x20))}


def table(w, rnd):
    U.table(w, rnd)
    w.u64(STATS_TABLE, rnd.choice((0, U.TABLE, U.TABLE)))


def option_row(w, rnd):
    w.write(STRINGS, b"kills_with\0")
    S["row"] = challenge(w, rnd, 3)
    w.write(S["row"] + 0x19, bytes([rnd.choice((0, 1, 3, 3))]))


def groups(w, rnd):
    users(w, rnd)
    w.write(GROUPS, struct.pack("<2I", *(rnd.choice((0, 1, 2, 6)) for _ in "ab")))
    w.u32(CHALLENGES + 0x2C, rnd.choice((0, 1, 2, 4)))


def lists(w, rnd):
    for i in range(257):  # the 257th is not an item: BG_UnlockablesBuildItemListForGroup
        at = ITEMS + 8 + 0x98 * i
        w.write(at, struct.pack("<h", i) + bytes(6) + struct.pack("<bbbB", 0, 0, rnd.choice((-1, 0, 1)), rnd.choice((0, 4, 4, 5))))
        w.u32(at + 0x18, rnd.choice((2, 2, 3, 0xFFFFFFFF)))
    w.write(LISTS, struct.pack("<6Q", *(rnd.choice((0, ITEMS + 8 + 0x98 * rnd.randrange(256), ITEMS + 8)) for _ in range(6))))
    w.write(LISTS + 0x800, struct.pack("<i", rnd.choice((0, 1, 6))))


SORT = {"api-ms-win-crt-utility-l1-1-0.dll!qsort": (U.sort, 0)}
SETS = also(bools(USE_SETS), lambda w, rnd: w.u64(CLASS_SETS, U.DDL), states(*CACS), lambda w, rnd: w.write(STRINGS, b"localized\0".ljust(0x11, b"\0")))
PRESTIGE = {"calls": {"CL_GetMaxPrestige": "i:"}}
MAXED = {"CL_GetMaxPrestige": some(0, 1, 3, 15), "LiveStats_GetIntPlayerStatFromBuffer": some(0, 1, 2, 3, 15, 0xFFFFFFFF)}
RANK = {"CL_GetRankForXp": some(0, 1, 4, 5, 60, 0xFFFFFFFF)}
LOCALIZED = {"SEH_LocalizeTextMessage": localized}


def few(w, rnd):
    """Arrays short enough to walk, the states' places in them near the start"""
    for i in range(7):
        w.write(U.MEMBERS + 0x30 * i + 0x24, struct.pack("<i", rnd.choice((1, 4, 6, 9, 12, 12))))


def zero(mu):
    log(mu.mem_read(reg(mu, X.UC_X86_REG_RCX), 0x18))


def by_name(mu):
    return S["rnd"].choice((-1, 0, 7, 129, 200, 255)) & 0xFFFFFFFF


# Branches the inputs can't reach, tests of what has just been tested or can't be: 1400B42B4 and 1400B438C (a name for
# slots 40 to 43), 14063B56E, 14063B8A7 and 14063BA77 (an argument that is there), 14063B62F (a slot's own name, found),
# 14063CDBA (the class sets' address)
ONE = lambda rnd, a: [("q", rnd.choice((0, POOL, POOL, POOL))), rnd.choice(ITEM_INDEX)]
ITEM = lambda rnd, a: [controller(rnd), rnd.choice(ITEM_INDEX)]
CASES = [
    stat("BG_UnlockablesGetColStringForItemIndex", **NONE, more=also(items, table), ret="cstr", seeds=300, calls={"StringTable_GetAsset": "v:sq"},
         fakes={"StringTable_GetAsset": U.FACTION_FAKES["StringTable_GetAsset"]},
         inputs=lambda rnd, a: [rnd.choice(ITEM_INDEX), rnd.randrange(-1, 6)]),
    stat("BG_UnlockablesGetItemGroupFromName", **NONE, keep=KEEP, seeds=60, more=class_names, inputs=lambda rnd, a: [name_arg(U.GROUPS)(rnd)]),
    stat("BG_UnlockablesGetClassIndexFromName", **NONE, keep=KEEP, seeds=60, more=class_names, inputs=lambda rnd, a: [name_arg(CLASSES)(rnd)]),
    stat("BG_UnlockablesIsPrestigeTokenSpent", **NONE, ddl="mr", inputs=lambda rnd, a: [("q", rnd.choice((0, POOL, POOL))), rnd.randrange(-1, 12)]),
    stat("BG_UnlockablesIsItemPermanentlyUnlockedFromBuffer", **NONE, ddl="mr", bits=(0, 1, 7, 129, 255), fakes=MAXED, **PRESTIGE, inputs=ONE),
    stat("BG_UnlockablesIsItemDLCAvailable", **NONE, more=also(items, packs), seeds=600, inputs=lambda rnd, a: [rnd.choice((0, 0, 1)), rnd.choice(ITEM_INDEX)],
         fakes={"Content_GetEnabledContentPacks": some(0, 1, 2, 6, 0x8000)}),
    stat("BG_UnlockablesPurchaseItem", ddl="ms", more=items, seeds=900,
         inputs=lambda rnd, a: [controller(rnd), rnd.choice(ITEM_INDEX), rnd.choice((0, 1, 2, 5))],
         fakes={"BG_UnlockablesIsItemPurchased": seldom, "BG_UnlockablesIsItemLocked": seldom, "BG_UnlockablesGetCurrentUnlocks": some(0, 1, 5, 9)}),
    stat("BG_UnlockablesIsItemPublicPurchasedFromBuffer", **NONE, ddl="mr", more=items, seeds=600, inputs=ONE,
         **PRESTIGE, fakes={**MAXED, **RANK, "BG_UnlockablesIsItemPermanentlyUnlockedFromBuffer": seldom}),
    # 140639473 and what follows: the second test that every item is free, just after the first
    stat("BG_UnlockablesIsItemPurchased", inputs=ITEM, seeds=500, fakes={"BG_UnlockablesIsItemLocked": seldom}),
    stat("BG_UnlockablesIsItemDualWieldPurchased", ddl="mr", more=items, seeds=1200, inputs=ITEM, fakes={"BG_UnlockablesIsItemLocked": seldom}),
    stat("BG_UnlockablesIsItemAttachmentLockedFromBuffer", **NONE, more=items, seeds=1200,
         inputs=lambda rnd, a: ONE(rnd, a) + [rnd.choice((0, 1, 2, 29, 30))],
         fakes={"BG_UnlockablesIsItemLockedFromBuffer": seldom, "BG_UnlockablesIsItemPublicPurchasedFromBuffer": some(1, 1, 1, 0),
                "BG_UnlockablesGetGunXPFromBuffer": some(0, 1, 99, 100, 0x8000, 0xFFFF, 0xFFFFFFFF)}),
    stat("ChallengeLockedByXPGroup", **NONE, more=groups, calls={"bdLobbyService_getStatus": "i:q"}, inputs=lambda rnd, a: [rnd.randrange(2), ("q", CHALLENGES)]),
    # it calls itself: kept, or both sides would only be the replacement
    stat("BG_UnlockablesItemOptionLockedByChallenge", ddl="r", keep=("BG_UnlockablesItemOptionLockedByChallenge",), more=also(items, option_row, bools(*CHECKS)), seeds=1500,
         calls={"BG_UnlockablesGetStatPathForChallenge": "i:xqi"}, bits=(0, 1, 2, 100, 101, 0xFFFFFFFF),
         inputs=lambda rnd, a: [controller(rnd), rnd.choice(ITEM_INDEX), rnd.choice((0, 15, 20))],
         fakes={"CL_FindChallegeRowForWeaponOption": lambda mu: S["rnd"].choice((0,) + (S["row"],) * 9),
                "BG_UnlockablesGetStatPathForChallenge": U.stat_path}),
    stat("BG_UnlockablesGetItemIndexFromName", **NONE, keep=KEEP, more=named_items, fakes=NAMED, imports=U.TOLOWER, seeds=600, inputs=lambda rnd, a: [name_arg(ITEM_NAMES)(rnd)]),
    stat("BG_UnlockablesGetItemIndexFromRef", **NONE, keep=KEEP, more=named_items, fakes=NAMED, imports=U.TOLOWER, inputs=lambda rnd, a: [name_arg(ITEM_NAMES)(rnd)]),
    stat("BG_UnlockablesEquipClassSpecialPropertiesToSlot", **NONE, seeds=60, calls={"BG_UnlockablesEquipClassToSlot": "v:qiis"},
         inputs=lambda rnd, a: [("q", ROOT), rnd.randrange(-1, 15), 0, name_arg((b"primary", b"SECONDARY", b"prim", b"secondary2", b"", None))(rnd)]),
    stat("BG_UnlockablesGetLocalEquippedItemInSlot", **NONE, keep=KEEP, more=U.name_tables, calls={**U.ROOT_CALLS, "BG_UnlockablesGetLoadoutItem": "i:xii"},
         fakes={"BG_UnlockablesGetLocalCACRoot": U.cac_root, "BG_UnlockablesGetLoadoutItem": U.loadout_item},
         inputs=lambda rnd, a: [controller(rnd), rnd.randrange(-1, 15), name_arg(U.SLOTS)(rnd)]),
    stat("BG_UnlockablesEquipClassCmd", **NONE, keep=KEEP, more=also(items, command((U.NUMBERS, ITEM_NAMES))), seeds=900, calls={**U.ROOT_CALLS, **U.SLOT_CALLS},
         fakes={**U.SLOT_FAKES, "BG_UnlockablesGetLocalCACRoot": U.cac_root, "BG_UnlockablesGetItemIndexFromName": by_name, "BG_UnlockablesIsItemPurchased": some(1, 1, 1, 0)}),
    stat("BG_UnlockablesSetLoadoutItem", **NONE, ddl="ms", more=also(root, U.name_tables), seeds=700,
         inputs=lambda rnd, a: [("q", ROOT), rnd.choice((-2, -1, 0, 9, 10)), slot(rnd), a[3]]),
    stat("BG_UnlockablesGetLoadoutItem", **NONE, ddl="mr", more=also(root, U.name_tables), seeds=1200,
         inputs=lambda rnd, a: [("q", ROOT), rnd.choice((-1, 0, 9, 10, 14, 15)), slot(rnd)]),
    stat("BG_UnlockablesGetDefaultClassSlotIndexFromName", **NONE, keep=KEEP, more=also(class_names, loadouts), seeds=300,
         inputs=lambda rnd, a: [name_arg(CLASSES)(rnd), name_arg(U.SLOTS)(rnd)]),
    stat("BG_UnlockablesClearItemNewCmd", **NONE, more=command((ITEM_NAMES,)), seeds=100, fakes={"BG_UnlockablesGetItemIndexFromName": by_name}),
    stat("BG_UnlockablesGetNumPurchasedItemsInCurrentList", **NONE, more=lists, seeds=100, inputs=lambda rnd, a: [controller(rnd)]),
    stat("BG_UnlockablesBuildItemListForGroup", **NONE, more=lists, seeds=40, imports=SORT, inputs=lambda rnd, a: [rnd.choice((2, 2, 3, -1, 20))]),
    stat("BG_UnlockablesBuildItemListForGroupForWeaponTable", **NONE, more=lists, seeds=40, imports=SORT, inputs=lambda rnd, a: [rnd.choice((2, 2, 3, -1, 20))]),
    stat("BG_UnlockablesZeroClassSet", **NONE, ddl="mt", more=also(SETS, few, command((U.NUMBERS,))), calls={"DDL_ZeroState": "v:xq"}, seeds=600,
         fakes={"DDL_ZeroState": zero, **LOCALIZED}, inputs=lambda rnd, a: [rnd.randrange(2), ("q", CACS[0])]),
    stat("BG_UnlockablesCopyToClassSet", **NONE, ddl="m", more=also(SETS, few, root), calls={"DDL_BitwiseCopy": "i:xxqq"}, seeds=600,
         fakes={"DDL_BitwiseCopy": U.copy}, inputs=lambda rnd, a: [rnd.randrange(2), ("q", ROOT), ("q", CACS[0]), rnd.randrange(10)]),
    stat("BG_UnlockablesSetClassSetNameFromLocStringCmdInternal", **NONE, ddl="mt", more=also(SETS, command((U.NUMBERS, ITEM_NAMES))), seeds=600,
         fakes=LOCALIZED, inputs=lambda rnd, a: [rnd.randrange(2), ("q", CACS[0])]),
]
for kind, line in (("CustomMatch", 0), ("League", 0)):
    CASES.append(stat(f"BG_UnlockablesEquipDefault{kind}ClassCmd", keep=KEEP, seeds=150, more=also(class_names, loadouts, command((U.NUMBERS, CLASSES[:3] * 3 + CLASSES))),
                      calls={"BG_UnlockablesSetLoadoutItem": "v:xiii"}, fakes={"BG_UnlockablesSetLoadoutItem": U.equip}))


def class_set(mu):
    """The three commands' last call: (controller, .., state), with the state of a local"""
    log(mu.mem_read(reg(mu, X.UC_X86_REG_RDX), 0x18))


def copy_set(mu):
    log(mu.mem_read(reg(mu, X.UC_X86_REG_RDX), 0x10) + mu.mem_read(reg(mu, X.UC_X86_REG_R8), 0x18))


for kind in ("PublicMatch", "CustomMatch", "LeagueMatch"):
    for command_name, callee in ((f"Zero{kind}ClassSetCmd", "ZeroClassSet"),
                                 (f"Set{kind}ClassSetNameFromLocStringCmd", "SetClassSetNameFromLocStringCmdInternal")):
        CASES.append(stat("BG_Unlockables" + command_name, **NONE, ddl="m", more=SETS, seeds=80, calls={"BG_Unlockables" + callee: "v:ix"},
                          fakes={"BG_Unlockables" + callee: class_set}))
    CASES.append(stat(f"BG_UnlockablesCopyTo{kind}ClassSetCmd", ddl="m", more=also(SETS, command((U.NUMBERS,))), seeds=400,
                      calls={"BG_UnlockablesCopyToClassSet": "v:ixxi"}, fakes={"BG_UnlockablesCopyToClassSet": copy_set}))
