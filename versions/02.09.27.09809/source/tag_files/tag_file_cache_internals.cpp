/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/array.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_file_cache_internals.h"
#include "tag_files/tag_file_cache_versions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\tag_file_cache_internals.cpp"

enum
{
	k_tag_file_cache_group_versions_signature = 'tfgr',
	k_tag_file_cache_group_versions_version = 1,
	k_tag_file_cache_blocks_signature = 'tfbk',
	k_tag_file_cache_blocks_version = 0
};

/* ---------- types */

typedef c_flags<long, unsigned long, k_number_of_tag_file_cache_types> c_tag_file_cache_type_flags;

struct s_tag_file_cache_group_version
{
	unsigned long group_tag;
	c_tag_file_cache_type_flags cache_types;
};

struct s_tag_file_cache_group_versions_header
{
	long cache_type_count;
	long group_count;
};

/* ---------- prototypes */

s_data_array *tag_file_cache_blocks_new(long maximum_count, c_allocation_base *allocation);
static bool tag_file_cache_group_is_dirty(s_tag_file_cache_group_version const *group_version, c_tag_file_cache_versions const *old_versions, c_tag_file_cache_versions const *current_versions);

/* ---------- code */

s_data_array *tag_file_cache_blocks_new(long maximum_count, c_allocation_base *allocation)
{
	return data_new("tag file cache blocks", maximum_count, sizeof(s_tag_file_cache_block), 0, THIS_FILE, 48, allocation);
}

c_tag_file_cache_chunk_reader::c_tag_file_cache_chunk_reader(
	array_template<unsigned long> *out_dirty_group_tags,
	s_data_array **out_cache_blocks,
	c_allocation_base *allocation,
	bool initialize_cache_blocks) :
	m_out_dirty_group_tags(out_dirty_group_tags),
	m_out_cache_blocks(out_cache_blocks),
	m_allocation(allocation),
	m_initialize_cache_blocks(initialize_cache_blocks),
	m_group_versions_read(false),
	m_cache_blocks_read(false)
{
	match_assert(THIS_FILE, 63, m_out_dirty_group_tags);
	match_assert(THIS_FILE, 64, m_out_cache_blocks);
	match_assert(THIS_FILE, 65, !m_initialize_cache_blocks || m_allocation);
	match_assert(THIS_FILE, 66, m_initialize_cache_blocks || *m_out_cache_blocks);
}

static bool tag_file_cache_group_is_dirty(
	s_tag_file_cache_group_version const *group_version,
	c_tag_file_cache_versions const *old_versions,
	c_tag_file_cache_versions const *current_versions)
{
	match_assert(THIS_FILE, 76, group_version);
	match_assert(THIS_FILE, 77, old_versions);
	match_assert(THIS_FILE, 78, current_versions);

	bool dirty = true;


	if (tag_group_get(group_version->group_tag)->cache_type_flags == group_version->cache_types.get_unsafe())
	{
		dirty = false;
		for (long cache_type = 0; cache_type < k_number_of_tag_file_cache_types; cache_type++)
		{
			if (group_version->cache_types.test(cache_type) && (*old_versions)[cache_type] != (*current_versions)[cache_type])
			{
				dirty = true;
				break;
			}
		}
	}

	return dirty;
}

bool tag_file_cache_persist_blocks(c_persist_chunk_writer *chunk_writer, s_data_array const *cache_blocks)
{
	bool success = true;

	{
		s_tag_file_cache_group_versions_header header = {};
		c_tag_file_cache_versions versions;

		for (tag_group const *group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			header.group_count++;
		}
		header.cache_type_count = k_number_of_tag_file_cache_types;
		tag_file_cache_get_versions(&versions);

		long size = sizeof(header) + sizeof(versions) + header.group_count * sizeof(s_tag_file_cache_group_version);

		c_persist_stream *chunk_stream = chunk_writer->begin_chunk(
			k_tag_file_cache_group_versions_signature,
			k_tag_file_cache_group_versions_version,
			size);
		if (chunk_stream)
		{
			if (chunk_stream->write(&header, sizeof(header)) && chunk_stream->write(&versions, sizeof(versions)))
			{
				for (tag_group const *group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
				{
					s_tag_file_cache_group_version group_version;

					group_version.group_tag = group->group_tag;
					group_version.cache_types.set_unsafe(group->cache_type_flags);
					if (!chunk_stream->write(&group_version, sizeof(group_version)))
					{
						success = false;
						error(_error_silent, "### ERROR failed to persist tag file cache group versions");
						break;
					}
				}
			}
			chunk_writer->end_chunk(chunk_stream);
		}
	}

	if (success)
	{
		long block_count = cache_blocks->count;

		c_persist_stream *chunk_stream = chunk_writer->begin_chunk(
			k_tag_file_cache_blocks_signature,
			k_tag_file_cache_blocks_version,
			data_persist_compact_size(cache_blocks) + sizeof(block_count));
		if (chunk_stream)
		{
			if (!chunk_stream->write(&block_count, sizeof(block_count)) || !data_persist(cache_blocks, chunk_stream, NULL))
			{
				success = false;
				error(_error_silent, "### ERROR failed to persist tag file cache blocks");
			}
			chunk_writer->end_chunk(chunk_stream);
		}
	}

	return success;
}

void c_tag_file_cache_chunk_reader::handle_chunk(unsigned long signature, long version, c_persist_stream *chunk_stream)
{
	switch (signature)
	{
	case k_tag_file_cache_group_versions_signature:
		if (!m_group_versions_read && (version == 0 || version == k_tag_file_cache_group_versions_version))
		{
			s_tag_file_cache_group_versions_header header;
			c_tag_file_cache_versions old_versions;
			c_tag_file_cache_versions current_versions;

			old_versions.set_all(NONE);
			switch (version)
			{
			case 0:
				/* the first version had the number of groups, eight versions and no number of them */
				if (!chunk_stream->read(&header.group_count, sizeof(header.group_count)) || !chunk_stream->read(&old_versions, sizeof(old_versions)))
				{
					return;
				}
				chunk_stream->move_position(sizeof(long));
				header.cache_type_count = k_number_of_tag_file_cache_types + 1;
				break;
			case k_tag_file_cache_group_versions_version:
				if (!chunk_stream->read(&header, sizeof(header)) || !chunk_stream->read(&old_versions, MIN(header.cache_type_count, k_number_of_tag_file_cache_types) * sizeof(long)))
				{
					return;
				}
				if (header.cache_type_count > k_number_of_tag_file_cache_types)
				{
					chunk_stream->move_position((header.cache_type_count - k_number_of_tag_file_cache_types) * sizeof(long));
				}
				break;
			default:
				return;
			}

			m_group_versions_read = true;
			m_out_dirty_group_tags->clear();
			tag_file_cache_get_versions(&current_versions);
			for (long group_index = 0; group_index < header.group_count; group_index++)
			{
				s_tag_file_cache_group_version group_version;

				if (!chunk_stream->read(&group_version, sizeof(group_version)))
				{
					m_group_versions_read = false;
					break;
				}
				if (tag_group_get(group_version.group_tag) && tag_file_cache_group_is_dirty(&group_version, &old_versions, &current_versions))
				{
					m_out_dirty_group_tags->new_element() = group_version.group_tag;
				}
			}
		}
		break;

	case k_tag_file_cache_blocks_signature:
		if (!m_cache_blocks_read && version == k_tag_file_cache_blocks_version)
		{
			long maximum_count;

			if (chunk_stream->read(&maximum_count, sizeof(maximum_count)))
			{
				if (m_initialize_cache_blocks)
				{
					*m_out_cache_blocks = tag_file_cache_blocks_new(maximum_count, m_allocation);
				}
				if (*m_out_cache_blocks && data_restore(*m_out_cache_blocks, chunk_stream, NULL))
				{
					m_cache_blocks_read = true;
				}
			}
		}
		break;
	}
}
