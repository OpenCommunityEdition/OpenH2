/* ---------- headers */

#include "xbox/tu_threads.h"

#include <chrono>
#include <condition_variable>
#include <errno.h>
#include <memory>
#include <mutex>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <system_error>
#include <thread>
#include <variant>

/* ---------- private types */

namespace
{
struct s_mutex
{
	pthread_mutex_t lock;

	s_mutex()
	{
		pthread_mutexattr_t attributes;
		int result = pthread_mutexattr_init(&attributes);
		if (!result)
		{
			result = pthread_mutexattr_settype(&attributes, PTHREAD_MUTEX_RECURSIVE);
			if (!result)
				result = pthread_mutexattr_setrobust(&attributes, PTHREAD_MUTEX_ROBUST);
			if (!result)
				result = pthread_mutex_init(&lock, &attributes);
			pthread_mutexattr_destroy(&attributes);
		}
		if (result)
			throw std::system_error(result, std::generic_category());
	}

	~s_mutex()
	{
		if (pthread_mutex_destroy(&lock))
			abort();
	}

	unsigned long wait(unsigned long timeout)
	{
		if (timeout != INFINITE)
			abort();
		int result = pthread_mutex_lock(&lock);
		if (result == EOWNERDEAD && !pthread_mutex_consistent(&lock))
			return WAIT_ABANDONED;
		if (result)
			abort();
		return WAIT_OBJECT_0;
	}
};

/* Events stay signalled until reset. A semaphore consumes one count per wait. */
struct s_signal
{
	std::mutex lock;
	std::condition_variable ready;
	long count;
	long maximum;
	unsigned long generation = 0;

	s_signal(long initial, long limit) : count(initial), maximum(limit) {}

	unsigned long wait(unsigned long timeout)
	{
		std::unique_lock guard(lock);
		/* A zero timeout polls the signal without releasing the lock to wait. */
		if (!timeout && !count)
			return WAIT_TIMEOUT;
		unsigned long before = generation;
		auto signalled = [&] { return count || generation != before; };
		if (timeout == INFINITE)
			ready.wait(guard, signalled);
		else if (!ready.wait_for(guard, std::chrono::milliseconds(timeout), signalled))
			return WAIT_TIMEOUT;
		if (maximum)
			count--;
		return WAIT_OBJECT_0;
	}
};

/* The caller can close the handle before the worker returns. Keep the
   native ID valid under the lock until the last priority request returns. */
struct s_thread_id
{
	std::mutex lock;
	std::condition_variable started;
	unsigned long id = 0;
	bool finished = false;
};

struct s_thread
{
	std::shared_ptr<s_thread_id> identity = std::make_shared<s_thread_id>();
	std::thread worker;

	s_thread(thread_start_proc start, void *parameter) :
		worker([state = identity, start, parameter]
		{
			{
				std::lock_guard guard(state->lock);
				state->id = system_thread_id();
				state->started.notify_one();
			}
			start(parameter);
			std::lock_guard guard(state->lock);
			state->finished = true;
		})
	{
	}

	~s_thread()
	{
		if (worker.joinable())
			worker.detach();
	}

	unsigned long wait(unsigned long timeout)
	{
		if (timeout != INFINITE)
			abort();
		worker.join();
		return WAIT_OBJECT_0;
	}
};

using t_handle = std::variant<s_mutex, s_signal, s_thread>;

template<typename T, typename... Args>
t_handle *create_handle(Args... args)
{
	try
	{
		return new t_handle(std::in_place_type<T>, args...);
	}
	catch (std::exception const &)
	{
		return nullptr;
	}
}

template<typename T>
T &get_handle(void *handle)
{
	if (!handle)
		abort();
	return std::get<T>(*static_cast<t_handle *>(handle));
}
}

/* ---------- public code */

bool SwitchToThread(void)
{
	return sched_yield() == 0;
}

void *CreateThread(void *, unsigned long stack_size, thread_start_proc start, void *parameter, unsigned long, void *)
{
	/* Use the host runtime stack when it covers TU's requested size. */
	pthread_attr_t attributes;
	if (!start || pthread_getattr_default_np(&attributes))
		return nullptr;
	size_t size;
	int result = pthread_attr_getstacksize(&attributes, &size);
	pthread_attr_destroy(&attributes);
	if (result || stack_size > size)
		return nullptr;

	return create_handle<s_thread>(start, parameter);
}

void SetThreadPriority(void *handle, int priority)
{
	if (!handle)
		return;
	s_thread_id &state = *get_handle<s_thread>(handle).identity;
	std::unique_lock guard(state.lock);
	state.started.wait(guard, [&] { return state.id != 0; });
	/* A higher TU priority requests a lower nice value. The OS may decline. */
	if (!state.finished && setpriority(PRIO_PROCESS, state.id, -priority))
		fprintf(stderr, "Thread priority request failed (errno %d)\n", errno);
}

void *CreateMutex(void *, BOOL owned, void *)
{
	auto mutex = create_handle<s_mutex>();
	if (mutex && owned)
		WaitForSingleObject(mutex, INFINITE);
	return mutex;
}

BOOL ReleaseMutex(void *handle)
{
	return !pthread_mutex_unlock(&get_handle<s_mutex>(handle).lock);
}

void *CreateEvent(void *, BOOL manual, BOOL initial, void *)
{
	return manual ? create_handle<s_signal>(initial != 0, 0) : nullptr;
}

BOOL SetEvent(void *handle)
{
	auto &event = get_handle<s_signal>(handle);
	std::lock_guard guard(event.lock);
	event.count = 1;
	/* Preserve this wake for existing waiters even if reset happens first. */
	event.generation++;
	event.ready.notify_all();
	return true;
}

BOOL ResetEvent(void *handle)
{
	auto &event = get_handle<s_signal>(handle);
	std::lock_guard guard(event.lock);
	event.count = 0;
	return true;
}

void *CreateSemaphore(void *, long initial, long maximum, void *)
{
	if (maximum <= 0 || initial < 0 || initial > maximum)
		return nullptr;
	return create_handle<s_signal>(initial, maximum);
}

BOOL ReleaseSemaphore(void *handle, long count, long *previous)
{
	auto &semaphore = get_handle<s_signal>(handle);
	std::lock_guard guard(semaphore.lock);
	if (count != 1 || semaphore.count == semaphore.maximum)
		return false;
	*previous = semaphore.count++;
	semaphore.ready.notify_one();
	return true;
}

unsigned long WaitForSingleObject(void *handle, unsigned long timeout)
{
	if (!handle)
		abort();
	return std::visit([timeout](auto &object) { return object.wait(timeout); }, *static_cast<t_handle *>(handle));
}

BOOL CloseHandle(void *handle)
{
	if (!handle)
		return false;
	delete static_cast<t_handle *>(handle);
	return true;
}
