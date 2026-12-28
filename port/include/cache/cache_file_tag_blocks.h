#ifndef OPENH2_CACHE_FILE_TAG_BLOCKS_H
#define OPENH2_CACHE_FILE_TAG_BLOCKS_H
#pragma once

/* A map can share a block across tags. Bound it by the loaded tag data. */
template<typename element_type>
inline bool cache_file_tag_block_valid(tag_block const &block)
{
	if (!block.count)
		return true;
	s_cache_file_header const *header = cache_files_get_header();
	unsigned long offset = (unsigned long)block.address - (unsigned long)cache_file_globals_get_tags_header();
	return block.count > 0 && block.address && !((unsigned long)block.address % alignof(element_type)) &&
		offset >= (unsigned long)(header->total_tags_size - header->tag_data_size) &&
		offset < (unsigned long)header->total_tags_size &&
		(unsigned long)block.count <= (header->total_tags_size - offset) / sizeof(element_type);
}

#endif
