// universal/com_color.h, Store build
#ifdef T6_STORE
#include <math.h>

#include "universal/q_shared.h"

// name made up
static unsigned char PackChannel(float value)
{
	const int byte = static_cast<int>(floorf(value * 255.0f + 0.5f));
	return static_cast<unsigned char>(byte < 1 ? 0 : byte > 255 ? 255 : byte);
}

// 0048AF70  universal/com_color.h:521 (140129DA0)
void Byte4PackRgba(const vec4_t &from, unsigned char to[4])
{
	for (int i = 0; i < 4; ++i)
		to[i] = PackChannel((&from.x)[i]);
}
#endif
