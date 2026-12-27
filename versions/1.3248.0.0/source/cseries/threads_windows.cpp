#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/cseries.h"
#include "cseries/threads.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\threads_windows.cpp"
#define match_unreachable(file, line) match_vassert(file, line, false, "unreachable")

typedef int BOOL;
#define TRUE 1
#define FALSE 0
#define INFINITE 0xFFFFFFFFUL
#define WAIT_OBJECT_0 0
#define WAIT_ABANDONED 0x80
#define WAIT_TIMEOUT 258
#define SEMAPHORE_ALL_ACCESS 0x1F0003

enum
{
	THREAD_PRIORITY_IDLE = -15,
	THREAD_PRIORITY_LOWEST = -2,
	THREAD_PRIORITY_BELOW_NORMAL = -1,
	THREAD_PRIORITY_NORMAL = 0,
	THREAD_PRIORITY_ABOVE_NORMAL = 1,
	THREAD_PRIORITY_HIGHEST = 2,
	THREAD_PRIORITY_TIME_CRITICAL = 15
};

struct CRITICAL_SECTION
{
	void *DebugInfo;
	long LockCount;
	long RecursionCount;
	void *OwningThread;
	void *LockSemaphore;
	size_t SpinCount;
};

extern "C"
{
	__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId();
	__declspec(dllimport) void __stdcall InitializeCriticalSection(CRITICAL_SECTION *);
	__declspec(dllimport) void __stdcall DeleteCriticalSection(CRITICAL_SECTION *);
	__declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *);
	__declspec(dllimport) void __stdcall LeaveCriticalSection(CRITICAL_SECTION *);
	__declspec(dllimport) BOOL __stdcall TryEnterCriticalSection(CRITICAL_SECTION *);
	__declspec(dllimport) void *__stdcall CreateThread(void *, size_t, unsigned long (__stdcall *)(void *), void *, unsigned long, unsigned long *);
	__declspec(dllimport) BOOL __stdcall CloseHandle(void *);
	__declspec(dllimport) BOOL __stdcall SetThreadPriority(void *, int);
	__declspec(dllimport) size_t __stdcall SetThreadAffinityMask(void *, size_t);
	__declspec(dllimport) BOOL __stdcall SwitchToThread();
	__declspec(dllimport) void __stdcall Sleep(unsigned long);
	__declspec(dllimport) void *__stdcall CreateEventW(void *, BOOL, BOOL, wchar_t const *);
	__declspec(dllimport) BOOL __stdcall SetEvent(void *);
	__declspec(dllimport) BOOL __stdcall ResetEvent(void *);
	__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *, unsigned long);
	__declspec(dllimport) unsigned long __stdcall WaitForSingleObjectEx(void *, unsigned long, BOOL);
	__declspec(dllimport) void *__stdcall CreateSemaphoreExW(void *, long, long, wchar_t const *, unsigned long, unsigned long);
	__declspec(dllimport) BOOL __stdcall ReleaseSemaphore(void *, long, long *);
}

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
		match_unreachable(THIS_FILE, 191);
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

	match_assert(THIS_FILE, 269, success);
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
		match_vassert(THIS_FILE, 70, false, "some thread terminated before releasing a sychronization primative");
		success = true;
		break;
	case WAIT_OBJECT_0:
		success = true;
		break;
	default:
		match_unreachable(THIS_FILE, 77);
		break;
	}

	match_assert(THIS_FILE, 81, (success) || (timeout_in_milliseconds != INFINITE));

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

	match_assert(THIS_FILE, 288, success);
}

void event_reset(s_event_handle event)
{
	BOOL success = FALSE;

	success = ResetEvent(event.handle);

	match_assert(THIS_FILE, 298, success);
}

void event_dispose(s_event_handle event)
{
	BOOL success = FALSE;

	success = CloseHandle(event.handle);

	match_assert(THIS_FILE, 308, success);
}

bool event_valid(s_event_handle event)
{
	bool valid = event.handle != NULL;

	return valid;
}

s_semaphore_handle semaphore_create(unsigned long maximum_count)
{
	s_semaphore_handle handle;

	handle.handle = CreateSemaphoreExW(NULL, 0, maximum_count, NULL, 0, SEMAPHORE_ALL_ACCESS);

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

	match_assert(THIS_FILE, 354, result_code);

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

c_main_thread::c_main_thread()
{
	g_main_thread_id = GetCurrentThreadId();
}

c_main_thread::~c_main_thread()
{
	g_main_thread_id = 0;
}

bool mutex_try_take(s_mutex_handle mutex)
{
	return TryEnterCriticalSection((CRITICAL_SECTION *)mutex.handle) != FALSE;
}

bool semaphore_try_take(s_semaphore_handle semaphore)
{
	return WaitForSingleObjectEx(semaphore.handle, 0, FALSE) == WAIT_OBJECT_0;
}

void thread_join(s_thread_handle thread)
{
	WaitForSingleObject(thread.handle, INFINITE);
}

void thread_set_affinity(s_thread_handle thread, unsigned long mask)
{
	SetThreadAffinityMask(thread.handle, mask);
}
