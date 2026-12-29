/* ---------- headers */

#include "xbox/tu_threads.h"
#include "cseries/threads.h"
#include <stdio.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- types */

static_assert(sizeof(s_thread_handle) == 4 && sizeof(s_event_handle) == 4);
static_assert(sizeof(s_semaphore_handle) == 4 && sizeof(s_mutex_handle) == 4);

struct s_test_queue
{
	s_mutex_handle mutex;
	s_semaphore_handle work;
	s_event_handle start;
	long completed;
};

struct s_test_task
{
	s_test_queue *queue;
	s_event_handle ready;
	s_event_handle done;
	s_thread_handle worker;
};

/* ---------- code */

static unsigned long __stdcall run_task(void *parameter)
{
	CHECK(!is_main_thread());
	s_test_task *task = (s_test_task *)parameter;
	s_test_queue *queue = task->queue;
	event_set(task->ready);
	event_wait(queue->start);
	semaphore_take(queue->work);
	{
		c_mutex_lock lock(queue->mutex);
		queue->completed++;
	}
	event_set(task->done);
	return 0;
}

static unsigned long __stdcall abandon_mutex(void *parameter)
{
	mutex_take(*(s_mutex_handle *)parameter);
	return 0;
}

void check_threads(void)
{
	threads_initialize();
	CHECK(is_main_thread() && !thread_valid(k_invalid_thread_handle));
	CHECK(!mutex_valid(k_invalid_mutex_handle) && !event_valid(k_invalid_event_handle));
	CHECK(!semaphore_valid(semaphore_create(0)));

	s_test_queue queue = { mutex_create(), semaphore_create(150), event_create(), 0 };
	CHECK(mutex_valid(queue.mutex) && semaphore_valid(queue.work) && event_valid(queue.start));
	CHECK(!event_wait_timeout(queue.start, 1));
	for (long i = 0; i < 150; i++)
		CHECK(semaphore_release(queue.work) == i);
	long previous;
	CHECK(!ReleaseSemaphore(queue.work.handle, 1, &previous));
	for (long i = 0; i < 150; i++)
		semaphore_take(queue.work);

	s_test_task tasks[2] = {};
	{
		c_mutex_lock lock(queue.mutex);
		mutex_take(queue.mutex);
		mutex_release(queue.mutex);
		for (s_test_task &task : tasks)
		{
			task.queue = &queue;
			task.ready = event_create();
			task.done = event_create();
			CHECK(event_valid(task.ready) && event_valid(task.done));
			task.worker = thread_create(0x4000, run_task, &task);
			CHECK(thread_valid(task.worker));
			thread_set_priority(task.worker, _thread_priority_above_normal);
			CHECK(event_wait_timeout(task.ready, 5000));
		}
		CHECK(semaphore_release(queue.work) == 0);
		CHECK(semaphore_release(queue.work) == 1);
		event_set(queue.start);
		CHECK(event_wait_timeout(queue.start, 0));
		for (s_test_task &task : tasks)
			CHECK(!event_wait_timeout(task.done, 1));
	}

	for (s_test_task &task : tasks)
	{
		CHECK(event_wait_timeout(task.done, 5000));
		CHECK(WaitForSingleObject(task.worker.handle, INFINITE) == WAIT_OBJECT_0);
		thread_dispose(task.worker);
		event_dispose(task.done);
		event_dispose(task.ready);
	}
	CHECK(queue.completed == 2 && is_main_thread());
	CHECK(event_wait_timeout(queue.start, 0));
	event_reset(queue.start);
	CHECK(!event_wait_timeout(queue.start, 0));
	CHECK(semaphore_release(queue.work) == 0);
	semaphore_take(queue.work);
	event_dispose(queue.start);
	semaphore_dispose(queue.work);
	/* Observe the wait result before the TU caller treats it as fatal. */
	s_thread_handle owner = thread_create(0x4000, abandon_mutex, &queue.mutex);
	CHECK(thread_valid(owner));
	CHECK(WaitForSingleObject(owner.handle, INFINITE) == WAIT_OBJECT_0);
	thread_dispose(owner);
	CHECK(WaitForSingleObject(queue.mutex.handle, INFINITE) == WAIT_ABANDONED);
	mutex_release(queue.mutex);
	mutex_dispose(queue.mutex);
	switch_to_thread();
	sleep(0UL);
	threads_dispose();
}
