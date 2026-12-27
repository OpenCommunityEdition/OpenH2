#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_definitions.h"
#include "animations/animation_search_path_iterator.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\animations\\animation_search_path_iterator.cpp"

/* ---------- public code */

void c_animation_search_path_iterator::begin(c_model_animation_graph const *graph, string_id mode, string_id weapon_class, string_id weapon_type)
{
	match_assert(THIS_FILE, 21, graph!= NULL);

	m_graph = graph;
	m_search_bit_flags = 0;
	m_current_mode = NULL;
	m_current_weapon_class = NULL;
	m_desired_mode_name = mode;
	m_desired_weapon_class = weapon_class;
	m_desired_weapon_type = weapon_type;
}

/* The search bits count from 0 to 7: a set bit replaces a requested name with "any", and the weapon type changes first. */
c_weapon_type const *c_animation_search_path_iterator::get_next_weapon_type(string_id *result_mode, string_id *result_weapon_class, string_id *result_weapon_type)
{
	match_assert(THIS_FILE, 43, m_graph);
	match_assert(THIS_FILE, 44, result_mode);
	match_assert(THIS_FILE, 45, result_weapon_class);
	match_assert(THIS_FILE, 46, result_weapon_type);

	c_weapon_type const *result = NULL;

	while (result == NULL && m_search_bit_flags < FLAG(k_total_search_iteration_bits))
	{
		if (m_current_mode == NULL)
		{
			bool skip_mode_search = false;

			if (TEST_BIT(m_search_bit_flags, _animation_mode_bit))
			{
				if (m_desired_mode_name != _string_id_any)
				{
					*result_mode = _string_id_any;
				}
				else
				{
					skip_mode_search = true;
				}
			}
			else
			{
				*result_mode = m_desired_mode_name;
			}

			if (!skip_mode_search)
			{
				m_current_mode = m_graph->find_mode(*result_mode);
				m_current_weapon_class = NULL;
			}
		}

		if (m_current_mode != NULL)
		{
			if (m_current_weapon_class == NULL)
			{
				bool skip_class_search = false;

				if (TEST_BIT(m_search_bit_flags, _weapon_class_bit))
				{
					if (m_desired_weapon_class != _string_id_any)
					{
						*result_weapon_class = _string_id_any;
					}
					else
					{
						skip_class_search = true;
					}
				}
				else
				{
					*result_weapon_class = m_desired_weapon_class;
				}

				if (!skip_class_search)
				{
					m_current_weapon_class = m_current_mode->find_class(*result_weapon_class);
				}
			}

			if (m_current_weapon_class != NULL)
			{
				bool skip_type_search = false;

				if (TEST_BIT(m_search_bit_flags, _weapon_name_bit))
				{
					if (m_desired_weapon_type != _string_id_any)
					{
						*result_weapon_type = _string_id_any;
					}
					else
					{
						skip_type_search = true;
					}
				}
				else
				{
					*result_weapon_type = m_desired_weapon_type;
				}

				if (!skip_type_search)
				{
					result = m_current_weapon_class->find_type(*result_weapon_type);
				}

				m_search_bit_flags++;
				if (!TEST_BIT(m_search_bit_flags, _weapon_name_bit))
				{
					m_current_weapon_class = NULL;
					if (!TEST_BIT(m_search_bit_flags, _weapon_class_bit))
					{
						m_current_mode = NULL;
					}
				}
			}
			else
			{
				m_search_bit_flags += FLAG(_weapon_class_bit);
				SET_BIT(m_search_bit_flags, _weapon_name_bit, false);
				if (!TEST_BIT(m_search_bit_flags, _weapon_class_bit))
				{
					m_current_mode = NULL;
				}
			}
		}
		else
		{
			m_search_bit_flags += FLAG(_animation_mode_bit);
			SET_BIT(m_search_bit_flags, _weapon_class_bit, false);
			SET_BIT(m_search_bit_flags, _weapon_name_bit, false);
			m_current_weapon_class = NULL;
		}
	}

	return result;
}
