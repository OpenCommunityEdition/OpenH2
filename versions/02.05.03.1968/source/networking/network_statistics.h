#ifndef __NETWORK_STATISTICS_H__
#define __NETWORK_STATISTICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

class c_network_statistics
{
public:
	c_network_statistics(long period_duration_msec);
	~c_network_statistics(void);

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

/* ---------- inline code */

inline c_network_statistics::c_network_statistics(long period_duration_msec)
{
	match_assert("..\\..\\source\\networking\\network_statistics.h", 67, period_duration_msec>0);

	m_period_duration_msec = period_duration_msec;
	m_interval_duration_msec = m_period_duration_msec / k_network_statistics_interval_count;
	m_period_inverse_seconds = 1000.0f / (real)m_period_duration_msec;
	reset();
}

inline c_network_statistics::~c_network_statistics(void)
{
}

#endif // __NETWORK_STATISTICS_H__
