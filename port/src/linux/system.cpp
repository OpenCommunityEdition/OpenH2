/* ---------- headers */

#include "xbox/tu_system.h"

#include <errno.h>
#include <limits.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

/* ---------- public code */

void system_get_local_time(s_system_local_time *time)
{
	timespec now;
	tm local;
	if (clock_gettime(CLOCK_REALTIME, &now) || !localtime_r(&now.tv_sec, &local))
		abort();

	*time = { local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
		local.tm_hour, local.tm_min, local.tm_sec, (int)(now.tv_nsec / 1000000) };
}

unsigned long system_tick_count(void)
{
	timespec now;
	if (clock_gettime(CLOCK_MONOTONIC, &now))
		abort();

	return (unsigned long)now.tv_sec * 1000UL + now.tv_nsec / 1000000;
}

void system_sleep(unsigned long milliseconds)
{
	if (!milliseconds)
	{
		sched_yield();
		return;
	}

	timespec delay = { (long)(milliseconds / 1000), (long)(milliseconds % 1000) * 1000000 };
	while (nanosleep(&delay, &delay) && errno == EINTR)
	{
	}
}

unsigned long system_thread_id(void)
{
	return gettid();
}

void system_memory_status(long *available, long *total)
{
	long size = sysconf(_SC_PAGESIZE);
	long pages = sysconf(_SC_PHYS_PAGES);
	long free_pages = sysconf(_SC_AVPHYS_PAGES);
	if (size <= 0 || pages < 0 || free_pages < 0)
		return;

	*available = free_pages > LONG_MAX / size ? LONG_MAX : free_pages * size;
	*total = pages > LONG_MAX / size ? LONG_MAX : pages * size;
}

bool system_debugger_present(void)
{
	FILE *status = fopen("/proc/self/status", "r");
	if (!status)
		return false;

	char line[128];
	int tracer = 0;
	while (fgets(line, sizeof(line), status))
	{
		if (sscanf(line, "TracerPid: %d", &tracer) == 1)
			break;
	}
	fclose(status);
	return tracer != 0;
}

void system_output_debug_string(char const *string)
{
	fputs(string, stderr);
}
