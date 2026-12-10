// qcommon/com_buildinfo.cpp (CoDMPServer_PC: com_buildinfo.obj)
//
// The build's name and number. The Store builds inline both: t6mp_msstore builds its version string from
// "COD_T6_S MP" (as Zombies does; campaign's is "COD_T6_S SP") and a build number of 0 (1403A06D0: "%s.%s.%d %s %s"
// with 0 where the server's Com_GetBuildVersion passes BUILD_NUMBER).
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\qcommon\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "com_buildinfo.cpp"
#define T6_SOURCE "qcommon/com_buildinfo.cpp"

#ifndef T6_STORE
extern const int BUILD_NUMBER;
extern const int CHANGELIST_NUMBER;
#endif

// 006B5B60  qcommon/com_buildinfo.cpp:81 (inlined in the Store build)
int Com_GetBuildNumber()
{
#ifdef T6_STORE
	return 0;
#else
	return BUILD_NUMBER;
#endif
}

// 006B5BB0  qcommon/com_buildinfo.cpp:127 (inlined in the Store build)
const char *Com_GetBuildName()
{
#if defined(T6_STORE_SP)
	return "COD_T6_S SP";
#elif defined(T6_STORE)
	return "COD_T6_S MP";  // Zombies' too
#else
	return "COD_T6_R MP";
#endif
}

// 006B5BF0  qcommon/com_buildinfo.cpp:148 (inlined in the Store build)
int Com_GetChangelist()
{
#ifdef T6_STORE
	return 0;
#else
	return CHANGELIST_NUMBER;
#endif
}
