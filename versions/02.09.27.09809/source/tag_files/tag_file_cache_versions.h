#ifndef __TAG_FILE_CACHE_VERSIONS_H__
#define __TAG_FILE_CACHE_VERSIONS_H__
#pragma once

/* The names of this file are inferred. */

/* ---------- headers */

#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_number_of_tag_file_cache_types = 7
};

/* ---------- types */

typedef c_static_array<long, k_number_of_tag_file_cache_types> c_tag_file_cache_versions;

/* ---------- prototypes */

void tag_file_cache_get_versions(c_tag_file_cache_versions *out_cache_versions);

#endif // __TAG_FILE_CACHE_VERSIONS_H__
