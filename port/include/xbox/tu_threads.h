#ifndef OPENH2_TU_THREADS_H
#define OPENH2_TU_THREADS_H
#pragma once

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include "xbox/tu_system.h"

/* ---------- constants */

/* The TU thread unit only creates unnamed objects with default attributes. */
typedef int BOOL;
typedef unsigned long (__attribute__((stdcall)) *thread_start_proc)(void *);

enum : unsigned long
{
	WAIT_OBJECT_0 = 0,
	WAIT_ABANDONED = 128,
	WAIT_TIMEOUT = 258,
	INFINITE = 0xFFFFFFFFUL
};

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

/* ---------- prototypes */

inline auto const GetCurrentThreadId = system_thread_id;
inline auto const Sleep = system_sleep;
bool SwitchToThread(void);
void *CreateThread(void *, unsigned long stack_size, thread_start_proc start, void *parameter, unsigned long, void *);
void SetThreadPriority(void *handle, int priority);
void *CreateMutex(void *, BOOL owned, void *);
BOOL ReleaseMutex(void *handle);
void *CreateEvent(void *, BOOL manual, BOOL initial, void *);
BOOL SetEvent(void *handle);
BOOL ResetEvent(void *handle);
void *CreateSemaphore(void *, long initial, long maximum, void *);
BOOL ReleaseSemaphore(void *handle, long count, long *previous);
unsigned long WaitForSingleObject(void *handle, unsigned long timeout);
BOOL CloseHandle(void *handle);
#endif

#endif
