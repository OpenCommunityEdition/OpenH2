/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "decorators/decorator_definitions.h"
#ifdef TAG_BUILD
#include "cseries/runtime_platform.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#endif
#include "math/color_math.h"
#ifdef TAG_BUILD
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "shaders/shader_definitions.h"
#include "shell/shell.h"
#include "tag_files/tag_files.h"

#include <stdio.h>
#endif
#include "tag_files/tag_groups.h"
#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\decorators\\decorator_definitions.cpp"

static real const k_tint_interpolation_scale = 1.0f / 7.0f;

static real k_close_fade_start_distance = 2.0f * k_decorator_block_size / 3.0f;
static real k_medium_fade_start_distance = 4.0f * k_decorator_block_size / 3.0f;
static real k_far_fade_start_distance = 2.0f * k_decorator_block_size;
static real k_close_fade_end_distance = k_decorator_block_size;
static real k_medium_fade_end_distance = 2.0f * k_decorator_block_size;
static real k_far_fade_end_distance = 3.0f * k_decorator_block_size;

#ifdef TAG_BUILD

/* ---------- structures */

/* before the scales of the lighting */
struct c_decorator_set_definition_v1
{
	tag_block shaders;
	tag_block classes;
	tag_block models;
	tag_block raw_vertices;
	tag_block indices;
	tag_block cached_data;
	geometry_block_info block_info;
	triangle_buffer triangle_buffer;
};

/* ---------- prototypes */

static wchar_t *decorator_shader_reference_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
#endif

/* ---------- globals */

#ifdef TAG_BUILD

extern tag_reference_definition global_shader_reference;
extern tag_struct_definition global_geometry_block_info_struct;

TAG_BLOCK(decorator_shader_reference_block, c_decorator_set_definition::k_maximum_shader_count, sizeof(s_decorator_shader_reference), NULL, decorator_shader_reference_format, NULL)
{
	{ _field_tag_reference, "shader", &global_shader_reference },
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(decorator_type_enum, 6)
{
	"model",
	"floating decal",
	"projected decal",
	"screen facing quad",
	"axis rotating quad",
	"cross quad"
};

TAG_FLAGS(decorator_permutations_flags, 3)
{
	"align to normal",
	"only on ground",
	"upright"
};

TAG_ENUM(decorator_permutations_fade_distance_enum, 3)
{
	"close",
	"medium",
	"far"
};

TAG_BLOCK_CONSTRUCTED(static, decorator_permutations_block, "decorator_permutations_block", c_decorator_permutation_definition::k_maximum_count, sizeof(c_decorator_permutation_definition), c_decorator_permutation_definition::postprocess, c_decorator_permutation_definition::format, c_decorator_permutation_definition::construct, NULL)
{
	{ _field_string_id, "name" },
	{ _field_char_block_index, "shader", &decorator_shader_reference_block },
	FIELD_PAD(3),
	{ _field_byte_flags, "flags", &decorator_permutations_flags },
	{ _field_char_enum, "fade distance", &decorator_permutations_fade_distance_enum },
	{ _field_char_integer, "index" },
	{ _field_char_integer, "distribution weight" },
	{ _field_real_bounds, "scale" },
	{ _field_rgb_color, "tint 1" },
	{ _field_rgb_color, "tint 2" },
	{ _field_real, "base map tint percentage" },
	{ _field_real, "lightmap tint percentage" },
	{ _field_real, "wind scale" },
	FIELD_TERMINATOR
};

TAG_BLOCK_CONSTRUCTED(static, decorator_classes_block, "decorator_classes_block", c_decorator_class_definition::k_maximum_count, sizeof(c_decorator_class_definition), NULL, c_decorator_class_definition::format, c_decorator_class_definition::construct, NULL)
{
	{ _field_string_id, "name" },
	{ _field_char_enum, "type", &decorator_type_enum },
	FIELD_PAD(3),
	{ _field_real, "scale" },
	{ _field_block, "permutations", &decorator_permutations_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(decorator_models_block, c_decorator_model_definition::k_maximum_count, sizeof(c_decorator_model_definition), NULL, c_decorator_model_definition::format, NULL)
{
	{ _field_string_id, "model name*" },
	{ _field_short_integer, "index start*" },
	{ _field_short_integer, "index count*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(decorator_model_vertices_block, c_decorator_set_definition::k_maximum_model_vertices, sizeof(s_decorator_model_vertex), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	{ _field_real_vector3d, "normal*" },
	{ _field_real_vector3d, "tangent*" },
	{ _field_real_vector3d, "binormal*" },
	{ _field_real_point2d, "texcoord*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(decorator_model_indices_block, c_decorator_set_definition::k_maximum_model_indices, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(cached_data_block, 1, sizeof(c_decorator_set_definition::s_cached_data), NULL, NULL, NULL)
{
	{ _field_vertex_buffer, "vertex buffer*" },
	FIELD_TERMINATOR
};

static tag_field decorator_set_fields_v1[] =
{
	{ _field_block, "shaders", &decorator_shader_reference_block },
	{ _field_block, "classes", &decorator_classes_block },
	{ _field_block, "models*", &decorator_models_block },
	{ _field_block, "raw vertices*", &decorator_model_vertices_block },
	{ _field_block, "indices*", &decorator_model_indices_block },
	{ _field_block, "cached data", &cached_data_block },
	{ _field_struct, "geometry section info", &global_geometry_block_info_struct },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

static tag_field decorator_set_fields_v2[] =
{
	{ _field_block, "shaders", &decorator_shader_reference_block },
	{ _field_real, "lighting min scale#0.0 defaults to 0.4" },
	{ _field_real, "lighting max scale#0.0 defaults to 2.0" },
	{ _field_block, "classes", &decorator_classes_block },
	{ _field_block, "models*", &decorator_models_block },
	{ _field_block, "raw vertices*", &decorator_model_vertices_block },
	{ _field_block, "indices*", &decorator_model_indices_block },
	{ _field_block, "cached data", &cached_data_block },
	{ _field_struct, "geometry section info", &global_geometry_block_info_struct },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

static tag_field_set decorator_set_block_field_sets[] =
{
	TAG_FIELD_SET(decorator_set_fields_v1, 0, c_decorator_set_definition::convert_from_v1, sizeof(c_decorator_set_definition_v1)),
	TAG_FIELD_SET(decorator_set_fields_v2, 0, NULL, sizeof(c_decorator_set_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(decorator_set_block, "decorator_set", 1, decorator_set_block_field_sets, NULL, NULL, c_decorator_set_definition::delete_element, NULL);

TAG_GROUP_WITH_BLOCK(decorator_set, DECORATOR_SET_DEFINITION_TAG, 1, FLAG(_tag_group_can_be_reloaded_bit), NONE, c_decorator_set_definition::postprocess, decorator_set_block);

#endif

real c_decorator_permutation_definition::g_fade_start_distances[k_number_of_decorator_fade_distances] =
{
	k_close_fade_start_distance,
	k_medium_fade_start_distance,
	k_far_fade_start_distance
};

real c_decorator_permutation_definition::g_fade_end_distances[k_number_of_decorator_fade_distances] =
{
	k_close_fade_end_distance,
	k_medium_fade_end_distance,
	k_far_fade_end_distance
};

real c_decorator_permutation_definition::g_fade_multipliers[k_number_of_decorator_fade_distances] =
{
	1.0f / (k_close_fade_end_distance - k_close_fade_start_distance),
	1.0f / (k_medium_fade_end_distance - k_medium_fade_start_distance),
	1.0f / (k_far_fade_end_distance - k_far_fade_start_distance)
};

real c_decorator_permutation_definition::g_fade_offsets[k_number_of_decorator_fade_distances] =
{
	k_close_fade_end_distance / (k_close_fade_end_distance - k_close_fade_start_distance),
	k_medium_fade_end_distance / (k_medium_fade_end_distance - k_medium_fade_start_distance),
	k_far_fade_end_distance / (k_far_fade_end_distance - k_far_fade_start_distance)
};

/* ---------- code */

#ifdef TAG_BUILD

#endif

#ifdef TAG_BUILD

void c_decorator_set_definition::append_model_indices(word const *indices, long count)
{
	long first_index = m_indices.count;

	match_assert(THIS_FILE, 261, indices!=NULL);
	match_assert(THIS_FILE, 262, count>= 0);

	tag_block_resize(&m_indices, m_indices.count + count);
	if (count > 0)
	{
		word *new_indices = TAG_BLOCK_GET_ELEMENT(&m_indices, first_index, word);

		csmemcpy(new_indices, indices, count * sizeof(word));
	}
}

void c_decorator_set_definition::append_model_vertices(s_decorator_model_vertex const *vertices, long count)
{
	long first_vertex_index = m_raw_vertices.count;

	match_assert(THIS_FILE, 278, vertices!=NULL);
	match_assert(THIS_FILE, 279, count>= 0);

	tag_block_resize(&m_raw_vertices, m_raw_vertices.count + count);
	if (count > 0)
	{
		s_decorator_model_vertex *new_vertices = TAG_BLOCK_GET_ELEMENT(&m_raw_vertices, first_vertex_index, s_decorator_model_vertex);

		csmemcpy(new_vertices, vertices, count * sizeof(s_decorator_model_vertex));
	}
}

void c_decorator_set_definition::delete_model_geometry()
{
	tag_block_resize(&m_raw_vertices, 0);
	tag_block_resize(&m_indices, 0);
	rasterizer_index_buffer_delete(m_index_buffer);
	m_index_buffer = NONE;

	for (long model_index = 0; model_index < get_model_count(); model_index++)
	{
		c_decorator_model_definition &model = get_model(model_index);

		model.set_indices(0, 0);
	}
}

long c_decorator_set_definition::add_model(string_id name)
{
	long model_index = tag_block_add_element(&m_models);

	if (model_index != NONE)
	{
		c_decorator_model_definition &model = get_model(model_index);

		model.set_indices((word)m_indices.count, 0);
		model.set_name(name);
	}

	return model_index;
}

void c_decorator_set_definition::delete_model(long model_index)
{
	tag_block_delete_element(&m_models, model_index);
}

wchar_t *c_decorator_class_definition::format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(tag_index);

	match_assert(THIS_FILE, 337, decorator_set);

	c_decorator_class_definition const &decorator_class = decorator_set->get_class(element_index);

	csstrnzcpy(string, c_string_converter(string_id_get_string_const(decorator_class.m_name)).get_wide(), string_size);

	return string;
}

void c_decorator_class_definition::construct(void *element)
{
	c_decorator_class_definition *decorator_class = (c_decorator_class_definition *)element;

	decorator_class->m_scale = 1.0f;
}

wchar_t *c_decorator_permutation_definition::format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	c_decorator_permutation_definition const *permutation = TAG_BLOCK_GET_ELEMENT(block, element_index, c_decorator_permutation_definition);

	csstrnzcpy(string, c_string_converter(match_assert_return(THIS_FILE, 363, string_id_get_string_const(permutation->m_permutation_name))).get_wide(), string_size);

	return string;
}

bool c_decorator_permutation_definition::postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		c_decorator_permutation_definition *permutation = (c_decorator_permutation_definition *)element;

		if (realcmp(permutation->m_scale_min, 0.0f))
		{
			permutation->m_scale_min = 1.0f;
		}
		if (realcmp(permutation->m_scale_max, 0.0f))
		{
			permutation->m_scale_max = 1.0f;
		}
	}

	return true;
}

void c_decorator_permutation_definition::construct(void *element)
{
	c_decorator_permutation_definition *permutation = (c_decorator_permutation_definition *)element;

	permutation->m_flags = 0;
	permutation->m_fade_distance = _decorator_fade_distance_close;
	permutation->m_distribution_weight = 5;
	permutation->m_base_map_tint_percentage = 0.0f;
	permutation->m_lightmap_tint_percentage = 1.0f;
	permutation->m_scale_min = 0.8f;
	permutation->m_scale_max = 1.0f;
	permutation->m_tint_1 = NONE;
	permutation->m_tint_2 = NONE;
}

wchar_t *c_decorator_model_definition::format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	c_decorator_model_definition const *model = TAG_BLOCK_GET_ELEMENT(block, element_index, c_decorator_model_definition);

	csnzprintf(string, string_size, string_size - 1, L"%d: %s", element_index, c_string_converter(string_id_get_string_const(model->m_name)).get_wide());

	return string;
}

static wchar_t *decorator_shader_reference_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_decorator_shader_reference const *reference = TAG_BLOCK_GET_ELEMENT(block, element_index, s_decorator_shader_reference);

	if (reference->shader.name != NULL)
	{
		wcsncpy_s(string, string_size, c_string_converter(tag_name_strip_path(reference->shader.name)).get_wide(), string_size - 1);
	}

	return string;
}

bool c_decorator_set_definition::convert_from_v1(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	c_decorator_set_definition_v1 *old_definition = (c_decorator_set_definition_v1 *)old_elements;
	c_decorator_set_definition *new_definition = (c_decorator_set_definition *)new_elements;

	tag_block_move(&new_definition->m_shaders, &old_definition->shaders);
	tag_block_move(&new_definition->m_classes, &old_definition->classes);
	tag_block_move(&new_definition->m_models, &old_definition->models);
	tag_block_move(&new_definition->m_indices, &old_definition->indices);
	tag_block_move(&new_definition->m_raw_vertices, &old_definition->raw_vertices);
	tag_block_move(&new_definition->m_cached_data, &old_definition->cached_data);
	new_definition->m_geometry_block_info = old_definition->block_info;
	new_definition->m_triangle_buffer = old_definition->triangle_buffer;
	old_definition->triangle_buffer.hardware_format = NULL;

	return true;
}

#endif

bool c_decorator_set_definition::loaded_in_cache() const
{
	return geometry_cache_block_load((geometry_block_info *)&m_geometry_block_info);
}

c_decorator_set_definition::s_cached_data *c_decorator_set_definition::get_cached_data() const
{
	return TAG_BLOCK_GET_ELEMENT(&m_cached_data, 0, s_cached_data);
}

void c_decorator_permutation_definition::apply_tinting(s_decorator_placement const &placement, real_rgb_color &lightmap_color, real_rgb_color &tint_color) const
{
	pixel32_to_real_rgb_color(placement.lightmap_color, &lightmap_color);
	pixel32_to_real_rgb_color(placement.tint_color, &tint_color);
	apply_tinting(lightmap_color, tint_color, placement.tint_interpolation);
}

void c_decorator_permutation_definition::apply_tinting(real_rgb_color &lightmap_color, real_rgb_color &tint_color, int tint_interpolation) const
{
	real_rgb_color tint_min;
	real_rgb_color tint_max;
	real_rgb_color random_tint;
	real interpolation = (real)tint_interpolation * k_tint_interpolation_scale;
	real base_map_tint_percentage = PIN(m_base_map_tint_percentage, 0.0f, 1.0f);
	real lightmap_tint_percentage = PIN(m_lightmap_tint_percentage, 0.0f, 1.0f);

	pixel32_to_real_rgb_color(m_tint_1, &tint_min);
	pixel32_to_real_rgb_color(m_tint_2, &tint_max);

	random_tint.red = (1.0f - interpolation) * tint_min.red + interpolation * tint_max.red;
	random_tint.green = (1.0f - interpolation) * tint_min.green + interpolation * tint_max.green;
	random_tint.blue = (1.0f - interpolation) * tint_min.blue + interpolation * tint_max.blue;

	tint_color.red = (base_map_tint_percentage * tint_color.red + (1.0f - base_map_tint_percentage)) * random_tint.red;
	tint_color.green = (base_map_tint_percentage * tint_color.green + (1.0f - base_map_tint_percentage)) * random_tint.green;
	tint_color.blue = (base_map_tint_percentage * tint_color.blue + (1.0f - base_map_tint_percentage)) * random_tint.blue;

	lightmap_color.red = lightmap_color.red * lightmap_tint_percentage + (1.0f - lightmap_tint_percentage) * 0.5f;
	lightmap_color.green = lightmap_color.green * lightmap_tint_percentage + (1.0f - lightmap_tint_percentage) * 0.5f;
	lightmap_color.blue = lightmap_color.blue * lightmap_tint_percentage + (1.0f - lightmap_tint_percentage) * 0.5f;
}

#ifdef TAG_BUILD

bool c_decorator_set_definition::postprocess(long tag_index, bool for_editing)
{
	c_decorator_set_definition *decorator_set = get_writable(tag_index);

	match_assert(THIS_FILE, 112, decorator_set);

	if (!for_editing)
	{
		geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();
		long declaration_index = get_runtime_platform_type() == _runtime_platform_xbox ?
			_rasterizer_vertex_declaration_decorator_model_compressed : _rasterizer_vertex_declaration_decorator_model;
		rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(declaration_index);

		tag_block_resize(&decorator_set->m_cached_data, 0);
		tag_block_resize(&decorator_set->m_cached_data, 1);

		s_cached_data *cached_data = decorator_set->get_cached_data();

		geometry_block_info_initialize(&decorator_set->m_geometry_block_info);

		if (realcmp(decorator_set->m_accuracy_min, 0.0f))
		{
			decorator_set->m_accuracy_min = 0.4f;
		}
		if (realcmp(decorator_set->m_accuracy_multiplier, 0.0f))
		{
			decorator_set->m_accuracy_multiplier = 2.0f;
		}
		/* the tag has the maximum, the game the inverse of the range */
		decorator_set->m_accuracy_multiplier = 1.0f / MAX(decorator_set->m_accuracy_multiplier - decorator_set->m_accuracy_min, 0.001f);

		if (decorator_set->m_raw_vertices.count > 0 &&
			(vertex_buffer_interface->geometry_is_prebuilt == NULL || !vertex_buffer_interface->geometry_is_prebuilt()))
		{
			if (vertex_buffer_interface->vertex_buffer_new(&cached_data->vertex_buffer, declaration, decorator_set->m_raw_vertices.count, 0, 0, NULL, 0, 0, tag_index))
			{
				void *data = NULL;
				long buffer_size = 0;
				s_decorator_model_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&decorator_set->m_raw_vertices, 0, s_decorator_model_vertex);

				if (vertex_buffer_interface->vertex_buffer_lock(&cached_data->vertex_buffer, 0, decorator_set->m_raw_vertices.count, &data, &buffer_size))
				{
					for (long vertex_index = 0; vertex_index < decorator_set->m_raw_vertices.count; vertex_index++, vertex++)
					{
						for (unsigned long register_index = 0; register_index < MAXIMUM_REGISTER_MAPPINGS_PER_VERTEX_DECLARATION; register_index++)
						{
							rasterizer_vertex_register_mapping const *register_mapping = &declaration->register_mappings[register_index];

							if (register_mapping->attribute >= 0)
							{
								switch (register_mapping->attribute)
								{
								case _rasterizer_vertex_attribute_position:
									rasterizer_vertex_write_real_point3d(register_mapping, &vertex->position, &data);
									break;
								case _rasterizer_vertex_attribute_texcoord:
									rasterizer_vertex_write_real_point2d(register_mapping, &vertex->texcoord, &data);
									break;
								case _rasterizer_vertex_attribute_normal:
									rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->normal, &data);
									break;
								case _rasterizer_vertex_attribute_binormal:
									rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->binormal, &data);
									break;
								case _rasterizer_vertex_attribute_tangent:
									rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->tangent, &data);
									break;
								default:
									match_unreachable(THIS_FILE, 174);
									break;
								}
							}
							else if (register_mapping->attribute == _rasterizer_vertex_attribute_skip_bytes)
							{
								match_assert(THIS_FILE, 179, register_mapping->format>0);
								csmemset(data, 0, register_mapping->format);
								data = (byte *)data + register_mapping->format;
							}
							else if (register_mapping->attribute == _rasterizer_vertex_attribute_terminator)
							{
								break;
							}
						}
					}

					vertex_buffer_interface->vertex_buffer_unlock(&cached_data->vertex_buffer);
				}
			}
		}

		geometry_section_build_block_info(tag_index, &decorator_set->m_cached_data, &decorator_set->m_geometry_block_info);
		geometry_section_prepare_for_cache(tag_index, decorator_set, sizeof(c_decorator_set_definition), &decorator_set->m_cached_data, &decorator_set->m_geometry_block_info, _tag_file_cache_invalid, NULL);
		decorator_set->m_geometry_block_info.flags.set(_geometry_block_is_not_section_bit, true);

		if (!is_dedicated_server() && shell_application_type() != _shell_application_tool)
		{
			decorator_set->create_index_buffer();
		}
		else
		{
			decorator_set->m_index_buffer = NONE;
		}
	}
	else
	{
		if (decorator_set->m_cached_data.count > 0)
		{
			s_cached_data *cached_data = decorator_set->get_cached_data();

			cached_data->vertex_buffer.hardware_format = NULL;
		}
		decorator_set->m_triangle_buffer.hardware_format = NULL;
		decorator_set->m_index_buffer = NONE;
	}

	return true;
}

void c_decorator_set_definition::create_index_buffer()
{
	if (m_indices.count > 0)
	{
		void const *indices = tag_block_get_address(&m_indices);

		if (indices)
		{
			rasterizer_index_buffer_new(get_index_count(), indices, &m_index_buffer);
		}
	}
}

void c_decorator_set_definition::delete_element(tag_block *block, long element_index)
{
	c_decorator_set_definition *decorator_set = TAG_BLOCK_GET_ELEMENT(block, element_index, c_decorator_set_definition);

	geometry_cache_block_delete(&decorator_set->m_geometry_block_info);

	if (decorator_set->m_cached_data.count > 0)
	{
		geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();
		s_cached_data *cached_data = decorator_set->get_cached_data();

		vertex_buffer_interface->vertex_buffer_delete(&cached_data->vertex_buffer);
		cached_data->vertex_buffer.hardware_format = NULL;
	}

	if (!is_dedicated_server() && shell_application_type() != _shell_application_tool)
	{
		decorator_set->delete_index_buffer();
	}
	decorator_set->m_triangle_buffer.hardware_format = NULL;
}

void c_decorator_set_definition::delete_index_buffer()
{
	if (m_index_buffer != NONE && m_index_buffer != 0)
	{
		rasterizer_index_buffer_delete(m_index_buffer);
		m_index_buffer = NONE;
	}
}

#endif
