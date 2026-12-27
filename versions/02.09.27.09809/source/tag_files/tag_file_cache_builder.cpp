/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "geometry/geometry_definitions_new.h"
#include "memory/array.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "memory/static_arrays.h"
#include "tag_files/files.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_file_cache_builder.h"
#include "tag_files/tag_file_cache_internals.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_files_sync_host_target.h"
#include "tag_files/tag_groups.h"
#include "geometry/geometry_block.h"
#include "toolbox/simple_persist_streams.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\tag_file_cache_builder.cpp"

enum
{
	k_tag_file_cache_page_count = 0x80000,
	k_maximum_tag_file_cache_blocks = 24000,
	k_tag_file_cache_growth_bits = 26,
	k_target_write_buffer_size = 0x1000000,
	k_minimum_tag_cache_buffer_size = 0x1000000,
	k_tag_file_cache_disk_cache_signature = 'tfdk',
	k_tag_file_cache_disk_cache_version = 0,
	k_number_of_tag_cache_types = 7
};

/* ---------- types */

/* The names of these classes and functions are inferred, those of most members are from assertions. */

class c_disk_tag_file_cache_builder : public c_tag_file_cache_builder
{
public:
	c_disk_tag_file_cache_builder(unsigned long flags, char const *target_file_name);

	virtual ~c_disk_tag_file_cache_builder();
	virtual void clear();
	virtual void flush(c_sync_target *target);
	virtual bool file_is_valid(tag_file_index_file const *file) const;
	virtual bool get_dirty_group_tags(array_template<unsigned long> *out_dirty_group_tags) const;
	virtual bool remove_file(tag_file_index_file *file);
	virtual bool add_file(tag_file_index_file *file, c_sync_target *target, char const *remote_path);
	virtual bool persist(c_persist_stream *persist_stream) const;

	bool restore(c_persist_stream *persist_stream);
	bool store_cache_data(c_sync_target *target, tag_file_index_file *file, void const *data, long data_size);

private:
	void delete_block(long cache_block_index);
	long new_block(c_sync_target *target, long size);
	void write_cache_data(c_sync_target *target, long offset, void const *data, long data_size);

	array_template<unsigned long> m_dirty_group_tags;
	bool m_restored;
	bool m_unload_tags;
	bool m_can_grow;
	array_template<byte> m_write_buffer;
	array_template<byte> m_temporary_buffer;
	s_data_array *m_cache_blocks;
	s_lruv_cache *m_disk_cache;
	c_static_string<256> m_target_file_name;
	c_static_array<char, k_target_write_buffer_size> m_target_write_buffer;
	long m_target_file_offset;
	long m_target_write_buffer_position;
};

/* Collects the resources of one tag. */
class c_tag_cache_data_writer : public c_tag_file_cache_writer
{
public:
	c_tag_cache_data_writer(tag_file_index_file *file, array_template<byte> *write_buffer, array_template<byte> *temporary_buffer, c_flags_no_init<long, unsigned long, k_number_of_tag_cache_types> cache_types);

	virtual long round_up_read_size(long offset);
	virtual void *get_scratch_space(long size, long *buffer_size);
	virtual bool write(long type, void const *data, long size, long *out_tag_file_cache_offset);

	bool commit(c_disk_tag_file_cache_builder *builder, c_sync_target *target);

private:
	void reserve(long size);

	tag_file_index_file *m_file;
	c_flags_no_init<long, unsigned long, k_number_of_tag_cache_types> m_cache_types;
	array_template<byte> *m_write_buffer;
	array_template<byte> *m_temporary_buffer;
	long m_size;
};

class c_disk_cache_chunk_reader : public c_tag_file_cache_chunk_reader
{
public:
	c_disk_cache_chunk_reader(array_template<unsigned long> *out_dirty_group_tags, s_data_array **out_cache_blocks, s_lruv_cache *disk_cache);

	bool disk_cache_read() const
	{
		return m_disk_cache_read;
	}

protected:
	virtual void handle_chunk(unsigned long signature, long version, c_persist_stream *chunk_stream);

private:
	s_lruv_cache *m_disk_cache;
	bool m_disk_cache_read;
};

/* ---------- prototypes */

static bool tag_file_cache_block_locked(long block_index);

/* ---------- globals */

/* makes the vertex buffers of the xbox; its name is a guess */
extern geometry_vertex_buffer_interface const tag_vertex_buffer_interface;

/* ---------- code */

static bool tag_file_cache_block_locked(
	long block_index)
{
	return true;
}

c_disk_tag_file_cache_builder::c_disk_tag_file_cache_builder(
	unsigned long flags,
	char const *target_file_name) :
	m_restored(false),
	m_unload_tags(!TEST_BIT(flags, 2)),
	m_can_grow(true),
	m_target_file_offset(0),
	m_target_write_buffer_position(0)
{
	m_target_file_name.set(target_file_name);
	m_disk_cache = lruv_new("tag file cache", k_tag_file_cache_page_count, k_tag_file_cache_page_bits, k_maximum_tag_file_cache_blocks, NULL, tag_file_cache_block_locked, NULL, THIS_FILE, 155, g_normal_allocation);
	m_cache_blocks = data_new("tag file cache blocks", k_maximum_tag_file_cache_blocks, sizeof(s_tag_file_cache_block), 0, THIS_FILE, 161, g_normal_allocation);
	data_make_valid(m_cache_blocks);
}

c_disk_tag_file_cache_builder::~c_disk_tag_file_cache_builder()
{
	data_dispose(m_cache_blocks, THIS_FILE, 170);
	lruv_delete(m_disk_cache, THIS_FILE, 171);
}

bool c_disk_tag_file_cache_builder::restore(
	c_persist_stream *persist_stream)
{
	match_assert(THIS_FILE, 179, persist_stream);

	bool success = false;
	c_disk_cache_chunk_reader chunk_reader(&m_dirty_group_tags, &m_cache_blocks, m_disk_cache);

	chunk_reader.read_chunks(persist_stream);
	if (chunk_reader.group_versions_read() && chunk_reader.cache_blocks_read() && chunk_reader.disk_cache_read())
	{
		success = lruv_verify_slave_data_array(m_disk_cache, m_cache_blocks);
	}

	if (success)
	{
		m_restored = true;
	}
	else
	{
		clear();
	}

	return success;
}

void c_disk_tag_file_cache_builder::clear()
{
	m_dirty_group_tags.clear();
	for (tag_group *group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		if (group->postprocess_on_sync)
		{
			m_dirty_group_tags.new_element() = group->group_tag;
		}
	}
	data_delete_all(m_cache_blocks);
	lruv_flush(m_disk_cache);
	m_restored = false;
}

void c_disk_tag_file_cache_builder::flush(
	c_sync_target *target)
{
	if (m_target_write_buffer_position > 0)
	{
		if (target->write_file(m_target_file_name.get_string(), m_target_file_offset, m_target_write_buffer.get_elements(), m_target_write_buffer_position))
		{
			m_target_file_offset = NONE;
			m_target_write_buffer_position = 0;
		}
		else
		{
			error(_error_silent, "### ERROR failed to write cache data to target!!!");
		}
	}
}

void c_disk_tag_file_cache_builder::write_cache_data(
	c_sync_target *target,
	long offset,
	void const *data,
	long data_size)
{
	match_assert(THIS_FILE, 250, (dword)offset==align_up(offset, k_tag_file_cache_page_bits));
	match_assert(THIS_FILE, 251, (dword)data_size==align_up(data_size, k_tag_file_cache_page_bits));

	if (m_target_write_buffer_position > 0 &&
		(dword)offset != align_up(m_target_file_offset + m_target_write_buffer_position, k_tag_file_cache_page_bits))
	{
		flush(target);
	}
	if (m_target_write_buffer_position <= 0)
	{
		m_target_file_offset = offset;
		m_target_write_buffer_position = 0;
	}

	match_assert(THIS_FILE, 264, (dword)offset==align_up(m_target_file_offset+m_target_write_buffer_position, k_tag_file_cache_page_bits));

	long remaining_size = data_size;
	long data_position = 0;

	while (remaining_size > 0)
	{
		long copy_size = MIN(remaining_size, k_target_write_buffer_size - m_target_write_buffer_position);

		match_assert(THIS_FILE, 271, copy_size>=0);

		if (copy_size > 0)
		{
			csmemcpy(&m_target_write_buffer[m_target_write_buffer_position], (char const *)data + data_position, copy_size);
			m_target_write_buffer_position += copy_size;
			remaining_size -= copy_size;
			data_position += copy_size;
		}

		match_assert(THIS_FILE, 281, m_target_write_buffer_position<=k_target_write_buffer_size);

		if (m_target_write_buffer_position == k_target_write_buffer_size)
		{
			long next_offset = m_target_file_offset + k_target_write_buffer_size;

			flush(target);
			if (remaining_size > 0)
			{
				m_target_file_offset = next_offset;
			}
		}
	}
}

bool c_disk_tag_file_cache_builder::get_dirty_group_tags(
	array_template<unsigned long> *out_dirty_group_tags) const
{
	match_assert(THIS_FILE, 302, out_dirty_group_tags);

	out_dirty_group_tags->copy_from(&m_dirty_group_tags);

	return true;
}

bool c_disk_tag_file_cache_builder::file_is_valid(
	tag_file_index_file const *file) const
{
	bool valid = true;

	if (m_restored && file->cache_file_block_index != NONE)
	{
		valid = datum_try_and_get(m_cache_blocks, file->cache_file_block_index) != NULL;
	}

	return valid;
}

bool c_disk_tag_file_cache_builder::add_file(
	tag_file_index_file *file,
	c_sync_target *target,
	char const *remote_path)
{
	bool success = false;
	tag_group *group = tag_group_get(file->group_tag);

	match_assert(THIS_FILE, 344, group->postprocess_on_sync);
	match_assert(THIS_FILE, 345, group->cache_type_flags!=0);

	geometry_vertex_buffer_interface const *old_interface = geometry_vertex_buffer_interface_set(&tag_vertex_buffer_interface);
	c_stop_watch stop_watch;
	long tag_index = tag_load(file->group_tag, file->name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_orphan_bit) | FLAG(_tag_load_without_default_bit));

	if (tag_index != NONE)
	{
		c_flags<long, unsigned long, k_number_of_tag_cache_types> cache_types;

		cache_types.set_unsafe(group->cache_type_flags);

		c_tag_cache_data_writer writer(file, &m_write_buffer, &m_temporary_buffer, cache_types);

		if (((bool (*)(long, c_tag_file_cache_writer *))group->postprocess_on_sync)(tag_index, &writer))
		{
			if (writer.commit(this, target))
			{
				char temporary_name[256];
				char temporary_path[256];

				if (tag_file_create_unique_name(file->group_tag, file->name, temporary_name, temporary_path) && tag_rename(tag_index, temporary_name))
				{
					s_file_reference temporary_file;

					if (tag_save(tag_index))
					{
						success = target->copy_file_to(temporary_path, remote_path, false);
					}
					else
					{
						error(_error_silent, "### WARNING couldn't save %s.%s to a temporary file", file->name, group->name);
					}
					file_delete(file_reference_create_from_path(&temporary_file, temporary_path, false));
				}
				else
				{
					error(_error_silent, "### WARNING couldn't create temporary file for %s.%s", file->name, group->name);
				}
			}
			else
			{
				error(_error_silent, "### WARNING couldn't commit cacheable data from %s.%s for xsyncing", file->name, group->name);
			}
		}
		else
		{
			error(_error_silent, "### WARNING couldn't postprocess %s.%s for xsyncing", file->name, group->name);
		}
		tag_unload(tag_index);
	}
	else
	{
		error(_error_silent, "### WARNING couldn't load %s.%s for xsyncing", file->name, group->name);
	}

	geometry_vertex_buffer_interface_set(old_interface);
	if (m_unload_tags)
	{
		string_id_reset();
		tag_groups_unload_all();
	}

	return success;
}

bool c_disk_tag_file_cache_builder::persist(
	c_persist_stream *persist_stream) const
{
	bool success = false;
	c_persist_chunk_writer chunk_writer(persist_stream);

	if (tag_file_cache_persist_blocks(&chunk_writer, m_cache_blocks))
	{
		c_persist_stream *chunk_stream = chunk_writer.begin_chunk(k_tag_file_cache_disk_cache_signature, k_tag_file_cache_disk_cache_version, lruv_persist_compact_size(m_disk_cache));

		if (chunk_stream)
		{
			if (lruv_persist(m_disk_cache, chunk_stream))
			{
				success = true;
			}
			else
			{
				error(_error_silent, "### ERROR couldn't save tag file disk cache");
			}
			chunk_writer.end_chunk(chunk_stream);
		}
	}

	return success;
}

void c_disk_tag_file_cache_builder::delete_block(
	long cache_block_index)
{
	if (cache_block_index != NONE)
	{
		lruv_block_delete(m_disk_cache, cache_block_index);
		datum_delete(m_cache_blocks, cache_block_index);
	}
}

bool c_disk_tag_file_cache_builder::remove_file(
	tag_file_index_file *file)
{
	if (m_restored)
	{
		delete_block(file->cache_file_block_index);
	}
	file->cache_file_block_index = NONE;

	return true;
}

bool c_disk_tag_file_cache_builder::store_cache_data(
	c_sync_target *target,
	tag_file_index_file *file,
	void const *data,
	long data_size)
{
	bool success = true;

	if (m_restored)
	{
		delete_block(file->cache_file_block_index);
	}
	file->cache_file_block_index = NONE;

	if (data_size > 0)
	{
		long cache_block_index = new_block(target, data_size);

		if (cache_block_index != NONE)
		{
			s_tag_file_cache_block const *cache_block = (s_tag_file_cache_block const *)datum_get(m_cache_blocks, cache_block_index);

			write_cache_data(target, cache_block->offset, data, data_size);
			file->cache_file_block_index = cache_block_index;
		}
		else
		{
			success = false;
		}
	}

	return success;
}

long c_disk_tag_file_cache_builder::new_block(
	c_sync_target *target,
	long size)
{
	long new_cache_block_index;

	do
	{
		new_cache_block_index = lruv_block_new(m_disk_cache, size, 0);
		if (new_cache_block_index != NONE)
		{
			long check_cache_block_index = datum_new_at_index(m_cache_blocks, new_cache_block_index);

			match_assert(THIS_FILE, 531, check_cache_block_index==new_cache_block_index);

			s_tag_file_cache_block *cache_block = (s_tag_file_cache_block *)datum_get(m_cache_blocks, check_cache_block_index);

			cache_block->size = size;
			cache_block->offset = lruv_block_get_address(m_disk_cache, new_cache_block_index);
		}
		else if (m_can_grow)
		{
			unsigned long old_size = lruv_get_page_count(m_disk_cache) << k_tag_file_cache_page_bits;
			unsigned long new_size = align_up(old_size + size, k_tag_file_cache_growth_bits);

			if (new_size > old_size)
			{
				if (target->create_file(m_target_file_name.get_string(), new_size, false, false))
				{
					lruv_resize(m_disk_cache, new_size >> k_tag_file_cache_page_bits);
				}
				else
				{
					error(_error_silent, "### ERROR could not grow tag file cache");
					m_can_grow = false;
				}
			}
			else
			{
				error(_error_silent, "### ERROR tag file cache way too big.");
				m_can_grow = false;
			}
		}
	}
	while (m_can_grow && new_cache_block_index == NONE);

	if (new_cache_block_index == NONE)
	{
		error(_error_silent, "### ERROR ran out of space in the disk cache, try xsync-clean");
	}

	return new_cache_block_index;
}

c_tag_cache_data_writer::c_tag_cache_data_writer(
	tag_file_index_file *file,
	array_template<byte> *write_buffer,
	array_template<byte> *temporary_buffer,
	c_flags_no_init<long, unsigned long, k_number_of_tag_cache_types> cache_types) :
	m_file(file),
	m_cache_types(cache_types),
	m_write_buffer(write_buffer),
	m_temporary_buffer(temporary_buffer),
	m_size(0)
{
	match_assert(THIS_FILE, 595, m_write_buffer->element_size==1);
	match_assert(THIS_FILE, 596, m_temporary_buffer->element_size==1);
}

long c_tag_cache_data_writer::round_up_read_size(
	long offset)
{
	return align_up(offset, k_tag_file_cache_page_bits);
}

void *c_tag_cache_data_writer::get_scratch_space(
	long size,
	long *buffer_size)
{
	match_assert(THIS_FILE, 609, buffer_size);

	size = MAX(size, k_minimum_tag_cache_buffer_size);
	if ((unsigned long)size > m_temporary_buffer->size())
	{
		m_temporary_buffer->resize_fill(size, 0);
	}
	*buffer_size = m_temporary_buffer->count;

	return m_temporary_buffer->elements;
}

bool c_tag_cache_data_writer::write(
	long type,
	void const *data,
	long size,
	long *out_tag_file_cache_offset)
{
	bool success = false;
	bool data_valid = !size || data;

	match_assert(THIS_FILE, 630, out_tag_file_cache_offset);

	if (data_valid)
	{
		long offset = round_up_read_size(m_size);

		if (m_cache_types.test(type))
		{
			long new_size = round_up_read_size(offset + size);

			reserve(new_size);
			if (m_size <= offset && (unsigned long)new_size <= m_write_buffer->size())
			{
				csmemcpy(m_write_buffer->elements + offset, data, size);
				m_size = new_size;
				*out_tag_file_cache_offset = offset;
				success = true;
			}
			else
			{
				error(_error_silent, "### WARNING could not resize write buffer while xsyncing '%s.%s'", m_file->name, tag_group_get(m_file->group_tag)->name);
			}
		}
		else
		{
			match_vassert(THIS_FILE, 656, false, "writing out invalid cache data for this tag group (update the cache_type_flags in the tag group)");
		}
	}
	else
	{
		error(_error_silent, "### WARNING could not write null cache data while xsyncing '%s.%s'", m_file->name, tag_group_get(m_file->group_tag)->name);
	}

	return success;
}

bool c_tag_cache_data_writer::commit(
	c_disk_tag_file_cache_builder *builder,
	c_sync_target *target)
{
	return builder->store_cache_data(target, m_file, m_write_buffer->get_elements(), m_size);
}

void c_tag_cache_data_writer::reserve(
	long size)
{
	size = MAX(size, k_minimum_tag_cache_buffer_size);
	if (m_write_buffer->size() < (unsigned long)size)
	{
		long new_size = m_write_buffer->count;

		while (new_size < size)
		{
			new_size = 2 * new_size + 2;
		}
		m_write_buffer->resize_fill(new_size, 0);
	}
}

c_disk_cache_chunk_reader::c_disk_cache_chunk_reader(
	array_template<unsigned long> *out_dirty_group_tags,
	s_data_array **out_cache_blocks,
	s_lruv_cache *disk_cache) :
	c_tag_file_cache_chunk_reader(out_dirty_group_tags, out_cache_blocks, NULL, false),
	m_disk_cache(disk_cache),
	m_disk_cache_read(false)
{
	match_assert(THIS_FILE, 701, m_disk_cache);
}

void c_disk_cache_chunk_reader::handle_chunk(
	unsigned long signature,
	long version,
	c_persist_stream *chunk_stream)
{
	if (signature != k_tag_file_cache_disk_cache_signature)
	{
		c_tag_file_cache_chunk_reader::handle_chunk(signature, version, chunk_stream);
	}
	else if (!m_disk_cache_read && version == k_tag_file_cache_disk_cache_version && lruv_restore(m_disk_cache, chunk_stream, true))
	{
		m_disk_cache_read = true;
	}
}

c_tag_file_cache_builder *tag_file_cache_builder_new(
	unsigned long flags,
	c_persist_stream *persist_stream,
	char const *cache_file_name)
{
	c_disk_tag_file_cache_builder *builder = new c_disk_tag_file_cache_builder(flags, cache_file_name);

	if (persist_stream)
	{
		builder->restore(persist_stream);
	}
	else
	{
		builder->clear();
	}

	return builder;
}

void tag_file_cache_builder_delete(
	c_tag_file_cache_builder *builder)
{
	delete builder;
}
