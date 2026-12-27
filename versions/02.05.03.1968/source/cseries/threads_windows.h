#ifndef __THREADS_WINDOWS_H__
#define __THREADS_WINDOWS_H__
#pragma once

/* ---------- constants */

enum
{
	_thread_attribute_flag_default = 0,
	_thread_attribute_flag_priority_low,
	_thread_attribute_flag_priority_high,
	NUMBER_OF_THREAD_ATTRIBUTE_FLAGS
};

/* ---------- types */

struct mutex;
struct thread;

/* ---------- prototypes */

thread *create_thread(long (*function)(void *), void *function_input, unsigned long flags);
unsigned char thread_has_exited(thread *thread, long *result_reference);
void dispose_thread(thread *thread);
mutex *create_mutex(void);
unsigned char take_mutex(mutex *mutex, unsigned char block);
void release_mutex(mutex *mutex);
void dispose_mutex(mutex *mutex);
void begin_critical_section(void);
void end_critical_section(void);
void process_pause(unsigned long milliseconds);

#endif // __THREADS_WINDOWS_H__
