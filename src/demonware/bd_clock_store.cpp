// The Store also has a low resolution stopwatch. All these clocks read
// the same millisecond sample until the next update.
#ifdef T6_STORE
extern "C" long long BdPerformanceFrequency();
extern "C" long long BdPerformanceCounter();
extern "C" volatile unsigned BdCachedMilliseconds;

extern "C" unsigned BdClockMilliseconds()
{
	const auto frequency = BdPerformanceFrequency();
	const auto counter = BdPerformanceCounter();
	const auto nanoseconds = frequency == 10000000 ? counter * 100 :
		(counter / frequency) * 1000000000 + ((counter % frequency) * 1000000000) / frequency;
	return static_cast<unsigned>(nanoseconds / 1000000);
}

extern "C" float BdElapsedMillisecondsAsSeconds(unsigned start, unsigned end)
{
	// B1410: the original adds UINT_MAX on wrap, losing one tick.
	const unsigned long long adjusted = end < start ? end + 0xffffffffULL : end;
	return static_cast<float>(adjusted - start) / 1000.0f;
}

extern "C" unsigned *BdConstructCachedStopwatch(unsigned *start)
{
	*start = 0;
	return start;
}

extern "C" float BdCachedStopwatchElapsed(const unsigned *start)
{
	return *start ? BdElapsedMillisecondsAsSeconds(*start, BdCachedMilliseconds) : 0.0f;
}

extern "C" void BdUpdateCachedClock()
{
	__atomic_exchange_n(&BdCachedMilliseconds, BdClockMilliseconds(), __ATOMIC_SEQ_CST);
}

extern "C" void BdCachedStopwatchReset(unsigned *start)
{
	*start = 0;
}

extern "C" void BdCachedStopwatchStart(unsigned *start)
{
	*start = BdCachedMilliseconds;
	if (!*start)
	{
		BdUpdateCachedClock();
		*start = BdCachedMilliseconds;
	}
}
#endif
