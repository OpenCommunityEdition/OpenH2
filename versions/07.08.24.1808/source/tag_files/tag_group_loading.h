#ifndef __TAG_GROUP_LOADING_H__
#define __TAG_GROUP_LOADING_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- constants */

enum tag_read_result
{
	_tag_read_success = 0,
	_tag_read_field_set_mismatch,
	_tag_read_file_error,
	_tag_read_corrupt,
	_tag_read_postprocess_failed,
	_tag_read_out_of_memory,
	_tag_read_convert_failed,
	NUMBER_OF_TAG_READ_RESULTS
};

/* ---------- forward declarations */

class c_file_old_string_id;

/* ---------- types */

/* What stands in front of the elements of a block in the file. */
struct field_set_definition
{
	unsigned long signature;
	unsigned long version;
	long count;
	long element_size;
};

/* Reads the blocks, data and references of one tag from the current tag file. */
class c_tag_group_loader
{
public:
	c_tag_group_loader(unsigned long group_tag, char const *name, long tag_index, unsigned long flags);

	bool load(tag_block *root_block);
	bool create_block_element(tag_block *block, void *element);
	tag_read_result read_status() const;

private:
	void __cdecl read_error(tag_read_result result, wchar_t const *format, ...);
	void read_error_update(tag_read_result result);

	bool postprocess_tag_block_element(tag_block_definition const *block_definition, void *element);
	void reset_tag_block(tag_block *block);
	void byte_swap_explicit_internal(char const *name, long size, long const *codes, long data_count, void *data);
	void byte_swap_field(tag_field const *field, void *address);
	bool fix_old_tag_block_element(tag_block_definition const *block_definition, long element_index, void *element, field_set_definition *definition, tag_field_set const *old_field_set, void *old_element);

	bool create_raw_tag_block(tag_block_definition const *block_definition, tag_block *block);
	bool create_raw_tag_data(tag_data_definition const *data_definition, tag_data *data);
	bool create_raw_tag_reference(tag_reference_definition const *reference_definition, tag_reference *reference);
	bool create_recursive_tag_block_element_children(tag_block_definition const *block_definition, void *element, tag_field_set const *field_set);

	bool read_field_set_definition(tag_block_definition const *block_definition, field_set_definition *definition, unsigned long signature, unsigned long old_signature, bool *broken);
	tag_field_set const *read_field_set(tag_block const *block, field_set_definition *definition, unsigned long signature, unsigned long old_signature);
	bool read_recursive_tag_block(tag_block_definition const *block_definition, tag_block *block);
	bool read_recursive_tag_block_element_children(void *element, tag_field_set const *field_set, long element_size);
	bool read_recursive_tag_struct(tag_struct_definition const *struct_definition, void *address, long remaining_size, long *current_size_adjustment);
	bool read_recursive_tag_data(tag_data_definition const *data_definition, void *block_element, tag_data *data);
	bool read_recursive_tag_reference(tag_reference_definition const *reference_definition, tag_reference *reference);
	bool read_string_id(string_id *id);
	bool read_old_string_id(c_file_old_string_id *id);

	unsigned long m_group_tag;
	char const *m_name;
	long m_tag_index;
	long m_position;
	tag_read_result m_status;
	bool m_for_editing : 1;
	bool m_fail_silently : 1;
	bool m_report_errors : 1;
	bool m_accept_corrupt_data : 1;
	bool m_skip_postprocess : 1;
	bool m_byte_swap : 1;
};

#endif // __TAG_GROUP_LOADING_H__
