#ifndef __AI_HINT_BASE_PICKER_H__
#define __AI_HINT_BASE_PICKER_H__
#pragma once

/* ---------- headers */

#include "sapien/scenario_object_collection.h"
#include "sapien/scenario_object_picker_container.h"
#include "sapien/tag_block_interface.h"

/* ---------- constants */

#ifndef AI_HINT_BASE_PICKER_H
#define AI_HINT_BASE_PICKER_H "e:\\h2v\\main\\source\\h2sapien\\ai_hint_base_picker.h"
#endif

/* ---------- types */

/* The names of the class and its members are guesses. The elements of a block with the shapes of hints, to which the hints of the scenario refer. */
template<typename t_hint, tag_block_definition &hint_block_definition>
class c_ai_hint_base_picker : public scenario_object_picker_container
{
protected:
	c_ai_hint_base_picker(scenario_object_collection &collection) :
		m_collection(collection)
	{
	}

	virtual long get_default_type() const
	{
		return 0;
	}

	virtual void position_object(long object_index, s_editor_collision_result const &collision) const
	{
	}

	t_hint *get_hint(long hint_index) const
	{
		tag_block_interface *ai_hint_block = m_collection.resolve_block_reference(&hint_block_definition);

		match_assert(AI_HINT_BASE_PICKER_H, 36, ai_hint_block);

		return (t_hint *)ai_hint_block->get_element(hint_index);
	}

	long add_hint() const
	{
		tag_block_interface *ai_hint_block = m_collection.resolve_block_reference(&hint_block_definition);

		match_assert(AI_HINT_BASE_PICKER_H, 44, ai_hint_block);

		return ai_hint_block->add_element();
	}

	scenario_object_collection &m_collection;
};

#endif // __AI_HINT_BASE_PICKER_H__
