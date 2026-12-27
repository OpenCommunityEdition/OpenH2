#ifndef __ANIMATION_SEARCH_PATH_ITERATOR_H__
#define __ANIMATION_SEARCH_PATH_ITERATOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_definitions.h"

/* ---------- classes */

/* Goes through the weapon types that can have an animation: the requested names first, then "any" in their place. */
class c_animation_search_path_iterator
{
public:
	enum e_search_iteration_bits
	{
		_weapon_name_bit = 0,
		_weapon_class_bit,
		_animation_mode_bit,
		k_total_search_iteration_bits
	};

	c_animation_search_path_iterator()
	{
		m_graph = NULL;
	}

	~c_animation_search_path_iterator()
	{
	}

	void begin(c_model_animation_graph const *graph, string_id mode, string_id weapon_class, string_id weapon_type);
	c_weapon_type const *get_next_weapon_type(string_id *result_mode, string_id *result_weapon_class, string_id *result_weapon_type);

private:
	c_model_animation_graph const *m_graph;
	string_id m_desired_mode_name;
	string_id m_desired_weapon_class;
	string_id m_desired_weapon_type;
	unsigned long m_search_bit_flags;
	c_animation_mode const *m_current_mode;
	c_weapon_class const *m_current_weapon_class;
};

#endif // __ANIMATION_SEARCH_PATH_ITERATOR_H__
