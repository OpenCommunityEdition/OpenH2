/*
NETWORK_STATISTICS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"

/* ---------- macros */

#define THIS_FILE "\\halo2\\source\\networking\\network_statistics.cpp"

/* ---------- public code */

void c_network_time_statistics::initialize(
	long period_duration_msec)
{
	match_assert(THIS_FILE, 18, period_duration_msec>0);

	m_period_duration_msec = period_duration_msec;
	m_interval_duration_msec = m_period_duration_msec / k_network_statistics_interval_count;
	real period_duration = (real)m_period_duration_msec;
	m_period_inverse_seconds = 1000.0f / period_duration;
	reset();
}

void c_network_time_statistics::reset(
	void)
{
	m_total_events = 0;
	m_total_values = 0;
	m_current_interval_start_timestamp = 0;
	csmemset(&m_current_interval, 0, sizeof(m_current_interval));
	m_next_interval_index = 0;
	csmemset(m_stored_intervals, 0, sizeof(m_stored_intervals));
	csmemset(&m_stored_total, 0, sizeof(m_stored_total));
}

void c_network_time_statistics::add_event(
	long value)
{
	match_assert(THIS_FILE, 51, value>=0);

	check_interval_rollover();
	m_total_events++;
	m_total_values += value;
	m_current_interval.events++;
	m_current_interval.total_values += value;
}

unsigned __int64 c_network_time_statistics::total_events(
	void) const
{
	return m_total_events;
}

unsigned __int64 c_network_time_statistics::total_values(
	void) const
{
	return m_total_values;
}

real c_network_time_statistics::average_events_per_second(
	void)
{
	check_interval_rollover();
	return (real)m_stored_total.events * m_period_inverse_seconds;
}

real c_network_time_statistics::average_values_per_second(
	void)
{
	check_interval_rollover();
	return (real)m_stored_total.total_values * m_period_inverse_seconds;
}

void c_network_time_statistics::check_interval_rollover(
	void)
{
	unsigned long current_timestamp = network_time_get();
	long intervals_elapsed = 0;

	match_assert(THIS_FILE, 109, m_period_duration_msec>0);

	if (m_current_interval_start_timestamp == 0)
	{
		m_current_interval_start_timestamp = current_timestamp;
	}

	if (current_timestamp >= m_current_interval_start_timestamp + m_interval_duration_msec)
	{
		match_assert(THIS_FILE, 119, m_interval_duration_msec>0);
		intervals_elapsed = (current_timestamp - m_current_interval_start_timestamp) / m_interval_duration_msec;
	}

	if (intervals_elapsed > k_network_statistics_interval_count)
	{
		/* an original bug: m_current_interval is not cleared, so its old events count for the new period */
		m_stored_total.events = 0;
		m_stored_total.total_values = 0;
		csmemset(m_stored_intervals, 0, sizeof(m_stored_intervals));
		m_current_interval_start_timestamp = current_timestamp;
	}
	else
	{
		while (current_timestamp >= m_current_interval_start_timestamp + m_interval_duration_msec)
		{
			match_assert(THIS_FILE, 135, m_next_interval_index>=0 && m_next_interval_index<k_network_statistics_interval_count);
			m_stored_total.events -= m_stored_intervals[m_next_interval_index].events;
			m_stored_total.total_values -= m_stored_intervals[m_next_interval_index].total_values;
			match_assert(THIS_FILE, 140, m_stored_total.events>=0);
			match_assert(THIS_FILE, 141, m_stored_total.total_values>=0);
			m_stored_total.events += m_current_interval.events;
			m_stored_total.total_values += m_current_interval.total_values;
			m_stored_intervals[m_next_interval_index] = m_current_interval;
			m_next_interval_index = (m_next_interval_index + 1) % k_network_statistics_interval_count;
			m_current_interval_start_timestamp += m_interval_duration_msec;
			m_current_interval.events = 0;
			m_current_interval.total_values = 0;
		}
	}
}

void c_network_window_statistics::initialize(
	long window_size)
{
	match_assert(THIS_FILE, 167, window_size>0);
	match_assert(THIS_FILE, 168, window_size<=k_network_statistics_maximum_window_size);

	m_window_size = window_size;
	reset();
}

void c_network_window_statistics::reset(
	void)
{
	unsigned long current_timestamp = network_time_get();
	long entry_index;

	match_assert(THIS_FILE, 183, m_window_size>0);

	for (entry_index = 0; entry_index < m_window_size; entry_index++)
	{
		m_window_entries[entry_index].timestamp = current_timestamp;
		m_window_entries[entry_index].value = 0;
	}

	m_window_next_entry = 0;
	m_window_total_values = 0;
	m_window_aperture_msec = 0;
}

void c_network_window_statistics::add_event(
	long value)
{
	unsigned long current_timestamp = network_time_get();

	match_assert(THIS_FILE, 203, m_window_size>0);
	match_assert(THIS_FILE, 204, m_window_next_entry>=0 && m_window_next_entry<m_window_size);

	m_window_aperture_msec = network_time_difference_msec(m_window_entries[m_window_next_entry].timestamp, current_timestamp);
	match_assert(THIS_FILE, 208, m_window_aperture_msec>=0);
	match_assert(THIS_FILE, 211, m_window_total_values>=m_window_entries[m_window_next_entry].value);

	m_window_total_values -= m_window_entries[m_window_next_entry].value;
	m_window_entries[m_window_next_entry].timestamp = current_timestamp;
	m_window_entries[m_window_next_entry].value = value;
	m_window_total_values += value;
	m_window_next_entry = (m_window_next_entry + 1) % m_window_size;
}

long c_network_window_statistics::window_size(
	void) const
{
	match_assert(THIS_FILE, 229, m_window_size>0);
	return m_window_size;
}

long c_network_window_statistics::window_aperture_msec(
	void) const
{
	return m_window_aperture_msec;
}

real c_network_window_statistics::average_values_in_window(
	void)
{
	match_assert(THIS_FILE, 242, m_window_size>0);
	real total_values = (real)m_window_total_values;
	return total_values / m_window_size;
}
