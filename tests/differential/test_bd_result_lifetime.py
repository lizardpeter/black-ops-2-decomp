"""Task result ABI sizes and scalar deleting destructors in the three Store executables."""
from harness import OBJECTS

STORES = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
ONLINE = STORES[:2]
RESULT = OBJECTS + 0x20000

SIZE_ALL = """
BdDMLInfoSizeOf
BdChannelMemberSizeOf
BdChannelInfoSizeOf
BdSessionIDSizeOf BdMatchMakingInfoSizeOf BdNotificationSizeOf BdPerformanceValueSizeOf
BdStatsInfoSizeOf BdSessionParamsSizeOf BdFileInfoSizeOf BdDMLHierarchicalInfoSizeOf
""".split()
SIZE_ONLINE = """
BdPreCopyResultSizeOf
BdURLSizeOf
BdLeagueUserTeamResultSizeOf BdLeagueSubdivisionInfoSizeOf BdLeagueTeamMemberInfoSizeOf
BdLeagueSubdivisionResultSizeOf BdLeagueStatsInfoSizeOf BdTwitchUserInfoSizeOf
BdYouTubeAuthorizationCodeSizeOf BdYouTubeUserTokenSizeOf BdFileMetaDataSizeOf BdTeamInfoSizeOf
BdUCDAccountInfoSizeOf BdVoteRankStatsInfoSizeOf BdRichPresenceInfoSizeOf BdUserInfoSizeOf
BdTwitterAccountSizeOf
""".split()
DELETE_ALL = """
BdDeleteConsoleID
BdDeleteDMLInfo
BdDeleteYouTubeRegistrationResult
BdDeleteChannelMember
BdDeleteChannelInfo
BdDeleteSessionID BdDeleteMatchMakingInfo BdDeleteNotification BdDeleteEventLogID
BdDeletePerformanceValue BdDeleteStatsInfo BdDeleteSessionParams BdDeleteFileInfo BdDeleteFileData
BdDeleteFeatureBanInfo BdDeleteCounterValue
""".split()
DELETE_ONLINE = """
BdDeletePreCopyResult
BdDeleteURL
BdDeleteRatingInfo BdDeleteCategorizedRatingInfo BdDeleteStatsInfoEx BdDeleteTeamProfile
BdDeleteProfileInfo BdDeleteLeagueUserTeamResult BdDeleteLeagueTeamInfo BdDeleteLeagueSubdivisionInfo
BdDeleteLeagueSubdivisionHistoryResult BdDeleteLeagueTeamMemberInfo BdDeleteLeagueSubdivisionResult
BdDeleteLeagueStatsInfo BdDeleteGenericLeagueID BdDeleteBoolResult BdDeleteTwitchUserInfo
BdDeleteYouTubeAuthorizationCode BdDeleteYouTubeUserToken BdDeleteTag BdDeleteTeamInfo
BdDeleteSubscriptionInfo BdDeleteUCDAccountInfo BdDeleteTeamMember BdDeleteUCDAccountStatus
BdDeleteFileID BdDeleteRichPresenceInfo BdDeleteUserInfo BdDeleteTwitterAccount
""".split()


def setup(w):
    w.write(RESULT, b"\xa5" * 0x1700)


def deletion(name, builds):
    # Leave the vtable untouched in the base hook so that the derived
    # destructor's last store is also checked against the original.
    hooks = {"BdFree": lambda _: 0, "BdDestroyTaskResult": lambda _: 0}
    return {"name": name, "builds": builds, "ret": "ptr",
            "inputs": [{"args": [RESULT, flag], "setup": setup} for flag in (*range(8), 0x101, 0xffffffff)],
            "fakes": hooks, "observe": {hook: "q" for hook in hooks}}


CASES = []
for builds, sizes, deletes in ((STORES, SIZE_ALL, DELETE_ALL), (ONLINE, SIZE_ONLINE, DELETE_ONLINE)):
    CASES.extend({"name": name, "builds": builds, "ret": "uint", "inputs": [[RESULT]]} for name in sizes)
    CASES.extend(deletion(name, builds) for name in deletes)
