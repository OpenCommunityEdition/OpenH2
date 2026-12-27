#ifndef __SIMULATION_QUEUE_H__
#define __SIMULATION_QUEUE_H__
#pragma once

#include "cseries/cseries.h"

enum
{
	_simulation_queue_element_type_none = 0,
	_simulation_queue_element_type_event = 1,
	_simulation_queue_element_type_entity_creation = 2,
	_simulation_queue_element_type_entity_update = 3,
	_simulation_queue_element_type_entity_deletion = 4,
	_simulation_queue_element_type_entity_promotion = 5,
	_simulation_queue_element_type_game_global_event = 6,
	_simulation_queue_element_type_game_global_bookkeeping_event = 7,
	_simulation_queue_element_type_player_event = 8,
	_simulation_queue_element_type_player_update = 9,
	_simulation_queue_element_type_gamestates_delete = 10,
	_simulation_queue_element_type_unknown11 = 11,
	k_simulation_queue_element_type_count = 12,
	k_simulation_queue_element_data_size_max = 1024,
	k_simulation_queue_count_max = 4096,
	k_simulation_queue_size_max = 0x20000,
	k_simulation_queue_max_encoded_size = 0xE7FF
};

struct s_simulation_queue_element
{
	long type;
	long data_size;
	byte *data;
	s_simulation_queue_element *next;
};

class c_bitstream;

class c_simulation_queue
{
public:
	void initialize();
	void dispose();
	void clear();
	void allocate(long size, s_simulation_queue_element **element_out);
	void encode(c_bitstream *bitstream) const;
	bool decode(c_bitstream *bitstream);
	void transfer(c_simulation_queue *simulation_queue);
	bool compare(c_simulation_queue const *queue) const;
	bool contains(long type) const;
	void deallocate(s_simulation_queue_element *element);
	void enqueue(s_simulation_queue_element *element);
	void dequeue(s_simulation_queue_element **element_out);
	void get_statistics(real *size_fraction, real *count_fraction) const;
	s_simulation_queue_element const *get_first() const;
	s_simulation_queue_element const *get_next(s_simulation_queue_element const *element) const;
	long allocated_count() const;
	long allocated_size_in_bytes() const;
	long allocated_encoded_size_in_bytes() const;
	long allocated_encoded_size_in_bytes_after_add(long size) const;
	long queued_count() const;
	long queued_size_in_bytes() const;
	long queued_encoded_size_in_bytes() const;
	long queued_encoded_size_in_bytes_after_add(long size) const;

private:
	friend class c_simulation_world;
	static long get_element_size(s_simulation_queue_element const *element);

	bool m_initialized;
	long m_allocated_count;
	long m_allocated_size;
	long m_queued_count;
	long m_size;
	s_simulation_queue_element *m_head;
	s_simulation_queue_element *m_tail;
};

static_assert(sizeof(s_simulation_queue_element) == 0x18, "s_simulation_queue_element");
static_assert(sizeof(c_simulation_queue) == 0x28, "c_simulation_queue");

#endif // __SIMULATION_QUEUE_H__
