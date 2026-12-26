// game/g_client_common.cpp, Store build: a player joining, as every game mode has it. Each comment gives the server's
// address and the Store MP's.
#define T6_SOURCE "game/g_client_common.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"

// 005BC6C0  game/g_client_common.cpp:134 (140268160): a name without colours, spaces at its start or more than three in a
// row. The Store's is compiled for the 32 bytes every caller has.
void ClientCleanName(const char *in, char *out, int)
{
	enum { outSize = 32 };
	int colorlessLen = 0;
	int spaces = 0;
	out[0] = '\0';
	char *p = out;
	while (*in)
	{
		char ch = *in++;
		if (!out[0] && ch == ' ')
			continue;
		if (ch == '^')
		{
			++in;  // the colour; what a name ends with isn't looked at, so one with a ^ at its end is read past it (B0897)
			continue;
		}
		if (ch == ' ')
		{
			if (++spaces > 3)
				continue;
		}
		else
		{
			spaces = 0;
		}
		if (colorlessLen > outSize - 2)
			break;
		*p++ = ch;
		++colorlessLen;
	}
	*p = '\0';
	if (!out[0] || !colorlessLen)
		I_strncpyz(out, "UnnamedPlayer", outSize - 1);
}
#endif
