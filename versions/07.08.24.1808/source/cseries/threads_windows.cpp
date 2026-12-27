/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/threads.h"
#include "math/real_math.h"

#include "cseries/system_headers.h"

/* ---------- macros */

#define THIS_FILE "..\\cseries\\threads_windows.cpp"

/* ---------- globals */

s_thread_handle const k_invalid_thread_handle = { NULL };
s_mutex_handle const k_invalid_mutex_handle = { NULL };
s_event_handle const k_invalid_event_handle = { NULL };

static unsigned long g_main_thread_id = GetCurrentThreadId();

/* ---------- prototypes */

static bool wait_for_single_object_internal(void *handle, unsigned long timeout_in_milliseconds);

/* ---------- code */

bool is_main_thread(void)
{
	bool main_thread = GetCurrentThreadId() == g_main_thread_id;

	return main_thread;
}

s_mutex_handle mutex_create(void)
{
	s_mutex_handle result;

	result.handle = new CRITICAL_SECTION;
	InitializeCriticalSection((CRITICAL_SECTION *)result.handle);

	return result;
}

void mutex_dispose(s_mutex_handle mutex)
{
	DeleteCriticalSection((CRITICAL_SECTION *)mutex.handle);
	delete (CRITICAL_SECTION *)mutex.handle;
}

void mutex_take(s_mutex_handle mutex)
{
	EnterCriticalSection((CRITICAL_SECTION *)mutex.handle);
}

void mutex_release(s_mutex_handle mutex)
{
	LeaveCriticalSection((CRITICAL_SECTION *)mutex.handle);
}

bool mutex_valid(s_mutex_handle mutex)
{
	bool valid = mutex.handle != NULL;

	return valid;
}

c_mutex_lock::c_mutex_lock(s_mutex_handle mutex)
{
	m_mutex = mutex;
	mutex_take(m_mutex);
}

c_mutex_lock::~c_mutex_lock()
{
	mutex_release(m_mutex);
}

s_thread_handle thread_create(unsigned long stack_size, unsigned long (__stdcall *start_address)(void *), void *parameter)
{
	s_thread_handle result;

	result.handle = CreateThread(NULL, stack_size, start_address, parameter, 0, NULL);

	return result;
}

void thread_dispose(s_thread_handle thread)
{
	CloseHandle(thread.handle);
}

void thread_set_priority(s_thread_handle thread, e_thread_priority priority)
{
	int windows_priority = THREAD_PRIORITY_NORMAL;

	switch (priority)
	{
	case _thread_priority_idle:
		windows_priority = THREAD_PRIORITY_IDLE;
		break;
	case _thread_priority_lowest:
		windows_priority = THREAD_PRIORITY_LOWEST;
		break;
	case _thread_priority_below_normal:
		windows_priority = THREAD_PRIORITY_BELOW_NORMAL;
		break;
	case _thread_priority_normal:
		windows_priority = THREAD_PRIORITY_NORMAL;
		break;
	case _thread_priority_above_normal:
		windows_priority = THREAD_PRIORITY_ABOVE_NORMAL;
		break;
	case _thread_priority_highest:
		windows_priority = THREAD_PRIORITY_HIGHEST;
		break;
	case _thread_priority_time_critical:
		windows_priority = THREAD_PRIORITY_TIME_CRITICAL;
		break;
	default:
		match_unreachable(THIS_FILE, 167);
		break;
	}

	SetThreadPriority(thread.handle, windows_priority);
}

bool thread_valid(s_thread_handle thread)
{
	bool valid = thread.handle != NULL;

	return valid;
}

void threads_initialize(void)
{
}

void threads_dispose(void)
{
}

bool switch_to_thread(void)
{
	bool result = false;

	if (SwitchToThread())
	{
		result = true;
	}

	return result;
}

void sleep(unsigned long sleep_time_in_milliseconds)
{
	Sleep(sleep_time_in_milliseconds);
}

s_event_handle event_create(void)
{
	s_event_handle handle;

	handle.handle = CreateEventW(NULL, TRUE, FALSE, NULL);

	return handle;
}

void event_wait(s_event_handle event)
{
	bool success = false;

	success = wait_for_single_object_internal(event.handle, INFINITE);

	match_assert(THIS_FILE, 236, success);
}

static bool wait_for_single_object_internal(void *handle, unsigned long timeout_in_milliseconds)
{
	unsigned long result = WaitForSingleObject(handle, timeout_in_milliseconds);
	bool success = false;

	switch (result)
	{
	case WAIT_TIMEOUT:
		success = false;
		break;
	case WAIT_ABANDONED:
		match_vassert(THIS_FILE, 58, false, "some thread terminated before releasing a sychronization primative");
		success = true;
		break;
	case WAIT_OBJECT_0:
		success = true;
		break;
	default:
		match_unreachable(THIS_FILE, 65);
		break;
	}

	match_assert(THIS_FILE, 69, (success) || (timeout_in_milliseconds != INFINITE));

	return success;
}

bool event_wait_timeout(s_event_handle event, unsigned long timeout_in_milliseconds)
{
	bool success = wait_for_single_object_internal(event.handle, timeout_in_milliseconds);

	return success;
}

void event_set(s_event_handle event)
{
	BOOL success = FALSE;

	success = SetEvent(event.handle);

	match_assert(THIS_FILE, 255, success);
}

void event_reset(s_event_handle event)
{
	BOOL success = FALSE;

	success = ResetEvent(event.handle);

	match_assert(THIS_FILE, 265, success);
}

void event_dispose(s_event_handle event)
{
	BOOL success = FALSE;

	success = CloseHandle(event.handle);

	match_assert(THIS_FILE, 275, success);
}

bool event_valid(s_event_handle event)
{
	bool valid = event.handle != NULL;

	return valid;
}

s_semaphore_handle semaphore_create(unsigned long maximum_count)
{
	s_semaphore_handle handle;

	handle.handle = CreateSemaphoreW(NULL, 0, maximum_count, NULL);

	return handle;
}

void semaphore_dispose(s_semaphore_handle semaphore)
{
	CloseHandle(semaphore.handle);
}

long semaphore_release(s_semaphore_handle semaphore)
{
	long previous_count = 0;
	BOOL result_code = ReleaseSemaphore(semaphore.handle, 1, &previous_count);

	match_assert(THIS_FILE, 319, result_code);

	return previous_count;
}

void semaphore_take(s_semaphore_handle semaphore)
{
	wait_for_single_object_internal(semaphore.handle, INFINITE);
}

bool semaphore_valid(s_semaphore_handle semaphore)
{
	bool valid = semaphore.handle != NULL;

	return valid;
}
