// win32/win_main.cpp, Store build: starting one of the game's other executables.
#pragma once
#ifdef T6_STORE
struct LaunchData  // what the next process is started with; only this is read here
{
	bool mpZombieMode;
};
extern LaunchData g_launchData;
const char *Win_GetTheOtherExeName(const char *mode);  // "t6mp.exe" and so on, from this one's
void Sys_QuitAndStartProcess(const char *exeName, const char *parameters);
#endif
