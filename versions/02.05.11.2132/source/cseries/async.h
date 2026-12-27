#ifndef __ASYNC_H__
#define __ASYNC_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/threads.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum async_completion
{
	_async_completion_retry = 0,
	_async_completion_done,
	_async_completion_defer
};

enum async_category
{
	_async_category_none = 0,
	_async_category_background_copy,
	_async_category_cache_misc,
	_async_category_cache_file_texture,
	_async_category_cache_file_geometry,
	_async_category_cache_file_sound,
	_async_category_cache_file_animation,
	_async_category_text,
	_async_category_saved_games,
	k_async_category_count
};

enum async_priority
{
	_async_priority_background = 0,
	_async_priority_stalls = 1,
	_async_priority_predicted_resources = 2,
	_async_priority_generic_blocking = 3,
	_async_priority_save_game = 3,
	_async_priority_blocking_bsp_switch = 3,
	_async_priority_sound = 4,
	_async_priority_blocking_render = 5,
	_async_priority_blocking_sound = 6,
	NUMBER_OF_ASYNC_PRIORITIES = 7
};

enum e_yield_reason
{
	_yield_for_unknown = 0,
	_yield_for_sound_cache,
	_yield_for_texture_cache,
	_yield_for_geometry_cache,
	_yield_for_font_cache
};

/* ---------- types */

/* Every kind of task has its own struct of at most this size. */
struct async_task
{
	long data[10];
};

struct async_statistics
{
	long free_list_locks;
	long work_list_locks;
	long work_callbacks;
	long work_retired;
	long milliseconds_yielded;
	long empty_queue_sleeps;
	long free_list_get_stalls;
	long last_semaphore_count;
};

struct s_async_priority_level_statistics
{
	long minimum_completion_ms;
	long maximum_completion_ms;
	long average_completion_ms;
};

struct async_priority_statistics
{
	s_async_priority_level_statistics priority_level_stats[NUMBER_OF_ASYNC_PRIORITIES];
};

/* ---------- prototypes */

void async_initialize(void);
void async_dispose(void);
void async_idle(void);
bool async_defer_work(async_completion (*callback)(async_task *), async_task *task, bool volatile *done);
bool async_category_in_queue(async_category category);
long async_task_add(async_priority priority, async_task *task, async_category category, async_completion (*callback)(async_task *), bool volatile *done);
long async_tasks_in_queue(void);
async_priority get_current_thread_priority(void);
bool async_task_change_priority(long id, async_priority new_priority);
void async_yield_until_done_function(void *data, bool (*callback)(void *), bool idle_sound, e_yield_reason yield_reason);
bool simple_yield_function(void *flag);
void async_yield_until_done_attributed(bool volatile *done, bool idle_sound, e_yield_reason yield_reason);
void async_yield_until_done(bool volatile *done, bool idle_sound);
void async_statistics_display(void);
void volatile_memcpy(void *void_dst, void volatile *void_src, long count);
void async_statistics_get(async_statistics *out_statistics);
void async_priority_statistics_get(async_priority_statistics *out_statistics);
void async_task_buffer_initialize(void);
void async_task_buffer_dispose(void);
long async_get_buffer_size(void);
void *async_get_buffer(async_task *task_buffer_is_for, bool *virgin_buffer);
void async_release_buffer(void);
void async_set_buffer(void *new_buffer, long new_buffer_size);
void async_reset_buffer(void);

inline bool async_test_completion_flag(void *flag);

/* ---------- globals */

extern bool async_display_statistics;
extern bool async_display_timings;

/* ---------- inline code */

inline bool async_test_completion_flag(void *flag)
{
	return *(bool volatile *)flag;
}

#endif // __ASYNC_H__
