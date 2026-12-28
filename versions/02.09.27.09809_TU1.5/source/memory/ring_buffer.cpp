/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/ring_buffer.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\memory\\ring_buffer.cpp"

enum
{
	k_ring_stream_block_signature = 'ring',
	k_ring_stream_garbage = 0xCD
};

/* ---------- types */

struct s_ring_stream_block_signature
{
	long signature;
	long block_size;
};

/* ---------- public code */

long c_ring_buffer::size() const
{
	return ring_size;
}

long c_ring_buffer::count() const
{
	match_assert(THIS_FILE, 25, element_count>=0 && element_count<=ring_size);

	return element_count;
}

bool c_ring_buffer::empty() const
{
	return count() == 0;
}

bool c_ring_buffer::full() const
{
	return count() == ring_size;
}

long c_ring_buffer::first_element() const
{
	return empty() ? NONE : head_index;
}

long c_ring_buffer::next_element(long element_index) const
{
	long next_element_index = NONE;

	if (element_index != NONE)
	{
		long element_position = (element_index - head_index + ring_size) % ring_size;

		if (element_position >= 0 && element_position < element_count - 1)
		{
			next_element_index = (element_index + 1) % ring_size;
		}
	}

	return next_element_index;
}

void c_ring_buffer::clear()
{
	head_index = 0;
	element_count = 0;
}

long c_ring_buffer::add_element()
{
	long new_index;

	match_assert(THIS_FILE, 81, !full());

	new_index = (head_index + element_count) % ring_size;
	element_count++;

	return new_index;
}

long c_ring_buffer::remove_element()
{
	long out_index = NONE;

	if (!empty())
	{
		out_index = head_index;
		head_index = (head_index + 1) % ring_size;
		element_count--;
	}

	return out_index;
}

long c_ring_buffer::add_elements(long add_element_count)
{
	long start_index;

	match_assert(THIS_FILE, 110, add_element_count>0 && add_element_count<=ring_size);
	match_assert(THIS_FILE, 111, element_count + add_element_count <= ring_size);

	start_index = (head_index + element_count) % ring_size;
	element_count += add_element_count;

	return start_index;
}

long c_ring_buffer::remove_elements(long remove_element_count)
{
	long out_index = NONE;

	match_assert(THIS_FILE, 123, remove_element_count>0 && remove_element_count<=ring_size);

	if (element_count >= remove_element_count)
	{
		out_index = head_index;
		head_index = (head_index + remove_element_count) % ring_size;
		element_count -= remove_element_count;
	}

	return out_index;
}

void c_ring_stream::attach(long storage_size, byte *storage_buffer)
{
	match_assert(THIS_FILE, 141, !attached());
	match_assert(THIS_FILE, 142, storage_size>0);
	match_assert(THIS_FILE, 143, storage_buffer);

	ring_size = storage_size;
	storage = storage_buffer;
	clear();
}

void c_ring_stream::detach()
{
	match_assert(THIS_FILE, 156, attached());

	ring_size = 0;
	storage = NULL;
}

void c_ring_stream::set_enforcement(bool enforce_block_boundaries)
{
	match_assert(THIS_FILE, 166, !attached());

#ifdef DEBUG
	block_boundaries_enforced = enforce_block_boundaries;
#endif
}

bool c_ring_stream::attached() const
{
	return storage != NULL;
}

long c_ring_stream::size() const
{
	match_assert(THIS_FILE, 183, attached());

	return ring_size;
}

long c_ring_stream::current_size() const
{
	match_assert(THIS_FILE, 190, attached());
	match_assert(THIS_FILE, 191, data_size>=0 && data_size<=ring_size);

	return data_size;
}

bool c_ring_stream::empty() const
{
	match_assert(THIS_FILE, 198, attached());

	return current_size() == 0;
}

bool c_ring_stream::can_add_block(long block_size) const
{
	long block_data_size = block_size;

	match_assert(THIS_FILE, 207, attached());

#ifdef DEBUG
	if (block_boundaries_enforced)
	{
		block_data_size += sizeof(s_ring_stream_block_signature);
	}
#endif

	return current_size() + block_data_size <= size();
}

void c_ring_stream::clear()
{
	match_assert(THIS_FILE, 221, attached());

	start_offset = 0;
	data_size = 0;
#ifdef DEBUG
	write_garbage_internal(0, ring_size);
#endif
}

long c_ring_stream::add_block(long block_size, void const *block_data)
{
	long block_index = NONE;

	match_assert(THIS_FILE, 241, attached());

	if (can_add_block(block_size))
	{
		long block_offset;
		long block_data_size;

		block_index = (start_offset + data_size) % ring_size;
		block_offset = block_index;
		block_data_size = block_size;

#ifdef DEBUG
		if (block_boundaries_enforced)
		{
			s_ring_stream_block_signature signature;

			signature.signature = k_ring_stream_block_signature;
			signature.block_size = block_size;

			write_data_internal(block_offset, sizeof(signature), &signature);
			block_offset = (block_offset + sizeof(signature)) % ring_size;
			block_data_size += sizeof(signature);
		}
#endif

		if (block_size > 0)
		{
			write_data_internal(block_offset, block_size, block_data);
		}

		match_assert(THIS_FILE, 274, data_size+block_data_size <= ring_size);
		data_size += block_data_size;
	}

	return block_index;
}

void c_ring_stream::retrieve_block(long block_index, long block_size, void *block_buffer)
{
	long block_offset = block_index;

	match_assert(THIS_FILE, 289, attached());
	match_assert(THIS_FILE, 292, block_index>=0 && block_index<ring_size);

#ifdef DEBUG
	if (block_boundaries_enforced)
	{
		s_ring_stream_block_signature signature;

		read_data_internal(block_offset, sizeof(signature), &signature);
		match_assert(THIS_FILE, 301, signature.signature==k_ring_stream_block_signature);
		match_assert(THIS_FILE, 302, signature.block_size==block_size);

		block_offset = (block_offset + sizeof(signature)) % ring_size;
	}
#endif

	if (block_buffer)
	{
		read_data_internal(block_offset, block_size, block_buffer);
	}
}

#ifdef OPENH2_NATIVE
/* port: enforced streams include the block signature in data_size. */
bool c_ring_stream::can_remove_block(long block_size)
{
	if (!attached() || block_size < 0 || block_size > data_size)
		return false;
#ifdef DEBUG
	if (block_boundaries_enforced)
	{
		s_ring_stream_block_signature signature;
		if (data_size - block_size < (long)sizeof(signature))
			return false;
		read_data_internal(start_offset, sizeof(signature), &signature);
		return signature.signature == k_ring_stream_block_signature && signature.block_size == block_size;
	}
#endif
	return true;
}
#endif

void c_ring_stream::remove_block(long block_size, void *block_buffer)
{
	long block_data_size = block_size;

	match_assert(THIS_FILE, 324, attached());

	retrieve_block(start_offset, block_size, block_buffer);

#ifdef DEBUG
	if (block_boundaries_enforced)
	{
		block_data_size += sizeof(s_ring_stream_block_signature);
	}
#endif

#ifdef DEBUG
	write_garbage_internal(start_offset, block_data_size);
#endif

	match_assert(THIS_FILE, 342, data_size>=block_data_size);
	start_offset = (start_offset + block_data_size) % ring_size;
	data_size -= block_data_size;
}

void c_ring_stream::write_data_internal(long write_offset, long write_size, void const *write_buffer)
{
	byte const *write_data = (byte const *)write_buffer;
	long first_write_length;
	long second_write_length;

	{
		long start_relative_offset = (write_offset - start_offset + ring_size) % ring_size;

		match_assert(THIS_FILE, 365, start_relative_offset>=data_size);
		match_assert(THIS_FILE, 366, start_relative_offset+write_size<=ring_size);
	}

	first_write_length = MIN(ring_size - write_offset, write_size);
	second_write_length = write_size - first_write_length;

	if (first_write_length > 0)
	{
		csmemcpy(storage + write_offset, write_data, first_write_length);
	}

	if (second_write_length > 0)
	{
		csmemcpy(storage, write_data + first_write_length, second_write_length);
	}
}

void c_ring_stream::read_data_internal(long read_offset, long read_size, void *read_buffer)
{
	byte *read_data = (byte *)read_buffer;
	long first_read_length;
	long second_read_length;

	{
		long start_relative_offset = (read_offset - start_offset + ring_size) % ring_size;

		match_assert(THIS_FILE, 400, start_relative_offset+read_size<=data_size);
	}

	first_read_length = MIN(ring_size - read_offset, read_size);
	second_read_length = read_size - first_read_length;

	if (first_read_length > 0)
	{
		csmemcpy(read_data, storage + read_offset, first_read_length);
	}

	if (second_read_length > 0)
	{
		csmemcpy(read_data + first_read_length, storage, second_read_length);
	}
}

#ifdef DEBUG
void c_ring_stream::write_garbage_internal(long garbage_offset, long garbage_size)
{
	long first_write_length = MIN(ring_size - garbage_offset, garbage_size);
	long second_write_length = garbage_size - first_write_length;

	match_assert(THIS_FILE, 429, storage);

	if (first_write_length > 0)
	{
		csmemset(storage + garbage_offset, k_ring_stream_garbage, first_write_length);
	}

	if (second_write_length > 0)
	{
		csmemset(storage, k_ring_stream_garbage, second_write_length);
	}
}
#endif
