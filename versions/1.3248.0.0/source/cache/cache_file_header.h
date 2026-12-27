#pragma once

#include "cseries/cseries.h"

class c_allocation_base;

struct s_cache_file_compression_block
{
	long size;
	long offset;
};

struct s_cache_file_compression_info
{
	long m_block_size;
	long m_base_offset;
	long unknown08;
	long m_block_count;
	s_cache_file_compression_block *m_blocks;

	long get_block_index(long uncompressed_offset) const;
	long get_block_offset(long uncompressed_offset) const;
	s_cache_file_compression_block const *get_block(long uncompressed_offset) const;
	unsigned long get_blocks_size() const;
	bool allocate_blocks(c_allocation_base *allocation);
	void free_blocks(c_allocation_base *allocation);
};

/* Partial layout of the original engine's MCC map header. */
struct s_cache_file_header
{
	long header_signature;
	long version;
	long size;
	byte engine;
	byte unknown0D[7];
	long total_tags_size;
	short scenario_type;
	byte unknown1A[2];
	byte flags[4];
	long debug_tag_name_count;
	byte unknown24[12];
	long string_id_count;
	long string_id_data_offset;
	long string_id_data_count;
	long string_id_index_offset;
	byte unknown40[4];
	long minor_version_number;
	byte unknown48[0x48];
	char build_number[32];
	char name[32];
	byte unknownD0[0x204];
	long tags_header_size;
	byte unknown2D8[0xC];
	long language_packs_offset;
	long language_packs_size;
	long custom_sound_gestalt_index;
	long geometry_data_offset;
	long geometry_data_size;
	byte unknown2F8[4];
	unsigned long checksum;
	byte unknown300[8];
	s_cache_file_compression_info compression_info;
	byte unknown320[0x5C];
	long footer_signature;

	bool is_compressed() const
	{
		return (flags[0] & 1) != 0;
	}

	bool initialize_compression();
	void dispose_compression();
};

static_assert(sizeof(s_cache_file_header) == 0x380);
