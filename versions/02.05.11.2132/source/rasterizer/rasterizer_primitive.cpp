/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/debug_memory.h"
#include "cseries/sort.h"
#include "rasterizer/rasterizer_primitive.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include "cseries/cseries_platform.h"
#ifdef _XBOX
#include <d3d8perf.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_primitive.cpp"

enum
{
	k_maximum_visible_primitives = 2560,
	k_maximum_lit_primitives = 1024,
	k_maximum_shadow_casting_primitives = 512
};

/* ---------- globals */

c_rasterizer_primitive_list c_rasterizer_primitive_list::g_rasterizer_primitives_by_scene_type[NUMBER_OF_RENDER_SCENE_TYPES];

c_rasterizer_primitive_list::sort_function c_rasterizer_primitive_list::g_sort_func[] =
{
	NULL,
	sort_by_pass,
	sort_by_pass_shader,
	sort_by_pass_vertex,
	sort_by_pass_shader_vertex,
	sort_by_pass_vertex_shader,
	sort_by_pass_shader
};

word c_rasterizer_primitive_list::g_sort_orders_by_layer[k_number_of_render_layers] = { 0 };

/* ---------- code */

void c_rasterizer_primitive_list::initialize_for_game()
{
	g_rasterizer_primitives_by_scene_type[0].initialize(k_maximum_visible_primitives);
	g_rasterizer_primitives_by_scene_type[1].initialize(k_maximum_lit_primitives);
	g_rasterizer_primitives_by_scene_type[2].initialize(k_maximum_shadow_casting_primitives);
}

void c_rasterizer_primitive_list::initialize_for_map()
{
}

void c_rasterizer_primitive_list::dispose_from_map()
{
}

void c_rasterizer_primitive_list::dispose_from_game()
{
	g_rasterizer_primitives_by_scene_type[0].dispose();
	g_rasterizer_primitives_by_scene_type[1].dispose();
	g_rasterizer_primitives_by_scene_type[2].dispose();
}

void c_rasterizer_primitive_list::initialize(short maximum_primitive_count)
{
	m_maximum_primitive_count = maximum_primitive_count;
	m_primitive_count = 0;

	if (maximum_primitive_count > 0)
	{
		m_primitives = (s_rasterizer_primitive *)match_malloc(THIS_FILE, 113, m_maximum_primitive_count * sizeof(s_rasterizer_primitive));
		m_sorted_indices = (short *)match_malloc(THIS_FILE, 114, m_maximum_primitive_count * sizeof(short));
	}
	else
	{
		m_primitives = NULL;
		m_sorted_indices = NULL;
	}

	m_sort_order = 0;
}

void c_rasterizer_primitive_list::dispose()
{
	if (m_primitives)
	{
		match_free(THIS_FILE, 129, m_primitives);
		m_primitives = NULL;
	}

	if (m_sorted_indices)
	{
		match_free(THIS_FILE, 134, m_sorted_indices);
		m_sorted_indices = NULL;
	}
}

void c_rasterizer_primitive_list::sort_primitives(long layer)
{
	long i;

	match_assert(THIS_FILE, 142, layer>=0 && layer<NUMBEROF(g_sort_orders_by_layer));
	match_assert(THIS_FILE, 143, g_sort_orders_by_layer[layer]>0 && g_sort_orders_by_layer[layer]<NUMBEROF(g_sort_func));

	m_sort_order = layer;
	for (i = 0; i < m_maximum_primitive_count; i++)
	{
		m_sorted_indices[i] = (short)i;
	}
	qsort_2byte(m_sorted_indices, m_primitive_count, g_sort_func[g_sort_orders_by_layer[layer]], this);
	m_sort_order = 0;
}

bool c_rasterizer_primitive_list::sort_by_pass(short inA, short inB, void const *compare_data)
{
	bool result = false;
	c_rasterizer_primitive_list const *list = (c_rasterizer_primitive_list const *)compare_data;

	match_assert(THIS_FILE, 163, inA >= 0 && inA<list->m_primitive_count);
	match_assert(THIS_FILE, 164, inB >= 0 && inB<list->m_primitive_count);

	s_rasterizer_primitive const *primA = &list->m_primitives[inA];
	s_rasterizer_primitive const *primB = &list->m_primitives[inB];
	s_shader_definition const *shader_a = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, primA->shader_index);
	s_shader_postprocess_global_lighting_model const *light_modelA = TAG_BLOCK_GET_ELEMENT(&shader_a->postprocess_definition, primA->global_lighting_model_index, s_shader_postprocess_global_lighting_model const);
	s_shader_postprocess_layer const *shader_layer0 = TAG_BLOCK_GET_ELEMENT(&light_modelA->layers, list->m_sort_order, s_shader_postprocess_layer const);
	s_shader_definition const *shader_b = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, primB->shader_index);
	s_shader_postprocess_global_lighting_model const *light_modelB = TAG_BLOCK_GET_ELEMENT(&shader_b->postprocess_definition, primB->global_lighting_model_index, s_shader_postprocess_global_lighting_model const);
	s_shader_postprocess_layer const *shader_layer1 = TAG_BLOCK_GET_ELEMENT(&light_modelB->layers, list->m_sort_order, s_shader_postprocess_layer const);

	if (primA->pass_index >= shader_layer0->passes.count)
	{
		result = true;
	}
	else if (primB->pass_index >= shader_layer1->passes.count)
	{
		result = false;
	}
	else if (primA->pass_index == primB->pass_index)
	{
		s_shader_postprocess_pass const *pass_a = TAG_BLOCK_GET_ELEMENT(&shader_layer0->passes, primA->pass_index, s_shader_postprocess_pass const);
		s_shader_postprocess_pass const *pass_b = TAG_BLOCK_GET_ELEMENT(&shader_layer1->passes, primB->pass_index, s_shader_postprocess_pass const);

		result = pass_a->shader_pass.index > pass_b->shader_pass.index;
	}
	else
	{
		result = primA->pass_index > primB->pass_index;
	}

	return result;
}

bool c_rasterizer_primitive_list::sort_by_pass_shader(short inA, short inB, void const *compare_data)
{
	c_rasterizer_primitive_list const *list = (c_rasterizer_primitive_list const *)compare_data;

	match_assert(THIS_FILE, 203, inA >= 0 && inA<list->m_primitive_count);
	match_assert(THIS_FILE, 204, inB >= 0 && inB<list->m_primitive_count);

	return false;
}

bool c_rasterizer_primitive_list::sort_by_pass_vertex(short inA, short inB, void const *compare_data)
{
	c_rasterizer_primitive_list const *list = (c_rasterizer_primitive_list const *)compare_data;

	match_assert(THIS_FILE, 213, inA >= 0 && inA<list->m_primitive_count);
	match_assert(THIS_FILE, 214, inB >= 0 && inB<list->m_primitive_count);

	return false;
}

bool c_rasterizer_primitive_list::sort_by_pass_shader_vertex(short inA, short inB, void const *compare_data)
{
	c_rasterizer_primitive_list const *list = (c_rasterizer_primitive_list const *)compare_data;

	match_assert(THIS_FILE, 223, inA >= 0 && inA<list->m_primitive_count);
	match_assert(THIS_FILE, 224, inB >= 0 && inB<list->m_primitive_count);

	return false;
}

bool c_rasterizer_primitive_list::sort_by_pass_vertex_shader(short inA, short inB, void const *compare_data)
{
	c_rasterizer_primitive_list const *list = (c_rasterizer_primitive_list const *)compare_data;

	match_assert(THIS_FILE, 233, inA >= 0 && inA<list->m_primitive_count);
	match_assert(THIS_FILE, 234, inB >= 0 && inB<list->m_primitive_count);

	return false;
}

bool c_rasterizer_primitive_list::sort_by_pass_template(short inA, short inB, void const *compare_data)
{
	c_rasterizer_primitive_list const *list = (c_rasterizer_primitive_list const *)compare_data;

	match_assert(THIS_FILE, 243, inA >= 0 && inA<list->m_primitive_count);
	match_assert(THIS_FILE, 244, inB >= 0 && inB<list->m_primitive_count);

	return false;
}

bool c_rasterizer_primitive_list::add_primitive(long shader_index, long global_lighting_model_index, rasterizer_primitive_rasterize_function rasterize, long user_data, long pass_index)
{
	bool has_room;

	match_assert(THIS_FILE, 256, shader_index!=NONE);
	match_assert(THIS_FILE, 257, rasterize!=NULL);

	has_room = m_primitive_count < m_maximum_primitive_count;
	if (has_room)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
		s_shader_postprocess_global_lighting_model const *light_model = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, global_lighting_model_index, s_shader_postprocess_global_lighting_model const);
		s_rasterizer_primitive *primitive = &m_primitives[m_primitive_count];
		long layer_index;

		m_primitive_count++;
		primitive->shader_index = shader_index;
		primitive->global_lighting_model_index = (byte)global_lighting_model_index;
		primitive->rasterize = rasterize;
		primitive->user_data = user_data;
		primitive->pass_index = (byte)pass_index;
		primitive->layer_flags = 0;

		for (layer_index = 0; layer_index < k_number_of_render_layers; layer_index++)
		{
			s_shader_postprocess_layer const *layer = TAG_BLOCK_GET_ELEMENT(&light_model->layers, layer_index, s_shader_postprocess_layer const);
			bool has_pass = primitive->pass_index < layer->passes.count;

			SET_FLAG(primitive->layer_flags, layer_index, has_pass);
		}

		primitive->shader_name = tag_name_strip_path(tag_get_name(shader_index));
	}

	return has_room;
}

void c_rasterizer_primitive_list::render_primitives(long scene_type, long layer_index)
{
	if (g_sort_orders_by_layer[layer_index])
	{
		long i;

		sort_primitives(layer_index);
		for (i = 0; i < m_primitive_count; i++)
		{
			long primitive_index = m_sorted_indices[i];
			s_rasterizer_primitive const *primitive = &m_primitives[primitive_index];

			if (TEST_FLAG(primitive->layer_flags, layer_index))
			{
				render_primitive(scene_type, layer_index, primitive);
			}
			else
			{
				break;
			}
		}
	}
	else
	{
		long primitive_index;

		for (primitive_index = 0; primitive_index < m_primitive_count; primitive_index++)
		{
			if (TEST_FLAG(m_primitives[primitive_index].layer_flags, layer_index))
			{
				render_primitive(scene_type, layer_index, &m_primitives[primitive_index]);
			}
		}
	}
}

inline void c_rasterizer_primitive_list::render_primitive(long scene_type, long layer_index, s_rasterizer_primitive const *primitive)
{
#ifdef _XBOX
	D3DPERF_BeginEvent(D3DCOLOR_ARGB(0x80, 0x80, 0x80, 0x80), primitive->shader_name);
#endif
	primitive->rasterize(primitive->shader_index, scene_type, primitive->global_lighting_model_index, layer_index, primitive->pass_index, primitive->user_data);
#ifdef _XBOX
	D3DPERF_EndEvent();
#endif
}
