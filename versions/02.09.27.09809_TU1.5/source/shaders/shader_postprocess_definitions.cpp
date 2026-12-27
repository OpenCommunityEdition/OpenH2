/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/particle_definition_interface.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\shaders\\shader_postprocess_definitions.cpp"

enum
{
	_shader_extern_shader_flag = FLAG(_shader_extern_dependency_shader),
	_shader_extern_object_flag = FLAG(_shader_extern_dependency_object),
	_shader_extern_light_flag = FLAG(_shader_extern_dependency_light),
	_shader_extern_object_lighting_flag = FLAG(_shader_extern_dependency_object_lighting),
	_shader_extern_view_flag = FLAG(_shader_extern_dependency_view)
};

/* ---------- types */

struct s_shader_extern_definition
{
	byte global_extern_index;
	byte parameter_type;
	char remapped_extern_index;
	long dynamic;
	byte dependency_flags;
	bool vector;
};

/* ---------- globals */

/* Every extern a shader pass can name, in the order of its list. */
static s_shader_extern_definition const g_extern_remapping[] =
{
	{ 0, _shader_extern_type_value, NONE, 0, 0, false },
	{ 1, _shader_extern_type_color, 0, 0, _shader_extern_view_flag, true },
	{ 2, _shader_extern_type_color, 1, 0, _shader_extern_view_flag, true },
	{ 3, _shader_extern_type_color, 2, 0, _shader_extern_view_flag, true },
	{ 4, _shader_extern_type_color, 3, 1, _shader_extern_object_flag, false },
	{ 5, _shader_extern_type_color, 4, 1, _shader_extern_object_flag, false },
	{ 6, _shader_extern_type_value, 0, 1, _shader_extern_object_flag, false },
	{ 7, _shader_extern_type_color, 5, 0, _shader_extern_light_flag, false },
	{ 8, _shader_extern_type_color, 6, 0, _shader_extern_light_flag, false },
	{ 9, _shader_extern_type_color, 7, 0, _shader_extern_light_flag, true },
	{ 10, _shader_extern_type_color, 8, 0, _shader_extern_light_flag, true },
	{ 11, _shader_extern_type_color, 9, 0, _shader_extern_light_flag, true },
	{ 12, _shader_extern_type_color, 10, 1, _shader_extern_light_flag, true },
	{ 13, _shader_extern_type_color, 11, 1, _shader_extern_light_flag, true },
	{ 14, _shader_extern_type_color, 12, 1, _shader_extern_light_flag, true },
	{ 15, _shader_extern_type_value, 1, 1, _shader_extern_light_flag, false },
	{ 16, _shader_extern_type_color, 13, 1, _shader_extern_light_flag, false },
	{ 17, _shader_extern_type_value, 2, 1, _shader_extern_object_lighting_flag, false },
	{ 18, _shader_extern_type_color, 14, 1, _shader_extern_object_lighting_flag, true },
	{ 19, _shader_extern_type_color, 15, 1, _shader_extern_object_lighting_flag, false },
	{ 20, _shader_extern_type_color, 16, 1, _shader_extern_object_lighting_flag, true },
	{ 21, _shader_extern_type_color, 17, 1, _shader_extern_object_lighting_flag, false },
	{ 22, _shader_extern_type_color, 18, 0, _shader_extern_view_flag, false },
	{ 23, _shader_extern_type_value, 10, 0, _shader_extern_view_flag, false },
	{ 24, _shader_extern_type_color, 19, 0, _shader_extern_view_flag, false },
	{ 25, _shader_extern_type_value, 3, 0, _shader_extern_view_flag, false },
	{ 26, _shader_extern_type_value, 4, 0, _shader_extern_view_flag, false },
	{ 27, _shader_extern_type_value, 5, 1, _shader_extern_view_flag, false },
	{ 28, _shader_extern_type_value, 6, 1, _shader_extern_view_flag, false },
	{ 29, _shader_extern_type_color, 20, 1, _shader_extern_view_flag, false },
	{ 30, _shader_extern_type_value, 7, 1, _shader_extern_view_flag, false },
	{ 31, _shader_extern_type_value, 8, 1, _shader_extern_object_flag, false },
	{ 32, _shader_extern_type_value, 9, 1, _shader_extern_object_flag, false },
	{ 33, _shader_extern_type_switch, 0, 0, _shader_extern_light_flag, false },
	{ 34, _shader_extern_type_switch, 1, 0, _shader_extern_light_flag, false },
	{ 35, _shader_extern_type_switch, 2, 0, _shader_extern_light_flag, false },
	{ 36, _shader_extern_type_switch, 3, 0, _shader_extern_light_flag, false },
	{ 37, _shader_extern_type_switch, 4, 0, _shader_extern_shader_flag, false },
	{ 38, _shader_extern_type_value, 11, 0, 0, false },
	{ 39, _shader_extern_type_value, 12, 0, 0, false },
	{ 40, _shader_extern_type_value, 13, 0, 0, false },
	{ 41, _shader_extern_type_value, 14, 0, 0, false },
	{ 42, _shader_extern_type_value, 15, 0, 0, false },
	{ 43, _shader_extern_type_value, 16, 1, _shader_extern_object_flag | _shader_extern_light_flag, false },
	{ 44, _shader_extern_type_value, 17, 0, _shader_extern_light_flag, false },
	{ 45, _shader_extern_type_value, 18, 0, _shader_extern_view_flag, false },
	{ 46, _shader_extern_type_value, 19, 0, _shader_extern_view_flag, false },
	{ 47, _shader_extern_type_value, 20, 0, _shader_extern_view_flag, false },
	{ 48, _shader_extern_type_color, 21, 1, _shader_extern_object_flag, false },
	{ 49, _shader_extern_type_color, 22, 1, _shader_extern_object_flag, false },
	{ 50, _shader_extern_type_color, 23, 1, _shader_extern_shader_flag | _shader_extern_object_lighting_flag, false },
	{ 51, _shader_extern_type_switch, 5, 0, _shader_extern_shader_flag, false },
	{ 52, _shader_extern_type_color, 24, 1, _shader_extern_shader_flag | _shader_extern_object_lighting_flag, false },
	{ 53, _shader_extern_type_value, 21, 0, _shader_extern_shader_flag, false },
	{ 54, _shader_extern_type_value, 22, 0, _shader_extern_object_lighting_flag, false },
	{ 55, _shader_extern_type_value, 23, 1, _shader_extern_object_lighting_flag, false },
	{ 56, _shader_extern_type_value, 24, 0, _shader_extern_view_flag, false },
	{ 57, _shader_extern_type_color, 25, 0, _shader_extern_view_flag, false },
	{ 58, _shader_extern_type_color, 26, 0, _shader_extern_view_flag, false },
	{ 59, _shader_extern_type_value, 25, 0, _shader_extern_view_flag, false },
	{ 60, _shader_extern_type_value, 26, 0, _shader_extern_view_flag, false },
	{ 61, _shader_extern_type_value, 27, 0, _shader_extern_view_flag, false },
	{ 62, _shader_extern_type_value, 28, 0, _shader_extern_view_flag, false },
	{ 63, _shader_extern_type_color, 27, 0, _shader_extern_view_flag, false },
	{ 64, _shader_extern_type_color, 28, 0, _shader_extern_view_flag, false },
	{ 65, _shader_extern_type_value, 29, 0, _shader_extern_view_flag, false },
	{ 66, _shader_extern_type_value, 30, 0, _shader_extern_view_flag, false },
	{ 67, _shader_extern_type_value, 31, 0, _shader_extern_view_flag, false },
	{ 68, _shader_extern_type_value, 32, 0, _shader_extern_view_flag, false },
	{ 69, _shader_extern_type_color, 29, 0, _shader_extern_view_flag, false },
	{ 70, _shader_extern_type_color, 30, 0, _shader_extern_view_flag, false },
	{ 71, _shader_extern_type_value, 33, 0, _shader_extern_view_flag, false },
	{ 72, _shader_extern_type_color, 31, 0, _shader_extern_view_flag, false },
	{ 73, _shader_extern_type_color, 32, 0, _shader_extern_view_flag, false },
	{ 74, _shader_extern_type_value, 34, 0, _shader_extern_view_flag, false },
	{ 75, _shader_extern_type_value, 35, 0, _shader_extern_view_flag, false },
	{ 76, _shader_extern_type_value, 36, 0, _shader_extern_view_flag, false },
	{ 77, _shader_extern_type_color, 33, 1, _shader_extern_light_flag, false },
	{ 78, _shader_extern_type_color, 34, 1, _shader_extern_light_flag, false },
	{ 79, _shader_extern_type_color, 35, 1, _shader_extern_shader_flag | _shader_extern_object_lighting_flag, false },
	{ 80, _shader_extern_type_switch, 6, 0, _shader_extern_light_flag, false },
	{ 81, _shader_extern_type_switch, 7, 0, _shader_extern_light_flag, false },
	{ 82, _shader_extern_type_value, 37, 1, _shader_extern_object_flag, false },
	{ 83, _shader_extern_type_value, 38, 1, _shader_extern_object_flag, false },
	{ 84, _shader_extern_type_color, 36, 1, _shader_extern_light_flag, false },
	{ 85, _shader_extern_type_color, 37, 1, _shader_extern_light_flag, false },
	{ 86, _shader_extern_type_color, 38, 1, _shader_extern_light_flag, false },
	{ 87, _shader_extern_type_color, 39, 1, _shader_extern_light_flag, false },
	{ 88, _shader_extern_type_color, 40, 1, _shader_extern_object_flag, false },
	{ 89, _shader_extern_type_color, 41, 1, _shader_extern_view_flag, true },
	{ 90, _shader_extern_type_value, 39, 1, _shader_extern_view_flag, false },
	{ 91, _shader_extern_type_value, 40, 1, _shader_extern_light_flag, false },
	{ 92, _shader_extern_type_value, 41, 1, _shader_extern_light_flag, false },
	{ 93, _shader_extern_type_value, 42, 1, _shader_extern_light_flag, false },
};

unsigned long k_object_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
unsigned long k_light_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
unsigned long k_object_lighting_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
unsigned long k_view_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
unsigned long k_shader_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
unsigned long k_vector_colors[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
unsigned long k_object_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
unsigned long k_light_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
unsigned long k_object_lighting_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
unsigned long k_view_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
unsigned long k_shader_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
unsigned long k_object_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
unsigned long k_light_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
unsigned long k_object_lighting_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
unsigned long k_view_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
unsigned long k_shader_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];

/* ---------- public code */

void shader_initialize_for_game(void)
{
	unsigned long *bitset_lookup[k_shader_extern_type_count][k_shader_extern_dependency_count] =
	{
		{ NULL, NULL, NULL, NULL, NULL },
		{ k_shader_value_externs, k_object_value_externs, k_light_value_externs, k_object_lighting_value_externs, k_view_value_externs },
		{ k_shader_color_externs, k_object_color_externs, k_light_color_externs, k_object_lighting_color_externs, k_view_color_externs },
		{ k_shader_switch_externs, k_object_switch_externs, k_light_switch_externs, k_object_lighting_switch_externs, k_view_switch_externs }
	};

	csmemset(k_object_color_externs, 0, sizeof(k_object_color_externs));
	csmemset(k_light_color_externs, 0, sizeof(k_light_color_externs));
	csmemset(k_object_lighting_color_externs, 0, sizeof(k_object_lighting_color_externs));
	csmemset(k_view_color_externs, 0, sizeof(k_view_color_externs));
	csmemset(k_shader_color_externs, 0, sizeof(k_shader_color_externs));
	csmemset(k_vector_colors, 0, sizeof(k_vector_colors));
	csmemset(k_object_value_externs, 0, sizeof(k_object_value_externs));
	csmemset(k_light_value_externs, 0, sizeof(k_light_value_externs));
	csmemset(k_object_lighting_value_externs, 0, sizeof(k_object_lighting_value_externs));
	csmemset(k_view_value_externs, 0, sizeof(k_view_value_externs));
	csmemset(k_shader_value_externs, 0, sizeof(k_shader_value_externs));
	csmemset(k_object_switch_externs, 0, sizeof(k_object_switch_externs));
	csmemset(k_light_switch_externs, 0, sizeof(k_light_switch_externs));
	csmemset(k_object_lighting_switch_externs, 0, sizeof(k_object_lighting_switch_externs));
	csmemset(k_view_switch_externs, 0, sizeof(k_view_switch_externs));
	csmemset(k_shader_switch_externs, 0, sizeof(k_shader_switch_externs));

	for (long extern_index = 0; extern_index < NUMBEROF(g_extern_remapping); extern_index++)
	{
		s_shader_extern_definition const *remapping = &g_extern_remapping[extern_index];

		for (long extern_dependancy_index = 0; extern_dependancy_index < k_shader_extern_dependency_count; extern_dependancy_index++)
		{
			if (TEST_FLAG(remapping->dependency_flags, extern_dependancy_index))
			{
				BIT_VECTOR_SET_FLAG(bitset_lookup[remapping->parameter_type][extern_dependancy_index], remapping->remapped_extern_index, true);
			}
		}

		if (remapping->vector && remapping->parameter_type == _shader_extern_type_color)
		{
			BIT_VECTOR_SET_FLAG(k_vector_colors, remapping->remapped_extern_index, true);
		}
	}
}

s_shader_postprocess_definition_new const *shader_postprocess_definition_get(long definition_index)
{
	s_shader_postprocess_definition_new const *postprocess = NULL;

	switch (tag_get_group_tag(definition_index))
	{
	case SHADER_DEFINITION_TAG:
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, definition_index);

		postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);
		break;
	}
	case PARTICLE_DEFINITION_TAG:
	case PARTICLE_MODEL_DEFINITION_TAG:
	{
		c_particle_definition_interface const *particle_def = c_particle_definition_interface::get(definition_index);

		postprocess = particle_def->get_postprocess_definition();
		break;
	}
	default:
		match_unreachable(THIS_FILE, 297);
	}

	return postprocess;
}
