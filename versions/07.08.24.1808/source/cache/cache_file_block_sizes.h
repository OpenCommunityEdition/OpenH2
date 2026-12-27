#ifndef __CACHE_FILE_BLOCK_SIZES_H__
#define __CACHE_FILE_BLOCK_SIZES_H__
#pragma once

/* ---------- types */

/* An element size as its definition has it in the source, and what is left of it in the cache file. */
struct s_cache_file_block_size
{
	char const *element_size_string;
	long cache_file_element_size;
};

/* ---------- globals */

extern s_cache_file_block_size const cache_file_block_sizes[];
extern long const number_of_cache_file_block_sizes;

#endif // __CACHE_FILE_BLOCK_SIZES_H__
