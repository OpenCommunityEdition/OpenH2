#ifndef __RASTERIZER_PRIMITIVE_H__
#define __RASTERIZER_PRIMITIVE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "render/render.h"
#include "render/render_layers.h"

/* ---------- constants */

#define RASTERIZER_PRIMITIVE_H "..\\..\\source\\rasterizer\\rasterizer_primitive.h"

/* What the geometry of a primitive list is drawn for; NUMBER_OF_RENDER_SCENE_TYPES of them. */
enum
{
	_render_scene_type_visible = 0,
	_render_scene_type_lit,
	_render_scene_type_shadow_casting
};

/* ---------- types */

typedef void (*rasterizer_primitive_rasterize_function)(long shader_index, long scene_type, long global_lighting_model_index, long layer_index, long pass_index, long user_data);

class c_rasterizer_primitive_list
{
public:
	static void initialize_for_game();
	static void initialize_for_map();
	static void dispose_from_map();
	static void dispose_from_game();

	bool add_primitive(long shader_index, long global_lighting_model_index, rasterizer_primitive_rasterize_function rasterize, long user_data, long pass_index);
	void render_primitives(long scene_type, long layer_index);

	static c_rasterizer_primitive_list *get_by_scene_type(long scene_type)
	{
		match_assert(RASTERIZER_PRIMITIVE_H, 95, scene_type>= 0 && scene_type<NUMBEROF(g_rasterizer_primitives_by_scene_type));

		return &g_rasterizer_primitives_by_scene_type[scene_type];
	}

	void reset()
	{
		m_primitive_count = 0;
	}

	bool get_has_layer(long layer_index) const
	{
		return true;
	}

private:
	struct s_rasterizer_primitive
	{
		rasterizer_primitive_rasterize_function rasterize;
		long user_data;
		long shader_index;
		char const *shader_name;
		unsigned long layer_flags;
		byte pass_index;
		byte global_lighting_model_index;
		word pad;
	};

	typedef bool (*sort_function)(short a, short b, void const *compare_data);

	void initialize(short maximum_primitive_count);
	void dispose();
	void sort_primitives(long layer);
	void render_primitive(long scene_type, long layer_index, s_rasterizer_primitive const *primitive);

	static bool sort_by_pass(short inA, short inB, void const *compare_data);
	static bool sort_by_pass_shader(short inA, short inB, void const *compare_data);
	static bool sort_by_pass_vertex(short inA, short inB, void const *compare_data);
	static bool sort_by_pass_shader_vertex(short inA, short inB, void const *compare_data);
	static bool sort_by_pass_vertex_shader(short inA, short inB, void const *compare_data);
	static bool sort_by_pass_template(short inA, short inB, void const *compare_data);

	static c_rasterizer_primitive_list g_rasterizer_primitives_by_scene_type[NUMBER_OF_RENDER_SCENE_TYPES];
	static sort_function g_sort_func[];
	static word g_sort_orders_by_layer[k_number_of_render_layers];

	short m_maximum_primitive_count;
	short m_primitive_count;
	s_rasterizer_primitive *m_primitives;
	short *m_sorted_indices;
	long m_sort_order;
};

#endif // __RASTERIZER_PRIMITIVE_H__
