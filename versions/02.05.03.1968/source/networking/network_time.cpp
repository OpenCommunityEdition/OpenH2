/*
NETWORK_TIME.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"

/* ---------- public code */

void network_time_lock(bool locked)
{
	network_globals.time_locked = locked;
	network_globals.time_locked_timestamp = system_milliseconds();
}

unsigned long network_time_get(void)
{
	return network_globals.time_locked
		? network_globals.time_locked_timestamp
		: system_milliseconds();
}

long network_time_difference_msec(unsigned long timestamp1, unsigned long timestamp2)
{
	return timestamp2 - timestamp1;
}

long network_time_since(unsigned long timestamp)
{
	return network_time_difference_msec(timestamp, network_time_get());
}
