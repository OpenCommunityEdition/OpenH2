#ifndef __SLIDING_WINDOW_H__
#define __SLIDING_WINDOW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/ring_buffer.h"

/* ---------- types */

class c_sliding_window
{
public:
	c_sliding_window(long window_size) :
		m_window(window_size)
	{
		m_initialized = false;
		m_size = window_size;
	}

	~c_sliding_window()
	{
	}

	bool initialized() const;
	long current_size() const;
	bool full() const;
	bool empty() const;
	long newest_sequence_number() const;
	long oldest_sequence_number() const;
	long trailing_edge() const;
	long get_storage_index(long sequence_number) const;
	void reset(bool initialize, long initial_sequence_number);
	void close(long new_trailing_edge);
	void open(long new_leading_edge);

private:
	bool m_initialized;
	long m_size;
	long m_leading_sequence_number;
	long m_trailing_sequence_number;
	c_ring_buffer m_window;
};

#endif // __SLIDING_WINDOW_H__
