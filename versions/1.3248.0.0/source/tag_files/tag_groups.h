#pragma once

#include "tag_files/string_ids.h"
#include "tag_files/tag_types.h"

struct s_cache_file_header;

class c_old_string_id
{
public:
	bool is_string(char const *string) const;
	char const *get_string() const;

	string_id m_id;
};

bool tag_reference_is_valid(tag_reference const *reference);
void *tag_data_get_pointer(tag_data const *data, long offset, long size);
void *tag_block_get_element_with_size(tag_block const *block, long index, long element_size);
void *tag_block_get_range_with_size(tag_block const *block, long index, long count, long element_size);
void *tag_block_get_element_within_range_with_size(tag_block const *block, long offset_index, long base_index, long count, long element_size);
void string_id_convert_string(char *string);
bool string_id_load_strings(s_cache_file_header *header);
string_id string_id_exists(char const *string);
char *string_id_get_string(string_id id, char *buffer);
char const *string_id_get_string_const(string_id id);
string_id string_id_exists_exact(char const *string);

enum
{
	k_first_shared_tag_index = 17000
};

char const *tag_get_name(long tag_index);
char const *tag_reference_get_short_name(tag_reference const *reference);
long tag_reference_get_index(tag_reference const *reference);
long tag_absolute_index_from_shared_index(long absolute_shared_index);
bool tag_absolute_index_is_local(long absolute_tag_index);
bool tag_absolute_index_is_shared(long absolute_tag_index);
long tag_absolute_index_to_shared_index(long absolute_tag_index);
bool tag_index_is_local(long tag_index);
bool tag_index_is_shared(long tag_index);
long tag_index_to_shared_index(long tag_index);
void tag_address_set_geometry_cache(void *address, long size);

#include "tag_files/tag_group_access.h"
