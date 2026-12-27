#pragma once

#include "cache/cache_file_header.h"
#include "memory/wrapped_arrays.h"

struct cache_file_tags_header;

struct s_cache_file_memory_globals
{
	bool tags_loaded;
	bool custom_map;
	void *tag_cache_base_address;
	s_cache_file_header *header;
	cache_file_tags_header *tags_header;
	c_wrapped_array<long> debug_tag_name_offsets;
	c_wrapped_array<char> debug_tag_name_strings_buffer;
};

extern s_cache_file_memory_globals g_cache_file_memory_globals;
