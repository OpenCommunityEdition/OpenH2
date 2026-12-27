#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cache/cache_files.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_group_tags.h"

#include "cseries/system_headers.h"

#include "architect/h2alang/h2alang.h"

#include <float.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\geometry\\geometry_definitions_new.cpp"

/* ---------- public code */

long geometry_classification_get_max_nodes_per_vertex(long classification)
{
	long max_nodes_per_vertex = NONE;

	switch (classification)
	{
	case _geometry_classification_world:
		max_nodes_per_vertex = 0;
		break;

	case _geometry_classification_rigid:
	case _geometry_classification_rigid_boned:
		max_nodes_per_vertex = 1;
		break;

	case _geometry_classification_skinned:
		max_nodes_per_vertex = MAXIMUM_NODES_PER_GEOMETRY_VERTEX;
		break;

	default:
		match_unreachable(THIS_FILE, 2388);
		break;
	}

	return max_nodes_per_vertex;
}

bool geometry_classification_is_software_skinned(long classification)
{
	bool result = false;

	switch (classification)
	{
	case _geometry_classification_world:
	case _geometry_classification_rigid:
	case _geometry_classification_rigid_boned:
		result = false;
		break;

	case _geometry_classification_skinned:
		result = true;
		break;

	default:
		match_unreachable(THIS_FILE, 2410);
		break;
	}

	return result;
}

bool geometry_classification_is_hardware_skinned(long classification)
{
	return !geometry_classification_is_software_skinned(classification);
}

bool geometry_part_type_is_opaque(long part_type)
{
	bool result = false;

	switch (part_type)
	{
	case _geometry_part_type_opaque_shadow_only:
	case _geometry_part_type_opaque_shadow_casting:
	case _geometry_part_type_opaque_non_shadowing:
		result = true;
		break;

	case _geometry_part_type_transparent:
	case _geometry_part_type_lightmap_only:
		result = false;
		break;

	default:
		result = true;
		break;
	}

	return result;
}

bool geometry_part_type_is_shadow_casting(long part_type)
{
	bool result = false;

	switch (part_type)
	{
	case _geometry_part_type_opaque_shadow_only:
	case _geometry_part_type_opaque_shadow_casting:
		result = true;
		break;

	case _geometry_part_type_opaque_non_shadowing:
	case _geometry_part_type_transparent:
	case _geometry_part_type_lightmap_only:
		result = false;
		break;

	default:
		match_unreachable(THIS_FILE, 2464);
		break;
	}

	return result;
}

bool geometry_part_type_is_shadow_only(long part_type)
{
	bool result = false;

	switch (part_type)
	{
	case _geometry_part_type_opaque_shadow_only:
		result = true;
		break;

	case _geometry_part_type_opaque_shadow_casting:
	case _geometry_part_type_opaque_non_shadowing:
	case _geometry_part_type_transparent:
	case _geometry_part_type_lightmap_only:
		result = false;
		break;

	default:
		match_unreachable(THIS_FILE, 2487);
		break;
	}

	return result;
}

bool geometry_part_type_is_renderable(long part_type)
{
	return part_type != _geometry_part_type_not_drawn && part_type != _geometry_part_type_lightmap_only;
}

bool geometry_part_type_is_transparent(long part_type)
{
	return !geometry_part_type_is_opaque(part_type);
}

geometry_material_property const *geometry_material_get_property_by_type(geometry_material const *material, word property_type)
{
	geometry_material_property const *result = NULL;

	if (material)
	{
		for (long property_index = 0; property_index < material->properties.count; property_index++)
		{
			geometry_material_property const *property = TAG_BLOCK_GET_ELEMENT(&material->properties, property_index, geometry_material_property);

			if (property->type == property_type)
			{
				result = property;
				break;
			}
		}
	}

	return result;
}

bool geometry_section_has_subpart_mopp(geometry_section *geometry_section)
{
	match_assert(THIS_FILE, 2840, geometry_section);

	return geometry_section->mopp_reorder_table.count > 0;
}

bool geometry_section_has_part_mopp(geometry_section *geometry_section)
{
	match_assert(THIS_FILE, 2847, geometry_section);

	return geometry_section->mopp_reorder_table.count > 2 * geometry_section->subparts.count;
}

word *geometry_section_get_mopp_subpart_order_element(geometry_section *geometry_section, short reorder_element_index)
{
	match_assert(THIS_FILE, 2855, reorder_element_index>=0 && reorder_element_index<geometry_section->subparts.count);

	return TAG_BLOCK_GET_ELEMENT(&geometry_section->mopp_reorder_table, reorder_element_index, word);
}

word *geometry_section_get_mopp_subpart_reorder_element(geometry_section *geometry_section, short reorder_element_index)
{
	match_assert(THIS_FILE, 2863, reorder_element_index>=0 && reorder_element_index<geometry_section->subparts.count);

	return TAG_BLOCK_GET_ELEMENT(&geometry_section->mopp_reorder_table, reorder_element_index + geometry_section->subparts.count, word);
}

word *geometry_section_get_mopp_part_order_element(geometry_section *geometry_section, short reorder_element_index)
{
	match_assert(THIS_FILE, 2871, reorder_element_index>=0 && reorder_element_index<geometry_section->parts.count);

	return TAG_BLOCK_GET_ELEMENT(&geometry_section->mopp_reorder_table, reorder_element_index + 2 * geometry_section->subparts.count, word);
}

word *geometry_section_get_mopp_part_reorder_element(geometry_section *geometry_section, short reorder_element_index)
{
	match_assert(THIS_FILE, 2880, reorder_element_index>=0 && reorder_element_index<geometry_section->parts.count);

	return TAG_BLOCK_GET_ELEMENT(&geometry_section->mopp_reorder_table, reorder_element_index + 2 * geometry_section->subparts.count + geometry_section->parts.count, word);
}

extern long g_vertex_shader_platform;

long geometry_material_get_diffuse_map_index(geometry_material const *material)
{
	long bitmap_group_index = NONE;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 2515, shader_postprocess);

		bitmap_group_index = match_assert_return(THIS_FILE, 2516, shader_postprocess->get_bitmap_property(_shader_bitmap_property_diffuse_map))->bitmap_index;

		if (bitmap_group_index != NONE)
		{
			bitmap_group_index = match_assert_return(THIS_FILE, 2520, shader_postprocess->get_bitmap(bitmap_group_index))->bitmap_group_index;
		}
	}

	return bitmap_group_index;
}

long geometry_material_get_lightmap_alphatest_map_index(geometry_material const *material)
{
	long bitmap_group_index = NONE;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 2537, shader_postprocess);

		bitmap_group_index = match_assert_return(THIS_FILE, 2538, shader_postprocess->get_bitmap_property(_shader_bitmap_property_lightmap_alphatest_map))->bitmap_index;

		if (bitmap_group_index != NONE)
		{
			bitmap_group_index = match_assert_return(THIS_FILE, 2542, shader_postprocess->get_bitmap(bitmap_group_index))->bitmap_group_index;
		}
	}

	return bitmap_group_index;
}

long geometry_material_get_lightmap_translucent_map_index(geometry_material const *material)
{
	long bitmap_group_index = NONE;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 2559, shader_postprocess);

		bitmap_group_index = match_assert_return(THIS_FILE, 2560, shader_postprocess->get_bitmap_property(_shader_bitmap_property_lightmap_translucent_map))->bitmap_index;

		if (bitmap_group_index != NONE)
		{
			bitmap_group_index = match_assert_return(THIS_FILE, 2564, shader_postprocess->get_bitmap(bitmap_group_index))->bitmap_group_index;
		}
	}

	return bitmap_group_index;
}

void geometry_material_get_lightmap_translucent_color(geometry_material const *material, real_rgb_color *color)
{
	color->red = color->green = color->blue = 1.0f;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 2582, shader_postprocess);

		*color = match_assert_return(THIS_FILE, 2583, shader_postprocess->get_color_property(_shader_color_property_lightmap_translucent_color))->color;
	}
}

real geometry_material_get_lightmap_translucent_alpha(geometry_material const *material)
{
	real translucent_alpha = 1.0f;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 2599, shader_postprocess);

		translucent_alpha = match_assert_return(THIS_FILE, 2600, shader_postprocess->get_value_property(_shader_value_property_lightmap_translucent_alpha))->value;
	}

	return translucent_alpha;
}

long geometry_material_get_lightmap_emissive_map_index(geometry_material const *material)
{
	long bitmap_group_index = NONE;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 2616, shader_postprocess);

		bitmap_group_index = match_assert_return(THIS_FILE, 2617, shader_postprocess->get_bitmap_property(_shader_bitmap_property_lightmap_emissive_map))->bitmap_index;

		if (bitmap_group_index != NONE)
		{
			bitmap_group_index = match_assert_return(THIS_FILE, 2621, shader_postprocess->get_bitmap(bitmap_group_index))->bitmap_group_index;
		}
	}

	return bitmap_group_index;
}

void geometry_material_get_lightmap_emissive_color(geometry_material const *material, real_rgb_color *color)
{
	match_assert(THIS_FILE, 2632, color);

	*color = global_real_argb_white->rgb;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 2641, shader_postprocess);

		*color = match_assert_return(THIS_FILE, 2642, shader_postprocess->get_color_property(_shader_color_property_lightmap_emissive_color))->color;
	}
}

real geometry_material_get_lightmap_emissive_power(geometry_material const *material)
{
	real emissive_power = 0.0f;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 2658, shader_postprocess);

		emissive_power = match_assert_return(THIS_FILE, 2659, shader_postprocess->get_value_property(_shader_value_property_lightmap_emissive_power))->value;
	}

	if (material)
	{
		geometry_material_property const *property = geometry_material_get_property_by_type(material, _geometry_material_property_lightmap_power);

		if (property)
		{
			emissive_power *= property->real_value;
		}
	}

	return emissive_power;
}

real geometry_material_get_lightmap_resolution_scale(geometry_material const *material)
{
	real resolution_scale = 1.0f;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 2686, shader_postprocess);

		real shader_resolution_scale = shader_postprocess->get_value_property(_shader_value_property_lightmap_resolution_scale)->value;

		if (shader_resolution_scale != 0.0f)
		{
			resolution_scale *= shader_resolution_scale;
		}
	}

	if (material)
	{
		geometry_material_property const *property = geometry_material_get_property_by_type(material, _geometry_material_property_lightmap_resolution);

		if (property)
		{
			resolution_scale *= property->real_value;
		}
	}

	return resolution_scale;
}

real geometry_material_get_lightmap_half_life(geometry_material const *material)
{
	real shader_half_life = 0.0f;
	real material_half_life = 0.0f;
	real half_life;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 2722, shader_postprocess);

		shader_half_life = shader_postprocess->get_value_property(_shader_value_property_lightmap_half_life)->value;
	}

	if (material)
	{
		geometry_material_property const *property = geometry_material_get_property_by_type(material, _geometry_material_property_lightmap_half_life);

		if (property)
		{
			material_half_life = property->real_value;
		}
	}

	if (shader_half_life == 0.0f && material_half_life == 0.0f)
	{
		half_life = 0.0f;
	}
	else if (shader_half_life == 0.0f)
	{
		half_life = material_half_life;
	}
	else if (material_half_life == 0.0f)
	{
		half_life = shader_half_life;
	}
	else
	{
		half_life = MIN(shader_half_life, material_half_life);
	}

	return half_life;
}

real geometry_material_get_lightmap_diffuse_scale(geometry_material const *material)
{
	real diffuse_scale = 1.0f;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 2767, shader_postprocess);

		diffuse_scale = shader_postprocess->get_value_property(_shader_value_property_lightmap_diffuse_scale)->value;

		if (diffuse_scale == 0.0f)
		{
			diffuse_scale = 1.0f;
		}
	}

	if (material)
	{
		geometry_material_property const *property = geometry_material_get_property_by_type(material, _geometry_material_property_lightmap_diffuse_scale);

		if (property)
		{
			diffuse_scale *= property->real_value;
		}
	}

	return diffuse_scale;
}

real geometry_material_get_lightmap_foliage_scale(geometry_material const *material)
{
	real foliage_scale = 0.0f;

	if (material && material->shader.index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
		s_shader_postprocess_definition_new const *shader_postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

		match_assert(THIS_FILE, 2800, shader_postprocess);

		foliage_scale = shader_postprocess->get_value_property(_shader_value_property_lightmap_foliage_scale)->value;
	}

	return foliage_scale;
}

enum { k_ib_long_none = NONE };

inline void *operator new(size_t size, char const *file, long line) noexcept
{
	return debug_malloc(size, 0, file, line, NULL, NULL, NULL);
}

inline void *operator new[](size_t size, char const *file, long line) noexcept
{
	return debug_malloc(size, 0, file, line, NULL, NULL, NULL);
}

inline void operator delete(void *pointer, char const *file, long line) noexcept
{
	debug_free(pointer, file, line);
}

inline void operator delete[](void *pointer, char const *file, long line) noexcept
{
	debug_free(pointer, file, line);
}

void geometry_section_index_buffer_new(geometry_section *thesection)
{
	word const *indices;
	long index;

	match_assert(THIS_FILE, 2303, thesection->run_time_dx9_index_buffer == nullptr);

	thesection->run_time_dx9_index_buffer = new (THIS_FILE, 2305) geometry_section_index_buffer;
	thesection->run_time_dx9_index_buffer->ib = k_ib_long_none;
	thesection->run_time_dx9_index_buffer->unknown04 = 0;
	thesection->run_time_dx9_index_buffer->part_ranges = NULL;
	thesection->run_time_dx9_index_buffer->subpart_ranges = NULL;

	if (thesection->parts.count > 0)
	{
		thesection->run_time_dx9_index_buffer->part_ranges = new (THIS_FILE, 2311) geometry_index_range[thesection->parts.count];
	}
	if (thesection->subparts.count > 0)
	{
		thesection->run_time_dx9_index_buffer->subpart_ranges = new (THIS_FILE, 2313) geometry_index_range[thesection->subparts.count];
	}

	indices = (word const *)tag_block_get_address(&thesection->indices);

	for (index = 0; index < thesection->parts.count; index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&thesection->parts, index, geometry_part);
		geometry_index_range *range = &thesection->run_time_dx9_index_buffer->part_ranges[index];
		long end_index;
		long strip_index;

		range->first_vertex_index = indices[part->indices_start_index];
		range->last_vertex_index = range->first_vertex_index;
		end_index = part->indices_start_index + part->indices_length;
		for (strip_index = part->indices_start_index + 1; strip_index < end_index; strip_index++)
		{
			if (range->last_vertex_index < indices[strip_index])
			{
				range->last_vertex_index = indices[strip_index];
			}
			if (range->first_vertex_index > indices[strip_index])
			{
				range->first_vertex_index = indices[strip_index];
			}
		}
	}

	for (index = 0; index < thesection->subparts.count; index++)
	{
		geometry_subpart const *subpart = TAG_BLOCK_GET_ELEMENT(&thesection->subparts, index, geometry_subpart);
		geometry_index_range *range = &thesection->run_time_dx9_index_buffer->subpart_ranges[index];
		long end_index;
		long strip_index;

		range->first_vertex_index = indices[subpart->indices_start_index];
		range->last_vertex_index = range->first_vertex_index;
		end_index = subpart->indices_start_index + subpart->indices_length;
		for (strip_index = subpart->indices_start_index + 1; strip_index < end_index; strip_index++)
		{
			if (range->last_vertex_index < indices[strip_index])
			{
				range->last_vertex_index = indices[strip_index];
			}
			if (range->first_vertex_index > indices[strip_index])
			{
				range->first_vertex_index = indices[strip_index];
			}
		}
	}
}

static __forceinline void geometry_index_ranges_delete(geometry_index_range *ranges, long line)
{
	if (ranges)
	{
		void *offset_pointer = (byte *)ranges - sizeof(long);
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\cseries.h", 2127, offset_pointer);
		debug_free(ranges, THIS_FILE, line);
	}
}

void geometry_section_index_buffer_delete(geometry_section *thesection)
{
	if (thesection->run_time_dx9_index_buffer)
	{
		match_assert(THIS_FILE, 2358, thesection->run_time_dx9_index_buffer->ib == k_ib_long_none);
		geometry_index_ranges_delete(thesection->run_time_dx9_index_buffer->part_ranges, 2360);
		geometry_index_ranges_delete(thesection->run_time_dx9_index_buffer->subpart_ranges, 2361);
		if (thesection->run_time_dx9_index_buffer)
		{
			debug_free(thesection->run_time_dx9_index_buffer, THIS_FILE, 2362);
		}
		thesection->run_time_dx9_index_buffer = NULL;
	}
}
