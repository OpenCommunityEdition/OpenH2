/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "memory/byte_swapping.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_loading.h"
#include "tag_files/tag_groups.h"
#include <stdarg.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\tag_files\\tag_group_loading.cpp"

enum
{
	TAG_BLOCK_FIELD_SET_SIGNATURE = 'tbfd',
	TAG_STRUCT_FIELD_SET_SIGNATURE = 'tsfd',
	MAXIMUM_TEMPORARY_BYTE_SWAP_CODES = 128
};

/* ---------- types */

/* The oldest files with field sets have only 16 bits for the version and the count. */
struct broken_field_set_definition
{
	unsigned long signature;
	word version;
	word count;
	long element_size;
};

/* ---------- public code */

c_tag_group_loader::c_tag_group_loader(unsigned long group_tag, char const *name, long tag_index, unsigned long flags) :
	m_group_tag(group_tag),
	m_name(name),
	m_tag_index(tag_index),
	m_position(0),
	m_status(_tag_read_success)
{
	m_for_editing = TEST_FLAG(flags, _tag_load_for_editing_bit);
	m_fail_silently = TEST_FLAG(flags, _tag_load_fail_silently_bit);
	m_report_errors = TEST_FLAG(flags, _tag_load_report_errors_bit);
	m_accept_corrupt_data = TEST_FLAG(flags, _tag_load_accept_corrupt_data_bit);
	m_skip_postprocess = TEST_FLAG(flags, _tag_load_without_postprocess_bit);
	m_byte_swap = false;
}

bool c_tag_group_loader::load(tag_block *root_block)
{
	bool success;

	m_byte_swap = tag_file_needs_byteswapping();

	success = create_raw_tag_block(root_block->definition, root_block);
	if (success)
	{
		success = read_recursive_tag_block(root_block->definition, root_block);
	}

	return success;
}

bool c_tag_group_loader::create_block_element(tag_block *block, void *element)
{
	return create_recursive_tag_block_element_children(block->definition, element, block->definition->current_field_set);
}

tag_read_result c_tag_group_loader::read_status() const
{
	return m_status;
}

/* ---------- private code */

bool c_tag_group_loader::read_recursive_tag_block(tag_block_definition const *block_definition, tag_block *block)
{
	bool success = false;
	bool postprocess_failed = false;

	match_assert(THIS_FILE, 175, block->definition==block_definition);
	match_assert(THIS_FILE, 176, !block->count==!block->address);

	if (block->count >= 0 && block->count <= block_definition->maximum_element_count)
	{
		if (block->count > 0 && block->address)
		{
			field_set_definition fsd;
			tag_field_set const *field_set = read_field_set(block, &fsd, TAG_BLOCK_FIELD_SET_SIGNATURE, TAG_BLOCK_FIELD_SET_SIGNATURE);

			if (field_set)
			{
				byte *elements = (byte *)block->address;
				void *temporary_elements = NULL;

				if (block->count == fsd.count)
				{
					long element_size;
					long read_size;
					bool read_success;

					if (field_set != block->definition->current_field_set || fsd.element_size > field_set->element_size)
					{
						elements = (byte *)match_malloc(THIS_FILE, 211, fsd.count * MAX(fsd.element_size, field_set->element_size));
						temporary_elements = elements;
					}

					read_success = false;
					read_size = fsd.count * fsd.element_size;
					element_size = fsd.element_size;

					if (fsd.element_size < field_set->element_size)
					{
						byte *element;
						long element_index;

						csmemset(elements, 0, field_set->element_size * block->count);
						element = elements;

						for (element_index = 0; element_index < fsd.count; element_index++)
						{
							read_success = tag_file_read(m_position + fsd.element_size * element_index, fsd.element_size, m_fail_silently, element);
							element += field_set->element_size;
						}

						element_size = field_set->element_size;
					}
					else
					{
						read_success = tag_file_read(m_position, read_size, m_fail_silently, elements);
					}

					m_position += read_size;

					if (read_success)
					{
						long element_index;

						for (element_index = 0; element_index < block->count; element_index++)
						{
							byte *old_element = &elements[element_index * element_size];

							success = read_recursive_tag_block_element_children(old_element, field_set, fsd.element_size);
							if (success)
							{
								void *element = tag_block_get_element(block, element_index);

								if (field_set != block_definition->current_field_set)
								{
									csmemset(element, 0, block_definition->current_field_set->element_size);

									if (create_recursive_tag_block_element_children(block_definition, element, block_definition->current_field_set) &&
										fix_old_tag_block_element(block_definition, element_index, element, &fsd, field_set, old_element))
									{
										success = true;
									}
									else
									{
										success = false;
										read_error(_tag_read_convert_failed, "couldn't convert element %d for %s block from an old version", element_index, block_definition->name);
									}
								}
								else if (fsd.element_size > field_set->element_size)
								{
									csmemcpy(element, old_element, field_set->element_size);
								}

								if (success && !m_skip_postprocess)
								{
									success = postprocess_tag_block_element(block_definition, tag_block_get_element(block, element_index));
									if (!success)
									{
										postprocess_failed = true;
										read_error_update(_tag_read_postprocess_failed);
									}
								}
							}
						}
					}

					if (temporary_elements)
					{
						match_free(THIS_FILE, 304, temporary_elements);
					}
				}
				else
				{
					read_error(_tag_read_corrupt, "read a corrupt field set definition for %s tag block", block_definition->name);
					success = false;
				}
			}
			else
			{
				read_error(_tag_read_corrupt, "couldn't find a valid field set definition for %s tag block", block_definition->name);
				success = false;
			}
		}
		else
		{
			success = true;
		}
	}
	else
	{
		read_error(_tag_read_corrupt, "%s block has invalid element count: #%d not in [0,#%d]", block_definition->name, block->count, block_definition->maximum_element_count);
		block->count = 0;
		success = m_accept_corrupt_data;
	}

	if (postprocess_failed)
	{
		success = false;
	}

	if (!success)
	{
		reset_tag_block(block);
	}

	return success;
}

void c_tag_group_loader::reset_tag_block(tag_block *block)
{
	if (block->count)
	{
		long element_index;

		csmemset(block->address, 0, block->count * block->definition->current_field_set->element_size);

		for (element_index = 0; element_index < block->count; element_index++)
		{
			tag_field_scan_state state;

			tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr, tag_block_get_element(block, element_index));
			tag_field_scan_state_add_field_type(&state, _field_block);
			tag_field_scan_state_add_field_type(&state, _field_data);

			while (tag_field_scan(&state))
			{
				switch (state.field->type)
				{
				case _field_block:
					tag_block_initialize((tag_block *)state.address, (tag_block_definition const *)state.field->definition);
					break;
				case _field_data:
					((tag_data *)state.address)->definition = (tag_data_definition *)state.field->definition;
					break;
				}
			}
		}
	}
}

void c_tag_group_loader::byte_swap_explicit_internal(char const *name, long size, long const *codes, long data_count, void *data)
{
	if (m_byte_swap)
	{
		byte_swap_data_explicit(name, size, codes, data_count, data);
	}
}

bool c_tag_group_loader::read_field_set_definition(tag_block_definition const *block_definition, field_set_definition *definition, unsigned long signature, unsigned long old_signature, bool *broken)
{
	bool success = false;
	bool read_success;
	long size;

	if (tag_file_has_broken_field_set_definitions())
	{
		broken_field_set_definition broken_fsd;

		read_success = tag_file_read(m_position, sizeof(broken_fsd), m_fail_silently, &broken_fsd);
		definition->signature = broken_fsd.signature;
		definition->version = broken_fsd.version;
		definition->count = broken_fsd.count;
		definition->element_size = broken_fsd.element_size;
		*broken = true;
		size = sizeof(broken_fsd);
	}
	else
	{
		read_success = tag_file_read(m_position, sizeof(*definition), m_fail_silently, definition);
		*broken = false;
		size = sizeof(*definition);
	}

	if (read_success)
	{
		if (definition->signature == signature)
		{
			success = true;
		}
		else if (definition->signature == old_signature)
		{
			definition->signature = signature;
			success = true;
		}
	}

	if (success)
	{
		m_position += size;
	}
	else if (!tag_file_seek(m_position))
	{
		read_error(_tag_read_file_error, "error rewinding, old version without field set header in %s block", block_definition->name);
	}

	return success;
}

tag_field_set const *c_tag_group_loader::read_field_set(tag_block const *block, field_set_definition *definition, unsigned long signature, unsigned long old_signature)
{
	tag_field_set const *field_set = NULL;
	bool fixed_old_fsd;

	if (read_field_set_definition(block->definition, definition, signature, old_signature, &fixed_old_fsd))
	{
		if (fixed_old_fsd && (word)block->count == definition->count)
		{
			definition->count = block->count;
		}

		if (definition->version > (unsigned long)block->definition->field_set_count - 1)
		{
			read_error(_tag_read_file_error, "error reading a field set that's newer(%ld) than what we know how to handle(%ld) in %s block", definition->version, (unsigned long)block->definition->field_set_count - 1, block->definition->name);
		}
		else
		{
			field_set = &block->definition->field_sets[definition->version];

			if (definition->element_size > field_set->element_size && !TEST_FLAG(field_set->flags, _tag_field_set_has_structs_bit))
			{
				read_error(_tag_read_file_error, "error reading a field set that's a larger size(%ld) from expected(%ld) in %s block", definition->element_size, field_set->element_size, block->definition->name);
				field_set = NULL;
			}
		}
	}
	else
	{
		field_set = &block->definition->field_sets[0];
		definition->signature = signature;
		definition->count = block->count;
		if (field_set->headerless_element_size != NONE)
		{
			definition->element_size = field_set->headerless_element_size;
		}
		else
		{
			definition->element_size = field_set->element_size;
		}
		definition->version = 0;
	}

	return field_set;
}

bool c_tag_group_loader::create_recursive_tag_block_element_children(tag_block_definition const *block_definition, void *element, tag_field_set const *field_set)
{
	bool success = true;

	if (TEST_FLAG(field_set->flags, _tag_field_set_has_children_bit))
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, field_set->field_ptr, element);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_data);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
			case _field_tag_reference:
				success = create_raw_tag_reference(((tag_reference_definition const *)state.field->definition)->group_tag, (tag_reference *)state.address) && success;
				break;
			case _field_block:
				success = create_raw_tag_block((tag_block_definition const *)state.field->definition, (tag_block *)state.address) && success;
				success = read_recursive_tag_block((tag_block_definition const *)state.field->definition, (tag_block *)state.address) && success;
				break;
			case _field_data:
				success = create_raw_tag_data((tag_data_definition const *)state.field->definition, (void *)state.base_address, (tag_data *)state.address) && success;
				break;
			default:
				match_halt(THIS_FILE, 562);
				break;
			}
		}
	}

	return success;
}

bool c_tag_group_loader::read_recursive_tag_block_element_children(void *element, tag_field_set const *field_set, long element_size)
{
	bool success = true;
	bool byteswapping_manually = TEST_FLAG(field_set->flags, _tag_field_set_has_structs_bit);
	bool byteswapped = false;

	if (!byteswapping_manually)
	{
		byte_swap_explicit_internal(field_set->bsd.name, field_set->element_size, field_set->bsd.codes, 1, element);

		byteswapped = true;
	}

	if (TEST_FLAG(field_set->flags, _tag_field_set_has_children_bit))
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, field_set->field_ptr, element);
		state.flags = FLAG(_tag_field_scan_structs_bit);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_data);
		tag_field_scan_state_add_field_type(&state, _field_string_id);
		tag_field_scan_state_add_field_type(&state, _field_old_string_id);
		tag_field_scan_state_add_field_type(&state, _field_struct);

		while (tag_field_scan(&state))
		{
			if (byteswapping_manually)
			{
				byte_swap_code temporary_codes[MAXIMUM_TEMPORARY_BYTE_SWAP_CODES];
				byte_swap_code const *codes = (byte_swap_code const *)tag_field_type_byte_swap_codes(state.field->type);
				byte_swap_code const *field_codes;
				short code_index = 0;
				short field_code_index;

				temporary_codes[code_index++] = _begin_bs_array;
				temporary_codes[code_index++] = 1;

				field_codes = (byte_swap_code const *)tag_field_type_byte_swap_codes(state.field->type);
				for (field_code_index = 0; field_codes[field_code_index]; field_code_index++)
				{
					match_assert(THIS_FILE, 624, code_index<NUMBEROF(temporary_codes));
					temporary_codes[code_index++] = field_codes[field_code_index];
				}

				match_assert(THIS_FILE, 629, code_index<NUMBEROF(temporary_codes));
				temporary_codes[code_index++] = _end_bs_array;

				if (*codes)
				{
					char const *name = tag_field_type_name(state.field->type);
					long size = tag_field_size(state.field);

					byte_swap_explicit_internal(name, size, temporary_codes, 1, state.address);
				}
			}

			switch (state.field->type)
			{
			case _field_block:
				success = create_raw_tag_block((tag_block_definition const *)state.field->definition, (tag_block *)state.address) && success;
				success = read_recursive_tag_block((tag_block_definition const *)state.field->definition, (tag_block *)state.address) && success;
				break;
			case _field_tag_reference:
				success = create_raw_tag_reference(((tag_reference_definition const *)state.field->definition)->group_tag, (tag_reference *)state.address) && success;
				success = read_recursive_tag_reference(((tag_reference_definition const *)state.field->definition)->group_tag, (tag_reference *)state.address) && success;
				break;
			case _field_data:
				success = create_raw_tag_data((tag_data_definition const *)state.field->definition, (void *)state.base_address, (tag_data *)state.address) && success;
				success = read_recursive_tag_data((tag_data_definition const *)state.field->definition, (void *)state.base_address, (tag_data *)state.address) && success;
				break;
			case _field_string_id:
				success = read_string_id((string_id *)state.address);
				break;
			case _field_old_string_id:
				success = read_old_string_id((c_old_string_id *)state.address);
				break;
			case _field_struct:
			{
				tag_struct_definition const *struct_definition = (tag_struct_definition const *)state.field->definition;

				if ((byte *)state.address - (byte *)state.base_address < element_size)
				{
					success = read_recursive_tag_struct(struct_definition, state.address, (byte *)state.base_address + field_set->element_size - (byte *)state.address);
				}
				else
				{
					success = create_recursive_tag_block_element_children(struct_definition->struct_block_definition, state.address, struct_definition->struct_block_definition->current_field_set);
				}
				break;
			}
			default:
				match_halt(THIS_FILE, 699);
			}

			if (byteswapping_manually)
			{
				byte_swap_code temporary_codes[MAXIMUM_TEMPORARY_BYTE_SWAP_CODES];
				byte_swap_code const *codes = (byte_swap_code const *)tag_field_type_byte_swap_codes(state.field->type);
				byte_swap_code const *field_codes;
				short code_index = 0;
				short field_code_index;

				temporary_codes[code_index++] = _begin_bs_array;
				temporary_codes[code_index++] = 1;

				field_codes = (byte_swap_code const *)tag_field_type_byte_swap_codes(state.field->type);
				for (field_code_index = 0; field_codes[field_code_index]; field_code_index++)
				{
					match_assert(THIS_FILE, 718, code_index<NUMBEROF(temporary_codes));
					temporary_codes[code_index++] = field_codes[field_code_index];
				}

				match_assert(THIS_FILE, 723, code_index<NUMBEROF(temporary_codes));
				temporary_codes[code_index++] = _end_bs_array;

				if (*codes)
				{
					char const *name = tag_field_type_name(state.field->type);
					long size = tag_field_size(state.field);

					byte_swap_explicit_internal(name, size, temporary_codes, 1, state.address);
				}
			}
		}

		if (byteswapping_manually)
		{
			byte_swap_explicit_internal(field_set->bsd.name, field_set->element_size, field_set->bsd.codes, 1, element);

			byteswapped = true;
		}
	}
	else
	{
		match_assert(THIS_FILE, 754, !byteswapping_manually);
	}

	match_assert(THIS_FILE, 757, !success || byteswapped);

	return success;
}

bool c_tag_group_loader::read_recursive_tag_data(tag_data_definition const *data_definition, void *block_element, tag_data *data)
{
	bool success = false;

	if (TEST_FLAG(data_definition->flags, _tag_data_never_streamed_bit) && !m_for_editing)
	{
		success = true;
	}
	else if (data->size > 0)
	{
		match_assert(THIS_FILE, 774, data->address!=NULL);

		if (tag_data_load(block_element, data, true, data->address))
		{
			success = true;
		}
		else
		{
			tag_data_free(data);
			read_error(_tag_read_file_error, "couldn't load tag data for '%s'", data_definition->name);
		}
	}
	else
	{
		success = true;
	}

	m_position += data->size;

	return success;
}

bool c_tag_group_loader::read_recursive_tag_reference(unsigned long group_tag, tag_reference *reference)
{
	bool success = false;

	if (reference->name)
	{
		if (!reference->name_length)
		{
			success = true;
		}
		else if (reference->name_length > 0 && reference->name_length <= TAG_FILE_NAME_LENGTH)
		{
			if (tag_file_read(m_position, reference->name_length + 1, m_fail_silently, reference->name))
			{
				long length = strlen(reference->name);

				if (length != reference->name_length)
				{
					read_error(_tag_read_corrupt, "tag reference name length mismatch (%d != %d) (this tag is corrupted).", length, reference->name_length);
					success = m_accept_corrupt_data;
				}
				else
				{
					csstrlwr(reference->name);
					m_position += reference->name_length + 1;
					success = true;
				}
			}
			else
			{
				read_error(_tag_read_file_error, "couldn't read tag reference name from file.");
			}
		}
		else
		{
			read_error(_tag_read_corrupt, "tag reference name length %d not within [0, %d] (this tag is corrupted).", reference->name_length, TAG_FILE_NAME_LENGTH);
			success = m_accept_corrupt_data;
		}
	}

	return success;
}

bool c_tag_group_loader::read_recursive_tag_struct(tag_struct_definition const *struct_definition, void *address, long remaining_size)
{
	bool success = false;
	tag_block fake_struct_block;
	field_set_definition fsd;
	tag_field_set const *field_set;

	tag_block_initialize(&fake_struct_block, struct_definition->struct_block_definition);
	fake_struct_block.address = address;
	fake_struct_block.count = 1;

	field_set = read_field_set(&fake_struct_block, &fsd, struct_definition->tag, TAG_STRUCT_FIELD_SET_SIGNATURE);
	if (field_set)
	{
		long struct_size;

		match_assert(THIS_FILE, 924, fsd.count==1);

		byte_swap_explicit_internal(struct_definition->name, field_set->element_size, field_set->bsd.codes, 1, address);

		struct_size = struct_definition->struct_block_definition->current_field_set->element_size;
		if (fsd.element_size < struct_size)
		{
			byte *old_end = (byte *)address + fsd.element_size;
			byte *new_end = (byte *)address + struct_size;

			csmemmove(new_end, old_end, remaining_size - struct_size);
			csmemset(old_end, 0, new_end - old_end);
		}

		if (field_set != struct_definition->struct_block_definition->current_field_set)
		{
			if (field_set->element_size)
			{
				byte *old_struct = (byte *)match_malloc(THIS_FILE, 958, field_set->element_size);

				if (old_struct)
				{
					csmemcpy(old_struct, address, fsd.element_size);
					if (field_set->element_size > fsd.element_size)
					{
						csmemset(old_struct + fsd.element_size, 0, field_set->element_size - fsd.element_size);
					}
					csmemset(address, 0, struct_definition->struct_block_definition->current_field_set->element_size);

					if (read_recursive_tag_block_element_children(old_struct, field_set, fsd.element_size))
					{
						success = create_recursive_tag_block_element_children(struct_definition->struct_block_definition, address, struct_definition->struct_block_definition->current_field_set) &&
							fix_old_tag_block_element(struct_definition->struct_block_definition, 0, address, &fsd, field_set, old_struct);
					}

					match_free(THIS_FILE, 981, old_struct);
				}
				else
				{
					read_error(_tag_read_out_of_memory, "couldn't allocate memory scratch space to update %s tag struct", struct_definition->name);
				}
			}
			else
			{
				success = create_recursive_tag_block_element_children(struct_definition->struct_block_definition, address, struct_definition->struct_block_definition->current_field_set) &&
					fix_old_tag_block_element(struct_definition->struct_block_definition, 0, address, &fsd, field_set, NULL);
			}

			if (!success)
			{
				read_error(_tag_read_convert_failed, "couldn't convert %s tag struct from an old version", struct_definition->name);
			}
		}
		else
		{
			byte_swap_explicit_internal(struct_definition->name, struct_definition->struct_block_definition->current_field_set->element_size, struct_definition->struct_block_definition->current_field_set->bsd.codes, 1, address);

			success = read_recursive_tag_block_element_children(address, struct_definition->struct_block_definition->current_field_set, fsd.element_size);
		}

		struct_size = struct_definition->struct_block_definition->current_field_set->element_size;
		if (fsd.element_size > struct_size)
		{
			csmemmove((byte *)address + struct_size, (byte *)address + fsd.element_size, remaining_size - struct_size);
		}

		if (success && !m_skip_postprocess)
		{
			success = postprocess_tag_block_element(struct_definition->struct_block_definition, address);
		}

		byte_swap_explicit_internal(struct_definition->name, struct_definition->struct_block_definition->current_field_set->element_size, struct_definition->struct_block_definition->current_field_set->bsd.codes, 1, address);
	}
	else
	{
		read_error(_tag_read_corrupt, "couldn't find a valid field set definition for %s tag struct", struct_definition->name);
		success = false;
	}

	if (!success)
	{
		reset_tag_block(&fake_struct_block);
	}

	return success;
}

bool c_tag_group_loader::read_string_id(string_id *id)
{
	bool success = true;
	char string[128];

	string[0] = '\0';

	if (*id != _string_id_empty_string)
	{
		byte length = (byte)string_id_length(*id);

		if (length > sizeof(string) - 1)
		{
			read_error(_tag_read_file_error, "string id appears to be corrupt");
		}
		else
		{
			success = tag_file_read(m_position, length, m_fail_silently, string);
			m_position += length;

			if (!success)
			{
				read_error(_tag_read_file_error, "unable to read string id from tag (length %d)", length);
			}
			else
			{
				string[length] = '\0';
			}
		}
	}

	if (success)
	{
		*id = string_id_new(string);
	}

	return success;
}

bool c_tag_group_loader::read_old_string_id(c_old_string_id *id)
{
	id->rebuild();

	return true;
}

bool c_tag_group_loader::create_raw_tag_block(tag_block_definition const *block_definition, tag_block *block)
{
	bool success = false;

	match_assert(THIS_FILE, 1059, block);

	block->address = NULL;
	block->definition = (tag_block_definition *)block_definition;

	if (block->count >= 0 && block->count <= block_definition->maximum_element_count)
	{
		if (block->count <= 0)
		{
			success = true;
		}
		else if (tag_block_realloc(block, block->count))
		{
			success = true;
		}
		else
		{
			read_error(_tag_read_out_of_memory, "couldn't allocate memory for #%d element %s block", block->count, block_definition->name);
		}
	}
	else
	{
		read_error(_tag_read_corrupt, "%s block has invalid element count: #%d not in [0,#%d]", block_definition->name, block->count, block_definition->maximum_element_count);
		block->count = 0;
		success = m_accept_corrupt_data;
	}

	return success;
}

bool c_tag_group_loader::create_raw_tag_data(tag_data_definition const *data_definition, void *block_element, tag_data *data)
{
	bool success = false;

	match_assert(THIS_FILE, 1102, data_definition);

	data->stream_position = m_position;
	data->definition = (tag_data_definition *)data_definition;
	data->address = NULL;

	if (TEST_FLAG(data_definition->flags, _tag_data_never_streamed_bit) && !m_for_editing)
	{
		success = true;
	}
	else if (data->size >= 0 && data->size <= data_definition->maximum_size)
	{
		if (tag_data_realloc(data, data->size))
		{
			success = true;
		}
		else
		{
			read_error(_tag_read_out_of_memory, "couldn't allocate tag data for '%s'", data_definition->name);
		}
	}
	else
	{
		read_error(_tag_read_corrupt, "tag data '%s' too large, size %d not within bounds [0, %d].", data_definition->name, data->size, data_definition->maximum_size);
		data->size = 0;
		success = m_accept_corrupt_data;
	}

	return success;
}

bool c_tag_group_loader::create_raw_tag_reference(unsigned long group_tag, tag_reference *reference)
{
	bool success = false;

	if (!reference->group_tag)
	{
		reference->group_tag = group_tag;
	}

	if (IN_RANGE(reference->name_length, 0, TAG_FILE_NAME_LENGTH))
	{
		reference->name = (char *)debug_malloc(reference->name_length + 1, 0, THIS_FILE, 1152, "tag", m_name, "tag_reference name");
		if (reference->name)
		{
			reference->name[0] = '\0';
			success = true;
		}
		else
		{
			read_error(_tag_read_out_of_memory, "couldn't allocate memory for tag reference name.");
		}
	}
	else
	{
		read_error(_tag_read_corrupt, "tag reference name_length too big...");
		reference->name = NULL;
	}

	reference->index = NONE;

	return success;
}

bool c_tag_group_loader::fix_old_tag_block_element(tag_block_definition const *block_definition, long element_index, void *element, field_set_definition *definition, tag_field_set const *old_field_set, void *old_element)
{
	bool success;

	if (old_field_set->convert)
	{
		tag_field_set const *field_set = block_definition->current_field_set;

		success = old_field_set->convert(definition->version, old_field_set->field_ptr, 1, old_field_set->element_size, old_element, field_set->field_ptr, 1, field_set->element_size, element);
	}
	else
	{
		success = old_field_set->element_size == 0;
	}

	if (!success)
	{
		read_error(_tag_read_convert_failed, "couldn't convert old field set to new in %s block element %d", block_definition->name, element_index);
	}

	return success;
}

bool c_tag_group_loader::postprocess_tag_block_element(tag_block_definition const *block_definition, void *element)
{
	bool success = true;

	if (block_definition->postprocess_block)
	{
		success = block_definition->postprocess_block(m_tag_index, element, m_for_editing);
	}

	return success;
}

void __cdecl c_tag_group_loader::read_error(tag_read_result result, char const *format, ...)
{
	if (!m_accept_corrupt_data || result != _tag_read_corrupt)
	{
		m_status = MAX(m_status, result);
	}

	if (m_report_errors)
	{
		va_list arguments;

		va_start(arguments, format);
		error_va(_error_silent, format, arguments);
		va_end(arguments);
	}
}

void c_tag_group_loader::read_error_update(tag_read_result result)
{
	m_status = MAX(m_status, result);
}
