#ifndef __THREADS_H__
#define __THREADS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_thread_priority
{
	_thread_priority_idle = 0,
	_thread_priority_lowest,
	_thread_priority_below_normal,
	_thread_priority_normal,
	_thread_priority_above_normal,
	_thread_priority_highest,
	_thread_priority_time_critical,
	k_thread_priority_count
};

/* ---------- types */

struct s_thread_handle
{
	void *handle;
};

struct s_mutex_handle
{
	void *handle;
};

struct s_event_handle
{
	void *handle;
};

struct s_semaphore_handle
{
	void *handle;
};

/* Takes a mutex and releases it at the end of the scope. */
class c_mutex_lock
{
public:
	c_mutex_lock(s_mutex_handle mutex);
	~c_mutex_lock();

private:
	s_mutex_handle m_mutex;
};

// The scoped registration name is inferred from the main thread ID accesses.
class c_main_thread
{
public:
	c_main_thread();
	~c_main_thread();
};

/* ---------- globals */

extern s_thread_handle const k_invalid_thread_handle;
extern s_mutex_handle const k_invalid_mutex_handle;
extern s_event_handle const k_invalid_event_handle;

/* ---------- prototypes */


s_mutex_handle mutex_create(void);
void mutex_dispose(s_mutex_handle mutex);
void mutex_take(s_mutex_handle mutex);
bool mutex_try_take(s_mutex_handle mutex);
void mutex_release(s_mutex_handle mutex);
bool mutex_valid(s_mutex_handle mutex);
s_thread_handle thread_create(unsigned long stack_size, unsigned long (__stdcall *start_address)(void *), void *parameter);
void thread_dispose(s_thread_handle thread);
void thread_join(s_thread_handle thread);
void thread_set_affinity(s_thread_handle thread, unsigned long mask);
void thread_set_priority(s_thread_handle thread, e_thread_priority priority);
bool thread_valid(s_thread_handle thread);
void threads_initialize(void);
void threads_dispose(void);
bool is_main_thread(void);
bool switch_to_thread(void);
void sleep(unsigned long sleep_time_in_milliseconds);
s_event_handle event_create(void);
void event_wait(s_event_handle event);
bool event_wait_timeout(s_event_handle event, unsigned long timeout_in_milliseconds);
void event_set(s_event_handle event);
void event_reset(s_event_handle event);
void event_dispose(s_event_handle event);
bool event_valid(s_event_handle event);
s_semaphore_handle semaphore_create(unsigned long maximum_count);
void semaphore_dispose(s_semaphore_handle semaphore);
long semaphore_release(s_semaphore_handle semaphore);
void semaphore_take(s_semaphore_handle semaphore);
bool semaphore_try_take(s_semaphore_handle semaphore);
bool semaphore_valid(s_semaphore_handle semaphore);

#endif // __THREADS_H__
