// universal/surfaceflags.cpp, Store build
#ifdef T6_STORE

// 007911A0  universal/surfaceflags.cpp:238 (140473F30): how much of the friction a surface of this type (an index into
// infoParms' names) has
float Com_SurfaceFrictionScale(int iTypeIndex)
{
	switch (iTypeIndex)
	{
	case 6:
	case 10:
	case 11:
		return 0.9f;
	case 12:
		return 0.75f;
	case 14:
	case 19:
		return 0.8f;
	default:
		return 1.0f;
	}
}
#endif
