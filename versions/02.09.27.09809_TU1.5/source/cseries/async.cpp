/* ---------- headers */

#ifdef OPENH2_NATIVE
/* port: use the desktop thread handles and keep seek and transfer together. */
#include "xbox/tu_threads.h"
#include "files/dvd.h"
#include <mutex>
#include <stdexcept>
#else
#include <xtl.h>
#endif

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "cseries/profile.h"
#include "cseries/threads.h"
#include "game/game.h"
#include "game/game_time.h"
#include "main/console.h"
#include "math/color_math.h"
#include "sound/sound_manager.h"

#include <stdio.h>

/* ---------- constants */

#define CYCLES_PER_MILLISECOND 733333.333

enum
{
	k_async_queue_element_count = 150,
	k_async_history_count = 128,
	k_async_task_time_history_count = 32,
	k_async_task_timing_count = 256,
	k_async_task_id_index_bits = 8,
	k_async_task_id_index_mask = MASK(k_async_task_id_index_bits),
	k_async_thread_stack_size = 0x4000,
	k_async_status_line_count = 10
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\cseries\\async.cpp"

/* ---------- types */

struct s_async_queue_element
{
	e_async_priority priority;
	long id;
	s_async_task work;
	e_async_category category;
	e_async_completion (*callback)(s_async_task *);
	bool volatile *done;
	s_async_queue_element *next;
};

struct s_async_globals
{
	s_mutex_handle free_list_mutex;
	s_mutex_handle work_list_mutex;
	s_semaphore_handle work_semaphore;
	long global_id;
	s_async_queue_element free_list_blocks[k_async_queue_element_count];
	s_async_queue_element *free_list;
	s_async_queue_element *work_list;
	long cached_tasks_in_queue;
};

struct s_async_history_globals
{
	c_static_array<s_async_queue_element, k_async_history_count> history;
	c_static_array<unsigned long, k_async_history_count> history_times;
	long history_index;
};

struct async_task_times
{
	unsigned __int64 cycle_count;
};

/* ---------- prototypes */

static void work_list_lock_internal(long line);
static void work_list_unlock(void);
static s_async_queue_element *free_list_get_and_remove(void);
static void free_list_lock_internal(long line);
static void free_list_unlock(void);
static long work_list_add(s_async_queue_element *element);
static void work_list_add_internal_assumes_locked_does_not_set_id_does_not_resume(s_async_queue_element *element);
static unsigned long __stdcall async_main(void *parameter);
static void async_work_function(void);
static void update_priority_timings(long priority, long index);
static void free_list_add(s_async_queue_element *element);
static void work_list_remove(s_async_queue_element *element);
static void work_list_remove_internal_assumes_locked_does_not_clear_id_does_not_suspend(s_async_queue_element *element);
static s_async_queue_element *work_list_get(void);
static void async_record_history(s_async_queue_element *element);

/* ---------- globals */

/* Only variables with an initializer stay in this order in memory. */

s_async_statistics g_cached_statistics = {};
s_thread_handle async_thread = {};
static s_async_statistics volatile g_async_statistics = {};
static s_async_priority_statistics volatile g_async_priority_statistics = {};
long task_ms_time_history[k_async_priorities_count][k_async_task_time_history_count] = {};
s_async_globals async_globals = {};
c_static_array<long, k_async_category_count> g_async_statistics_cached_categories;
c_static_array<long, k_async_category_count> g_async_statistics_current_categories;
s_async_history_globals async_history_globals = {};
#ifdef OPENH2_NATIVE
/* port: finish submission before shutdown takes the queue away. */
static std::mutex async_submit_mutex;
static bool async_stopping = true;
static_assert(sizeof(s_async_queue_element) == 64);
#endif
static bool async_thread_has_crashed = false;
bool g_async_display_statistics = false;
bool g_async_record_statistics = false;
bool g_async_display_timings = false;
long task_time_history_next_index[k_async_priorities_count] = {};
async_task_times task_timings[k_async_task_timing_count] = {};
s_async_queue_element *current_thread = NULL;
s_status_line g_async_status_lines[k_async_status_line_count];
s_status_line async_task_timing_lines[k_async_priorities_count];
s_status_line g_async_category_status_lines[k_async_category_count];

static char const *k_async_task_priority_names[k_async_priorities_count] =
{
	"background loading",
	"predicted",
	"important non blocking",
	"blocking below sound",
	"sound",
	"very important non blocking",
	"blocking generic",
	"blocking render",
	"blocking animation"
};

/* ---------- code */

void async_initialize(void)
{
#ifdef OPENH2_NATIVE
	/* port: the console keeps its status line list across shell restarts. */
	if (thread_valid(async_thread))
		throw std::logic_error("Async worker already running");
	if (!g_async_status_lines[0].in_use)
	{
#endif
	status_lines_initialize(g_async_status_lines, &g_async_display_statistics, NUMBEROF(g_async_status_lines));
	status_lines_initialize(g_async_category_status_lines, &g_async_display_statistics, NUMBEROF(g_async_category_status_lines));
#ifndef OPENH2_NATIVE
	csmemset((void *)&g_async_statistics, 0, sizeof(g_async_statistics));
#endif

	status_lines_initialize(async_task_timing_lines, &g_async_display_timings, NUMBEROF(async_task_timing_lines));
#ifdef OPENH2_NATIVE
	}
	/* port: reset the counters even when the lines are already registered. */
	csmemset((void *)&g_async_statistics, 0, sizeof(g_async_statistics));
	csmemset((void *)&g_async_priority_statistics, 0, sizeof(g_async_priority_statistics));
	csmemset(task_time_history_next_index, 0, sizeof(task_time_history_next_index));
	g_cached_statistics = {};
#endif
	csmemset(task_ms_time_history, NONE, sizeof(task_ms_time_history));

	for (e_async_category category = _async_category_none; category < k_async_category_count; category++)
	{
		g_async_statistics_current_categories[category] = 0;
		g_async_statistics_cached_categories[category] = 0;
	}

	csmemset(async_globals.free_list_blocks, 0, sizeof(async_globals.free_list_blocks));
	for (long itr = 0; itr < k_async_queue_element_count; itr++)
	{
		async_globals.free_list_blocks[itr].next = &async_globals.free_list_blocks[itr] + 1;
		async_globals.free_list_blocks[itr].id = NONE;
	}
	async_globals.free_list_blocks[k_async_queue_element_count - 1].next = NULL;
	async_globals.free_list = async_globals.free_list_blocks;
	async_globals.work_list = NULL;

	async_globals.free_list_mutex = mutex_create();
#ifdef OPENH2_NATIVE
	/* port: unwind partial startup even when assertions are disabled. */
	auto require_handle = [](void *handle)
	{
		if (!handle)
		{
			async_dispose();
			throw std::runtime_error("Failed to start async worker");
		}
	};
	require_handle(async_globals.free_list_mutex.handle);
#endif
	match_assert(THIS_FILE, 476, mutex_valid(async_globals.free_list_mutex));

	async_globals.work_list_mutex = mutex_create();
#ifdef OPENH2_NATIVE
	/* port: stop startup before using a failed handle. */
	require_handle(async_globals.work_list_mutex.handle);
#endif
	match_assert(THIS_FILE, 479, mutex_valid(async_globals.work_list_mutex));

	async_globals.work_semaphore = semaphore_create(k_async_queue_element_count);
#ifdef OPENH2_NATIVE
	/* port: stop startup before using a failed handle. */
	require_handle(async_globals.work_semaphore.handle);
#endif
	match_assert(THIS_FILE, 482, semaphore_valid(async_globals.work_semaphore));

	async_task_buffer_initialize();

	async_thread = thread_create(k_async_thread_stack_size, async_main, NULL);
#ifdef OPENH2_NATIVE
	/* port: stop startup before using a failed handle. */
	require_handle(async_thread.handle);
#endif
	match_assert(THIS_FILE, 489, thread_valid(async_thread));
	thread_set_priority(async_thread, _thread_priority_above_normal);
#ifdef OPENH2_NATIVE
	/* port: accept requests only after the worker and both lists are ready. */
	std::lock_guard<std::mutex> submit(async_submit_mutex);
	async_stopping = false;
#endif
}

bool async_usable(void)
{
	bool usable = !async_thread_has_crashed;

	return usable;
}

void async_dispose(void)
{
#ifdef OPENH2_NATIVE
	/* port: a close alone leaves a desktop thread running. Drain retries before freeing its buffer. */
	if (thread_valid(async_thread))
	{
		{
			std::lock_guard<std::mutex> submit(async_submit_mutex);
			c_mutex_lock lock(async_globals.work_list_mutex);
			async_stopping = true;
			if (!async_globals.work_list)
				semaphore_release(async_globals.work_semaphore);
		}
		if (WaitForSingleObject(async_thread.handle, INFINITE) != WAIT_OBJECT_0)
			abort();
		thread_dispose(async_thread);
		async_thread = k_invalid_thread_handle;
		async_release_buffer();
		async_reset_buffer();
	}
	if (semaphore_valid(async_globals.work_semaphore))
		semaphore_dispose(async_globals.work_semaphore);
	if (mutex_valid(async_globals.work_list_mutex))
		mutex_dispose(async_globals.work_list_mutex);
	if (mutex_valid(async_globals.free_list_mutex))
		mutex_dispose(async_globals.free_list_mutex);

	long global_id = async_globals.global_id;
	async_globals = {};
	async_globals.global_id = global_id;
	async_history_globals = {};
#else
	thread_dispose(async_thread);
	semaphore_dispose(async_globals.work_semaphore);
	mutex_dispose(async_globals.work_list_mutex);
	mutex_dispose(async_globals.free_list_mutex);
#endif
	async_task_buffer_dispose();
}

void async_idle(void)
{
	c_profile_attribute_scoped attribute(_profile_system_frame, _profile_frame_subsystem_io);
	static profile_section profile_section_async_idle = { "async_idle", NONE, true };
	c_profile_section_scoped section(&profile_section_async_idle);

#ifdef OPENH2_NATIVE
	/* port: serialise the submission counters with the frame update. */
	std::lock_guard<std::mutex> submit(async_submit_mutex);
#endif
	async_globals.cached_tasks_in_queue = async_tasks_in_queue();
}

bool async_busy_hint(void)
{
#ifdef OPENH2_NATIVE
	/* port: serialise the submission counters with the frame update. */
	std::lock_guard<std::mutex> submit(async_submit_mutex);
#endif
	long const k_async_busy_threshold = 25;
	bool busy = async_globals.cached_tasks_in_queue > k_async_busy_threshold;

	return busy;
}

bool async_category_in_queue(e_async_category category)
{
	bool category_in_queue = false;

	work_list_lock_internal(548);
	for (s_async_queue_element *itr = async_globals.work_list; itr != NULL; itr = itr->next)
	{
		if (itr->category == category)
		{
			category_in_queue = true;
			break;
		}
	}
	work_list_unlock();

	return category_in_queue;
}

static void work_list_lock_internal(long line)
{
	mutex_take(async_globals.work_list_mutex);
	g_async_statistics.work_list_locks += 1;
}

static void work_list_unlock(void)
{
	mutex_release(async_globals.work_list_mutex);
}

long async_task_add(e_async_priority priority, s_async_task *task, e_async_category category, e_async_completion (*callback)(s_async_task *), bool volatile *done)
{
	static profile_section profile_section_async_task_add = { "async_task_add", NONE, true };
	c_profile_section_scoped profile_scope_async_task_add(&profile_section_async_task_add);
	s_async_queue_element *element;
	long task_id;
	__int64 start_cycle;

#ifdef OPENH2_NATIVE
	/* port: keep both lists alive through submission, including a wait for a free slot. */
	std::lock_guard<std::mutex> submit(async_submit_mutex);
	if (async_stopping)
		throw std::logic_error("Async worker unavailable");
#endif
	async_globals.cached_tasks_in_queue++;
	g_async_statistics_current_categories[category]++;

	*done = false;
	start_cycle = RDTSC();

	{
		static profile_section profile_section_async_task_add_free_list = { "async_task_add_free_list", NONE, true };
		c_profile_section_scoped profile_scope_async_task_add_free_list(&profile_section_async_task_add_free_list);

		element = free_list_get_and_remove();
	}

#ifdef OPENH2_NATIVE
	/* port: the worker must see the start time before it can retire this task. */
	c_mutex_lock lock(async_globals.work_list_mutex);
#endif
	csmemcpy(&element->work, task, sizeof(s_async_task));
	element->done = done;
	element->priority = priority;
	element->callback = callback;
	element->category = category;

	{
		static profile_section profile_section_async_task_add_work_list = { "async_task_add_work_list", NONE, true };
		c_profile_section_scoped profile_scope_async_task_add_work_list(&profile_section_async_task_add_work_list);

		task_id = work_list_add(element);
	}

	if (task_id == NONE)
	{
		task_timings[task_id & k_async_task_id_index_mask].cycle_count = RDTSC() - start_cycle;
	}
	else
	{
		task_timings[task_id & k_async_task_id_index_mask].cycle_count = start_cycle;
	}

	return task_id;
}

static s_async_queue_element *free_list_get_and_remove(void)
{
	bool stalled = false;
	s_async_queue_element *result = NULL;

	while (result == NULL)
	{
		free_list_lock_internal(249);

		if (async_globals.free_list != NULL)
		{
			match_assert(THIS_FILE, 254, async_globals.free_list->next != async_globals.free_list);

			result = async_globals.free_list;
			async_globals.free_list = result->next;

			if (async_globals.free_list != NULL)
			{
				match_assert(THIS_FILE, 261, async_globals.free_list->next != async_globals.free_list);
			}
		}

		if (result != NULL)
		{
			result->next = NULL;
		}

		free_list_unlock();

		if (result == NULL)
		{
			if (!stalled)
			{
#ifdef OPENH2_NATIVE
				/* port: the statistics snapshot holds the free list mutex. */
				c_mutex_lock lock(async_globals.free_list_mutex);
#endif
				stalled = true;
				g_async_statistics.free_list_get_stalls += 1;
			}

			SwitchToThread();
		}
	}

	return result;
}

static void free_list_lock_internal(long line)
{
	mutex_take(async_globals.free_list_mutex);
	g_async_statistics.free_list_locks += 1;
}

static void free_list_unlock(void)
{
	mutex_release(async_globals.free_list_mutex);
}

static long work_list_add(s_async_queue_element *element)
{
	work_list_lock_internal(353);
	work_list_add_internal_assumes_locked_does_not_set_id_does_not_resume(element);

	element->id = element - async_globals.free_list_blocks;
#ifdef OPENH2_NATIVE
	/* port: keep the generation in the upper 24 bits when it wraps. */
	element->id |= (unsigned long)async_globals.global_id << k_async_task_id_index_bits;
	async_globals.global_id = (async_globals.global_id + 1) & (UNSIGNED_LONG_MAX >> k_async_task_id_index_bits);
#else
	element->id |= async_globals.global_id << k_async_task_id_index_bits;
	async_globals.global_id++;
#endif
	long result = element->id;

	work_list_unlock();

	long last_semaphore_count = semaphore_release(async_globals.work_semaphore);
	g_async_statistics.last_semaphore_count = last_semaphore_count;

	return result;
}

static void work_list_add_internal_assumes_locked_does_not_set_id_does_not_resume(s_async_queue_element *element)
{
	s_compare_tasks_data compare_tasks_data;

	async_compare_tasks_start(&compare_tasks_data);

	if (async_globals.work_list == NULL)
	{
		async_globals.work_list = element;
		element->next = NULL;
	}
	else if (element->priority > async_globals.work_list->priority)
	{
		element->next = async_globals.work_list;
		async_globals.work_list = element;
	}
	else
	{
		s_async_queue_element *itr = async_globals.work_list;

		while (true)
		{
			if (itr->next == NULL)
			{
				itr->next = element;
				element->next = NULL;
				break;
			}

			if (async_compare_tasks(&compare_tasks_data, element->callback, itr->next->callback, element->priority, itr->next->priority, &element->work, &itr->next->work))
			{
				element->next = itr->next;
				itr->next = element;
				break;
			}

			match_assert(THIS_FILE, 338, itr->next != NULL);
			itr = itr->next;
		}
	}

	match_assert(THIS_FILE, 343, element->next != element);
}

long async_tasks_in_queue(void)
{
	long result = 0;

	work_list_lock_internal(625);
	for (s_async_queue_element *itr = async_globals.work_list; itr != NULL; itr = itr->next)
	{
		result++;
	}
	work_list_unlock();

	return result;
}

e_async_priority get_current_thread_priority(void)
{
	e_async_priority priority = k_async_priorities_count;

#ifdef OPENH2_NATIVE
	/* port: the worker clears the active task before recycling its slot. */
	c_mutex_lock lock(async_globals.work_list_mutex);
#endif
	if (current_thread != NULL)
	{
		priority = current_thread->priority;
	}

	return priority;
}

#ifndef OPENH2_NATIVE
/* port: the Xbox exception filter cannot handle a desktop thread fault. */
int __stdcall async_crashed(_EXCEPTION_POINTERS *exception_information)
{
	cache_exception_information(exception_information);
	async_thread_has_crashed = true;

	while (true)
	{
		SwitchToThread();
	}

	return EXCEPTION_CONTINUE_SEARCH;
}
#endif

static unsigned long __stdcall async_main(void *parameter)
{
#ifdef OPENH2_NATIVE
	/* port: never return a failed callback to a waiter as completed. */
	try
	{
		async_work_function();
	}
	catch (...)
	{
		abort();
	}
#else
	__try
	{
		async_work_function();
	}
	__except (async_crashed(GetExceptionInformation()))
	{
	}
#endif

	return 0;
}

static void async_work_function(void)
{
	while (true)
	{
		semaphore_take(async_globals.work_semaphore);

#ifdef OPENH2_NATIVE
		/* port: keep the task visible to priority changes without exposing a half-updated offset. */
		s_async_task work;
		{
			c_mutex_lock lock(async_globals.work_list_mutex);
			current_thread = work_list_get();
			if (!current_thread && async_stopping)
				return;
			async_record_history(current_thread);
			work = current_thread->work;
		}

		s_async_queue_element *element = current_thread;
		e_async_completion completion_status;
		{
			c_dvd_lock lock;
			completion_status = element->callback(&work);
		}
#ifdef OPENH2_TEST_ASYNC
		async_io_observe(completion_status, element->id);
#endif
		c_mutex_lock lock(async_globals.work_list_mutex);
		current_thread = NULL;
#else
		s_async_queue_element *element = work_list_get();
		current_thread = element;
		async_record_history(element);

		e_async_completion completion_status = element->callback(&element->work);
#endif
		g_async_statistics.work_callbacks += 1;

		if (completion_status != _async_completion_retry)
		{
			g_async_statistics.work_retired += 1;

			if (completion_status == _async_completion_done)
			{
				task_timings[element->id & k_async_task_id_index_mask].cycle_count = RDTSC() - task_timings[element->id & k_async_task_id_index_mask].cycle_count;
				update_priority_timings(element->priority, element->id & k_async_task_id_index_mask);

				if (element->done != NULL)
				{
#ifdef OPENH2_NATIVE
					/* port: publish the result to callers that poll outside the queue lock. */
					__atomic_store_n(element->done, true, __ATOMIC_RELEASE);
#else
					*element->done = true;
#endif
				}
			}

			work_list_remove(element);
			free_list_add(element);
#ifdef OPENH2_NATIVE
			/* port: a busy queue needs no extra semaphore count to exit. */
			if (async_stopping && !async_globals.work_list)
				return;
#endif
		}
		else
		{
#ifdef OPENH2_NATIVE
			/* port: resume from the completed block on the next callback. */
			element->work = work;
#endif
			long old_value = semaphore_release(async_globals.work_semaphore);
			g_async_statistics.last_semaphore_count = old_value;
		}
	}
}

static void update_priority_timings(long priority, long index)
{
	match_assert(THIS_FILE, 126, priority>=0 && priority<k_async_priorities_count);

	long ms_time = (long)(task_timings[index].cycle_count / CYCLES_PER_MILLISECOND);
	long time_index = task_time_history_next_index[priority];

	task_time_history_next_index[priority]++;
	task_time_history_next_index[priority] %= k_async_task_time_history_count;
	task_ms_time_history[priority][time_index] = ms_time;

	long min_ms_time = LONG_MAX;
	long max_ms_time = 0;
	long total_ms_time = 0;

	for (time_index = 0; time_index < k_async_task_time_history_count && task_ms_time_history[priority][time_index] != NONE; time_index++)
	{
		min_ms_time = MIN(task_ms_time_history[priority][time_index], min_ms_time);
		max_ms_time = MAX(task_ms_time_history[priority][time_index], max_ms_time);
		total_ms_time += task_ms_time_history[priority][time_index];
	}

	if (time_index != 0)
	{
		s_async_priority_level_statistics volatile *priority_stats = &g_async_priority_statistics.priority_level_stats[priority];

		priority_stats->average_completion_ms = total_ms_time / time_index;
		priority_stats->maximum_completion_ms = max_ms_time;
		priority_stats->minimum_completion_ms = min_ms_time;
	}
}

static void free_list_add(s_async_queue_element *element)
{
	free_list_lock_internal(227);

	element->next = async_globals.free_list;
	async_globals.free_list = element;
	match_assert(THIS_FILE, 233, async_globals.free_list->next != async_globals.free_list);

	free_list_unlock();
}

static void work_list_remove(s_async_queue_element *element)
{
	work_list_lock_internal(411);
	work_list_remove_internal_assumes_locked_does_not_clear_id_does_not_suspend(element);
	element->id = NONE;
	work_list_unlock();
}

static void work_list_remove_internal_assumes_locked_does_not_clear_id_does_not_suspend(s_async_queue_element *element)
{
	match_assert(THIS_FILE, 382, async_globals.work_list != NULL);

	if (async_globals.work_list == element)
	{
		async_globals.work_list = element->next;
	}
	else
	{
		s_async_queue_element *itr = async_globals.work_list;

		while (true)
		{
			if (itr->next == element)
			{
				itr->next = element->next;
				break;
			}

			itr = itr->next;
		}
	}
}

static s_async_queue_element *work_list_get(void)
{
	work_list_lock_internal(426);
	s_async_queue_element *result = async_globals.work_list;
	work_list_unlock();

	return result;
}

static void async_record_history(s_async_queue_element *element)
{
	async_history_globals.history_index = (async_history_globals.history_index + 1) % async_history_globals.history.get_count();
	async_history_globals.history[async_history_globals.history_index] = *element;
	async_history_globals.history_times[async_history_globals.history_index] = system_milliseconds();
}

bool async_task_change_priority(long id, e_async_priority new_priority)
{
	bool success = false;
	s_async_queue_element *task = NULL;

#ifdef OPENH2_NATIVE
	/* port: NONE and unused task slots cannot identify an active request. */
	if ((id & k_async_task_id_index_mask) >= k_async_queue_element_count)
		return false;
#endif
	work_list_lock_internal(755);

	task = &async_globals.free_list_blocks[id & k_async_task_id_index_mask];
	if (task->id == id)
	{
		work_list_remove_internal_assumes_locked_does_not_clear_id_does_not_suspend(task);
		task->priority = new_priority;
		task_timings[id & k_async_task_id_index_mask].cycle_count = RDTSC();
		work_list_add_internal_assumes_locked_does_not_set_id_does_not_resume(task);
		success = true;
	}

	work_list_unlock();

	return success;
}

void async_yield_until_done_function(void *data, bool (*callback)(void *), bool idle_sound, e_yield_reason yield_reason)
{
	static profile_section profile_section_blocking_io_sound_cache = { "blocking_io_sound_cache", NONE, true };
	static profile_section profile_section_blocking_io_texture_cache = { "blocking_io_texture_cache", NONE, true };
	static profile_section profile_section_blocking_io_geometry_cache = { "blocking_io_geometry_cache", NONE, true };
	static profile_section profile_section_blocking_io_font_cache = { "blocking_io_font_cache", NONE, true };
	static profile_section profile_section_blocking_io_animation_cache = { "blocking_io_font_cache", NONE, true };
	static profile_section profile_section_blocking_io_other = { "blocking_io_other", NONE, true };

	if (!callback(data))
	{
		unsigned long start_time = system_milliseconds();

		profile_attribute_enter_private(_profile_system_frame, _profile_frame_subsystem_blocking_io);
		switch (yield_reason)
		{
		case _yield_for_sound_cache:
			profile_enter_private(&profile_section_blocking_io_sound_cache);
			break;
		case _yield_for_texture_cache:
			profile_enter_private(&profile_section_blocking_io_texture_cache);
			break;
		case _yield_for_geometry_cache:
			profile_enter_private(&profile_section_blocking_io_geometry_cache);
			break;
		case _yield_for_font_cache:
			profile_enter_private(&profile_section_blocking_io_font_cache);
			break;
		case _yield_for_animation_cache:
			profile_enter_private(&profile_section_blocking_io_animation_cache);
			break;
		default:
			profile_enter_private(&profile_section_blocking_io_other);
			break;
		}

		while (!callback(data))
		{
			SwitchToThread();

			if (async_thread_has_crashed)
			{
				exceptions_update();
			}

			if (idle_sound)
			{
				sound_idle();
			}
		}

		switch (yield_reason)
		{
		case _yield_for_sound_cache:
			profile_exit_private(&profile_section_blocking_io_sound_cache);
			break;
		case _yield_for_texture_cache:
			profile_exit_private(&profile_section_blocking_io_texture_cache);
			break;
		case _yield_for_geometry_cache:
			profile_exit_private(&profile_section_blocking_io_geometry_cache);
			break;
		case _yield_for_font_cache:
			profile_exit_private(&profile_section_blocking_io_font_cache);
			break;
		case _yield_for_animation_cache:
			profile_exit_private(&profile_section_blocking_io_animation_cache);
			break;
		default:
			profile_exit_private(&profile_section_blocking_io_other);
			break;
		}
		profile_attribute_exit_private(_profile_system_frame, _profile_frame_subsystem_blocking_io);

#ifdef OPENH2_NATIVE
		/* port: synchronise elapsed time with the display snapshot. */
		c_mutex_lock lock(async_globals.work_list_mutex);
#endif
		g_async_statistics.milliseconds_yielded += system_milliseconds() - start_time;
	}
}

bool simple_yield_function(void *flag)
{
	return async_test_completion_flag(flag);
}

void async_yield_until_done_attributed(bool volatile *done, bool idle_sound, e_yield_reason yield_reason)
{
	async_yield_until_done_function((void *)done, simple_yield_function, idle_sound, yield_reason);
}

void async_yield_until_done(bool volatile *done, bool idle_sound)
{
	async_yield_until_done_function((void *)done, simple_yield_function, idle_sound, _yield_for_unknown);
}

void async_record_seek(void)
{
#ifdef OPENH2_NATIVE
	/* port: synchronise the worker counters with the display snapshot. */
	c_mutex_lock lock(async_globals.work_list_mutex);
#endif
	g_async_statistics.seeks += 1;
}

void async_record_read(long size)
{
#ifdef OPENH2_NATIVE
	/* port: disc transfers can cross the signed limit within one session. */
	c_mutex_lock lock(async_globals.work_list_mutex);
	g_async_statistics.read_bytes += (unsigned long)size;
#else
	g_async_statistics.read_bytes += size;
#endif
	g_async_statistics.reads += 1;
}

void async_record_write(long size)
{
#ifdef OPENH2_NATIVE
	/* port: disc transfers can cross the signed limit within one session. */
	c_mutex_lock lock(async_globals.work_list_mutex);
	g_async_statistics.write_bytes += (unsigned long)size;
#else
	g_async_statistics.write_bytes += size;
#endif
	g_async_statistics.writes += 1;
}

void async_statistics_display(void)
{
	static long last_time;

	s_async_statistics current_statistics;
	long now = system_milliseconds();
	bool updated = false;
	real free_list_locks = 0.0f;
	real work_list_locks = 0.0f;
	real work_callbacks = 0.0f;
	real work_retired = 0.0f;
	real milliseconds_yielded = 0.0f;
	real empty_queue_sleeps = 0.0f;
	real free_list_get_stalls = 0.0f;
	real seeks = 0.0f;
	real read_kbytes = 0.0f;
	real write_kbytes = 0.0f;
	real elapsed_time = 0.0f;
	real divisor = 1.0f;
	real reads = 0.0f;
	real writes = 0.0f;

	async_statistics_get(&current_statistics);

	if (now > last_time + 1000)
	{
		elapsed_time = (real)(now - last_time);
		last_time = now;
		divisor = elapsed_time / 1000.0f;
		divisor = PIN(divisor, 1.0f, 60000.0f);

		free_list_locks = (real)(current_statistics.free_list_locks - g_cached_statistics.free_list_locks);
		work_list_locks = (real)(current_statistics.work_list_locks - g_cached_statistics.work_list_locks);
		work_callbacks = (real)(current_statistics.work_callbacks - g_cached_statistics.work_callbacks);
		work_retired = (real)(current_statistics.work_retired - g_cached_statistics.work_retired);
		milliseconds_yielded = (real)(current_statistics.milliseconds_yielded - g_cached_statistics.milliseconds_yielded);
		empty_queue_sleeps = (real)(current_statistics.empty_queue_sleeps - g_cached_statistics.empty_queue_sleeps);
		free_list_get_stalls = (real)(current_statistics.free_list_get_stalls - g_cached_statistics.free_list_get_stalls);
		seeks = (real)(current_statistics.seeks - g_cached_statistics.seeks);
#ifdef OPENH2_NATIVE
		/* port: take the difference modulo the 32-bit byte counters. */
		read_kbytes = (real)(((unsigned long)current_statistics.read_bytes - g_cached_statistics.read_bytes) / 1024);
		write_kbytes = (real)(((unsigned long)current_statistics.write_bytes - g_cached_statistics.write_bytes) / 1024);
#else
		read_kbytes = (real)((current_statistics.read_bytes - g_cached_statistics.read_bytes) / 1024);
		write_kbytes = (real)((current_statistics.write_bytes - g_cached_statistics.write_bytes) / 1024);
#endif
		reads = (real)(current_statistics.reads - g_cached_statistics.reads);
		writes = (real)(current_statistics.writes - g_cached_statistics.writes);

		g_cached_statistics = current_statistics;

		if (g_async_display_statistics)
		{
			async_categories_update_requested();
		}

		updated = true;
	}

	if (g_async_display_statistics)
	{
		c_static_array<long, k_async_category_count> categories;

		async_categories_get_pending(&categories);

		for (e_async_category category = _async_category_none; category < k_async_category_count; category++)
		{
			g_async_category_status_lines[category].text.print("%s %2d [%2d]",
				async_category_get_name(category),
				categories[category],
				g_async_statistics_cached_categories[category]);
		}
	}

	if (g_async_display_statistics && updated)
	{
		g_async_status_lines[0].text.print("free_list_locks %.2f", free_list_locks / divisor);
		g_async_status_lines[1].text.print("work_list_locks %.2f", work_list_locks / divisor);
		g_async_status_lines[2].text.print("work_callbacks %.2f", work_callbacks / divisor);
		g_async_status_lines[3].text.print("work_retired %.2f", work_retired / divisor);
		g_async_status_lines[4].text.print("milliseconds_yielded %.2f", milliseconds_yielded / divisor);
		g_async_status_lines[5].text.print("empty_queue_sleeps %.2f", empty_queue_sleeps / divisor);
		g_async_status_lines[6].text.print("free_list_get_stalls %.2f", free_list_get_stalls / divisor);
		g_async_status_lines[7].text.print("seeks %.2f", seeks / divisor);
		g_async_status_lines[8].text.print("read kbytes %.2f", read_kbytes / divisor);
		g_async_status_lines[9].text.print("write kbytes %.2f", write_kbytes / divisor);

#ifndef OPENH2_NATIVE
		/* port: the Xbox diagnostics path must not open a host file. */
		if (g_async_record_statistics)
		{
			static FILE *stream;

			if (stream == NULL)
			{
				stream = fopen("d:\\async_statistics.csv", "w");
				if (stream != NULL)
				{
					fprintf(stream, "elapsed time,game time,work retired,milliseconds yielded,seeks,reads,writes,read kbytes,write kbytes\n");
				}
			}

			if (stream != NULL)
			{
				fprintf(stream, "%5.2f,%5d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n",
					elapsed_time,
					game_in_progress() ? game_time_get() : NONE,
					work_retired,
					milliseconds_yielded,
					seeks,
					reads,
					writes,
					read_kbytes,
					write_kbytes);
				fflush(stream);
			}
		}
#endif
	}

	s_async_priority_statistics current_timings;
	async_priority_statistics_get(&current_timings);

	if (g_async_display_timings)
	{
		for (long priority = 0; priority < k_async_priorities_count; priority++)
		{
			async_task_timing_lines[priority].text.print("%s timing (ms): min %d, max %d, average %d",
				k_async_task_priority_names[priority],
#ifdef OPENH2_NATIVE
				/* port: display the locked snapshot. */
				current_timings.priority_level_stats[priority].minimum_completion_ms,
				current_timings.priority_level_stats[priority].maximum_completion_ms,
				current_timings.priority_level_stats[priority].average_completion_ms);
#else
				g_async_priority_statistics.priority_level_stats[priority].minimum_completion_ms,
				g_async_priority_statistics.priority_level_stats[priority].maximum_completion_ms,
				g_async_priority_statistics.priority_level_stats[priority].average_completion_ms);
#endif
		}
	}
}

void volatile_memcpy(void *void_dst, void volatile *void_src, long count)
{
	char volatile *src = (char volatile *)void_src;
	char *dst = (char *)void_dst;

	for (long itr = 0; itr < count; itr++)
	{
		dst[itr] = src[itr];
	}
}

void async_statistics_get(s_async_statistics *out_statistics)
{
#ifdef OPENH2_NATIVE
	/* port: the two lists account for lock calls under their respective mutexes. */
	c_mutex_lock work_lock(async_globals.work_list_mutex);
	c_mutex_lock free_lock(async_globals.free_list_mutex);
#endif
	s_async_statistics local_statistics[2];

	match_assert(THIS_FILE, 1073, NULL != out_statistics);

	while (true)
	{
		volatile_memcpy(&local_statistics[0], &g_async_statistics, sizeof(s_async_statistics));
		volatile_memcpy(&local_statistics[1], &g_async_statistics, sizeof(s_async_statistics));

		if (0 == csmemcmp(&local_statistics[0], &local_statistics[1], sizeof(s_async_statistics)))
		{
			break;
		}
	}

	csmemcpy(out_statistics, &local_statistics[0], sizeof(s_async_statistics));
}

char const *async_category_get_name(e_async_category category)
{
	char const *names[k_async_category_count] =
	{
		"none",
		"background copy",
		"cache file misc",
		"cache file texture",
		"cache file geometry",
		"cache file sound",
		"cache file animation",
		"text",
		"saved games"
	};

	return names[category];
}

void async_categories_get_pending(c_static_array<long, k_async_category_count> *categories)
{
	for (long index = 0; index < k_async_category_count; index++)
	{
		(*categories)[index] = 0;
	}

	work_list_lock_internal(1117);
	for (s_async_queue_element *current = async_globals.work_list; current != NULL; current = current->next)
	{
		(*categories)[current->category]++;
	}
	work_list_unlock();
}

void async_categories_get_requested(c_static_array<long, k_async_category_count> *categories)
{
	*categories = g_async_statistics_cached_categories;
}

void async_categories_update_requested(void)
{
#ifdef OPENH2_NATIVE
	/* port: count requests in exactly one interval. */
	std::lock_guard<std::mutex> submit(async_submit_mutex);
#endif
	for (e_async_category category = _async_category_none; category < k_async_category_count; category++)
	{
		g_async_statistics_cached_categories[category] = g_async_statistics_current_categories[category];
		g_async_statistics_current_categories[category] = 0;
	}
}

void async_priority_statistics_get(s_async_priority_statistics *out_statistics)
{
#ifdef OPENH2_NATIVE
	/* port: synchronise the worker counters with the display snapshot. */
	c_mutex_lock lock(async_globals.work_list_mutex);
#endif
	s_async_priority_statistics local_statistics[2];

	match_assert(THIS_FILE, 1160, NULL != out_statistics);

	while (true)
	{
		volatile_memcpy(&local_statistics[0], &g_async_priority_statistics, sizeof(s_async_priority_statistics));
		volatile_memcpy(&local_statistics[1], &g_async_priority_statistics, sizeof(s_async_priority_statistics));

		if (0 == csmemcmp(&local_statistics[0], &local_statistics[1], sizeof(s_async_priority_statistics)))
		{
			break;
		}
	}

	csmemcpy(out_statistics, &local_statistics[0], sizeof(s_async_priority_statistics));
}
