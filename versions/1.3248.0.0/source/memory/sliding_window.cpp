#define CSERIES_ASSERT_ACTION_LOOP
/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/sliding_window.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\sliding_window.cpp"

/* ---------- public code */

bool c_sliding_window::initialized() const
{
	return m_initialized;
}

long c_sliding_window::current_size() const
{
	long size = m_leading_sequence_number - m_trailing_sequence_number;

	match_assert(THIS_FILE, 26, m_initialized);
	match_assert(THIS_FILE, 27, size>=0 && size<=m_size);

	return size;
}

bool c_sliding_window::full() const
{
	return current_size() >= m_size;
}

bool c_sliding_window::empty() const
{
	return current_size() == 0;
}

long c_sliding_window::newest_sequence_number() const
{
	match_assert(THIS_FILE, 50, m_initialized);

	return m_leading_sequence_number;
}

long c_sliding_window::oldest_sequence_number() const
{
	match_assert(THIS_FILE, 58, m_initialized);
	match_assert(THIS_FILE, 59, !empty());

	return m_trailing_sequence_number + 1;
}

long c_sliding_window::trailing_edge() const
{
	match_assert(THIS_FILE, 67, m_initialized);

	return m_trailing_sequence_number;
}

long c_sliding_window::get_storage_index(long sequence_number) const
{
	long storage_index = NONE;

	match_assert(THIS_FILE, 77, m_initialized);

	if (sequence_number > m_trailing_sequence_number && sequence_number <= m_leading_sequence_number)
	{
		long index_in_window = sequence_number - (m_trailing_sequence_number + 1);

		match_assert(THIS_FILE, 85, index_in_window>=0 && index_in_window<current_size());
		match_assert(THIS_FILE, 88, m_window.size()==m_size);
		match_assert(THIS_FILE, 89, m_window.count()==current_size());

		storage_index = (m_window.first_element() + index_in_window) % m_size;
		match_assert(THIS_FILE, 92, storage_index>=0 && storage_index<m_size);
	}

	return storage_index;
}

void c_sliding_window::reset(bool initialize, long initial_sequence_number)
{
	m_leading_sequence_number = initial_sequence_number;
	m_trailing_sequence_number = initial_sequence_number;
	m_window.clear();
	m_initialized = initialize;
}

void c_sliding_window::close(long new_trailing_edge)
{
	match_assert(THIS_FILE, 123, m_initialized);
	match_assert(THIS_FILE, 126, new_trailing_edge >= m_trailing_sequence_number);
	match_assert(THIS_FILE, 127, new_trailing_edge <= m_leading_sequence_number);

	long amount_to_close = new_trailing_edge - m_trailing_sequence_number;

	match_assert(THIS_FILE, 131, amount_to_close>=0 && amount_to_close<m_size);

	if (amount_to_close > 0)
	{
		m_window.remove_elements(amount_to_close);
		m_trailing_sequence_number = new_trailing_edge;
	}

	match_assert(THIS_FILE, 140, m_window.count()==current_size());
}

void c_sliding_window::open(long new_leading_edge)
{
	match_assert(THIS_FILE, 149, m_initialized);
	match_assert(THIS_FILE, 152, new_leading_edge >= m_leading_sequence_number);

	match_assert(THIS_FILE, 155, new_leading_edge >= m_trailing_sequence_number);
	match_assert(THIS_FILE, 156, new_leading_edge <= m_trailing_sequence_number + m_size);

	if (new_leading_edge > m_leading_sequence_number)
	{
		m_window.add_elements(new_leading_edge - m_leading_sequence_number);
		m_leading_sequence_number = new_leading_edge;
	}

	match_assert(THIS_FILE, 165, m_window.count()==current_size());
}
