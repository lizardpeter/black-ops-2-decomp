"""Check untouched bytes, vtable transitions, and optional input buffers."""
from harness import OBJECTS

RESULT = OBJECTS + 0x50000
DATA = RESULT + 0x2000
STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
ONLINE = STORES[:2]
CTOR_ALL = """
BdConstructConsoleID
BdConstructDMLInfo
BdConstructYouTubeRegistrationResult
BdConstructChannelMember
BdConstructChannelInfo
BdConstructNotification BdConstructEventLogID BdConstructPerformanceValue BdConstructStatsInfo
BdConstructSessionParams BdConstructFileInfo BdConstructFileData BdConstructFeatureBanInfo
BdConstructCounterValue BdConstructGroupCount BdConstructTimeStamp
""".split()
CTOR_ONLINE = """
BdConstructPreCopyResult
BdConstructURL
BdConstructCategorizedRatingInfo BdConstructRatingInfo BdConstructStatsInfoEx BdConstructTeamProfile
BdConstructProfileInfo BdConstructLeagueUserTeamResult BdConstructLeagueTeamInfo
BdConstructLeagueSubdivisionHistoryResult BdConstructLeagueSubdivisionResult
BdConstructLeagueStatsInfo BdConstructGenericLeagueID BdConstructBoolResult BdConstructTwitchUserInfo
BdConstructYouTubeAuthorizationCode BdConstructYouTubeUserToken BdConstructTeamInfo
BdConstructSubscriptionInfo ??0bdTeamMember@@QEAA@XZ BdConstructUCDAccountStatus bdFileID_construct
BdConstructRichPresenceInfo BdConstructUserInfo BdConstructTwitterAccount
""".split()
DTOR_ALL = """
BdDestroyConsoleID
BdDestroyDMLInfo
BdDestroyYouTubeRegistrationResult
BdDestroyChannelMember
BdDestroyChannelInfo
BdDestroyMatchMakingInfo BdDestroyNotification BdDestroyEventLogID BdDestroyPerformanceValue
BdDestroyStatsInfo BdDestroySessionParams BdDestroyFileInfo BdDestroyFileData BdDestroyFeatureBanInfo
""".split()
DTOR_ONLINE = """
BdDestroyRatingInfo BdDestroyStatsInfoEx BdDestroyTeamProfile BdDestroyProfileInfo
BdDestroyLeagueUserTeamResult BdDestroyLeagueTeamInfo BdDestroyLeagueSubdivisionInfo
BdDestroyLeagueSubdivisionHistoryResult BdDestroyLeagueTeamMemberInfo BdDestroyLeagueSubdivisionResult
BdDestroyLeagueStatsInfo BdDestroyGenericLeagueID BdDestroyTag BdDestroyTeamInfo
BdDestroySubscriptionInfo ??1bdTeamMember@@QEAA@XZ BdDestroyUCDAccountStatus bdFileID_destroy
BdDestroyUserInfo
""".split()


def storage(fill):
    def write(w):
        w.write(RESULT, bytes([fill]) * 0x1700)
        w.write(DATA, bytes(range(64)))
    return write


def case(name, builds, destroy):
    # Keep the derived vtable visible after teardown.
    base = "BdDestroyTaskResult" if destroy else "BdConstructTaskResult"
    args = [[RESULT]]
    if name in ("BdConstructFileData", "BdConstructRichPresenceInfo"):
        args = [[RESULT, data, size] for data in (0, DATA) for size in (0, 1, 31, 32, 33, 0xffffffff)]
    return {"name": name, "builds": builds,
            "ret": "void" if destroy or name == "bdFileID_construct" else "ptr",
            "inputs": [{"args": a, "setup": storage(fill)} for fill in (0, 0xa5, 0xff) for a in args],
            "fakes": {base: lambda _: RESULT}, "observe": {base: "q"}}


CASES = []
for builds, constructors, destructors in ((STORES, CTOR_ALL, DTOR_ALL), (ONLINE, CTOR_ONLINE, DTOR_ONLINE)):
    CASES.extend(case(name, builds, False) for name in constructors)
    CASES.extend(case(name, builds, True) for name in destructors)
