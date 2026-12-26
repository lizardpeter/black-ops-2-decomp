// The C library's and Windows' side of the test (probe.cpp).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <string>

extern "C" int Probe();
static std::string s_calls;
static void Record(const char *call) { s_calls += call; }
extern "C" void Print(const char *text) { fputs(text, stdout); }
extern "C" void ClearCalls() { s_calls.clear(); }
extern "C" int CallsAre(const char *expected)
{
	if (s_calls == expected)
		return 1;
	printf("       wanted: %s\n       got:    %s\n", expected, s_calls.c_str());
	return 0;
}
extern "C" void LoadVendor(const char *name, int refuse)
{
	const HMODULE library = LoadLibraryA((std::string("vendors\\") + name).c_str());
	HMODULE loaded = GetModuleHandleA(name);
	if (loaded == nullptr)
		loaded = library;
	const auto record = reinterpret_cast<void (*)(void (*)(const char *), int)>(reinterpret_cast<void *>(GetProcAddress(loaded, "Record")));
	if (record == nullptr)
	{
		printf("FAILED %s: not the stand-in\n", name);
		exit(1);
	}
	record(Record, refuse);
}
int main()
{
	const int failures = Probe();
	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
