/* ---------- headers */

#include "stdafx.h"
#include "multiselect_update_object.h"

#include "sapien/selection_updater.h"
#include "sapien/tag_block_interface.h"
#include "tag_files/tag_group_editing.h"
#include "toolbox/tag_helpers.h"
#include "tag_files/tag_field_scan.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\multiselect_update_object.cpp"

/* ---------- classes */

/* Goes through the indices of the selected items. */
class selected_item_iterator
{
public:
	selected_item_iterator(std::vector<long>::iterator first, std::vector<long>::iterator last) :
		current(first),
		end(last)
	{
	}

	operator void const *() const
	{
		return current != end ? this : NULL;
	}

	selected_item_iterator &operator++()
	{
		++current;

		return *this;
	}

	std::vector<long>::iterator &operator*()
	{
		return current;
	}

private:
	std::vector<long>::iterator current;
	std::vector<long>::iterator end;
};

/* ---------- prototypes */

void fill_selected_item_indices(bit_vector const &selected_items);

/* architect/sapien/sapien_ui_extensions.cpp; the name is a guess: it looks for the definition in a table and calls the function there with the element */
void sapien_ui_extensions_new_element(tag_block_definition const *definition, tag_block *block, long index);

/* ---------- globals */

static std::vector<long> selected_item_indices;

/* ---------- code */

void fill_selected_item_indices(bit_vector const &selected_items)
{
	selected_item_indices.resize(0);

	long item = selected_items.first_set_flag();

	while (item != NONE)
	{
		selected_item_indices.push_back(item);
		item = selected_items.next_set_flag(item);
	}
}

multiselect_update_object::multiselect_update_object() :
	block(NULL),
	field_count(0)
{
	csmemset(&multiselect_block, 0, sizeof(multiselect_block));
}

multiselect_update_object::~multiselect_update_object()
{
	destroy_multiselect_object();
}

void multiselect_update_object::reset(tag_block_interface *new_block)
{
	destroy_multiselect_object();
	block = new_block;
	create_multiselect_object();
}

void *multiselect_update_object::get_address()
{
	return tag_block_get_address(&multiselect_block);
}

void multiselect_update_object::create_multiselect_object()
{
	match_line_base(58);

	if (block)
	{
		tag_field_scan_state state;

		field_count = 0;
		field_list.resize(0);
		element_size = 0;

		tag_field_scan_state_new(&state, block->get_fields(), (void const *)1);
		tag_field_scan_state_add_all_field_types(&state);

		while (tag_field_scan(&state))
		{
			multiselect_field_datum field_datum;

			field_count++;
			field_datum.field = state.field;
			field_datum.offset = pointer_difference((void const *)1, state.address);
			field_list.push_back(field_datum);
			element_size += tag_field_size(state.field);
		}

		match_assert(THIS_FILE, __LINE__Var + 27, (long)field_list.size()==field_count);

		displayable_fields.resize(field_count);
		displayable_fields.set();

		tag_block_initialize(&multiselect_block, block->get_definition());
		tag_block_add_element(&multiselect_block);
		sapien_ui_extensions_new_element(block->get_definition(), &multiselect_block, 0);
	}
}

void multiselect_update_object::destroy_multiselect_object()
{
	if (multiselect_block.definition && multiselect_block.count)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, multiselect_block.definition->current_field_set->field_ptr, tag_block_get_address(&multiselect_block));
		tag_field_scan_state_add_field_type(&state, _field_block);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
			case _field_block:
				((tag_block *)state.address)->offset_from_base_address = NONE;
				((tag_block *)state.address)->count = 0;
				break;
			}
		}

		tag_block_delete_all_elements(&multiselect_block);
	}
}

void multiselect_update_object::initialize_new_element(void *element)
{
	char *new_element = (char *)element;
	tag_field_scan_state state;

	tag_field_scan_state_new(&state, block->get_fields(), tag_block_get_address(&multiselect_block));
	tag_field_scan_state_add_all_field_types(&state);

	while (tag_field_scan(&state))
	{
		long offset = state.next_offset - state.size;
		void *address = new_element + offset;

		switch (state.field->type)
		{
		case _field_block:
			break;

		default:
			tag_field_copy(state.field, address, state.address);
			break;
		}
	}
}

bool multiselect_update_object::can_display_field_data(tag_field const *field, void const *address) const
{
	match_line_base(155);

	long offset = pointer_difference(tag_block_get_address(&multiselect_block), address);
	long field_index;

	match_assert(THIS_FILE, __LINE__Var + 2, IN_RANGE(offset, 0, element_size));

	for (field_index = 0; field_index < field_count; field_index++)
	{
		if (field_list[field_index].field == field && field_list[field_index].offset == offset)
		{
			break;
		}
	}

	return field_index < field_count ? displayable_fields[field_index] : false;
}

void multiselect_update_object::set_selection(long focus_index, bit_vector const &selected_items, bool update_field_flags)
{
	set_selection_internal(focus_index, selected_items, update_field_flags);
}

void multiselect_update_object::set_selection_internal(long focus_index, bit_vector const &selected_items, bool update_field_flags)
{
	match_line_base(184);

	if (update_field_flags)
	{
		displayable_fields.set();
	}

	long first_selected_item = selected_items.first_set_flag();

	if (first_selected_item != NONE)
	{
		fill_selected_item_indices(selected_items);

		long selected_item_count = selected_item_indices.size();
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, block->get_fields(), tag_block_get_address(&multiselect_block));
		tag_field_scan_state_add_all_field_types(&state);

		void *focus_address = NULL;

		if (focus_index != NONE)
		{
			focus_index = selected_items[focus_index] ? PIN(focus_index, 0, block->count() - 1) : selected_item_indices[0];
			focus_address = block->get_element(focus_index);
		}
		else
		{
			focus_address = block->get_element(selected_item_indices[0]);
		}

		for (long field_index = 0; tag_field_scan(&state); field_index++)
		{
			long offset = state.next_offset - state.size;
			void *source = (char *)focus_address + offset;

			switch (state.field->type)
			{
			case _field_data:
			{
				tag_data *data = (tag_data *)state.address;

				displayable_fields.set_flag(field_index, selected_item_count == 1);

				if (selected_item_count == 1)
				{
					match_assert(THIS_FILE, __LINE__Var + 47, focus_address);

					tag_data *source_data = (tag_data *)source;

					tag_data_resize(data, source_data->size);
					/* the size of the destination is read from the data itself, not from the tag_data: a bug of the original */
					memcpy_s(tag_data_get_address(data), ((tag_data *)tag_data_get_address(data))->size, tag_data_get_address(source_data), source_data->size);
				}
				else
				{
					tag_data_resize(data, 0);
				}
				break;
			}

			case _field_block:
				if (selected_item_count == 1)
				{
					memcpy_s(state.address, state.size, source, state.size);
				}
				break;

			default:
				tag_field_copy(state.field, state.address, source);
				break;
			}

			if (selected_item_count > 1 && update_field_flags)
			{
				selected_item_iterator iter(selected_item_indices.begin(), selected_item_indices.end());
				bool equal = displayable_fields.get_flag(field_index);

				while (iter && equal)
				{
					void *address = offset_pointer(block->get_element(**iter), offset);

					switch (state.field->type)
					{
					case _field_tag_reference:
					{
						tag_reference *reference = (tag_reference *)state.address;
						tag_reference *other_reference = (tag_reference *)address;

						equal = csstricmp(reference->name, other_reference->name) == 0 && reference->group_tag == other_reference->group_tag;
						break;
					}

					case _field_block:
					case _field_short_block_index_custom_search:
					case _field_long_block_index_custom_search:
					case _field_data:
						equal = false;
						break;

					default:
						equal = csmemcmp(state.address, address, state.size) == 0;
						break;
					}

					displayable_fields.set_flag(field_index, equal);
					++iter;
				}
			}
		}
	}
	else
	{
		c_tag_field_scanner block_index_scanner(block->get_fields(), tag_block_get_address(&multiselect_block));

		block_index_scanner.add_scan_type(_field_short_block_index);
		block_index_scanner.add_scan_type(_field_long_block_index);

		while (block_index_scanner.next())
		{
			tag_block_interface *referenced_block = block->resolve_block_reference((tag_block_definition const *)block_index_scanner.definition());
			long block_index = tag_field_get_block_index(block_index_scanner.field(), block_index_scanner.address());

			if (!referenced_block || PIN(block_index, 0, referenced_block->count() - 1) != block_index)
			{
				tag_field_set_block_index(block_index_scanner.field(), (void *)block_index_scanner.address(), NONE);
			}
		}
	}
}

void multiselect_update_object::update_selection(tag_field const *field, void const *old_data, c_selection_updater const &updater, bit_vector const &selected_items)
{
	match_line_base(321);

	if (field->type != _field_data)
	{
		long offset = (char const *)old_data - (char const *)tag_block_get_address(&multiselect_block);

		fill_selected_item_indices(selected_items);

		long field_size = tag_field_size(field);

		if (field_size > 0)
		{
			updater.update(field, (void *)old_data);

			selected_item_iterator iter(selected_item_indices.begin(), selected_item_indices.end());

			while (iter)
			{
				void *address = (char *)block->get_element(**iter) + offset;

				switch (field->type)
				{
				case _field_data:
					match_assert(THIS_FILE, __LINE__Var + 20, FALSE);
					break;

				case _field_block:
					if (selected_item_indices.size() == 1)
					{
						updater.update(field, address);
					}
					break;

				default:
					updater.update(field, address);
					break;
				}

				++iter;
			}
		}
	}

	set_selection_internal(NONE, selected_items, false);
}
