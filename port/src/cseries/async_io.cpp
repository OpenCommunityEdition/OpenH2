/* ---------- headers */

#include "files/dvd.h"
#include "cseries/async_helpers.h"
#include "cseries/profile.h"
#include "tag_files/string_ids.h"
#include "sound/sound_manager.h"
#include "xbox/async.h"

#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

/* ---------- globals */

static SDL_Thread *worker;
static SDL_Mutex *queue_mutex;
static SDL_Condition *completed;
static bool stopping;

/* ---------- private code */

#ifndef _WIN32
static void SwitchToThread(void)
{
	SDL_Delay(0);
}
#endif

void mutex_take(s_mutex_handle mutex)
{
	SDL_LockMutex((SDL_Mutex *)mutex.handle);
}

void mutex_release(s_mutex_handle mutex)
{
	SDL_UnlockMutex((SDL_Mutex *)mutex.handle);
}

long semaphore_release(s_semaphore_handle semaphore)
{
	SDL_Semaphore *work = (SDL_Semaphore *)semaphore.handle;
	long previous = SDL_GetSemaphoreValue(work);
	SDL_SignalSemaphore(work);
	return previous;
}

/* The selected Xbox source owns insertion order, priorities, task IDs, free list and categories. */
#include "async_queue.inc"

static_assert(sizeof(s_async_task) == 40);
static_assert(sizeof(s_async_queue_element) == 64);

#ifdef OPENH2_TEST_ASYNC
void async_io_observe(e_async_completion result, long id);
#endif

static int SDLCALL async_io_worker(void *)
{
#ifdef _WIN32
	/* SDL's high priority selects THREAD_PRIORITY_HIGHEST on Windows.
	   TU and Shipping request the step immediately above normal. */
	if (!SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL))
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Async thread priority: Windows error %lu", GetLastError());
#else
	if (!SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH))
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Async thread priority: %s", SDL_GetError());
#endif
	for (;;)
	{
		SDL_WaitSemaphore((SDL_Semaphore *)async_globals.work_semaphore.handle);
		SDL_LockMutex(queue_mutex);
		s_async_queue_element *element = async_globals.work_list;
		if (stopping && !element)
		{
			SDL_UnlockMutex(queue_mutex);
			return 0;
		}

		/* Keep the entry visible to category drains and the priority
		   comparator. Only publish a changed offset between callbacks. */
		s_async_task work = element->work;
		SDL_UnlockMutex(queue_mutex);

		e_async_completion result;
		{
			c_dvd_lock lock;
			result = element->callback(&work);
		}
#ifdef OPENH2_TEST_ASYNC
		async_io_observe(result, element->id);
#endif
		SDL_LockMutex(queue_mutex);
		g_async_statistics.work_callbacks++;
		if (result == _async_completion_retry)
		{
			element->work = work;
			SDL_SignalSemaphore((SDL_Semaphore *)async_globals.work_semaphore.handle);
		}
		else
		{
			g_async_statistics.work_retired++;
			/* Cache callbacks can poll the flag without waiting on the condition. */
			if (element->done)
				__atomic_store_n(element->done, true, __ATOMIC_RELEASE);
			work_list_remove(element);
			free_list_add(element);
			SDL_BroadcastCondition(completed);
		}
		SDL_UnlockMutex(queue_mutex);
	}
}

/* ---------- public code */

void async_initialize(void)
{
	if (worker)
		throw std::logic_error("Async file worker already running");
	if (!dvd_file_count())
		throw std::runtime_error("Mount the DVD before starting file I/O");

	stopping = false;
	queue_mutex = SDL_CreateMutex();
	completed = queue_mutex ? SDL_CreateCondition() : NULL;
	async_globals.free_list_mutex.handle = queue_mutex;
	async_globals.work_list_mutex.handle = queue_mutex;
	async_globals.work_semaphore.handle = completed ? SDL_CreateSemaphore(0) : NULL;
	csmemset((void *)&g_async_statistics, 0, sizeof(g_async_statistics));
	for (long i = 0; i < k_async_category_count; i++)
		g_async_statistics_current_categories[i] = 0;
	for (long i = k_async_queue_element_count - 1; i >= 0; i--)
	{
		s_async_queue_element *element = &async_globals.free_list_blocks[i];
		element->id = NONE;
		element->next = async_globals.free_list;
		async_globals.free_list = element;
	}
	async_task_buffer_initialize();
	if (async_globals.work_semaphore.handle)
		worker = SDL_CreateThread(async_io_worker, "async_io", NULL);
	if (!worker)
	{
		/* Cleanup may replace SDL's thread-local error. */
		std::runtime_error failure(SDL_GetError());
		async_dispose();
		throw failure;
	}
}

void async_wait_for_category(e_async_category category)
{
	/* A returning halt already joined the worker. During normal shutdown
	   keep the queue locked between the category check and the wait. */
	if (!worker)
		return;
	SDL_LockMutex(queue_mutex);
	while (async_category_in_queue(category))
		SDL_WaitCondition(completed, queue_mutex);
	SDL_UnlockMutex(queue_mutex);
}

void async_yield_until_done_attributed(bool volatile *done, bool idle_sound, e_yield_reason)
{
	SDL_LockMutex(queue_mutex);
	while (!*done)
	{
		if (idle_sound)
		{
			/* Sound can queue work. Release the lock before calling it
			   and keep the caller's completion storage alive. */
			SDL_UnlockMutex(queue_mutex);
			SwitchToThread();
			sound_idle();
			SDL_LockMutex(queue_mutex);
		}
		else
			SDL_WaitCondition(completed, queue_mutex);
	}
	SDL_UnlockMutex(queue_mutex);
}

void async_yield_until_done(bool volatile *done, bool idle_sound)
{
	async_yield_until_done_attributed(done, idle_sound, _yield_for_unknown);
}

void async_dispose(void)
{
	if (worker)
	{
		SDL_LockMutex(queue_mutex);
		stopping = true;
		SDL_UnlockMutex(queue_mutex);
		SDL_SignalSemaphore((SDL_Semaphore *)async_globals.work_semaphore.handle);
		SDL_WaitThread(worker, NULL);
		worker = NULL;

		/* The original disposer is empty. Detach the caller's buffer
		   after the last callback and before its storage can be freed. */
		async_release_buffer();
		async_reset_buffer();
	}

	/* The shell can halt before SDL selects a semaphore implementation. */
	if (async_globals.work_semaphore.handle)
		SDL_DestroySemaphore((SDL_Semaphore *)async_globals.work_semaphore.handle);
	/* Preserve the ID generation across restarts, never task pointers. */
	long global_id = async_globals.global_id;
	csmemset(&async_globals, 0, sizeof(async_globals));
	async_globals.global_id = global_id;
	SDL_DestroyCondition(completed);
	completed = NULL;
	SDL_DestroyMutex(queue_mutex);
	queue_mutex = NULL;
	async_task_buffer_dispose();
}
