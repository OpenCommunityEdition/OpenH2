#ifndef __NETWORK_STATISTICS_H__
#define __NETWORK_STATISTICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

class c_network_time_statistics
{
public:
	c_network_time_statistics(void)
	{
		m_period_duration_msec = 0;
		m_interval_duration_msec = 0;
		m_period_inverse_seconds = 0.0f;
	}

	~c_network_time_statistics(void)
	{
	}

	void initialize(long period_duration_msec);
	void reset(void);
	void add_event(long value);
	unsigned __int64 total_events(void) const;
	unsigned __int64 total_values(void) const;
	real average_events_per_second(void);
	real average_values_per_second(void);

private:
	static long const k_network_statistics_interval_count = 20;

	struct s_statistics_interval
	{
		long events;
		long total_values;
	};

	void check_interval_rollover(void);

	unsigned __int64 m_total_events;
	unsigned __int64 m_total_values;
	unsigned long m_current_interval_start_timestamp;
	s_statistics_interval m_current_interval;
	long m_period_duration_msec;
	long m_interval_duration_msec;
	real m_period_inverse_seconds;
	long m_next_interval_index;
	s_statistics_interval m_stored_intervals[k_network_statistics_interval_count];
	s_statistics_interval m_stored_total;
};

class c_network_window_statistics
{
public:
	c_network_window_statistics(void)
	{
		m_window_size = 0;
	}

	~c_network_window_statistics(void)
	{
	}

	void initialize(long window_size);
	void reset(void);
	void add_event(long value);
	long window_size(void) const;
	long window_aperture_msec(void) const;
	real average_values_in_window(void);

private:
	static long const k_network_statistics_maximum_window_size = 32;

	struct s_statistics_window_entry
	{
		unsigned long timestamp;
		long value;
	};

	long m_window_size;
	long m_window_next_entry;
	s_statistics_window_entry m_window_entries[k_network_statistics_maximum_window_size];
	long m_window_total_values;
	long m_window_aperture_msec;
};

#endif // __NETWORK_STATISTICS_H__
