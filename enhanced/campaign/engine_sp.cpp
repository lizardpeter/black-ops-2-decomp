// What the campaign's exe has no copy of, for the enhanced code that uses it.
#if defined(T6_STORE) && defined(T6_STORE_SP)

// The campaign compiled its prints out, as the other modes did, and has no developer console to show them.
void Com_Printf(int, const char *, ...)
{
}

// Nobody hosts a dedicated campaign server; its com_dedicated test is compiled out.
bool Com_IsDedicatedServer()
{
	return false;
}

// Not imported by the campaign's exe
extern "C" float floorf(float x)
{
	if (!(x > -8388608.0f && x < 8388608.0f))
		return x;  // already whole, infinite or not a number
	const int whole = (int)x;
	const float back = (float)whole;
	return back > x ? back - 1.0f : back;
}
#endif
