/* ---------- headers */

#include "stdafx.h"
#include "sapien/undo_redo_deletion.h"

#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/tag_block_interface.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_group_editing.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\architect\\sapien\\undo_redo_deletion.cpp"

/* ---------- prototypes */

static bool copy_element_from_interface(tag_block_interface *source_block_interface, long source_index, tag_block *destination_block, long destination_index);
static bool copy_element_to_interface(tag_block *source_block, long source_index, tag_block_interface *destination_block_interface, long destination_index);

/* ---------- code */

static bool copy_element_from_interface(tag_block_interface *source_block_interface, long source_index, tag_block *destination_block, long destination_index)
{
	match_line_base(16);

	tag_block_definition const *definition = source_block_interface->get_definition();
	bool success = true;
	void *source_element = source_block_interface->get_element(source_index);
	void *destination_element = tag_block_get_element(destination_block, destination_index);
	tag_field_scan_state source;
	tag_field_scan_state destination;

	match_assert(THIS_FILE, __LINE__Var + 9, source_block_interface->get_definition()==destination_block->definition);

	tag_field_scan_state_new(&source, definition->current_field_set->field_ptr, source_element);
	tag_field_scan_state_add_all_field_types(&source);
	tag_field_scan_state_new(&destination, definition->current_field_set->field_ptr, destination_element);
	tag_field_scan_state_add_all_field_types(&destination);

	while (tag_field_scan(&source))
	{
		tag_field_scan(&destination);
		match_assert(THIS_FILE, __LINE__Var + 18, source.field->type==destination.field->type);
		tag_field_copy(source.field, destination.address, source.address);
	}

	return success;
}

static bool copy_element_to_interface(tag_block *source_block, long source_index, tag_block_interface *destination_block_interface, long destination_index)
{
	match_line_base(46);

	tag_block_definition const *definition = source_block->definition;
	bool success = true;
	void *source_element = tag_block_get_element(source_block, source_index);
	void *destination_element = destination_block_interface->get_element(destination_index);
	tag_field_scan_state source;
	tag_field_scan_state destination;

	match_assert(THIS_FILE, __LINE__Var + 9, source_block->definition==destination_block_interface->get_definition());

	tag_field_scan_state_new(&source, definition->current_field_set->field_ptr, source_element);
	tag_field_scan_state_add_all_field_types(&source);
	tag_field_scan_state_new(&destination, definition->current_field_set->field_ptr, destination_element);
	tag_field_scan_state_add_all_field_types(&destination);

	while (tag_field_scan(&source))
	{
		tag_field_scan(&destination);
		match_assert(THIS_FILE, __LINE__Var + 18, source.field->type==destination.field->type);
		tag_field_copy(source.field, destination.address, source.address);
	}

	return success;
}

c_undo_redo_deletion::c_undo_redo_deletion(editor_facade_interface *facade, tag_block_interface *block_interface, bit_vector &selected_items) :
	c_undo_redo(5151)
{
	match_line_base(76);

	m_block_interface = block_interface;
	m_facade = facade;
	m_element_size = block_interface->get_definition()->current_field_set->element_size;

	long num_selected_items = 0;

	for (long i = 0; i < selected_items.size(); i++)
	{
		if (selected_items[i])
		{
			num_selected_items++;
		}
	}

	m_elements.resize(num_selected_items);
	tag_block_initialize(&m_block, block_interface->get_definition());
	tag_block_resize(&m_block, num_selected_items);

	long j = 0;

	for (long i = 0; i < selected_items.size(); i++)
	{
		if (!selected_items[i])
		{
			continue;
		}

		match_assert(THIS_FILE, __LINE__Var + 20, j < num_selected_items);
		m_elements[j].index = i;
		copy_element_from_interface(block_interface, i, &m_block, j);
		j++;
	}
}

bool c_undo_redo_deletion::can_undo()
{
	return true;
}

bool c_undo_redo_deletion::can_redo()
{
	return true;
}

bool c_undo_redo_deletion::undo()
{
	match_line_base(114);
	match_assert(THIS_FILE, __LINE__Var + 1, m_block_interface);
	match_assert(THIS_FILE, __LINE__Var + 2, m_elements.size() == (unsigned)m_block.count);

	for (unsigned long i = 0; i < m_elements.size(); i++)
	{
		long index = m_block_interface->insert_element(m_elements[i].index);

		if (index == NONE)
		{
			continue;
		}

		copy_element_to_interface(&m_block, i, m_block_interface, index);
		m_elements[i].index = index;
	}

	m_facade->reset_views(false);

	return true;
}

bool c_undo_redo_deletion::redo()
{
	bit_vector items;

	items.resize(m_facade->get_current_selection().size());

	for (unsigned long i = 0; i < m_elements.size(); i++)
	{
		items[m_elements[i].index] = true;
	}

	m_block_interface->delete_elements(items);
	m_facade->reset_views(false);

	return true;
}
