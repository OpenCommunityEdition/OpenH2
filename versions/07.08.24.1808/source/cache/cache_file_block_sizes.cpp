/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_file_block_sizes.h"
#include "decorators/decorators.h"

/* An object of its own in the original, between those of wdp.cpp and cache_file_resource_database.cpp; the name of the file is ours. */

/* ---------- globals */

#define VERIFY_TAG_BLOCK_SIZE(block_name, element_size, cache_file_size) { #element_size, cache_file_size },
s_cache_file_block_size const cache_file_block_sizes[] =
{
#include "tag_files/tag_group_redemption_list.h"
};
#undef VERIFY_TAG_BLOCK_SIZE

long const number_of_cache_file_block_sizes = NUMBEROF(cache_file_block_sizes);
