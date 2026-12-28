#ifndef OPENH2_CACHE_FILE_READS_H
#define OPENH2_CACHE_FILE_READS_H
#pragma once

/* TU reads whole sectors from the active map. Include padding in both limits. */
inline bool cache_file_read_fits(s_cache_file_header const *header, long offset, long size, long capacity)
{
	if (offset < (long)sizeof(*header) || offset % cache_file_round_up_read_size(1) ||
		offset > header->size || size <= 0 || size > capacity || size > header->size - offset)
		return false;

	long read_count = cache_file_round_up_read_size(size);
	return read_count <= capacity && read_count <= header->size - offset;
}

#endif
