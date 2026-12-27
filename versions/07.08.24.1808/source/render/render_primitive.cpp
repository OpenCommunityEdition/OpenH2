/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "game/game_globals.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "render/render_layers.h"
#include "render/render_primitive.h"
#include "render/render_submit.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"

/* ---------- constants */

#define THIS_FILE "..\\render\\render_primitive.cpp"

/* ---------- globals */

c_render_primitive_list c_render_primitive_list::g_render_primitives_by_primitive_list_type[k_primitive_list_types_count];

static profile_section profile_section_sort_rendered_geometry = { "render_primitive_sort_rendered_geometry", NONE, true };
static profile_section profile_section_build_rendered_geometry = { "render_primitive_build_rendered_geometry", NONE, true };

/* ---------- public code */

void c_render_primitive_list::initialize_for_game()
{
	g_render_primitives_by_primitive_list_type[_render_primitive_list_type_visible].initialize(k_maximum_visible_primitives);
	g_render_primitives_by_primitive_list_type[_render_primitive_list_type_lit].initialize(k_maximum_lit_primitives);
	g_render_primitives_by_primitive_list_type[_render_primitive_list_type_shadow_casting].initialize(k_maximum_shadow_casting_primitives);
}

void c_render_primitive_list::initialize_for_map()
{
}

void c_render_primitive_list::dispose_from_map()
{
}

void c_render_primitive_list::dispose_from_game()
{
	g_render_primitives_by_primitive_list_type[_render_primitive_list_type_visible].dispose();
	g_render_primitives_by_primitive_list_type[_render_primitive_list_type_lit].dispose();
	g_render_primitives_by_primitive_list_type[_render_primitive_list_type_shadow_casting].dispose();
}

void c_render_primitive_list::initialize(short max_primitive_count)
{
	match_assert(THIS_FILE, 68, max_primitive_count>0);

	m_max_primitive_count = max_primitive_count;
	m_primitive_count = 0;
	m_primitives = (s_render_primitive *)debug_malloc(m_max_primitive_count * sizeof(s_render_primitive), 0, THIS_FILE, 72, NULL, NULL, NULL);
	match_malloc_assert(THIS_FILE, 73, m_primitives);
}

void c_render_primitive_list::dispose()
{
	if (m_primitives)
	{
		debug_free(m_primitives, THIS_FILE, 80);
		m_primitives = NULL;
	}
}

bool c_render_primitive_list::add_primitive(long shader_index, long level_of_detail, long part_type, unsigned long layer_mask, unsigned long additional_layers, render_primitive_build_function build_func, render_primitive_render_function render_func, long user_data, long pass_index)
{
	bool result = false;

	match_assert(THIS_FILE, 98, shader_index!=NONE);
	match_assert(THIS_FILE, 99, build_func!=NULL);
	match_assert(THIS_FILE, 100, render_func!=NULL);

	if (m_primitive_count < m_max_primitive_count)
	{
		unsigned long available_layers = shader_get_available_layers(shader_index, level_of_detail);
		s_render_primitive *primitive = &m_primitives[m_primitive_count];

		m_primitive_count++;
		primitive->shader_index = shader_index;
		primitive->level_of_detail = (byte)level_of_detail;
		primitive->build_func = build_func;
		primitive->render_func = render_func;
		primitive->user_data = user_data;
		primitive->pass_index = (byte)pass_index;
		match_assert(THIS_FILE, 116, build_func && render_func);

		primitive->layer_mask = (available_layers & layer_mask) | additional_layers;
		m_layer_mask |= primitive->layer_mask;
		result = true;
	}

	return result;
}

bool c_render_primitive_list::layer_is_empty(long layer_index) const
{
	match_assert(THIS_FILE, 134, layer_index>=0 && layer_index<k_number_of_render_layers);

	return (FLAG(layer_index) & m_layer_mask) == 0;
}

long c_render_primitive_list::build_rendered_geometry(long primitive_list_index, long layer_index, s_rendered_geometry *rendered_geometry_array, long rendered_geometry_max_count)
{
	long rendered_geometry_count = 0;
	long primitive_index;

	profile_enter(profile_section_build_rendered_geometry);

	match_assert(THIS_FILE, 152, rendered_geometry_array);

	for (primitive_index = m_first_primitive_index; primitive_index < m_primitive_count; primitive_index++)
	{
		s_render_primitive const *primitive = &m_primitives[primitive_index];

		if (FLAG(layer_index) & primitive->layer_mask)
		{
			long render_layer_index = layer_index;
			long shader_index = primitive->shader_index;
			long lod = primitive->level_of_detail;
			s_rendered_geometry *rendered_geometry = &rendered_geometry_array[rendered_geometry_count];

			if (!render_layer_enabled(render_layer_index) && layer_index != _render_layer_lightmap_indirect)
			{
				long pass_count = shader_get_pass_count(global_rasterizer_data->default_shader.index, 0, render_layer_index);

				if (pass_count > 0)
				{
					shader_index = global_rasterizer_data->default_shader.index;
					lod = 0;
				}
				else
				{
					continue;
				}
			}
			else if (layer_index == _render_layer_lightmap_indirect && render_layers_enabled() == FLAG(_render_layer_texaccum))
			{
				continue;
			}

			rendered_geometry_count++;
			match_assert(THIS_FILE, 191, rendered_geometry_count<=rendered_geometry_max_count);

			rendered_geometry->render_primitive_index = (word)primitive_index;
			rendered_geometry->shader_absolute_index = (word)DATUM_INDEX_TO_ABSOLUTE_INDEX(primitive->shader_index);

			match_assert(THIS_FILE, 195, primitive && primitive->build_func);

			if (!primitive->build_func(shader_index, (short)primitive_list_index, lod, render_layer_index, primitive->pass_index, primitive->user_data, rendered_geometry))
			{
				rendered_geometry_count--;
			}
		}
	}

	profile_exit(profile_section_build_rendered_geometry);

	if (rasterizer_debug_options.sort)
	{
		sort_elements_compare_function sort_function = sort_rendered_geometry_by_shader;

		if (layer_index == _render_layer_sh_prt)
		{
			sort_function = sort_rendered_geometry_prt;
		}

		if (rendered_geometry_count > 0)
		{
			profile_enter(profile_section_sort_rendered_geometry);
			qsort_elements(rendered_geometry_array, rendered_geometry_count, sizeof(s_rendered_geometry), sort_function, this);
			profile_exit(profile_section_sort_rendered_geometry);
		}
	}

	return rendered_geometry_count;
}

bool c_render_primitive_list::sort_rendered_geometry_by_shader(void const *a, void const *b, void const *compare_data)
{
	s_rendered_geometry const *geometry_a = (s_rendered_geometry const *)a;
	s_rendered_geometry const *geometry_b = (s_rendered_geometry const *)b;

	if (geometry_a->pass_implementation > geometry_b->pass_implementation)
	{
		return true;
	}
	else if (geometry_a->pass_implementation < geometry_b->pass_implementation)
	{
		return false;
	}

	if (geometry_a->shader_absolute_index > geometry_b->shader_absolute_index)
	{
		return true;
	}
	else if (geometry_a->shader_absolute_index < geometry_b->shader_absolute_index)
	{
		return false;
	}

	if (geometry_a->geometry_type > geometry_b->geometry_type)
	{
		return true;
	}
	else if (geometry_a->geometry_type < geometry_b->geometry_type)
	{
		return false;
	}

	if (geometry_a->vertex_shader_class > geometry_b->vertex_shader_class)
	{
		return true;
	}
	else if (geometry_a->vertex_shader_class < geometry_b->vertex_shader_class)
	{
		return false;
	}

	return false;
}

bool c_render_primitive_list::sort_rendered_geometry_prt(void const *a, void const *b, void const *compare_data)
{
	s_rendered_geometry const *geometry_a = (s_rendered_geometry const *)a;
	s_rendered_geometry const *geometry_b = (s_rendered_geometry const *)b;

	if (geometry_a->geometry_type > geometry_b->geometry_type)
	{
		return true;
	}
	else if (geometry_a->geometry_type < geometry_b->geometry_type)
	{
		return false;
	}

	if (geometry_a->primary_sort_key > geometry_b->primary_sort_key)
	{
		return true;
	}
	else if (geometry_a->primary_sort_key < geometry_b->primary_sort_key)
	{
		return false;
	}

	if (geometry_a->pass_implementation > geometry_b->pass_implementation)
	{
		return true;
	}
	else if (geometry_a->pass_implementation < geometry_b->pass_implementation)
	{
		return false;
	}

	if (geometry_a->shader_absolute_index > geometry_b->shader_absolute_index)
	{
		return true;
	}
	else if (geometry_a->shader_absolute_index < geometry_b->shader_absolute_index)
	{
		return false;
	}

	if (geometry_a->secondary_sort_key > geometry_b->secondary_sort_key)
	{
		return true;
	}
	else if (geometry_a->secondary_sort_key < geometry_b->secondary_sort_key)
	{
		return false;
	}

	if (geometry_a->render_primitive_index > geometry_b->render_primitive_index)
	{
		return true;
	}
	else if (geometry_a->render_primitive_index < geometry_b->render_primitive_index)
	{
		return false;
	}

	return false;
}

void c_render_primitive_list::render_primitives(long primitive_list_index, long layer_index)
{
	s_rendered_geometry rendered_geometry_array[k_maximum_primitives];
	long rendered_geometry_count = build_rendered_geometry(primitive_list_index, layer_index, rendered_geometry_array, NUMBEROF(rendered_geometry_array));

	for (long rendered_geometry_index = 0; rendered_geometry_index < rendered_geometry_count; rendered_geometry_index++)
	{
		long render_layer_index = layer_index;
		s_rendered_geometry const *rendered_geometry = &rendered_geometry_array[rendered_geometry_index];
		s_render_primitive const *primitive = &m_primitives[rendered_geometry->render_primitive_index];
		long shader_index = primitive->shader_index;
		long lod = primitive->level_of_detail;

		match_assert(THIS_FILE, 302, rendered_geometry->render_primitive_index>=0 && rendered_geometry->render_primitive_index<m_primitive_count);

		/* nothing is left of what this did */
		if (rasterizer_debug_options.sort_force_layer != NONE)
		{
		}

		if (!render_layer_enabled(render_layer_index) && layer_index != _render_layer_lightmap_indirect)
		{
			unsigned long pass_count = shader_get_pass_count(global_rasterizer_data->default_shader.index, 0, render_layer_index);

			if (pass_count > 0)
			{
				shader_index = global_rasterizer_data->default_shader.index;
				lod = 0;
			}
			else
			{
				continue;
			}
		}

#ifdef _XBOX
		match_assert(THIS_FILE, 335, rendered_geometry);
		match_assert(THIS_FILE, 336, rendered_geometry->pass_implementation);

		if (rendered_geometry->pass_implementation->vertex_shader_index != NONE)
#endif
		{
			rasterizer_profile_begin_shader(shader_index);

			match_assert(THIS_FILE, 351, primitive && primitive->render_func);

			primitive->render_func(shader_index, (short)primitive_list_index, lod, render_layer_index, primitive->pass_index, primitive->user_data, rendered_geometry);
			rasterizer_profile_end_shader(shader_index);
		}
	}
}
