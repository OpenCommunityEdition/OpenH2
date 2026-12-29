#ifndef OPENH2_TU_SYSTEM_H
#define OPENH2_TU_SYSTEM_H
#pragma once

/* ---------- types */

/* Only the local calendar fields read by system_get_date_and_time. */
struct s_system_local_time
{
	int wYear, wMonth, wDay;
	int wHour, wMinute, wSecond, wMilliseconds;
};

/* ---------- prototypes */

void system_get_local_time(s_system_local_time *time);
unsigned long system_tick_count(void);
void system_sleep(unsigned long milliseconds);
unsigned long system_thread_id(void);
void system_memory_status(long *available, long *total);
bool system_debugger_present(void);
void system_output_debug_string(char const *string);

#endif
