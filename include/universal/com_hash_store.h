// universal/q_shared.cpp's Com_HashString without a length, inlined in the Store builds: 0 for no name
#pragma once
#ifdef T6_STORE
extern "C" int tolower(int c);
inline int Com_HashString(const char *name)
{
	int hash = 0x1505;
	for (; name && *name; ++name)
		hash = 33 * hash + tolower(*name);
	return name ? hash : 0;
}
#endif
