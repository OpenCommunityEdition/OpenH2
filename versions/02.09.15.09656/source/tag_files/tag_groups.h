#ifndef __TAG_GROUPS_H__
#define __TAG_GROUPS_H__
#pragma once

/* ---------- macros */

#ifndef DEBUG
#define tag_block_get_range_with_size(block, index, count, element_size) tag_block_get_element_with_size(block, index, element_size)
#endif

#ifdef DEBUG
#define TAG_BLOCK_GET_ELEMENT(block, index, type) \
	((type *)tag_block_get_element_with_size(block, index, sizeof(type)))
#else
#define TAG_BLOCK_GET_ELEMENT(block, index, type) \
	(&((type *)(block)->address)[index])
#endif

#ifdef DEBUG
#define TAG_BLOCK_GET_RANGE(block, index, count, type) \
	((type *)tag_block_get_range_with_size(block, index, count, sizeof(type)))
#else
#define TAG_BLOCK_GET_RANGE(block, index, count, type) \
	TAG_BLOCK_GET_ELEMENT(block, index, type)
#endif

#ifdef DEBUG
#define TAG_DATA_GET_POINTER(data, offset, size, type) \
	((type *)tag_data_get_pointer(data, offset, size))
#else
#define TAG_DATA_GET_POINTER(data, offset, size, type) \
	((type *)((byte *)(data)->address + (offset)))
#endif

/* ---------- forward declarations */

enum string_id;
struct s_cache_file_header;

/* ---------- types */

struct tag_block
{
	long count;
	void *address;
};

struct tag_data
{
	long size;
	void *address;
};

struct tag_reference
{
	unsigned long group_tag;
	long index;
};

class c_old_string_id
{
public:
	bool is_string(char const *string) const;
	char const *get_string() const;

	string_id m_id;
};

/* ---------- prototypes */

void tag_load_missing_tags_reset(void);
void tag_load_missing_tags_report(void);
void *tag_data_get_pointer(tag_data const *data, long offset, long size);
void *tag_block_get_element_within_range_with_size(tag_block const *block, long offset_index, long base_index, long count, long element_size);
void string_id_convert_string(char *string);
bool string_id_load_strings(s_cache_file_header *header);
string_id string_id_exists(char const *string);
char *string_id_get_string(string_id id, char *buffer);
char const *string_id_get_string_const(string_id id);

void *tag_block_get_element_with_size(tag_block const *block, long index, long element_size);

#ifdef DEBUG
void *tag_block_get_range_with_size(tag_block const *block, long index, long count, long element_size);
#endif

#endif // __TAG_GROUPS_H__
