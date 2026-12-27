/* ---------- headers */

#include "cseries/cseries_platform.h"
#include <stdio.h>

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "main/console.h"
#include "memory/cp_circular_queue.h"
#include "sound/sound_manager.h"

/* ---------- constants */

#define CYCLES_PER_MILLISECOND 733333.333

enum
{
	k_async_queue_element_count = 150,
	k_async_defer_queue_element_count = 5,
	k_async_task_time_history_count = 32,
	k_async_task_timing_count = 256,
	k_async_task_id_index_bits = 8,
	k_async_task_id_index_mask = MASK(k_async_task_id_index_bits),
	k_async_thread_stack_size = 0x4000,
	k_async_status_line_count = 16
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\cseries\\async.cpp"

/* ---------- types */

struct async_queue_element
{
	async_priority priority;
	long id;
	async_task work;
	async_category category;
	async_completion (*callback)(async_task *);
	bool volatile *done;
	async_queue_element *next;
};

struct async_defer_element
{
	async_task work;
	bool volatile *done;
	async_completion (*callback)(async_task *);
};

struct async_task_times
{
	__int64 cycle_count;
};

/* ---------- prototypes */

static void work_list_lock_internal(long line);
static void work_list_unlock(void);
static async_queue_element *free_list_get_and_remove(void);
static void free_list_lock_internal(long line);
static void free_list_unlock(void);
static void work_list_add(async_queue_element *element);
static void work_list_add_internal_assumes_locked_does_not_set_id_does_not_resume(async_queue_element *element);
static unsigned long __stdcall async_work_function(void *parameter);
static void update_priority_timings(long priority, long index);
static void free_list_add(async_queue_element *element);
static void work_list_remove(async_queue_element *element);
static void work_list_remove_internal_assumes_locked_does_not_clear_id_does_not_suspend(async_queue_element *element);
static async_queue_element *work_list_get(void);

/* ---------- globals */

async_statistics delta_statistics = { 0 };
async_statistics cached_statistics = { 0 };
HANDLE async_thread = NULL;
#ifdef _XBOX
long volatile work_list_lock_holder = 0;
long volatile free_list_lock_holder = 0;
#endif
static async_statistics volatile g_async_statistics = { 0 };
static async_priority_statistics volatile g_async_priority_statistics = { 0 };
long task_ms_time_history[NUMBER_OF_ASYNC_PRIORITIES][k_async_task_time_history_count] = { 0 };
HANDLE work_semaphore = NULL;
HANDLE work_list_mutex = NULL;
HANDLE free_list_mutex = NULL;
async_queue_element free_list_blocks[k_async_queue_element_count] = { _async_priority_background };
status_line async_task_timing_lines[NUMBER_OF_ASYNC_PRIORITIES];
status_line async_status_lines[k_async_status_line_count];
bool async_display_statistics = false;
bool async_display_timings = false;
cp_circular_queue *defer_queue = NULL;
async_queue_element *free_list = NULL;
async_queue_element *work_list = NULL;
long task_time_history_next_index[NUMBER_OF_ASYNC_PRIORITIES] = { 0 };
async_task_times task_timings[k_async_task_timing_count] = { 0 };
async_queue_element *current_thread = NULL;
long global_id = 1;

/* ---------- code */

void async_initialize(void)
{
	status_line_initialize(async_status_lines, &async_display_statistics, NUMBEROF(async_status_lines));
	csmemset((void *)&g_async_statistics, 0, sizeof(g_async_statistics));

	status_line_initialize(async_task_timing_lines, &async_display_timings, NUMBEROF(async_task_timing_lines));
	csmemset(task_ms_time_history, NONE, sizeof(task_ms_time_history));

	csmemset(free_list_blocks, 0, sizeof(free_list_blocks));
	for (long itr = 0; itr < k_async_queue_element_count; itr++)
	{
		free_list_blocks[itr].next = &free_list_blocks[itr] + 1;
		free_list_blocks[itr].id = NONE;
	}
	free_list_blocks[k_async_queue_element_count - 1].next = NULL;
	free_list = free_list_blocks;
	work_list = NULL;

	defer_queue = cp_circular_queue_new("async defer queue", sizeof(async_defer_element), k_async_defer_queue_element_count);

	free_list_mutex = CreateMutex(NULL, FALSE, NULL);
	work_list_mutex = CreateMutex(NULL, FALSE, NULL);
	work_semaphore = CreateSemaphore(NULL, 0, k_async_queue_element_count, NULL);

	async_task_buffer_initialize();

	async_thread = CreateThread(NULL, k_async_thread_stack_size, async_work_function, NULL, 0, NULL);
	SetThreadPriority(async_thread, THREAD_PRIORITY_ABOVE_NORMAL);
}

void async_dispose(void)
{
	CloseHandle(async_thread);
	CloseHandle(work_semaphore);
	CloseHandle(work_list_mutex);
	CloseHandle(free_list_mutex);

	if (defer_queue)
	{
		cp_circular_queue_delete(defer_queue);
		defer_queue = NULL;
	}

	async_task_buffer_dispose();
}

void async_idle(void)
{
	while (true)
	{
		async_defer_element *element = (async_defer_element *)cp_circular_queue_peek(defer_queue, false);

		if (!element)
		{
			break;
		}

		async_completion completion_status = element->callback(&element->work);
		bool done = completion_status == _async_completion_done;

		if (!done)
		{
			break;
		}

		if (done)
		{
			if (element->done)
			{
				*element->done = true;
			}

			bool dequeued = cp_circular_queue_dequeue_data(defer_queue, NULL, false);
			match_assert(THIS_FILE, 513, dequeued);
		}
	}
}

bool async_defer_work(async_completion (*callback)(async_task *), async_task *task, bool volatile *done)
{
	async_defer_element element;
	bool success;

	element.done = done;
	element.work = *task;
	element.callback = callback;
	success = cp_circular_queue_queue_data(defer_queue, &element, true);

	return success;
}

bool async_category_in_queue(async_category category)
{
	bool category_in_queue = false;

	work_list_lock_internal(537);
	for (async_queue_element *itr = work_list; itr != NULL; itr = itr->next)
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
	unsigned long result = WaitForSingleObject(work_list_mutex, INFINITE);

#ifdef _XBOX
	work_list_lock_holder = line;
#endif
	g_async_statistics.work_list_locks++;
	match_assert(THIS_FILE, 198, WAIT_OBJECT_0 == result);
}

static void work_list_unlock(void)
{
	BOOL success = ReleaseMutex(work_list_mutex);

#ifdef _XBOX
	work_list_lock_holder = 0;
#endif
	match_assert(THIS_FILE, 212, success);
}

long async_task_add(async_priority priority, async_task *task, async_category category, async_completion (*callback)(async_task *), bool volatile *done)
{
	async_queue_element *element;
	long task_id;
	__int64 start_cycle;

	*done = false;
	start_cycle = RDTSC();

	element = free_list_get_and_remove();
	csmemcpy(&element->work, task, sizeof(async_task));
	element->done = done;
	element->priority = priority;
	element->callback = callback;
	element->category = category;
	work_list_add(element);
	task_id = element->id;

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

static async_queue_element *free_list_get_and_remove(void)
{
	bool stalled = false;
	async_queue_element *result = NULL;

	while (result == NULL)
	{
		free_list_lock_internal(242);

		if (free_list != NULL)
		{
			match_assert(THIS_FILE, 246, free_list->next != free_list);

			result = free_list;
			free_list = result->next;

			if (free_list != NULL)
			{
				match_assert(THIS_FILE, 253, free_list->next != free_list);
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
				stalled = true;
				g_async_statistics.free_list_get_stalls++;
			}

			Sleep(1);
		}
	}

	return result;
}

static void free_list_lock_internal(long line)
{
	unsigned long result = WaitForSingleObject(free_list_mutex, INFINITE);

#ifdef _XBOX
	free_list_lock_holder = line;
#endif
	g_async_statistics.free_list_locks++;
	match_assert(THIS_FILE, 166, WAIT_OBJECT_0 == result);
}

static void free_list_unlock(void)
{
	BOOL success = ReleaseMutex(free_list_mutex);

#ifdef _XBOX
	free_list_lock_holder = 0;
#endif
	match_assert(THIS_FILE, 180, success);
}

static void work_list_add(async_queue_element *element)
{
	BOOL release_semaphore_success;

	work_list_lock_internal(336);
	work_list_add_internal_assumes_locked_does_not_set_id_does_not_resume(element);

	element->id = element - free_list_blocks;
	element->id = (global_id << k_async_task_id_index_bits) | element->id;
	global_id++;

	work_list_unlock();

	release_semaphore_success = ReleaseSemaphore(work_semaphore, 1, (long *)&g_async_statistics.last_semaphore_count);
	match_assert(THIS_FILE, 348, release_semaphore_success);
}

static void work_list_add_internal_assumes_locked_does_not_set_id_does_not_resume(async_queue_element *element)
{
	if (work_list == NULL)
	{
		work_list = element;
		element->next = NULL;
	}
	else if (element->priority > work_list->priority)
	{
		element->next = work_list;
		work_list = element;
	}
	else
	{
		async_queue_element *itr = work_list;

		while (true)
		{
			if (itr->next == NULL)
			{
				itr->next = element;
				element->next = NULL;
				break;
			}

			if (element->priority > itr->next->priority)
			{
				element->next = itr->next;
				itr->next = element;
				break;
			}

			match_assert(THIS_FILE, 324, itr->next != NULL);
			itr = itr->next;
		}
	}

	match_assert(THIS_FILE, 329, element->next != element);
}

long async_tasks_in_queue(void)
{
	long result = 0;

	work_list_lock_internal(595);
	for (async_queue_element *itr = work_list; itr != NULL; itr = itr->next)
	{
		result++;
	}
	work_list_unlock();

	return result;
}

async_priority get_current_thread_priority(void)
{
	async_priority priority = NUMBER_OF_ASYNC_PRIORITIES;

	if (current_thread != NULL)
	{
		priority = current_thread->priority;
	}

	return priority;
}

static unsigned long __stdcall async_work_function(void *parameter)
{
	while (true)
	{
		unsigned long semaphore_wait_result = WaitForSingleObject(work_semaphore, INFINITE);
		match_assert(THIS_FILE, 626, WAIT_OBJECT_0 == semaphore_wait_result);

		async_queue_element *task = work_list_get();
		current_thread = task;

		if (task == NULL)
		{
			match_assert(THIS_FILE, 633, !"this should no longer be valid");
			g_async_statistics.empty_queue_sleeps++;
			Sleep(1);
		}
		else
		{
			async_completion completion_status = task->callback(&task->work);
			g_async_statistics.work_callbacks++;

			if (completion_status != _async_completion_retry)
			{
				g_async_statistics.work_retired++;

				if (completion_status == _async_completion_done)
				{
					task_timings[task->id & k_async_task_id_index_mask].cycle_count = RDTSC() - task_timings[task->id & k_async_task_id_index_mask].cycle_count;
					update_priority_timings(task->priority, task->id & k_async_task_id_index_mask);

					if (task->done != NULL)
					{
						*task->done = true;
					}
				}
				else if (completion_status == _async_completion_defer)
				{
					async_defer_work(task->callback, &task->work, task->done);
				}

				work_list_remove(task);
				free_list_add(task);
			}
			else
			{
				BOOL release_semaphore_success = ReleaseSemaphore(work_semaphore, 1, (long *)&g_async_statistics.last_semaphore_count);
				match_assert(THIS_FILE, 678, release_semaphore_success);
			}
		}
	}

	return 0;
}

static void update_priority_timings(long priority, long index)
{
	match_assert(THIS_FILE, 110, priority>=0 && priority<NUMBER_OF_ASYNC_PRIORITIES);

	long ms_time = (long)((unsigned __int64)task_timings[index].cycle_count / CYCLES_PER_MILLISECOND);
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

static void free_list_add(async_queue_element *element)
{
	free_list_lock_internal(223);

	element->next = free_list;
	free_list = element;
	match_assert(THIS_FILE, 228, free_list->next != free_list);

	free_list_unlock();
}

static void work_list_remove(async_queue_element *element)
{
	work_list_lock_internal(384);
	work_list_remove_internal_assumes_locked_does_not_clear_id_does_not_suspend(element);
	element->id = NONE;
	work_list_unlock();
}

static void work_list_remove_internal_assumes_locked_does_not_clear_id_does_not_suspend(async_queue_element *element)
{
	match_assert(THIS_FILE, 355, work_list != NULL);

	if (work_list == element)
	{
		work_list = element->next;
	}
	else
	{
		async_queue_element *itr = work_list;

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

static async_queue_element *work_list_get(void)
{
	async_queue_element *result;

	work_list_lock_internal(398);
	result = work_list;
	work_list_unlock();

	return result;
}

bool async_task_change_priority(long id, async_priority new_priority)
{
	bool success = false;
	async_queue_element *task = NULL;

	work_list_lock_internal(691);

	task = &free_list_blocks[id & k_async_task_id_index_mask];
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
	static profile_section profile_section_blocking_io_other = { "blocking_io_other", NONE, true };

	if (!callback(data))
	{
		unsigned long start_time = system_milliseconds();

		profile_attribute_enter_private(_profile_system_frame, _profile_frame_subsystem_io);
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
		default:
			profile_enter_private(&profile_section_blocking_io_other);
			break;
		}

		while (!callback(data))
		{
			SwitchToThread();
			async_idle();

			if (idle_sound && system_milliseconds() - sound_render_time() > 33)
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
		default:
			profile_exit_private(&profile_section_blocking_io_other);
			break;
		}
		profile_attribute_exit_private(_profile_system_frame, _profile_frame_subsystem_io);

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

void async_statistics_display(void)
{
	static char const *async_priority_names[NUMBER_OF_ASYNC_PRIORITIES] =
	{
		"background",
		"predicted resources",
		"stalls",
		"generic blocking",
		"save game",
		"blocking bsp switch",
		"sound",
		"blocking render",
		"blocking sound"
	};

	static long last_time;

	async_statistics current_statistics;
	long now = system_milliseconds();

	async_statistics_get(&current_statistics);

	if (now > last_time + 1000)
	{
		last_time = now;

		delta_statistics.free_list_locks = current_statistics.free_list_locks - cached_statistics.free_list_locks;
		delta_statistics.work_list_locks = current_statistics.work_list_locks - cached_statistics.work_list_locks;
		delta_statistics.work_callbacks = current_statistics.work_callbacks - cached_statistics.work_callbacks;
		delta_statistics.work_retired = current_statistics.work_retired - cached_statistics.work_retired;
		delta_statistics.milliseconds_yielded = current_statistics.milliseconds_yielded - cached_statistics.milliseconds_yielded;
		delta_statistics.empty_queue_sleeps = current_statistics.empty_queue_sleeps - cached_statistics.empty_queue_sleeps;
		delta_statistics.free_list_get_stalls = current_statistics.free_list_get_stalls - cached_statistics.free_list_get_stalls;

		cached_statistics = current_statistics;
	}

	if (true)
	{
		sprintf(async_status_lines[1].text, "delta free_list_locks %d", delta_statistics.free_list_locks);
		sprintf(async_status_lines[2].text, "delta work_list_locks %d", delta_statistics.work_list_locks);
		sprintf(async_status_lines[3].text, "delta work_callbacks %d", delta_statistics.work_callbacks);
		sprintf(async_status_lines[4].text, "delta work_retired %d", delta_statistics.work_retired);
		sprintf(async_status_lines[5].text, "delta milliseconds_yielded %d", delta_statistics.milliseconds_yielded);
		sprintf(async_status_lines[6].text, "delta empty_queue_sleeps %d", delta_statistics.empty_queue_sleeps);
		sprintf(async_status_lines[7].text, "delta free_list_get_stalls %d", delta_statistics.free_list_get_stalls);
		sprintf(async_status_lines[8].text, "current free_list_locks %d", current_statistics.free_list_locks);
		sprintf(async_status_lines[9].text, "current work_list_locks %d", current_statistics.work_list_locks);
		sprintf(async_status_lines[10].text, "current work_callbacks %d", current_statistics.work_callbacks);
		sprintf(async_status_lines[11].text, "current work_retired %d", current_statistics.work_retired);
		sprintf(async_status_lines[12].text, "current milliseconds_yielded %d", current_statistics.milliseconds_yielded);
		sprintf(async_status_lines[13].text, "current empty_queue_sleeps %d", current_statistics.empty_queue_sleeps);
		sprintf(async_status_lines[14].text, "current free_list_get_stalls %d", current_statistics.free_list_get_stalls);
		sprintf(async_status_lines[15].text, "semaphore count %d", current_statistics.last_semaphore_count);
	}

	async_priority_statistics current_timings;
	async_priority_statistics_get(&current_timings);

	if (async_display_timings)
	{
		for (long priority = 0; priority < NUMBER_OF_ASYNC_PRIORITIES; priority++)
		{
			sprintf(async_task_timing_lines[priority].text, "%s timing (ms): min %d, max %d, average %d",
				async_priority_names[priority],
				g_async_priority_statistics.priority_level_stats[priority].minimum_completion_ms,
				g_async_priority_statistics.priority_level_stats[priority].maximum_completion_ms,
				g_async_priority_statistics.priority_level_stats[priority].average_completion_ms);
		}
	}
}

void volatile_memcpy(void *void_dst, void volatile *void_src, long count)
{
	char volatile *src = (char volatile *)void_src;
	char *dst = (char *)void_dst;
	long itr;

	for (itr = 0; itr < count; itr++)
	{
		dst[itr] = src[itr];
	}
}

void async_statistics_get(async_statistics *out_statistics)
{
	async_statistics local_statistics[2];

	match_assert(THIS_FILE, 892, NULL != out_statistics);

	while (true)
	{
		volatile_memcpy(&local_statistics[0], &g_async_statistics, sizeof(async_statistics));
		volatile_memcpy(&local_statistics[1], &g_async_statistics, sizeof(async_statistics));

		if (0 == csmemcmp(&local_statistics[0], &local_statistics[1], sizeof(async_statistics)))
		{
			break;
		}
	}

	csmemcpy(out_statistics, &local_statistics[0], sizeof(async_statistics));
}

void async_priority_statistics_get(async_priority_statistics *out_statistics)
{
	async_priority_statistics local_statistics[2];

	match_assert(THIS_FILE, 914, NULL != out_statistics);

	while (true)
	{
		volatile_memcpy(&local_statistics[0], &g_async_statistics, sizeof(async_priority_statistics));
		volatile_memcpy(&local_statistics[1], &g_async_statistics, sizeof(async_priority_statistics));

		if (0 == csmemcmp(&local_statistics[0], &local_statistics[1], sizeof(async_priority_statistics)))
		{
			break;
		}
	}

	csmemcpy(out_statistics, &local_statistics[0], sizeof(async_priority_statistics));
}
