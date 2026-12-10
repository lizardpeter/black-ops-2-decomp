"""qcommon/com_buildinfo.cpp: the build's number and name (the Store builds inline both)."""

SERVER = ["CoDMPServer_PC"]

CASES = [
    {"name": "Com_GetBuildNumber", "ret": "int", "builds": SERVER, "inputs": [{"args": []}]},
    {"name": "Com_GetBuildName", "ret": "cstr", "builds": SERVER, "inputs": [{"args": []}]},
]
