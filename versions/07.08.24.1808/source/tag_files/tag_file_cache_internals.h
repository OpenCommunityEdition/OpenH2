#ifndef __TAG_FILE_CACHE_INTERNALS_H__
#define __TAG_FILE_CACHE_INTERNALS_H__
#pragma once

/* The names of this file are inferred, except those of the members in assertions. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"
#include "memory/data.h"
#include "toolbox/simple_persist_streams.h"

/* ---------- constants */

enum
{
	k_tag_file_cache_page_bits = 12
};

/* ---------- types */

class c_allocation_base;

struct s_tag_file_cache_block : s_datum_header
{
	long offset;
	long size;
};

/* Reads what tag_file_cache_persist_blocks() has written. */
class c_tag_file_cache_chunk_reader : public c_persist_chunk_reader
{
public:
	c_tag_file_cache_chunk_reader(array_template<unsigned long> *out_dirty_group_tags, s_data_array **out_cache_blocks, c_allocation_base *allocation, bool initialize_cache_blocks);

	bool group_versions_read() const
	{
		return m_group_versions_read;
	}

	bool cache_blocks_read() const
	{
		return m_cache_blocks_read;
	}

protected:
	virtual void handle_chunk(unsigned long signature, long version, c_persist_stream *chunk_stream);

private:
	array_template<unsigned long> *m_out_dirty_group_tags;
	s_data_array **m_out_cache_blocks;
	c_allocation_base *m_allocation;
	bool m_initialize_cache_blocks;
	bool m_group_versions_read;
	bool m_cache_blocks_read;
};

/* ---------- prototypes */

bool tag_file_cache_persist_blocks(c_persist_chunk_writer *chunk_writer, s_data_array const *cache_blocks);

#endif // __TAG_FILE_CACHE_INTERNALS_H__
