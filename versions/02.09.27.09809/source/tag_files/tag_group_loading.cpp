/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "memory/byte_swapping.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_loading.h"
#include "tag_files/tag_groups.h"
#include <stdarg.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\tag_group_loading.cpp"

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

/* c_old_string_id in files that are older than the string ids of four bytes */
class c_file_old_string_id
{
public:
	void rebuild();

	char m_string[28];
	string_id m_id;
};

/* ---------- public code */

void c_file_old_string_id::rebuild()
{
	m_string[sizeof(m_string) - 1] = '\0';
	string_id_convert_string(m_string);
	m_id = string_id_new(m_string);
	match_assert(THIS_FILE, 32, m_id != _string_id_invalid);
}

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
	bool success = true;

	m_byte_swap = tag_file_needs_byteswapping();

	if (!create_raw_tag_block(root_block->definition, root_block) || !read_recursive_tag_block(root_block->definition, root_block))
	{
		success = false;
	}

	return success;
}

bool c_tag_group_loader::create_block_element(tag_block *block, void *element)
{
	bool success = true;

	if (!create_recursive_tag_block_element_children(block->definition, element, block->definition->current_field_set))
	{
		success = false;
	}

	return success;
}

tag_read_result c_tag_group_loader::read_status() const
{
	return m_status;
}

/* ---------- private code */

bool c_tag_group_loader::read_recursive_tag_block(tag_block_definition const *block_definition, tag_block *block)
{
	bool success = true;

	match_assert(THIS_FILE, 208, block_definition);
	match_assert(THIS_FILE, 209, block);
	match_assert(THIS_FILE, 210, block_definition==block->definition);
	match_assert(THIS_FILE, 211, IN_RANGE(block->count, 0, block_definition->maximum_element_count));
	match_assert(THIS_FILE, 212, !block->count==!block->address);

	if (block->count > 0)
	{
		field_set_definition fsd;
		tag_field_set const *field_set = read_field_set(block, &fsd, TAG_BLOCK_FIELD_SET_SIGNATURE, TAG_BLOCK_FIELD_SET_SIGNATURE);

		if (field_set == NULL)
		{
			read_error(_tag_read_corrupt, "couldn't find a valid field set definition for block '%s'", block_definition->name);
			success = false;
		}
		else if (fsd.count != block->count)
		{
			read_error(_tag_read_corrupt, "read a corrupt field set definition for block '%s'", block_definition->name);
			success = false;
		}
		else
		{
			bool read_success = true;
			long read_size = fsd.count * fsd.element_size;
			long element_size = fsd.element_size;
			byte *elements = (byte *)block->address;
			void *temporary_elements = NULL;
			long element_index;
			bool has_useless_padding = tag_file_has_useless_padding() && TEST_FLAG(field_set->flags, _tag_field_set_has_useless_padding_bit) && field_set->useless_padding_size > 0;

			if (field_set != block->definition->current_field_set || has_useless_padding || fsd.element_size > field_set->element_size)
			{
				long field_set_size = has_useless_padding ? field_set->element_size + field_set->useless_padding_size : field_set->element_size;

				temporary_elements = match_malloc(THIS_FILE, 264, fsd.count * MAX(fsd.element_size, field_set_size));
				elements = (byte *)temporary_elements;
			}

			if (fsd.element_size < field_set->element_size)
			{
				csmemset(elements, 0, field_set->element_size * block->count);

				for (element_index = 0; element_index < fsd.count; element_index++)
				{
					if (!tag_file_read(m_position + fsd.element_size * element_index, fsd.element_size, m_fail_silently, elements + element_index * field_set->element_size))
					{
						read_success = false;
					}
				}

				element_size = field_set->element_size;
			}
			else if (!tag_file_read(m_position, read_size, m_fail_silently, elements))
			{
				read_success = false;
			}

			m_position += read_size;

			if (!read_success)
			{
				read_error(_tag_read_file_error, "couldn't read block '%s'", block->definition->name);
				success = false;
			}
			else
			{
				for (element_index = 0; element_index < block->count; element_index++)
				{
					byte *old_element = elements + element_index * element_size;
					bool element_success = true;

					if (!read_recursive_tag_block_element_children(old_element, field_set, fsd.element_size))
					{
						match_assert(THIS_FILE, 314, read_status()!=_tag_read_success);
						element_success = false;
					}
					else
					{
						void *element = tag_block_get_element(block, element_index);

						if (field_set != block_definition->current_field_set)
						{
							csmemset(element, 0, block_definition->current_field_set->element_size);

							if (!create_recursive_tag_block_element_children(block_definition, element, block_definition->current_field_set) ||
								!fix_old_tag_block_element(block_definition, element_index, element, &fsd, field_set, old_element))
							{
								read_error(_tag_read_convert_failed, "couldn't convert element %d for %s block from an old version", element_index, block_definition->name);
								element_success = false;
							}
						}
						else if (element != old_element)
						{
							csmemcpy(element, old_element, field_set->element_size);
						}

						bool postprocess = element_success && !m_skip_postprocess;

						if (postprocess && !postprocess_tag_block_element(block_definition, tag_block_get_element(block, element_index)))
						{
							read_error_update(_tag_read_postprocess_failed);
							element_success = false;
						}
					}

					if (!element_success)
					{
						match_assert(THIS_FILE, 360, read_status()!=_tag_read_success);
						success = false;
					}
				}
			}

			if (temporary_elements)
			{
				match_free(THIS_FILE, 369, temporary_elements);
			}
		}

		if (!success)
		{
			reset_tag_block(block);
		}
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
	char expected_tag[8];
	char read_tag[8];

	if (tag_file_has_broken_field_set_definitions())
	{
		broken_field_set_definition broken_fsd;

		read_success = tag_file_read(m_position, sizeof(broken_fsd), true, &broken_fsd);
		definition->signature = broken_fsd.signature;
		definition->version = broken_fsd.version;
		definition->count = broken_fsd.count;
		definition->element_size = broken_fsd.element_size;
		*broken = true;
		size = sizeof(broken_fsd);
	}
	else
	{
		read_success = tag_file_read(m_position, sizeof(*definition), true, definition);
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
		else
		{
			tag_to_string(signature, expected_tag);
			tag_to_string(definition->signature, read_tag);
			read_error(_tag_read_field_set_mismatch, "mismatching field set signatures: expected %s, got %s", expected_tag, read_tag);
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
		if (fixed_old_fsd && definition->count == (word)block->count)
		{
			definition->count = block->count;
		}

		if (!IN_RANGE((long)definition->version, 0, (long)block->definition->field_set_count - 1))
		{
			read_error(_tag_read_corrupt, "block '%s' field set has invalid version: #%d not in [#0, #%d]", block->definition->name, definition->version, block->definition->field_set_count - 1);
		}
		else
		{
			long size_with_useless_padding = block->definition->field_sets[definition->version].element_size + block->definition->field_sets[definition->version].useless_padding_size;
			bool valid_size = tag_file_has_useless_padding()
				? definition->element_size <= size_with_useless_padding
				: definition->element_size <= block->definition->field_sets[definition->version].element_size;

			if (TEST_FLAG(block->definition->field_sets[definition->version].flags, _tag_field_set_has_structs_bit) ||
				(tag_file_has_old_string_ids() && TEST_FLAG(block->definition->field_sets[definition->version].flags, _tag_field_set_has_old_string_ids_bit)) ||
				valid_size)
			{
				field_set = &block->definition->field_sets[definition->version];
			}
			else
			{
				read_error(_tag_read_file_error, "block '%s' field set is larger than expected: %d>%d", block->definition->name, definition->element_size, block->definition->field_sets[definition->version].element_size);
			}
		}
	}
	else
	{
		match_assert(THIS_FILE, 439, block->definition->field_sets);
		match_assert(THIS_FILE, 440, block->definition->field_set_count>0);

		field_set = &block->definition->field_sets[0];
		definition->signature = signature;
		definition->version = 0;
		definition->count = block->count;
		definition->element_size = field_set->headerless_element_size == NONE ? field_set->element_size : field_set->headerless_element_size;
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
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_data);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
			case _field_tag_reference:
			{
				tag_reference_definition const *reference_definition = (tag_reference_definition const *)state.field->definition;
				tag_reference *reference = (tag_reference *)state.address;

				if (!create_raw_tag_reference(reference_definition, reference))
				{
					success = false;
				}
				break;
			}
			case _field_block:
			{
				tag_block_definition const *child_definition = (tag_block_definition const *)state.field->definition;
				tag_block *child_block = (tag_block *)state.address;

				if (!create_raw_tag_block(child_definition, child_block))
				{
					success = false;
				}
				if (!read_recursive_tag_block(child_definition, child_block))
				{
					success = false;
				}
				break;
			}
			case _field_data:
			{
				tag_data_definition const *data_definition = (tag_data_definition const *)state.field->definition;
				tag_data *data = (tag_data *)state.address;

				if (!create_raw_tag_data(data_definition, data))
				{
					success = false;
				}
				break;
			}
			default:
				match_halt(THIS_FILE, 635);
				break;
			}
		}
	}

	return success;
}

bool c_tag_group_loader::read_recursive_tag_block_element_children(void *element, tag_field_set const *field_set, long element_size)
{
	bool result_success = true;
	bool byteswapping_manually = TEST_FLAG(field_set->flags, _tag_field_set_has_structs_bit);
	bool byteswapped = false;
	bool has_useless_padding = TEST_FLAG(field_set->flags, _tag_field_set_has_useless_padding_bit) && tag_file_has_useless_padding();

	if (!byteswapping_manually)
	{
		byte_swap_explicit_internal(field_set->bsd.name, field_set->element_size, field_set->bsd.codes, 1, element);
		byteswapped = true;
	}

	if (TEST_FLAG(field_set->flags, _tag_field_set_has_children_bit) || has_useless_padding)
	{
		long size_adjustment = 0;
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, field_set->field_ptr, element);
		state.flags = FLAG(_tag_field_scan_structs_bit);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_data);
		tag_field_scan_state_add_field_type(&state, _field_string_id);
		tag_field_scan_state_add_field_type(&state, _field_old_string_id);
		tag_field_scan_state_add_field_type(&state, _field_struct);
		tag_field_scan_state_add_field_type(&state, _field_useless_pad);

		while (tag_field_scan(&state))
		{
			if (byteswapping_manually)
			{
				byte_swap_field(state.field, state.address);
			}

			bool success = true;

			switch (state.field->type)
			{
			case _field_block:
			{
				tag_block_definition const *block_definition = (tag_block_definition const *)state.field->definition;
				tag_block *block = (tag_block *)state.address;

				if (!create_raw_tag_block(block_definition, block))
				{
					success = false;
				}
				if (!read_recursive_tag_block(block_definition, block))
				{
					success = false;
				}
				break;
			}
			case _field_data:
			{
				tag_data_definition const *data_definition = (tag_data_definition const *)state.field->definition;
				tag_data *data = (tag_data *)state.address;

				if (!create_raw_tag_data(data_definition, data))
				{
					success = false;
				}
				if (!read_recursive_tag_data(data_definition, (void *)state.base_address, data))
				{
					success = false;
				}
				break;
			}
			case _field_tag_reference:
			{
				tag_reference_definition const *reference_definition = (tag_reference_definition const *)state.field->definition;
				tag_reference *reference = (tag_reference *)state.address;

				if (!create_raw_tag_reference(reference_definition, reference))
				{
					success = false;
				}
				if (!read_recursive_tag_reference(reference_definition, reference))
				{
					success = false;
				}
				break;
			}
			case _field_string_id:
				success = read_string_id((string_id *)state.address);
				break;
			case _field_old_string_id:
				if (tag_file_has_old_string_ids())
				{
					c_file_old_string_id *old_string_id = (c_file_old_string_id *)state.address;
					success = read_old_string_id(old_string_id);
					long remaining_size = element_size - state.base_address_offset - sizeof(c_file_old_string_id);

					/* only the id is left of the string and its id */
					csmemmove(state.address, &old_string_id->m_id, sizeof(string_id));
					csmemmove((byte *)state.address + sizeof(string_id), (byte *)state.address + sizeof(c_file_old_string_id), remaining_size);
					element_size -= sizeof(c_file_old_string_id) - sizeof(string_id);
					csmemset((byte *)element + element_size, 0, sizeof(c_file_old_string_id) - sizeof(string_id));
				}
				else
				{
					success = read_string_id((string_id *)state.address);
				}
				break;
			case _field_useless_pad:
				if (has_useless_padding)
				{
					long padding_size = tag_field_useless_padding_size(state.field);
					long new_element_size = element_size - padding_size;
					long remaining_size = element_size - padding_size - state.base_address_offset;

					if (remaining_size >= 0)
					{
						csmemmove(state.address, (byte *)state.address + padding_size, remaining_size);
						csmemset((byte *)state.address + remaining_size, 0, padding_size);
						element_size = new_element_size;
					}
					else
					{
						read_error(_tag_read_file_error, "invalid useless padding size");
						success = false;
					}
				}
				break;
			case _field_struct:
			{
				tag_struct_definition const *struct_definition = (tag_struct_definition const *)state.field->definition;
				long remaining_size = element_size + size_adjustment - state.base_address_offset;
				long current_size_adjustment = 0;

				if (remaining_size > 0 || (remaining_size == 0 && struct_definition->struct_block_definition->current_field_set->element_size == 0))
				{
					success = read_recursive_tag_struct(struct_definition, state.address, MAX(element_size, field_set->element_size) - state.base_address_offset, &current_size_adjustment);
					size_adjustment += current_size_adjustment;
				}
				else
				{
					/* the file is older than the struct */
					success = create_recursive_tag_block_element_children(struct_definition->struct_block_definition, state.address, struct_definition->struct_block_definition->current_field_set);
					if (success)
					{
						tag_struct_construct(struct_definition, state.address);
					}
				}
				break;
			}
			default:
				match_halt(THIS_FILE, 842);
				break;
			}

			if (byteswapping_manually)
			{
				byte_swap_field(state.field, state.address);
			}

			if (!success)
			{
				result_success = false;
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
		match_assert(THIS_FILE, 870, !byteswapping_manually);
	}

	match_assert(THIS_FILE, 873, !result_success || byteswapped);

	return result_success;
}

bool c_tag_group_loader::read_recursive_tag_data(tag_data_definition const *data_definition, void *block_element, tag_data *data)
{
	bool success = false;

	if ((!TEST_FLAG(data_definition->flags, _tag_data_never_streamed_bit) || m_for_editing) && data->size > 0)
	{
		match_assert(THIS_FILE, 890, data->address!=NULL);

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

bool c_tag_group_loader::read_recursive_tag_reference(tag_reference_definition const *reference_definition, tag_reference *reference)
{
	bool success = false;

	if (reference->name_length == 0)
	{
		success = true;
	}
	else
	{
		char buffer[TAG_FILE_NAME_LENGTH + 1];

		if (reference->name_length >= 0 && reference->name_length < (long)NUMBEROF(buffer))
		{
			success = tag_file_read(m_position, reference->name_length + 1, m_fail_silently, buffer);
			m_position += reference->name_length + 1;

			if (!success)
			{
				read_error(_tag_read_file_error, "couldn't read tag reference name from file.");
			}
			else if (strlen(buffer) != (unsigned long)reference->name_length)
			{
				success = false;
				read_error(_tag_read_corrupt, "tag reference name length mismatch (%d != %d) (this tag is corrupted).", strlen(buffer), reference->name_length);
			}
			else
			{
				reference->name = tag_name_new(buffer);
			}
		}
		else
		{
			read_error(_tag_read_corrupt, "tag reference name length %d not within [0, %d] (this tag is corrupted).", reference->name_length, TAG_FILE_NAME_LENGTH);
		}

		if (!success && m_accept_corrupt_data)
		{
			tag_reference_set(reference, reference->group_tag, "");
			success = true;
		}
	}

	return success;
}

bool c_tag_group_loader::read_recursive_tag_struct(tag_struct_definition const *struct_definition, void *address, long remaining_size, long *current_size_adjustment)
{
	bool success;
	tag_block fake_struct_block;
	field_set_definition fsd;
	tag_field_set const *field_set;

	match_assert(THIS_FILE, 1025, current_size_adjustment);
	*current_size_adjustment = 0;
	success = false;

	tag_block_initialize(&fake_struct_block, struct_definition->struct_block_definition);
	fake_struct_block.address = address;
	fake_struct_block.count = 1;

	field_set = read_field_set(&fake_struct_block, &fsd, struct_definition->tag, TAG_STRUCT_FIELD_SET_SIGNATURE);
	if (field_set)
	{
		match_assert(THIS_FILE, 1041, fsd.count==1);

		*current_size_adjustment = struct_definition->struct_block_definition->current_field_set->element_size - fsd.element_size;

		byte_swap_explicit_internal(struct_definition->name, field_set->element_size, field_set->bsd.codes, 1, address);

		if (fsd.element_size < struct_definition->struct_block_definition->current_field_set->element_size)
		{
			byte *old_end = (byte *)address + fsd.element_size;
			byte *new_end = (byte *)address + struct_definition->struct_block_definition->current_field_set->element_size;

			if (remaining_size >= struct_definition->struct_block_definition->current_field_set->element_size)
			{
				memmove_guarded(new_end, old_end, remaining_size - struct_definition->struct_block_definition->current_field_set->element_size, address, remaining_size);
				csmemset(old_end, 0, new_end - old_end);
			}

			match_assert(THIS_FILE, 1069, *current_size_adjustment>0);
		}

		if (field_set != struct_definition->struct_block_definition->current_field_set)
		{
			if (field_set->element_size)
			{
				byte *old_struct = (byte *)match_malloc(THIS_FILE, 1084, field_set->element_size);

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

					match_free(THIS_FILE, 1107, old_struct);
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

		if (fsd.element_size > struct_definition->struct_block_definition->current_field_set->element_size)
		{
			match_assert(THIS_FILE, 1143, *current_size_adjustment<0);

			if (remaining_size >= fsd.element_size)
			{
				memmove_guarded((byte *)address + struct_definition->struct_block_definition->current_field_set->element_size, (byte *)address + fsd.element_size, remaining_size - fsd.element_size, address, remaining_size);
			}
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

		if (length >= sizeof(string))
		{
			read_error(_tag_read_corrupt, "string id appears to be corrupt");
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

bool c_tag_group_loader::read_old_string_id(c_file_old_string_id *id)
{
	id->rebuild();

	return true;
}

bool c_tag_group_loader::create_raw_tag_block(tag_block_definition const *block_definition, tag_block *block)
{
	bool success = true;

	match_assert(THIS_FILE, 1193, block);
	match_assert(THIS_FILE, 1194, block_definition);

	block->address = NULL;
	block->definition = block_definition;

	if (!IN_RANGE(block->count, 0, block_definition->maximum_element_count))
	{
		read_error(_tag_read_corrupt, "block '%s' has invalid element count: #%d not in [0,#%d]", block_definition->name, block->count, block_definition->maximum_element_count);
		block->count = 0;
		if (!m_accept_corrupt_data)
		{
			success = false;
		}
	}

	if (success && !tag_block_realloc(block, block->count))
	{
		read_error(_tag_read_out_of_memory, "couldn't allocate memory for #%d element %s block", block->count, block_definition->name);
		success = false;
	}

	return success;
}

bool c_tag_group_loader::create_raw_tag_data(tag_data_definition const *data_definition, tag_data *data)
{
	bool success = true;

	match_assert(THIS_FILE, 1230, data_definition);
	match_assert(THIS_FILE, 1231, data);

	data->stream_position = m_position;
	data->address = NULL;
	data->definition = (tag_data_definition *)data_definition;

	if (m_for_editing || !TEST_FLAG(data_definition->flags, _tag_data_never_streamed_bit))
	{
		if (!IN_RANGE(data->size, 0, data_definition->maximum_size))
		{
			read_error(_tag_read_corrupt, "tag data '%s' has invalid size: %d not in [0, %d]", data_definition->name, data->size, data_definition->maximum_size);
			data->size = 0;
			if (!m_accept_corrupt_data)
			{
				success = false;
			}
		}

		if (success && !tag_data_realloc(data, data->size))
		{
			read_error(_tag_read_out_of_memory, "couldn't allocate tag data for '%s'", data_definition->name);
			success = false;
		}
	}

	return success;
}

bool c_tag_group_loader::create_raw_tag_reference(tag_reference_definition const *reference_definition, tag_reference *reference)
{
	bool success = true;

	if (!reference->group_tag)
	{
		reference->group_tag = reference_definition->group_tag;
	}

	reference->name = tag_name_new("");
	reference->index = NONE;

	if (!IN_RANGE(reference->name_length, 0, TAG_FILE_NAME_LENGTH))
	{
		read_error(_tag_read_corrupt, "tag reference has invalid length: %d not in [0, %d]", reference->name_length, TAG_FILE_NAME_LENGTH);
		reference->name_length = 0;
		if (!m_accept_corrupt_data)
		{
			success = false;
		}
	}

	return success;
}

void c_tag_group_loader::byte_swap_field(tag_field const *field, void *address)
{
	long field_type;
	long size;
	byte_swap_code temporary_codes[MAXIMUM_TEMPORARY_BYTE_SWAP_CODES];
	byte_swap_code const *codes;
	byte_swap_code const *field_codes;
	short code_index = 0;
	short field_code_index;

	if (tag_file_has_old_string_ids() && field->type == _field_old_string_id)
	{
		/* only the string counts, and it needs no swapping */
		field_type = _field_string;
		size = sizeof(c_file_old_string_id);
	}
	else
	{
		field_type = field->type;
		size = tag_field_size(field);
	}

	codes = (byte_swap_code const *)tag_field_type_byte_swap_codes(field_type);

	temporary_codes[code_index++] = _begin_bs_array;
	temporary_codes[code_index++] = 1;

	field_codes = (byte_swap_code const *)tag_field_type_byte_swap_codes(field_type);
	for (field_code_index = 0; field_codes[field_code_index]; field_code_index++)
	{
		match_assert(THIS_FILE, 1328, code_index<NUMBEROF(temporary_codes));
		temporary_codes[code_index++] = field_codes[field_code_index];
	}

	match_assert(THIS_FILE, 1333, code_index<NUMBEROF(temporary_codes));
	temporary_codes[code_index++] = _end_bs_array;

	if (*codes)
	{
		byte_swap_explicit_internal(tag_field_type_name(field_type), size, temporary_codes, 1, address);
	}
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
		error_va(_error_category_tags, _error_silent, format, arguments);
		va_end(arguments);
	}
}

void c_tag_group_loader::read_error_update(tag_read_result result)
{
	m_status = MAX(m_status, result);
}
