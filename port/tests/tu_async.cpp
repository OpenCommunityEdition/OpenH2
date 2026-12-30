/* ---------- headers */

#include "xbox/tu_threads.h"
#include "cseries/async.h"

void async_io_observe(e_async_completion result, long id);

/* Hold dispatch until all four requests are queued. */
#include "cseries/async.cpp"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "async line %d failed: %s\n", __LINE__, #test); abort(); } } while (0)

/* ---------- test services */

static_assert(sizeof(s_async_task) == 40);
static long registered;
static long callbacks;
static bool volatile done[4];

void status_lines_initialize(s_status_line *lines, bool *flag, long count)
{
	CHECK(!lines->in_use && flag && count > 0);
	lines->in_use = flag;
	registered++;
}

/* ---------- private code */

static e_async_completion check_order(s_async_task *task)
{
	static long const order[] = { 2, 2, 1, 0, 3 };
	long index = task->data[0];
	CHECK(!is_main_thread() && callbacks < NUMBEROF(order) && index == order[callbacks]);
	CHECK(!async_test_completion_flag((void *)&done[index]));
	CHECK(task->data[1] == (callbacks == 1));
	CHECK(get_current_thread_priority() == (index == 2 ? _async_priority_blocking_generic :
		index == 1 ? _async_priority_predicted : _async_priority_background_loading));
	callbacks++;
	task->data[1]++;
	return callbacks == 1 ? _async_completion_retry : _async_completion_done;
}

static e_async_completion finish_on_stop(s_async_task *task)
{
	if (task->data[0]++)
		return _async_completion_done;

	while (true)
	{
		{
			c_mutex_lock lock(async_globals.work_list_mutex);
			if (async_stopping)
				return _async_completion_retry;
		}
		switch_to_thread();
	}
}

/* ---------- public code */

void check_tu_async(void)
{
	async_dispose();
	try
	{
		s_async_task task = {};
		async_task_add(_async_priority_sound, &task, _async_category_text, check_order, &done[0]);
		CHECK(false);
	}
	catch (std::logic_error const &)
	{
		CHECK(!done[0]);
	}

	async_initialize();
	CHECK(async_usable() && registered == 3);
	{
		c_mutex_lock lock(async_globals.work_list_mutex);
		for (long i = 0; i < 4; i++)
		{
			s_async_task task = { { i } };
			e_async_priority priority = i == 1 || i == 2 ? _async_priority_predicted : _async_priority_background_loading;
			CHECK(async_task_add(priority, &task, _async_category_text, check_order, &done[i]) == i * 257);
		}
		CHECK(async_tasks_in_queue() == 4 && async_category_in_queue(_async_category_text));
		CHECK(async_task_change_priority(514, _async_priority_blocking_generic));
	}
	async_yield_until_done(&done[3], false);
	CHECK(callbacks == 5 && !async_tasks_in_queue() && !async_category_in_queue(_async_category_text));
	for (long i = 0; i < 4; i++)
		CHECK(done[i] && !async_task_change_priority(i * 257, _async_priority_sound));
	s_async_statistics statistics;
	async_statistics_get(&statistics);
	CHECK(statistics.work_callbacks == 5 && statistics.work_retired == 4);

	/* Cross both limits without copying gigabytes into a test file. */
	g_async_statistics.read_bytes = LONG_MAX - 1023;
	g_async_statistics.write_bytes = -1024;
	async_record_read(2048);
	async_record_write(2048);
	async_statistics_get(&statistics);
	CHECK(statistics.read_bytes == LONG_MIN + 1024 && statistics.write_bytes == 1024);
	async_dispose();

	async_initialize();
	s_async_task task = {};
	bool volatile finished = true;
	byte buffer[2048];
	async_set_buffer(buffer, sizeof(buffer));
	CHECK(async_task_add(_async_priority_sound, &task, _async_category_text, finish_on_stop, &finished) == 1024);
	CHECK(!async_task_change_priority(0, _async_priority_blocking_render));
	CHECK(!finished && !async_task_change_priority(NONE, _async_priority_sound));
	async_dispose();
	CHECK(finished && async_get_buffer_size() == 0x8000);
	async_initialize();
	async_statistics_get(&statistics);
	CHECK(!statistics.read_bytes && !statistics.write_bytes && !statistics.work_retired);
	CHECK(!async_tasks_in_queue() && registered == 3);
	async_dispose();
	printf("Verified TU priority changes, retry, shutdown and restart\n");
}
