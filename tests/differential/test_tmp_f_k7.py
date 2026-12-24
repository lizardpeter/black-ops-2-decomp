from test_live_sessions_store import CASES as C
CASES = [c for c in C if c['name'] in 'Session_CreateNonMatchmakingSessionSuccess Session_ModifySessionSuccess Live_FileshareSearch_ReadViewsSuccess LiveStorage_RefetchOnlineWAD'.split()]
