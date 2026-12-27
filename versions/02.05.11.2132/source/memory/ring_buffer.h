#ifndef __RING_BUFFER_H__
#define __RING_BUFFER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

class c_ring_buffer
{
public:
	c_ring_buffer(long maximum_size)
	{
		ring_size = maximum_size;
		clear();
	}

	~c_ring_buffer()
	{
	}

	long size() const;
	long count() const;
	bool empty() const;
	bool full() const;
	long first_element() const;
	long next_element(long element_index) const;
	void clear();
	long add_element();
	long remove_element();
	long add_elements(long add_element_count);
	long remove_elements(long remove_element_count);

private:
	long ring_size;
	long head_index;
	long element_count;
};

class c_ring_stream
{
public:
	c_ring_stream(long storage_size, byte *storage_buffer, bool enforce_block_boundaries)
	{
		match_assert("..\\..\\source\\memory\\ring_buffer.h", 130, storage_size>0);
		match_assert("..\\..\\source\\memory\\ring_buffer.h", 131, storage_buffer);

		ring_size = storage_size;
		storage = storage_buffer;
#ifdef DEBUG
		block_boundaries_enforced = enforce_block_boundaries;
#endif
		clear();
	}

	~c_ring_stream()
	{
	}

	void attach(long storage_size, byte *storage_buffer);
	bool attached() const;
	long size() const;
	long current_size() const;
	bool empty() const;
	bool can_add_block(long block_size) const;
	void clear();
	long add_block(long block_size, void const *block_data);
	void retrieve_block(long block_index, long block_size, void *block_buffer);
	void remove_block(long block_size, void *block_buffer);

private:
	void write_data_internal(long write_offset, long write_size, void const *write_buffer);
	void read_data_internal(long read_offset, long read_size, void *read_buffer);
#ifdef DEBUG
	void write_garbage_internal(long garbage_offset, long garbage_size);
#endif

#ifdef DEBUG
	bool block_boundaries_enforced;
#endif
	long ring_size;
	byte *storage;
	long start_offset;
	long data_size;
};

#endif // __RING_BUFFER_H__
