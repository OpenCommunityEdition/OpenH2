#ifndef __TAG_FIELD_VALUES_H__
#define __TAG_FIELD_VALUES_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

union real_argb_color;

/* ---------- constants */

/* what the procedure of a button in a tag ('edit') did */
enum
{
	_tag_edit_command_done = 0,
	_tag_edit_command_changed_tag = 3,
	_tag_edit_command_not_connected
};

/* ---------- prototypes */

void tag_groups_initialize_for_new_map(void);
#ifdef TAG_BUILD
long tag_reload(unsigned long group_tag, char const *name);
#else
long tag_reload(unsigned long group_tag, char const *name, bool *is_part_of_scenario);
#endif
bool tag_postprocess(long tag_index);
long tag_size(long tag_index);
unsigned long tag_checksum(long tag_index);

real tag_field_get_real(tag_field const *field, void const *address, long index);
void tag_field_set_real(tag_field const *field, void *address, long index, real value);
void tag_field_get_color(tag_field const *field, void const *address, real_argb_color *color);
void tag_field_set_color(tag_field const *field, void *address, real_argb_color const *color);
long tag_field_max_string_size(tag_field const *field);

bool tag_field_matches_block_definition(tag_field const *field, tag_block_definition const *block_definition, bool fatal);
long tag_block_duplicate_element(tag_block *block, long index);
void tag_data_unload(void *block_element, tag_data *data, bool free_data);
void tag_blocks_synchronize(tag_block *master_block, tag_block *slave_block);
wchar_t *format_tag_block_element(long tag_index, tag_block *block, long element_index, wchar_t *buffer, long buffer_size);

bool reference_is_valid(tag_reference const *reference);
void create_tag_reference(tag_reference *reference);

void string_id_reset(void);
string_id string_id_unique_new(void);
bool string_id_is_string(string_id id, char const *string);

#endif // __TAG_FIELD_VALUES_H__
