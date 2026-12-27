#ifndef __TAG_GROUP_EDITING_H__
#define __TAG_GROUP_EDITING_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- constants */

/* What a field holds, whatever its size. Only _tag_field_type_string is known from an assertion. */
enum e_tag_field_base_type
{
	_tag_field_type_integer = 0,
	_tag_field_type_block_index,
	_tag_field_type_custom_block_index,
	_tag_field_type_color,
	_tag_field_type_flags,
	_tag_field_type_real,
	_tag_field_type_enum,
	_tag_field_type_string,
	_tag_field_type_other,
	NUMBER_OF_TAG_FIELD_BASE_TYPES
};

/* ---------- forward declarations */

union real_argb_color;

/* ---------- prototypes */

void *tag_field_copy(tag_field const *field, void *field_address, void const *new_value);
bool tag_field_matches_block_definition(tag_field const *field, tag_block_definition const *block_definition);
long tag_field_get_block_index(tag_field const *field, void const *address);
void tag_field_set_block_index(tag_field const *field, void *address, long index);
void tag_block_delete_elements_and_adjust_indexes(long tag_index, tag_block *block, unsigned long const *deleted_items_bit_vector);
long tag_field_get_enum(tag_field const *field, void const *address);
void tag_field_set_enum(tag_field const *field, void *address, long new_value);
long tag_field_max_string_size(tag_field const *field);
void tag_field_set_string(tag_field const *field, void *address, char const *in_string);
unsigned long tag_field_get_flags(tag_field const *field, void const *address);
void tag_field_set_flags(tag_field const *field, void *address, unsigned long flags);
bool tag_field_test_flag(tag_field const *field, void const *address, long bit);
void tag_field_set_flag(tag_field const *field, void *address, long bit, bool value);
e_tag_field_base_type tag_field_get_base_type(tag_field const *field);
long tag_field_get_integer(tag_field const *field, void const *address);

/* these correct the block indices of the tag that refer to the block */
long tag_block_insert_element_and_adjust_indexes(long tag_index, tag_block *block, long index);
void tag_block_delete_element_and_adjust_indexes(long tag_index, tag_block *block, long index);
void tag_block_delete_elements_and_adjust_indexes(long tag_index, tag_block *block, unsigned long const *deleted_items_bit_vector);
void tag_block_delete_all_elements_and_adjust_indexes(long tag_index, tag_block *block);
void tag_field_get_string(tag_field const *field, void const *address, char *out_string, long out_string_size);
char const *tag_field_get_string_const(tag_field const *field, void const *address);
real tag_field_get_real(tag_field const *field, void const *address, long index);
void tag_field_set_real(tag_field const *field, void *address, long index, real value);
void tag_field_get_color(tag_field const *field, void const *address, real_argb_color *color);
void tag_field_set_color(tag_field const *field, void *address, real_argb_color const *color);
long tag_block_find_element_by_string_id(tag_block const *block, string_id string);
long tag_block_find_or_add_element_by_string_id(tag_block *block, string_id string);
void tag_block_delete_elements_and_adjust_indexes(long tag_index, tag_block *block, unsigned long const *deleted_items_bit_vector);
void dump_loaded_tags(void);

bool tag_block_reorder_elements(tag_block *in_block, long const *old_block_index_to_new_block_index_map, long count);

long tag_block_find_element_by_string_id(tag_block const *block, string_id string);

#endif // __TAG_GROUP_EDITING_H__
