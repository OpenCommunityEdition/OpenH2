/* ---------- headers */

/* process.h only declares the functions for threads for the multithreaded run-time library. */
#ifndef _MT
#define _MT
#endif

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/threads.h"
#include "cseries/threads_windows.h"

#include "cseries/cseries_platform.h"
#include <process.h>
#include <stdio.h>

/* ---------- constants */

enum
{
	MAXIMUM_THREADS = 16,
	MAXIMUM_MUTEXES = 64,
	MAXIMUM_MUTEX_NAME_LENGTH = 32,
	THREAD_STACK_SIZE = 0x4000
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\cseries\\threads_windows.cpp"

/* ---------- structures */

struct thread
{
	HANDLE handle;
	unsigned int id;
	long (*function)(void *);
	void *function_input;
	long result;
};

struct mutex
{
	HANDLE handle;
	char name[MAXIMUM_MUTEX_NAME_LENGTH];
};

/* ---------- prototypes */

static unsigned char take_internal_mutex(void);
static unsigned char release_mutex_internal(HANDLE handle);
static unsigned int __stdcall win32_thread_function_wrapper(void *parameter);
static unsigned char thread_reference_valid(thread *thread_reference);
static unsigned char mutex_reference_valid(mutex *mutex_reference);

/* ---------- globals */

static thread threads[MAXIMUM_THREADS];
static mutex mutexes[MAXIMUM_MUTEXES];
static HANDLE internal_mutex;
static bool inside_critical_section;

/* ---------- public code */

void threads_initialize(void)
{
	csmemset(threads, 0, sizeof(threads));
	csmemset(mutexes, 0, sizeof(mutexes));
	match_assert(THIS_FILE, 82, internal_mutex == NULL);
}

void threads_dispose(void)
{
	if (internal_mutex)
	{
		CloseHandle(internal_mutex);
		internal_mutex = NULL;
	}
}

thread *create_thread(long (*function)(void *), void *function_input, unsigned long flags)
{
	thread *result = NULL;

	match_assert(THIS_FILE, 106, function != NULL);

	if (take_internal_mutex())
	{
		long success;
		short index;

		for (index = 0; index < MAXIMUM_THREADS; index++)
		{
			if (!threads[index].handle)
			{
				threads[index].function = function;
				threads[index].function_input = function_input;
				threads[index].handle = (HANDLE)_beginthreadex(NULL, THREAD_STACK_SIZE, win32_thread_function_wrapper, &threads[index], CREATE_SUSPENDED, &threads[index].id);

				if (threads[index].handle)
				{
					long priority = THREAD_PRIORITY_NORMAL;

					if (flags & FLAG(_thread_attribute_flag_priority_low))
					{
						priority = THREAD_PRIORITY_BELOW_NORMAL;
					}
					else if (flags & FLAG(_thread_attribute_flag_priority_high))
					{
						priority = THREAD_PRIORITY_ABOVE_NORMAL;
					}

					if (SetThreadPriority(threads[index].handle, priority) && ResumeThread(threads[index].handle) != NONE)
					{
						result = &threads[index];
					}
					else
					{
						error(_error_silent, "failed to set thread priority/resume thread");
						if (!CloseHandle(threads[index].handle))
						{
							error(_error_silent, "failed to close thread handle, leaking");
						}
						threads[index].handle = NULL;
					}
				}
				else
				{
					error(_error_silent, "failed to create thread");
				}

				break;
			}
		}

		success = release_mutex_internal(internal_mutex);
		match_assert(THIS_FILE, 162, success);
	}
	else
	{
		error(_error_silent, "failed to lock internal mutex");
	}

	return result;
}

unsigned char thread_has_exited(thread *thread, long *result_reference)
{
	unsigned char exited = FALSE;
	unsigned long exit_code;

	match_assert(THIS_FILE, 179, thread_reference_valid(thread));

	if (GetExitCodeThread(thread->handle, &exit_code))
	{
		switch (exit_code)
		{
		case 0:
			exited = TRUE;
			break;
		}
	}
	else
	{
		match_assert(THIS_FILE, 193, !"GetExitCodeThread()");
	}

	if (exited && result_reference)
	{
		*result_reference = thread->result;
	}

	return exited;
}

void dispose_thread(thread *thread)
{
	unsigned char success;

	match_assert(THIS_FILE, 235, thread_reference_valid(thread));

	if (thread->handle && !CloseHandle(thread->handle))
	{
		error(_error_silent, "failed to close thread handle; leaking");
	}

	success = take_internal_mutex();
	match_assert(THIS_FILE, 246, success);
	csmemset(thread, 0, sizeof(*thread));
	success = release_mutex_internal(internal_mutex);
	match_assert(THIS_FILE, 249, success);
}

mutex *create_mutex(void)
{
	mutex *result = NULL;

	if (take_internal_mutex())
	{
		long success;
		short index;

		for (index = 0; index < MAXIMUM_MUTEXES; index++)
		{
			if (!mutexes[index].handle)
			{
				_snprintf(mutexes[index].name, sizeof(mutexes[index].name), "mutex_%d", index);
				mutexes[index].handle = CreateMutex(NULL, FALSE, mutexes[index].name);

				if (mutexes[index].handle)
				{
					result = &mutexes[index];
				}
				else
				{
					error(_error_silent, "failed to create mutex");
				}

				break;
			}
		}

		success = release_mutex_internal(internal_mutex);
		match_assert(THIS_FILE, 282, success);
	}
	else
	{
		error(_error_silent, "failed to lock internal mutex");
	}

	return result;
}

unsigned char take_mutex(mutex *mutex, unsigned char block)
{
	unsigned char success = FALSE;
	unsigned long milliseconds_to_wait = block ? INFINITE : 1;

	match_assert(THIS_FILE, 299, mutex_reference_valid(mutex));

	switch (WaitForSingleObject(mutex->handle, milliseconds_to_wait))
	{
	case WAIT_OBJECT_0:
	case WAIT_ABANDONED:
		success = TRUE;
		break;
	default:
		success = FALSE;
		break;
	}

	return success;
}

void release_mutex(mutex *mutex)
{
	unsigned char success;

	match_assert(THIS_FILE, 321, mutex_reference_valid(mutex));
	success = release_mutex_internal(mutex->handle);
	match_assert(THIS_FILE, 323, success);
}

void dispose_mutex(mutex *mutex)
{
	unsigned char success;

	match_assert(THIS_FILE, 333, mutex_reference_valid(mutex));

	if (!CloseHandle(mutex->handle))
	{
		error(_error_silent, "failed to dispose mutex, leaking");
	}

	success = take_internal_mutex();
	match_assert(THIS_FILE, 341, success);
	csmemset(mutex, 0, sizeof(*mutex));
	success = release_mutex_internal(internal_mutex);
	match_assert(THIS_FILE, 344, success);
}

void begin_critical_section(void)
{
	if (!take_internal_mutex())
	{
		match_assert(THIS_FILE, 355, !"failed to take internal mutex");
	}

	match_assert(THIS_FILE, 357, !inside_critical_section);
	inside_critical_section = true;
}

void end_critical_section(void)
{
	match_assert(THIS_FILE, 366, inside_critical_section);
	inside_critical_section = false;

	if (!release_mutex_internal(internal_mutex))
	{
		match_assert(THIS_FILE, 370, !"failed to release internal mutex");
	}
}

void process_pause(unsigned long milliseconds)
{
	Sleep(milliseconds);
}

/* ---------- private code */

static unsigned char take_internal_mutex(void)
{
	unsigned char success = FALSE;

	if (!internal_mutex)
	{
		internal_mutex = CreateMutex(NULL, FALSE, "internal mutex");
	}

	if (!internal_mutex)
	{
		error(_error_silent, "failed to create internal mutex");
	}
	else
	{
		switch (WaitForSingleObject(internal_mutex, INFINITE))
		{
		case WAIT_OBJECT_0:
		case WAIT_ABANDONED:
			success = TRUE;
			break;
		default:
			success = FALSE;
			break;
		}
	}

	return success;
}

static unsigned char release_mutex_internal(HANDLE handle)
{
	unsigned char success = (unsigned char)ReleaseMutex(handle);

	return success;
}

static unsigned int __stdcall win32_thread_function_wrapper(void *parameter)
{
	thread *caller_data = (thread *)parameter;

	match_assert(THIS_FILE, 434, caller_data != NULL);
	match_assert(THIS_FILE, 435, caller_data->function != NULL);

	caller_data->result = caller_data->function(caller_data->function_input);
	_endthreadex(0);

	return 0;
}

static unsigned char thread_reference_valid(thread *thread_reference)
{
	unsigned char valid = FALSE;

	if (thread_reference)
	{
		short index;

		for (index = 0; index < MAXIMUM_THREADS; index++)
		{
			if (thread_reference == &threads[index])
			{
				valid = TRUE;
				break;
			}
		}
	}

	return valid;
}

static unsigned char mutex_reference_valid(mutex *mutex_reference)
{
	unsigned char valid = FALSE;

	if (mutex_reference)
	{
		short index;

		for (index = 0; index < MAXIMUM_MUTEXES; index++)
		{
			if (mutex_reference == &mutexes[index])
			{
				valid = TRUE;
				break;
			}
		}
	}

	return valid;
}
