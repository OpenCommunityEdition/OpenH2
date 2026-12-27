#ifndef __UNDO_REDO_TRANSLATION_H__
#define __UNDO_REDO_TRANSLATION_H__
#pragma once

/* ---------- headers */

#include "sapien/scenario_object_collection.h"
#include "sapien/undo_redo.h"

#include <vector>

/* ---------- types */

class bit_vector;

/* Objects that were moved or rotated. m_collection and m_selected_items are named in assertions. */
class c_undo_redo_translation : public c_undo_redo
{
public:
	struct object_state
	{
		long index;
		real_point3d position;
		game_object_orientation orientation;
	};

	c_undo_redo_translation() :
		c_undo_redo(5021),
		m_collection(NULL),
		m_selected_items(NULL)
	{
	}

	c_undo_redo_translation(long name_string_resource_id) :
		c_undo_redo(name_string_resource_id),
		m_collection(NULL)
	{
		m_collection = NULL;
		m_selected_items = NULL;
	}

	~c_undo_redo_translation()
	{
		if (m_collection)
		{
			delete m_collection;
		}
	}

	/* before the objects move, and afterwards */
	bool initialize(scenario_object_collection &collection, bit_vector const &selected_items);
	bool finish();

	virtual bool can_undo();
	virtual bool can_redo();
	virtual bool undo();
	virtual bool redo();

private:
	std::vector<object_state> m_old_states;
	std::vector<object_state> m_new_states;
	scenario_object_collection *m_collection;
	long *m_selected_items;
};

#endif // __UNDO_REDO_TRANSLATION_H__
