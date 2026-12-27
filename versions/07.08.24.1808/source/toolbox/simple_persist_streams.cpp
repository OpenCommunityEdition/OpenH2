/* ---------- headers */

#include "cseries/cseries.h"
#include "toolbox/simple_persist_streams.h"

/* ---------- constants */

#define THIS_FILE "..\\toolbox\\simple_persist_streams.cpp"

/* ---------- code */

bool c_simple_file_persist_stream::read(void *buffer, long size)
{
	bool success = false;

	if (size >= 0 && m_open && file_read_from_position(&m_file_reference, m_position, size, true, buffer))
	{
		m_position += size;
		success = true;
	}

	return success;
}

bool c_simple_file_persist_stream::write(void const *buffer, long size)
{
	bool success = false;

	if (size >= 0 && m_open && file_write_to_position(&m_file_reference, m_position, size, buffer))
	{
		m_position += size;
		success = true;
	}

	return success;
}

bool c_simple_file_persist_stream::move_position(long offset)
{
	bool success = false;

	if (m_open)
	{
		m_position += offset;
		success = true;
	}

	return success;
}

bool c_simple_file_persist_stream::set_position(unsigned long position)
{
	bool success = false;

	if (m_open)
	{
		m_position = position;
		success = true;
	}

	return success;
}

bool c_simple_file_persist_stream::get_position(unsigned long *out_position)
{
	bool success = m_open;

	if (m_open)
	{
		*out_position = m_position;
	}

	return success;
}

bool c_simple_file_persist_stream::get_total_size(unsigned long *out_total_size)
{
	return m_open && file_get_size(&m_file_reference, out_total_size);
}

bool c_simple_file_persist_stream::close()
{
	bool success = false;

	if (m_open && file_close(&m_file_reference))
	{
		success = true;
		m_open = false;
		m_position = NONE;
	}

	return success;
}

bool c_simple_file_persist_stream::open(unsigned long open_flags)
{
	unsigned long error_code;

	if (!file_exists(&m_file_reference) && TEST_BIT(open_flags, _permission_write_bit))
	{
		file_create_parent_directories_if_not_present(&m_file_reference);
		file_create(&m_file_reference);
	}

	m_open = file_open(&m_file_reference, open_flags, &error_code);
	if (m_open)
	{
		m_position = 0;
	}

	return m_open;
}

bool c_simple_file_persist_stream::set_total_size(unsigned long total_size)
{
	return m_open && file_set_eof(&m_file_reference, total_size);
}

void c_simple_file_persist_stream::get_file_reference(s_file_reference *out_file_reference) const
{
	match_assert(THIS_FILE, 171, out_file_reference);

	file_reference_copy(out_file_reference, &m_file_reference);
}

c_relative_persist_stream::c_relative_persist_stream(c_persist_stream *parent_stream, unsigned long parent_offset, unsigned long total_size) :
	m_parent_stream(parent_stream),
	m_parent_offset(parent_offset),
	m_total_size(total_size),
	m_position(0)
{
	match_assert(THIS_FILE, 187, m_parent_stream);
}

bool c_relative_persist_stream::read(void *buffer, long size)
{
	bool success = false;

	if (size >= 0 &&
		m_position <= m_total_size &&
		m_position + size <= m_total_size &&
		m_parent_stream->set_position(m_parent_offset + m_position) &&
		m_parent_stream->read(buffer, size))
	{
		m_position += size;
		success = true;
	}

	return success;
}

bool c_relative_persist_stream::write(void const *buffer, long size)
{
	bool success = false;

	if (size >= 0 &&
		m_position <= m_total_size &&
		m_position + size <= m_total_size &&
		m_parent_stream->set_position(m_parent_offset + m_position) &&
		m_parent_stream->write(buffer, size))
	{
		m_position += size;
		success = true;
	}

	return success;
}

bool c_relative_persist_stream::move_position(long offset)
{
	bool success = false;

	if (m_position + offset <= m_total_size)
	{
		m_position += offset;
		success = true;
	}

	return success;
}

bool c_relative_persist_stream::set_position(unsigned long position)
{
	bool success = false;

	if (position <= m_total_size)
	{
		m_position = position;
		success = true;
	}

	return success;
}

bool c_relative_persist_stream::get_position(unsigned long *out_position)
{
	*out_position = m_position;

	return true;
}

bool c_relative_persist_stream::get_total_size(unsigned long *out_total_size)
{
	*out_total_size = m_total_size;

	return true;
}

c_dynamic_memory_persist_stream::c_dynamic_memory_persist_stream(array_template<byte> *array, bool can_grow) :
	m_array(array),
	m_position(0),
	m_can_grow(can_grow)
{
}

bool c_dynamic_memory_persist_stream::ensure_total_size(unsigned long total_size)
{
	bool success = false;

	if (m_can_grow && total_size > m_array->size())
	{
		m_array->resize(total_size);
	}

	if (total_size <= m_array->size())
	{
		success = true;
	}

	return success;
}

bool c_dynamic_memory_persist_stream::read(void *buffer, long size)
{
	bool success = false;

	if (size >= 0 && m_position <= m_array->size() && m_position + size <= m_array->size())
	{
		csmemcpy(buffer, m_array->get_element(m_position), size);
		m_position += size;
		success = true;
	}

	return success;
}

bool c_dynamic_memory_persist_stream::write(void const *buffer, long size)
{
	bool success = false;

	if (size >= 0 && ensure_total_size(m_position + size))
	{
		csmemcpy(m_array->get_element(m_position), buffer, size);
		m_position += size;
		success = true;
	}

	return success;
}

bool c_dynamic_memory_persist_stream::move_position(long offset)
{
	bool success = false;

	if (m_position + offset <= m_array->size())
	{
		m_position += offset;
		success = true;
	}

	return success;
}

bool c_dynamic_memory_persist_stream::set_position(unsigned long position)
{
	bool success = false;

	if (position <= m_array->size())
	{
		m_position = position;
		success = true;
	}

	return success;
}

bool c_dynamic_memory_persist_stream::get_position(unsigned long *out_position)
{
	match_assert(THIS_FILE, 347, out_position);
	*out_position = m_position;

	return true;
}

bool c_dynamic_memory_persist_stream::get_total_size(unsigned long *out_total_size)
{
	match_assert(THIS_FILE, 355, out_total_size);
	*out_total_size = m_array->size();

	return true;
}

c_persist_chunk_writer::c_persist_chunk_writer(c_persist_stream *persist_stream) :
	m_persist_stream(persist_stream),
	m_position(0)
{
	match_assert(THIS_FILE, 394, m_persist_stream);
}

c_persist_stream *c_persist_chunk_writer::begin_chunk(unsigned long signature, long version, unsigned long size)
{
	c_persist_stream *chunk_stream = NULL;
	s_persist_chunk_header header;

	header.signature = signature;
	header.version = version;
	header.size = size;

	if (m_persist_stream->set_position(m_position) && m_persist_stream->write(&header, sizeof(header)))
	{
		m_position += sizeof(header);
		chunk_stream = new c_relative_persist_stream(m_persist_stream, m_position, size);
		m_position += size;
	}

	return chunk_stream;
}

void c_persist_chunk_writer::end_chunk(c_persist_stream *chunk_stream)
{
	if (chunk_stream)
	{
		c_relative_persist_stream *relative_stream = (c_relative_persist_stream *)chunk_stream;

		delete relative_stream;
	}
}

void c_persist_chunk_reader::read_chunks(c_persist_stream *persist_stream)
{
	unsigned long total_size;

	match_assert(THIS_FILE, 437, persist_stream);

	if (persist_stream->get_total_size(&total_size))
	{
		unsigned long position = 0;

		while (position < total_size)
		{
			s_persist_chunk_header header;

			if (persist_stream->set_position(position) && persist_stream->read(&header, sizeof(header)))
			{
				position += sizeof(header);
				if (position + header.size <= total_size)
				{
					c_relative_persist_stream chunk_stream(persist_stream, position, header.size);

					handle_chunk(header.signature, header.version, &chunk_stream);
					position += header.size;
				}
				else
				{
					break;
				}
			}
		}
	}
}

c_simple_file_persist_stream::c_simple_file_persist_stream(char const *path, unsigned long open_flags) :
	m_open(false)
{
	file_reference_create_from_path(&m_file_reference, path, false);
	open(open_flags);
}

c_simple_file_persist_stream::c_simple_file_persist_stream(s_file_reference const *directory, char const *name, unsigned long open_flags) :
	m_open(false)
{
	file_reference_create(&m_file_reference, NONE);
	file_reference_copy(&m_file_reference, directory);
	file_reference_set_name(&m_file_reference, name);
	open(open_flags);
}

c_simple_file_persist_stream::~c_simple_file_persist_stream()
{
	if (m_open)
	{
		close();
	}
}
