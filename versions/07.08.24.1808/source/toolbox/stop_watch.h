#ifndef __STOP_WATCH_H__
#define __STOP_WATCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#define STOP_WATCH_H "e:\\h2v\\main\\source\\toolbox\\stop_watch.h"

/* ---------- types */

/* The traits say which clock a stop watch reads and how fast that runs. */
template<typename t_traits>
class c_stop_watch_template
{
public:
	c_stop_watch_template()
	{
		m_total_time = 0;
		m_start_time = t_traits::get_absolute_time();
		m_paused = false;
	}

	c_stop_watch_template(__int64 initial_time, bool start_paused)
	{
		m_total_time = 0;
		m_start_time = initial_time;
		m_paused = start_paused;
	}

	__int64 start()
	{
		__int64 result = total_elapsed_time_in_cycles();

		if (m_paused)
		{
			m_paused = false;
			m_start_time = t_traits::get_absolute_time();
		}

		return result;
	}

	__int64 hold()
	{
		if (!m_paused)
		{
			m_total_time += get_current_delta();
			m_paused = true;
		}

		return m_total_time;
	}

	__int64 reset()
	{
		__int64 result = stop();

		start();

		return result;
	}

	__int64 stop()
	{
		__int64 result = hold();

		m_total_time = 0;

		return result;
	}

	bool paused() const
	{
		return m_paused;
	}

	__int64 get_current_delta() const
	{
		__int64 result = 0;

		match_assert(STOP_WATCH_H, 91, !m_paused);

		result = t_traits::get_absolute_time() - m_start_time;

		if (result < 0)
		{
			result = 0;
		}

		return result;
	}

	__int64 total_elapsed_time_in_cycles() const
	{
		__int64 result = m_total_time;

		if (!m_paused)
		{
			result += get_current_delta();
		}

		return result;
	}

private:
	__int64 m_total_time;
	__int64 m_start_time;
	bool m_paused;
};

class c_default_stop_watch_traits
{
public:
	static __int64 get_absolute_time();
	static __int64 cycles_per_second();
};

/* Counts only the time of the current thread: in the kernel on the Xbox, outside of it on Windows. */
class c_thread_stop_watch_traits
{
public:
	static __int64 get_absolute_time();
	static __int64 cycles_per_second();
};

/* Counts game ticks. */
class c_game_time_stop_watch_traits
{
public:
	static __int64 get_absolute_time();
	static __int64 cycles_per_second();
};

#endif // __STOP_WATCH_H__
