/* ---------- headers */

#include "cseries/async_io.h"
#include "files/dvd.h"
#include "cseries/async_helpers.h"
#include "cseries/profile.h"

/* ---------- globals */

static SDL_Thread *worker;
static SDL_Mutex *queue_mutex;
static SDL_Condition *completed;
static bool stopping;

/* ---------- private code */

static void SwitchToThread(void)
{
	SDL_Delay(0);
}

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

/* sep27 owns insertion order, priorities, task IDs, free list and categories. */
#include "async_queue.inc"

static_assert(sizeof(s_async_task) == 40);
static_assert(sizeof(s_async_queue_element) == 64);

#ifdef OPENH2_TEST_ASYNC
void async_io_observe(e_async_completion result, long id);
#endif

static int SDLCALL async_io_worker(void *)
{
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
			if (element->done)
				*element->done = true;
			work_list_remove(element);
			free_list_add(element);
			SDL_BroadcastCondition(completed);
		}
		SDL_UnlockMutex(queue_mutex);
	}
}

/* ---------- public code */

bool async_io_start(void)
{
	if (worker)
		return SDL_SetError("Async file worker already running");
	if (!dvd_file_count())
		return SDL_SetError("Mount the DVD before starting file I/O");

	stopping = false;
	queue_mutex = SDL_CreateMutex();
	completed = SDL_CreateCondition();
	async_globals.free_list_mutex.handle = queue_mutex;
	async_globals.work_list_mutex.handle = queue_mutex;
	async_globals.work_semaphore.handle = SDL_CreateSemaphore(0);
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
	if (queue_mutex && completed && async_globals.work_semaphore.handle)
		worker = SDL_CreateThread(async_io_worker, "async_io", NULL);
	if (worker)
		return true;

	async_io_stop();
	return false;
}

void async_io_wait(bool volatile const *done)
{
	SDL_LockMutex(queue_mutex);
	while (!*done)
		SDL_WaitCondition(completed, queue_mutex);
	SDL_UnlockMutex(queue_mutex);
}

void async_io_stop(void)
{
	if (worker)
	{
		SDL_LockMutex(queue_mutex);
		stopping = true;
		SDL_UnlockMutex(queue_mutex);
		SDL_SignalSemaphore((SDL_Semaphore *)async_globals.work_semaphore.handle);
		SDL_WaitThread(worker, NULL);
		worker = NULL;
	}

	SDL_DestroySemaphore((SDL_Semaphore *)async_globals.work_semaphore.handle);
	/* Preserve the ID generation across restarts, never task pointers. */
	long global_id = async_globals.global_id;
	csmemset(&async_globals, 0, sizeof(async_globals));
	async_globals.global_id = global_id;
	SDL_DestroyCondition(completed);
	completed = NULL;
	SDL_DestroyMutex(queue_mutex);
	queue_mutex = NULL;
}
