#ifndef __RENDER_FIRST_PERSON_H__
#define __RENDER_FIRST_PERSON_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "render/render_visible_geometry.h"

/* ---------- constants */

enum
{
	MAXIMUM_VISIBLE_FIRST_PERSON_SECTIONS = 32,
	MAXIMUM_FIRST_PERSON_DYNAMIC_LIGHTS = 8
};

/* ---------- types */

struct s_lit_first_person_collection
{
	s_render_visible_section sections[MAXIMUM_VISIBLE_FIRST_PERSON_SECTIONS];
	long light_index;
	short section_count;
};

class c_first_person_model_renderer
{
public:
	static void begin_scene();
	static bool render_visible_sections(long render_pass, bool fog);
	static void create_dynamic_light_render_primitives(long collection_index, long render_pass);
	static bool render_lit_sections(long render_pass);
	static bool render_transparency();

	static void add_visible_section(short section_index)
	{
		if (m_number_of_visible_sections >= 0 && m_number_of_visible_sections < MAXIMUM_VISIBLE_FIRST_PERSON_SECTIONS)
		{
			m_visible_section_indices[m_number_of_visible_sections] = section_index;
			m_number_of_visible_sections++;
		}
	}

	static void add_dynamic_light(long light_index)
	{
		if (m_num_of_dynamic_lights >= 0 && m_num_of_dynamic_lights < MAXIMUM_FIRST_PERSON_DYNAMIC_LIGHTS)
		{
			m_lit_collections[m_num_of_dynamic_lights].light_index = light_index;
			m_num_of_dynamic_lights++;
		}
	}

	/* adds to the light of the last add_dynamic_light */
	static void add_lit_section(s_render_visible_section const *section)
	{
		if (m_num_of_dynamic_lights > 0)
		{
			match_assert("e:\\h2v\\main\\source\\render\\render_first_person.h", 68, m_num_of_dynamic_lights <= _countof(m_lit_collections));

			long section_index = m_lit_collections[m_num_of_dynamic_lights - 1].section_count;

			if (section_index < MAXIMUM_VISIBLE_FIRST_PERSON_SECTIONS)
			{
				m_lit_collections[m_num_of_dynamic_lights - 1].sections[section_index] = *section;
				m_lit_collections[m_num_of_dynamic_lights - 1].section_count++;
			}
		}
	}

private:
	static s_lit_first_person_collection m_lit_collections[MAXIMUM_FIRST_PERSON_DYNAMIC_LIGHTS];
	static short m_visible_section_indices[MAXIMUM_VISIBLE_FIRST_PERSON_SECTIONS];
	static long m_number_of_visible_sections;
	static long m_num_of_dynamic_lights;
};

#endif // __RENDER_FIRST_PERSON_H__
