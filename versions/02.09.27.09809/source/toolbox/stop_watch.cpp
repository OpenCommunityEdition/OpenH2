/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "toolbox/stop_watch.h"

#include "cseries/system_headers.h"

/* ---------- public code */

__int64 c_default_stop_watch_traits::get_absolute_time()
{
	__int64 result = profile_get_time();

	return result;
}

__int64 c_default_stop_watch_traits::cycles_per_second()
{
	__int64 result = profile_get_timer_frequency();

	return result;
}

__int64 c_thread_stop_watch_traits::get_absolute_time()
{
	__int64 result = 0;
	FILETIME dummy_times[3];

#ifdef _XBOX
	GetThreadTimes(GetCurrentThread(), &dummy_times[0], &dummy_times[1], (FILETIME *)&result, &dummy_times[2]);
#else
	GetThreadTimes(GetCurrentThread(), &dummy_times[0], &dummy_times[1], &dummy_times[2], (FILETIME *)&result);
#endif

	return result;
}

__int64 c_thread_stop_watch_traits::cycles_per_second()
{
	__int64 result = 10000000;

	return result;
}

__int64 c_game_time_stop_watch_traits::get_absolute_time()
{
	return game_time_get();
}

__int64 c_game_time_stop_watch_traits::cycles_per_second()
{
	return game_tick_rate();
}
