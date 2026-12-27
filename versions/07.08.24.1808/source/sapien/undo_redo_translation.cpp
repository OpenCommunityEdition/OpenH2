/* ---------- headers */

#include "stdafx.h"
#include "sapien/undo_redo_translation.h"

#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/game_view_interface.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\architect\\sapien\\undo_redo_translation.cpp"

enum
{
	MAXIMUM_TRANSLATED_ITEMS = 1024
};

/* ---------- code */

bool c_undo_redo_translation::initialize(scenario_object_collection &collection, bit_vector const &selected_items)
{
	match_line_base(13);

	if (m_collection)
	{
		delete m_collection;
	}

	m_collection = new scenario_object_collection(collection);
	match_assert(THIS_FILE, __LINE__Var + 5, m_collection);

	long count = 0;

	for (long i = 0; i < m_collection->size(); i++)
	{
		if (selected_items[i])
		{
			count++;
		}
	}

	if (m_selected_items)
	{
		delete m_selected_items;
	}

	count++; // the list ends with NONE
	m_selected_items = new long[count];
	match_assert(THIS_FILE, __LINE__Var + 17, m_selected_items);
	csmemset(m_selected_items, 0xff, count * sizeof(long));

	for (long i = 0, j = 0; i < m_collection->size() && j < count; i++)
	{
		if (selected_items[i])
		{
			m_selected_items[j++] = i;
		}
	}

	count--;
	m_old_states.resize(count);
	m_new_states.resize(count);

	for (long i = 0; m_selected_items[i] >= 0 && i < count; i++)
	{
		m_old_states[i].index = m_selected_items[i];
		m_collection->position_from_index(m_selected_items[i], &m_old_states[i].position);
		m_collection->orientation_from_index(m_selected_items[i], &m_old_states[i].orientation);
	}

	return true;
}

bool c_undo_redo_translation::finish()
{
	for (long i = 0; m_selected_items[i] >= 0; i++)
	{
		m_new_states[i].index = m_selected_items[i];
		m_collection->position_from_index(m_selected_items[i], &m_new_states[i].position);
		m_collection->orientation_from_index(m_selected_items[i], &m_new_states[i].orientation);
	}

	return true;
}

bool c_undo_redo_translation::can_undo()
{
	return true;
}

bool c_undo_redo_translation::can_redo()
{
	return true;
}

bool c_undo_redo_translation::undo()
{
	if (!m_collection)
	{
		return false;
	}

	bit_vector bv_selected_items;

	bv_selected_items.resize(global_editor_facade->get_current_selection().size());

	for (long i = 0; m_selected_items[i] >= 0 && i < MAXIMUM_TRANSLATED_ITEMS; i++)
	{
		bv_selected_items[m_selected_items[i]] = true;
	}

	global_game_view->select_multiple_items(bv_selected_items, true, true);

	for (unsigned long i = 0; i < m_old_states.size(); i++)
	{
		m_collection->set_item_position(m_old_states[i].index, m_old_states[i].position);
		m_collection->set_item_orientation(m_old_states[i].index, m_old_states[i].orientation);
	}

	global_game_view->update(true);

	return true;
}

bool c_undo_redo_translation::redo()
{
	if (!m_collection)
	{
		return false;
	}

	bit_vector bv_selected_items;

	bv_selected_items.resize(global_editor_facade->get_current_selection().size());

	for (long i = 0; m_selected_items[i] >= 0 && i < MAXIMUM_TRANSLATED_ITEMS; i++)
	{
		bv_selected_items[m_selected_items[i]] = true;
	}

	global_game_view->select_multiple_items(bv_selected_items, true, true);

	for (unsigned long i = 0; i < m_new_states.size(); i++)
	{
		m_collection->set_item_position(m_new_states[i].index, m_new_states[i].position);
		m_collection->set_item_orientation(m_new_states[i].index, m_new_states[i].orientation);
	}

	global_game_view->update(true);

	return true;
}
