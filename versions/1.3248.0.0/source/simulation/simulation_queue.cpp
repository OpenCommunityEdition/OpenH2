#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_memory.h"
#include "simulation_queue.h"

#undef memset
#undef memcmp

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_queue.cpp"

#define QUEUE_ALLOCATION_ERROR(args) \
	do \
	{ \
		if (game_time_initialized() && (game_time_get_paused() || game_time_get_speed() == 0.0f)) \
		{ \
			NETWORK_EVENT(_network_event_level_warning, args); \
		} \
		else \
		{ \
			NETWORK_EVENT(_network_event_level_critical, args); \
		} \
	} while (0)

enum
{
	k_simulation_queue_element_block_type = 17
};

bool simulation_queue_global_event_ends_transfer(s_simulation_queue_element const *element);

void c_simulation_queue::initialize()
{
	m_allocated_count = 0;
	m_allocated_size = 0;
	m_queued_count = 0;
	m_size = 0;
	m_head = NULL;
	m_tail = NULL;
	m_initialized = true;
}

void c_simulation_queue::dispose()
{
	if (m_initialized)
	{
		clear();
		m_initialized = false;
	}
}

void c_simulation_queue::transfer(c_simulation_queue *simulation_queue)
{
	long count = simulation_queue->queued_count();

	match_assert(THIS_FILE, 54, queued_count() == 0);
	match_assert(THIS_FILE, 55, queued_size_in_bytes() == 0);
	match_assert(THIS_FILE, 58, simulation_queue->queued_count() > 0);
	match_assert(THIS_FILE, 59, simulation_queue->queued_size_in_bytes() > 0);

	for (long i = 0; i < count; i++)
	{
		s_simulation_queue_element *element = NULL;
		simulation_queue->dequeue(&element);
		simulation_queue->m_allocated_count--;
		simulation_queue->m_allocated_size -= sizeof(*element) + element->data_size;
		m_allocated_count++;
		m_allocated_size += sizeof(*element) + element->data_size;
		enqueue(element);
		if (element->type == _simulation_queue_element_type_game_global_event && simulation_queue_global_event_ends_transfer(element))
		{
			goto finished;
		}
	}

	match_assert(THIS_FILE, 91, simulation_queue->queued_count() == 0);
	match_assert(THIS_FILE, 92, simulation_queue->queued_size_in_bytes() == 0);

finished:
	match_assert(THIS_FILE, 96, queued_count() > 0);
	match_assert(THIS_FILE, 97, queued_size_in_bytes() > 0);
	match_assert(THIS_FILE, 100, simulation_queue->queued_count() >= 0);
	match_assert(THIS_FILE, 101, simulation_queue->queued_size_in_bytes() >= 0);
	match_assert(THIS_FILE, 102, simulation_queue->allocated_count() >= 0);
	match_assert(THIS_FILE, 103, simulation_queue->allocated_size_in_bytes() >= 0);
	if (simulation_queue->queued_count() == 0)
	{
		match_assert(THIS_FILE, 107, simulation_queue->queued_size_in_bytes() == 0);
	}
	m_initialized = true;
}

void c_simulation_queue::encode(c_bitstream *bitstream) const
{
	match_assert(THIS_FILE, 118, bitstream);
	match_assert(THIS_FILE, 119, m_initialized);
	match_assert(THIS_FILE, 120, m_allocated_count == m_queued_count);

	bitstream->write_integer("queue-count", m_queued_count, 12);
	bitstream->write_integer("queue-size", m_size, 17);

	s_simulation_queue_element const *element = get_first();
	long element_index = 0;
	while (element)
	{
		match_assert(THIS_FILE, 131, element_index < m_queued_count);
		match_assert(THIS_FILE, 132, element->type != _simulation_queue_element_type_none);
		match_assert(THIS_FILE, 133, VALID_INDEX(element->type, k_simulation_queue_element_type_count));
		match_assert(THIS_FILE, 134, element->data_size > 0);
		bitstream->write_integer("type", element->type, 4);
		bitstream->write_integer("size", element->data_size, 10);
		bitstream->write_raw_data("data", element->data, element->data_size * 8);
		element = get_next(element);
		element_index++;
	}
}

bool c_simulation_queue::decode(c_bitstream *bitstream)
{
	bool success = true;
	match_assert(THIS_FILE, 153, bitstream);
	match_assert(THIS_FILE, 154, !m_initialized);
	initialize();

	long count = bitstream->read_integer("queue-count", 12);
	long size = bitstream->read_integer("queue-size", 17);
	if (count < 0 || count > k_simulation_queue_count_max)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: bad queue count %d during decode", count));
		success = false;
	}
	else if (size < 0 || size > k_simulation_queue_size_max)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: bad queue size %d during decode", size));
		success = false;
	}
	else
	{
		for (long element_index = 0; element_index < count; element_index++)
		{
			long type = bitstream->read_integer("type", 4);
			long data_size = bitstream->read_integer("size", 10);
			s_simulation_queue_element *element = NULL;
			if (!VALID_INDEX(type, k_simulation_queue_element_type_count))
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: bad element type %d during decode (size %d)", type, data_size));
				success = false;
			}
			else if (type == _simulation_queue_element_type_none)
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: element type none during decode (size %d)", data_size));
				success = false;
			}
			else if (data_size <= 0)
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: bad element size %d during decode (type %d)", data_size, type));
				success = false;
			}
			else
			{
				allocate(data_size, &element);
				if (!element)
				{
					QUEUE_ALLOCATION_ERROR(("networking:simulation:queue: failed to allocate element %d/%d while decoding for queue type %d size %d", element_index, count, type, data_size));
					success = false;
				}
				else
				{
					element->type = type;
					bitstream->read_raw_data("data", element->data, element->data_size * 8);
					enqueue(element);
				}
			}
			if (!success)
			{
				break;
			}
		}

		if (count != m_queued_count)
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: queue count mismatch during decode %d!=%d", count, m_queued_count));
			success = false;
		}
		if (size != m_size)
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: size mismatch during decode %d!=%d", size, m_size));
			success = false;
		}
	}
	return success;
}

void c_simulation_queue::allocate(long size, s_simulation_queue_element **element_out)
{
	match_assert(THIS_FILE, 364, size > 0);
	match_assert(THIS_FILE, 365, element_out);
	*element_out = NULL;
	if (m_initialized)
	{
		long block_size = size + sizeof(s_simulation_queue_element);
		if (m_allocated_count + 1 >= k_simulation_queue_count_max)
		{
			QUEUE_ALLOCATION_ERROR(("networking:simulation_queue: can't allocate element, would exceed count maximum [max 0x%8X]", k_simulation_queue_count_max));
		}
		else if (m_allocated_size + block_size >= k_simulation_queue_size_max)
		{
			QUEUE_ALLOCATION_ERROR(("networking:simulation_queue: can't allocate element, would exceed size maximum [0x%08X/0x%8X]", size, k_simulation_queue_size_max));
		}
		else if (size >= k_simulation_queue_element_data_size_max)
		{
			QUEUE_ALLOCATION_ERROR(("networking:simulation_queue: can't allocate element, would exceed element size maximum [0x%08X/0x%8X]", size, k_simulation_queue_element_data_size_max));
		}
		else if (allocated_encoded_size_in_bytes_after_add(size) >= k_simulation_queue_max_encoded_size)
		{
			QUEUE_ALLOCATION_ERROR(("networking:simulation_queue: can't allocate element, would exceed encoded size maximum [0x%08X/0x%8X]", allocated_encoded_size_in_bytes_after_add(size), k_simulation_queue_max_encoded_size));
		}
		else
		{
			s_simulation_queue_element *element = (s_simulation_queue_element *)network_heap_allocate_block(THIS_FILE, 434, k_simulation_queue_element_block_type, size + sizeof(s_simulation_queue_element));
			if (!element)
			{
				char heapbuf[1024];
				csstrnzcpy(heapbuf, "UNKNOWN", sizeof(heapbuf));
				network_heap_describe(heapbuf, sizeof(heapbuf));
				NETWORK_EVENT(_network_event_level_critical, ("networking:simulation_queue: OUT OF MEMORY requesting allocation for %d bytes [%s]", size, heapbuf));
			}
			else
			{
				memset(element, 0, sizeof(*element) + size);
				element->type = _simulation_queue_element_type_none;
				element->data_size = size;
				element->data = (byte *)(element + 1);
				element->next = NULL;
				m_allocated_count++;
				m_allocated_size += block_size;
				*element_out = element;
			}
		}
	}
}

bool c_simulation_queue::compare(c_simulation_queue const *queue) const
{
	bool equal = true;
	match_assert(THIS_FILE, 273, queue);
	if (m_queued_count != queue->queued_count())
	{
		equal = false;
	}
	else if (m_size != queue->queued_size_in_bytes())
	{
		equal = false;
	}
	else
	{
		s_simulation_queue_element const *a = get_first();
		s_simulation_queue_element const *b = queue->get_first();
		while (equal && a && b)
		{
			if (a->type != b->type)
			{
				equal = false;
			}
			else if (a->data_size != b->data_size)
			{
				equal = false;
			}
			else if (memcmp(a->data, b->data, a->data_size) != 0)
			{
				equal = false;
			}
			a = get_next(a);
			b = queue->get_next(b);
		}
		if (a || b)
		{
			equal = false;
		}
	}
	return equal;
}

bool c_simulation_queue::contains(long type) const
{
	bool found = false;
	s_simulation_queue_element const *element = get_first();
	while (element)
	{
		if (element->type == type)
		{
			found = true;
			break;
		}
		element = get_next(element);
	}
	return found;
}

void c_simulation_queue::clear()
{
	if (m_initialized)
	{
		while (m_head)
		{
			s_simulation_queue_element *element_to_dequeue = NULL;
			dequeue(&element_to_dequeue);
			match_assert(THIS_FILE, 338, element_to_dequeue);
			deallocate(element_to_dequeue);
		}

		match_assert(THIS_FILE, 342, m_queued_count == 0);
		match_assert(THIS_FILE, 343, m_allocated_count == 0);
		match_assert(THIS_FILE, 344, m_size == 0);
	}
}

void c_simulation_queue::deallocate(s_simulation_queue_element *element)
{
	match_assert(THIS_FILE, 469, element);
	if (m_initialized)
	{
		match_assert(THIS_FILE, 473, element->data);
		match_assert(THIS_FILE, 474, element->data_size > 0 && element->data_size < k_simulation_queue_element_data_size_max);
		match_assert(THIS_FILE, 475, element->next == NULL);
		m_allocated_size -= sizeof(*element) + element->data_size;
		m_allocated_count--;
		match_assert(THIS_FILE, 480, allocated_size_in_bytes() >= 0);
		match_assert(THIS_FILE, 481, allocated_count() >= 0);
		network_heap_verify_block(THIS_FILE, 483, k_simulation_queue_element_block_type, element);
		network_heap_free_block(THIS_FILE, 484, k_simulation_queue_element_block_type, element);
	}
}

void c_simulation_queue::enqueue(s_simulation_queue_element *element)
{
	match_assert(THIS_FILE, 493, element);
	if (m_initialized)
	{
		match_assert(THIS_FILE, 497, element->type != _simulation_queue_element_type_none);
		match_assert(THIS_FILE, 498, VALID_INDEX(element->type, k_simulation_queue_element_type_count));
		match_assert(THIS_FILE, 499, element->data);
		match_assert(THIS_FILE, 500, element->data_size > 0);
		match_assert(THIS_FILE, 501, element->next == NULL);
		match_assert(THIS_FILE, 502, m_queued_count >= 0);
		match_assert(THIS_FILE, 503, queued_count() < k_simulation_queue_count_max);
		match_assert(THIS_FILE, 504, queued_size_in_bytes() < k_simulation_queue_size_max);
		network_heap_verify_block(THIS_FILE, 506, k_simulation_queue_element_block_type, element);
		if (m_tail == NULL)
		{
			match_assert(THIS_FILE, 510, m_head == NULL);
			match_assert(THIS_FILE, 511, m_queued_count == 0);
			m_head = element;
		}
		else
		{
			network_heap_verify_block(THIS_FILE, 517, k_simulation_queue_element_block_type, m_tail);
			m_tail->next = element;
		}
		m_tail = element;
		m_queued_count++;
		m_size += sizeof(*element) + element->data_size;

		match_assert(THIS_FILE, 526, queued_count() < k_simulation_queue_count_max);
		match_assert(THIS_FILE, 527, queued_size_in_bytes() < k_simulation_queue_size_max);
		match_assert(THIS_FILE, 528, queued_encoded_size_in_bytes() < k_simulation_queue_max_encoded_size);
	}
}

void c_simulation_queue::dequeue(s_simulation_queue_element **element_out)
{
	match_assert(THIS_FILE, 537, element_out);
	*element_out = NULL;
	if (m_initialized)
	{
		if (m_head)
		{
			match_assert(THIS_FILE, 545, m_queued_count > 0);
			match_assert(THIS_FILE, 546, m_size > 0);
			network_heap_verify_block(THIS_FILE, 548, k_simulation_queue_element_block_type, m_head);
			*element_out = m_head;
			m_head = m_head->next;
			m_queued_count--;
			m_size -= sizeof(**element_out) + (*element_out)->data_size;
			(*element_out)->next = NULL;
		}
		if (m_head == NULL)
		{
			m_tail = NULL;
		}
	}
}

void c_simulation_queue::get_statistics(real *size_fraction, real *count_fraction) const
{
	*size_fraction = (real)m_allocated_size / k_simulation_queue_size_max;
	*count_fraction = (real)m_allocated_count / k_simulation_queue_count_max;
}

s_simulation_queue_element const *c_simulation_queue::get_first() const
{
	s_simulation_queue_element const *element = NULL;
	if (queued_count() > 0)
	{
		match_assert(THIS_FILE, 686, m_head);
		network_heap_verify_block(THIS_FILE, 687, k_simulation_queue_element_block_type, m_head);
		element = m_head;
	}
	return element;
}

s_simulation_queue_element const *c_simulation_queue::get_next(s_simulation_queue_element const *element) const
{
	s_simulation_queue_element const *next = NULL;
	if (m_initialized && element)
	{
		match_assert(THIS_FILE, 703, queued_count() > 0);
		next = element->next;
		if (next)
		{
			network_heap_verify_block(THIS_FILE, 709, k_simulation_queue_element_block_type, next);
		}
	}
	return next;
}

long c_simulation_queue::get_element_size(s_simulation_queue_element const *element)
{
	match_assert(THIS_FILE, 721, element);
	return sizeof(*element) + element->data_size;
}

long c_simulation_queue::allocated_count() const
{
	long value = 0;
	if (m_initialized)
	{
		value = m_allocated_count;
	}
	return value;
}

long c_simulation_queue::allocated_size_in_bytes() const
{
	long value = 0;
	if (m_initialized)
	{
		value = m_allocated_size;
	}
	return value;
}

long c_simulation_queue::allocated_encoded_size_in_bytes() const
{
	long header_size = (36 + 14 * allocated_count()) / 8;
	return header_size + allocated_size_in_bytes() - (long)sizeof(s_simulation_queue_element) * allocated_count();
}

long c_simulation_queue::allocated_encoded_size_in_bytes_after_add(long size) const
{
	long extra_size = size + 2;
	return allocated_encoded_size_in_bytes() + extra_size;
}

long c_simulation_queue::queued_count() const
{
	long value = 0;
	if (m_initialized)
	{
		value = m_queued_count;
	}
	return value;
}

long c_simulation_queue::queued_size_in_bytes() const
{
	long value = 0;
	if (m_initialized)
	{
		value = m_size;
	}
	return value;
}

long c_simulation_queue::queued_encoded_size_in_bytes() const
{
	long header_size = (36 + 14 * queued_count()) / 8;
	return header_size + queued_size_in_bytes() - (long)sizeof(s_simulation_queue_element) * queued_count();
}

long c_simulation_queue::queued_encoded_size_in_bytes_after_add(long size) const
{
	long extra_size = size + 2;
	return queued_encoded_size_in_bytes() + extra_size;
}
