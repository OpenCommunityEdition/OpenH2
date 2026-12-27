#ifndef __RENDER_PRIMITIVE_H__
#define __RENDER_PRIMITIVE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/rasterizer_transparent_geometry.h"

/* ---------- constants */

#define RENDER_PRIMITIVE_H "e:\\h2v\\main\\source\\render\\render_primitive.h"

enum e_render_primitive_list_type
{
	_render_primitive_list_type_visible = 0,
	_render_primitive_list_type_lit,
	_render_primitive_list_type_shadow_casting,
	k_primitive_list_types_count
};

/* s_rendered_geometry.geometry_type, which is only sorted by */
enum e_rendered_geometry_type
{
	_rendered_geometry_type_widget = 0,
	_rendered_geometry_type_rigid,
	_rendered_geometry_type_skinned,
	_rendered_geometry_type_particle,
	_rendered_geometry_type_decorator
};

/* ---------- forward declarations */

struct s_rendered_geometry;
struct s_shader_pass_postprocess_implementation_new;
struct shader_extern_info;

/* ---------- types */

/* Prepares a primitive for a layer; returns whether there is anything to render. */
typedef bool (*render_primitive_build_function)(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *rendered_geometry);
typedef void (*render_primitive_render_function)(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *rendered_geometry);

/* What the build procedure of a primitive prepares for its render procedure. Only the precomputed radiance transfer layer is sorted by the sort keys. */
struct s_rendered_geometry
{
	word render_primitive_index;
	word shader_absolute_index;
	byte implementation_index;
	byte geometry_type;
	word primary_sort_key;
	word vertex_shader_class;
	unsigned long secondary_sort_key;
	s_shader_pass_postprocess_implementation_new const *pass_implementation;
	shader_extern_info const *extern_info;
};

struct s_render_primitive
{
	render_primitive_build_function build_func;
	render_primitive_render_function render_func;
	long shader_index;
	long user_data;
	unsigned long layer_mask;
	byte pass_index;
	byte level_of_detail;
	word pad;
};

class c_render_primitive_list
{
public:
	static void initialize_for_game();
	static void initialize_for_map();
	static void dispose_from_map();
	static void dispose_from_game();

	bool add_primitive(long shader_index, long level_of_detail, long part_type, unsigned long layer_mask, unsigned long additional_layers, render_primitive_build_function build_func, render_primitive_render_function render_func, long user_data, long pass_index);
	bool layer_is_empty(long layer_index) const;
	void render_primitives(long primitive_list_index, long layer_index);

	static c_render_primitive_list *get_primitive_list_by_type(long primitive_list_type)
	{
		match_assert(RENDER_PRIMITIVE_H, 103, primitive_list_type>= 0 && primitive_list_type<NUMBEROF(g_render_primitives_by_primitive_list_type));

		return &g_render_primitives_by_primitive_list_type[primitive_list_type];
	}

	static void reset_primitive_list(long collection_type)
	{
		if (collection_type == 0)
		{
			get_primitive_list_by_type(_render_primitive_list_type_visible)->reset();
			rasterizer_transparent_geometry_nodes_clear();
		}
		else
		{
			get_primitive_list_by_type(_render_primitive_list_type_lit)->reset();
			get_primitive_list_by_type(_render_primitive_list_type_shadow_casting)->reset();
		}
	}

	void reset()
	{
		m_primitive_count = 0;
		m_first_primitive_index = 0;
		m_layer_mask = 0;
	}

	/* Until the marker is cleared, only the primitives added after it are rendered. */
	void add_marker()
	{
		m_marked_layer_mask = m_layer_mask;
		m_layer_mask = 0;
		m_first_primitive_index = m_primitive_count;
	}

	void clear_marker()
	{
		m_layer_mask = m_marked_layer_mask;
		m_first_primitive_index = 0;
	}

private:
	void initialize(short max_primitive_count);
	void dispose();
	long build_rendered_geometry(long primitive_list_index, long layer_index, s_rendered_geometry *rendered_geometry_array, long rendered_geometry_max_count);

	static bool sort_rendered_geometry_by_shader(void const *a, void const *b, void const *compare_data);
	static bool sort_rendered_geometry_prt(void const *a, void const *b, void const *compare_data);

	static long const k_maximum_visible_primitives = 2560;
	static long const k_maximum_lit_primitives = 1024;
	static long const k_maximum_shadow_casting_primitives = 512;
	static long const k_maximum_primitives = k_maximum_visible_primitives;

	static c_render_primitive_list g_render_primitives_by_primitive_list_type[k_primitive_list_types_count];

	long m_max_primitive_count;
	long m_primitive_count;
	unsigned long m_layer_mask;
	long m_first_primitive_index;
	unsigned long m_marked_layer_mask;
	s_render_primitive *m_primitives;
};

#endif // __RENDER_PRIMITIVE_H__
