/*
NETWORK_STATISTICS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\networking\\network_statistics.cpp"

/* ---------- public code */

void c_network_statistics::reset(void)
{
	m_total_events = 0;
	m_total_values = 0;
	m_current_interval_start_timestamp = 0;
	csmemset(&m_current_interval, 0, sizeof(m_current_interval));
	m_next_interval_index = 0;
	csmemset(m_stored_intervals, 0, sizeof(m_stored_intervals));
	csmemset(&m_stored_total, 0, sizeof(m_stored_total));
}

void c_network_statistics::add_event(long value)
{
	match_assert(THIS_FILE, 35, value>=0);

	check_interval_rollover();
	m_total_events++;
	m_total_values += value;
	m_current_interval.events++;
	m_current_interval.total_values += value;
}

unsigned __int64 c_network_statistics::total_events(void) const
{
	return m_total_events;
}

unsigned __int64 c_network_statistics::total_values(void) const
{
	return m_total_values;
}

real c_network_statistics::average_events_per_second(void)
{
	check_interval_rollover();
	return (real)m_stored_total.events * m_period_inverse_seconds;
}

real c_network_statistics::average_values_per_second(void)
{
	check_interval_rollover();
	return (real)m_stored_total.total_values * m_period_inverse_seconds;
}

void c_network_statistics::check_interval_rollover(void)
{
	unsigned long current_timestamp = network_time_get();

	if (m_current_interval_start_timestamp == 0)
	{
		m_current_interval_start_timestamp = current_timestamp;
	}

	while (current_timestamp >= m_current_interval_start_timestamp + m_interval_duration_msec)
	{
		match_assert(THIS_FILE, 99, m_next_interval_index>=0 && m_next_interval_index<k_network_statistics_interval_count);
		m_stored_total.events -= m_stored_intervals[m_next_interval_index].events;
		m_stored_total.total_values -= m_stored_intervals[m_next_interval_index].total_values;
		match_assert(THIS_FILE, 104, m_stored_total.events>=0);
		match_assert(THIS_FILE, 105, m_stored_total.total_values>=0);
		m_stored_total.events += m_current_interval.events;
		m_stored_total.total_values += m_current_interval.total_values;
		m_stored_intervals[m_next_interval_index] = m_current_interval;
		m_next_interval_index = (m_next_interval_index + 1) % k_network_statistics_interval_count;
		m_current_interval_start_timestamp += m_interval_duration_msec;
		m_current_interval.events = 0;
		m_current_interval.total_values = 0;
	}
}
