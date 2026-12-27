/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess.h"
#include "shaders/shader_postprocess_definitions.h"
#include "shaders/shaders.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\shaders\\shader_postprocess.cpp"

enum
{
	k_number_of_shader_animation_property_types = k_shader_animation_type_count
};

/* ---------- prototypes */

static s_shader_template_parameter const *shader_postprocess_get_parameter_from_categories(tag_block const *template_category_block, string_id name, long type);

/* ---------- public code */

bool shader_postprocess_build(long shader_index, tag_block const *shader_parameter_block, long shader_template_index, long light_response_index, tag_block *result_property_block, tag_block *result)
{
	bool success = true;
	s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
	s_shader_light_response_definition const *light_response = shader_get_light_response_definition(shader_template_index, light_response_index);
	tag_block template_parameter_block;
	long level_of_detail_count = 0;

	match_assert(THIS_FILE, 591, shader_parameter_block);
	match_assert(THIS_FILE, 592, result);

	tag_block_resize(result, 0);
	level_of_detail_count = shader_template->levels_of_detail.count;

	if (light_response)
	{
		level_of_detail_count = MAX(light_response->levels_of_detail.count, level_of_detail_count);
	}

	/* the last level of detail is good for every distance */
	if (shader_template->levels_of_detail.count > 0)
	{
		s_shader_template_level_of_detail *level_of_detail = TAG_BLOCK_GET_ELEMENT(&shader_template->levels_of_detail, shader_template->levels_of_detail.count - 1, s_shader_template_level_of_detail);

		level_of_detail->projected_diameter = 0.0f;
	}

	csmemset(&template_parameter_block, 0, sizeof(template_parameter_block));

	long category_index;

	for (category_index = 0; category_index < shader_template->categories.count; category_index++)
	{
		s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);

		if (!template_parameter_block.definition)
		{
			tag_block_initialize(&template_parameter_block, category->parameters.definition);
		}

		if (duplicate_recursive_tag_block_elements(&category->parameters, &template_parameter_block))
		{
		}
		else
		{
			match_unreachable(THIS_FILE, 636);
		}
	}

	if (light_response)
	{
		for (category_index = 0; category_index < light_response->categories.count; category_index++)
		{
			s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(&light_response->categories, category_index, s_shader_template_category);

			if (!template_parameter_block.definition)
			{
				tag_block_initialize(&template_parameter_block, category->parameters.definition);
			}

			if (duplicate_recursive_tag_block_elements(&category->parameters, &template_parameter_block))
			{
			}
			else
			{
				match_unreachable(THIS_FILE, 659);
			}
		}
	}

	tag_block_resize(result, 1);
	shader_postprocess(shader_index, shader_parameter_block, shader_template_index, result_property_block, result);

	if (template_parameter_block.definition)
	{
		tag_block_delete_all_elements(&template_parameter_block);
	}

	if (result_property_block)
	{
		s_shader_properties *properties = NULL;
		string_id diffuse_map_name = shader_template_get_property_name(shader_template_index, _shader_property_type_diffuse_map);
		string_id lightmap_emissive_map_name = shader_template_get_property_name(shader_template_index, _shader_property_type_lightmap_emissive_map);
		string_id lightmap_emissive_color_name = shader_template_get_property_name(shader_template_index, _shader_property_type_lightmap_emissive_color);
		string_id lightmap_emissive_power_name = shader_template_get_property_name(shader_template_index, _shader_property_type_lightmap_emissive_power);
		string_id lightmap_resolution_scale_name = shader_template_get_property_name(shader_template_index, _shader_property_type_lightmap_resolution_scale);
		string_id lightmap_half_life_name = shader_template_get_property_name(shader_template_index, _shader_property_type_lightmap_half_life);
		string_id lightmap_diffuse_scale_name = shader_template_get_property_name(shader_template_index, _shader_property_type_lightmap_diffuse_scale);
		string_id lightmap_foliage_scale_name = shader_template_get_property_name(shader_template_index, _shader_property_type_lightmap_foliage_scale);
		string_id lightmap_alphatest_map_name = shader_template_get_property_name(shader_template_index, _shader_property_type_lightmap_alphatest_map);
		string_id lightmap_translucent_map_name = shader_template_get_property_name(shader_template_index, _shader_property_type_lightmap_translucent_map);
		string_id lightmap_translucent_color_name = shader_template_get_property_name(shader_template_index, _shader_property_type_lightmap_translucent_color);
		string_id lightmap_translucent_alpha_name = shader_template_get_property_name(shader_template_index, _shader_property_type_lightmap_translucent_alpha);

		tag_reference const *diffuse_map = (tag_reference const *)shader_get_parameter_address_by_name(shader_parameter_block, shader_template_index, _shader_parameter_type_bitmap, diffuse_map_name);
		tag_reference const *lightmap_emissive_map = (tag_reference const *)shader_get_parameter_address_by_name(shader_parameter_block, shader_template_index, _shader_parameter_type_bitmap, lightmap_emissive_map_name);
		real_rgb_color const *lightmap_emissive_color = (real_rgb_color const *)shader_get_parameter_address_by_name(shader_parameter_block, shader_template_index, _shader_parameter_type_color, lightmap_emissive_color_name);
		real const *lightmap_emissive_power = (real const *)shader_get_parameter_address_by_name(shader_parameter_block, shader_template_index, _shader_parameter_type_value, lightmap_emissive_power_name);
		real const *lightmap_resolution_scale = (real const *)shader_get_parameter_address_by_name(shader_parameter_block, shader_template_index, _shader_parameter_type_value, lightmap_resolution_scale_name);
		real const *lightmap_half_life = (real const *)shader_get_parameter_address_by_name(shader_parameter_block, shader_template_index, _shader_parameter_type_value, lightmap_half_life_name);
		real const *lightmap_diffuse_scale = (real const *)shader_get_parameter_address_by_name(shader_parameter_block, shader_template_index, _shader_parameter_type_value, lightmap_diffuse_scale_name);
		real const *lightmap_foliage_scale = (real const *)shader_get_parameter_address_by_name(shader_parameter_block, shader_template_index, _shader_parameter_type_value, lightmap_foliage_scale_name);
		tag_reference const *lightmap_alphatest_map = (tag_reference const *)shader_get_parameter_address_by_name(shader_parameter_block, shader_template_index, _shader_parameter_type_bitmap, lightmap_alphatest_map_name);
		tag_reference const *lightmap_translucent_map = (tag_reference const *)shader_get_parameter_address_by_name(shader_parameter_block, shader_template_index, _shader_parameter_type_bitmap, lightmap_translucent_map_name);
		real_rgb_color const *lightmap_translucent_color = (real_rgb_color const *)shader_get_parameter_address_by_name(shader_parameter_block, shader_template_index, _shader_parameter_type_color, lightmap_translucent_color_name);
		real const *lightmap_translucent_alpha = (real const *)shader_get_parameter_address_by_name(shader_parameter_block, shader_template_index, _shader_parameter_type_value, lightmap_translucent_alpha_name);
		match_assert(THIS_FILE, 757, result_property_block->count==0);
		tag_block_resize(result_property_block, 1);
		properties = TAG_BLOCK_GET_ELEMENT(result_property_block, 0, s_shader_properties);

		if (diffuse_map)
		{
			tag_reference const *bitmap = diffuse_map;

			if (bitmap->index != NONE)
			{
				tag_reference_set(&properties->diffuse_map, BITMAP_GROUP_TAG, bitmap->name);
				properties->diffuse_map.index = bitmap->index;
			}
		}

		if (lightmap_emissive_map)
		{
			tag_reference const *bitmap = lightmap_emissive_map;

			if (bitmap->index != NONE)
			{
				tag_reference_set(&properties->lightmap_emissive_map, BITMAP_GROUP_TAG, bitmap->name);
				properties->lightmap_emissive_map.index = bitmap->index;
			}
		}

		if (lightmap_emissive_color)
		{
			properties->lightmap_emissive_color = *lightmap_emissive_color;
		}

		if (lightmap_emissive_power)
		{
			properties->lightmap_emissive_power = *lightmap_emissive_power;
		}

		if (lightmap_resolution_scale)
		{
			properties->lightmap_resolution_scale = *lightmap_resolution_scale;
		}

		if (lightmap_half_life)
		{
			properties->lightmap_half_life = *lightmap_half_life;
		}

		if (lightmap_diffuse_scale)
		{
			properties->lightmap_diffuse_scale = *lightmap_diffuse_scale;
		}

		if (lightmap_foliage_scale)
		{
			properties->lightmap_foliage_scale = *lightmap_foliage_scale;
		}

		if (lightmap_alphatest_map)
		{
			tag_reference const *bitmap = lightmap_alphatest_map;

			if (bitmap->index != NONE)
			{
				tag_reference_set(&properties->alphatest_map, BITMAP_GROUP_TAG, bitmap->name);
				properties->alphatest_map.index = bitmap->index;
			}
		}

		if (lightmap_translucent_map)
		{
			tag_reference const *bitmap = lightmap_translucent_map;

			if (bitmap->index != NONE)
			{
				tag_reference_set(&properties->translucent_map, BITMAP_GROUP_TAG, bitmap->name);
				properties->translucent_map.index = bitmap->index;
			}
		}

		if (lightmap_translucent_color)
		{
			properties->lightmap_translucent_color = *lightmap_translucent_color;
		}

		if (lightmap_translucent_alpha)
		{
			properties->lightmap_translucent_alpha = *lightmap_translucent_alpha;
		}
	}

	return success;
}

void shader_postprocess_remove_unused_parameters(long shader_index, tag_block *shader_parameter_block, long shader_template_index, long light_response_index)
{
	match_assert(THIS_FILE, 339, shader_parameter_block);

	if (shader_template_index != NONE)
	{
		s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
		s_shader_light_response_definition const *light_response = shader_get_light_response_definition(shader_template_index, light_response_index);
		long deleted_parameter_count = 0;

		for (long parameter_index = shader_parameter_block->count - 1; parameter_index >= 0; parameter_index--)
		{
			s_shader_parameter *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameter_block, parameter_index, s_shader_parameter);
			s_shader_template_parameter const *template_parameter = shader_postprocess_get_parameter_from_categories(&shader_template->categories, parameter->name, parameter->type);

			if (!template_parameter && light_response)
			{
				template_parameter = shader_postprocess_get_parameter_from_categories(&light_response->categories, parameter->name, parameter->type);
			}

			if (template_parameter)
			{
				long deleted_animation_property_types[k_number_of_shader_animation_property_types];
				long deleted_animation_property_count = 0;
				unsigned long bitmap_animation_flags = 0;
				bool animation_is_constant = true;
				bool animated = false;

				if (TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
				{
					bitmap_animation_flags = template_parameter->bitmap_animation_flags;
					animated = true;
				}

				for (long animation_property_index = parameter->animation_properties.count - 1; animation_property_index >= 0; animation_property_index--)
				{
					s_shader_animation_property *animation_property = TAG_BLOCK_GET_ELEMENT(&parameter->animation_properties, animation_property_index, s_shader_animation_property);
					bool is_bitmap = parameter->type == _shader_parameter_type_bitmap;
					bool has_depth = template_parameter->bitmap_type == _bitmap_type_3d || template_parameter->bitmap_type == _bitmap_type_cube_map;
					bool used = false;

					switch (animation_property->type)
					{
					case _shader_animation_type_bitmap_scale_uniform:
						used = is_bitmap && TEST_FLAG(bitmap_animation_flags, _shader_bitmap_animation_scale_uniform_bit);
						break;
					case _shader_animation_type_bitmap_scale_x:
					case _shader_animation_type_bitmap_scale_y:
						used = is_bitmap && TEST_FLAG(bitmap_animation_flags, _shader_bitmap_animation_scale_bit);
						break;
					case _shader_animation_type_bitmap_scale_z:
						used = has_depth && TEST_FLAG(bitmap_animation_flags, _shader_bitmap_animation_scale_bit);
						break;
					case _shader_animation_type_bitmap_translation_x:
					case _shader_animation_type_bitmap_translation_y:
						used = is_bitmap && TEST_FLAG(bitmap_animation_flags, _shader_bitmap_animation_translation_bit);
						break;
					case _shader_animation_type_bitmap_translation_z:
						used = has_depth && TEST_FLAG(bitmap_animation_flags, _shader_bitmap_animation_translation_bit);
						break;
					case _shader_animation_type_bitmap_rotation_angle:
						used = is_bitmap && TEST_FLAG(bitmap_animation_flags, _shader_bitmap_animation_rotation_bit);
						break;
					case _shader_animation_type_bitmap_rotation_axis_x:
					case _shader_animation_type_bitmap_rotation_axis_y:
					case _shader_animation_type_bitmap_rotation_axis_z:
						used = has_depth && TEST_FLAG(bitmap_animation_flags, _shader_bitmap_animation_rotation_bit);
						break;
					case _shader_animation_type_value:
						used = animated && parameter->type == _shader_parameter_type_value;
						break;
					case _shader_animation_type_color:
						used = animated && parameter->type == _shader_parameter_type_color;
						break;
					case _shader_animation_type_bitmap_index:
						used = is_bitmap && TEST_FLAG(bitmap_animation_flags, _shader_bitmap_animation_index_bit);
						break;
					default:
						match_unreachable(THIS_FILE, 440);
						break;
					}

					if (used)
					{
						if (!animation_property->function.is_constant())
						{
							animation_is_constant = false;
						}
					}
					else
					{
						match_assert(THIS_FILE, 454, deleted_animation_property_count<k_number_of_shader_animation_property_types);
						deleted_animation_property_types[deleted_animation_property_count++] = animation_property->type;
						tag_block_delete_element(&parameter->animation_properties, animation_property_index);
					}
				}

				if (animation_is_constant && TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
				{
					SET_FLAG(parameter->flags, _shader_parameter_animation_is_constant_bit, true);
				}

				/* nobody reads the name any more */
				if (deleted_animation_property_count > 0)
				{
					for (long deleted_animation_property_index = 0; deleted_animation_property_index < deleted_animation_property_count; deleted_animation_property_index++)
					{
						long animation_property_type = deleted_animation_property_types[deleted_animation_property_index];
						char const *animation_property_name = "UNKNOWN";

						switch (animation_property_type)
						{
						case _shader_animation_type_bitmap_scale_uniform: animation_property_name = "bitmap scale uniform"; break;
						case _shader_animation_type_bitmap_scale_x: animation_property_name = "bitmap scale x"; break;
						case _shader_animation_type_bitmap_scale_y: animation_property_name = "bitmap scale y"; break;
						case _shader_animation_type_bitmap_scale_z: animation_property_name = "bitmap scale z"; break;
						case _shader_animation_type_bitmap_translation_x: animation_property_name = "bitmap translation x"; break;
						case _shader_animation_type_bitmap_translation_y: animation_property_name = "bitmap translation y"; break;
						case _shader_animation_type_bitmap_translation_z: animation_property_name = "bitmap translation z"; break;
						case _shader_animation_type_bitmap_rotation_angle: animation_property_name = "bitmap rotation angle"; break;
						case _shader_animation_type_bitmap_rotation_axis_x: animation_property_name = "bitmap rotation axis i"; break;
						case _shader_animation_type_bitmap_rotation_axis_y: animation_property_name = "bitmap rotation axis j"; break;
						case _shader_animation_type_bitmap_rotation_axis_z: animation_property_name = "bitmap rotation axis k"; break;
						case _shader_animation_type_value: animation_property_name = "value"; break;
						case _shader_animation_type_color: animation_property_name = "color"; break;
						case _shader_animation_type_bitmap_index: animation_property_name = "bitmap index"; break;
						}
					}
				}

				if (parameter->type == _shader_parameter_type_bitmap)
				{
					parameter->value = template_parameter->bitmap_scale;
				}
			}
			else
			{
				tag_block_delete_element(shader_parameter_block, parameter_index);
				deleted_parameter_count++;
			}
		}
	}
}

void shader_pass_postprocess_remove_unused_parameters(long shader_pass_index)
{
	s_shader_pass_definition *pass = (s_shader_pass_definition *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);

	match_assert(THIS_FILE, 857, pass);

	for (long parameter_index = pass->parameters.count - 1; parameter_index >= 0; parameter_index--)
	{
		s_shader_pass_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&pass->parameters, parameter_index, s_shader_pass_parameter);

		if (parameter->type == _shader_parameter_type_bitmap)
		{
			bool used = false;

			for (long implementation_index = 0; implementation_index < pass->implementations.count; implementation_index++)
			{
				s_shader_pass_implementation const *implementation = TAG_BLOCK_GET_ELEMENT(&pass->implementations, implementation_index, s_shader_pass_implementation);

				for (long texture_index = 0; texture_index < implementation->textures.count; texture_index++)
				{
					s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&implementation->textures, texture_index, s_shader_pass_texture);

					if (texture->source_parameter_name == parameter->name)
					{
						used = true;
						break;
					}
				}

				for (long constant_index = 0; constant_index < implementation->vertex_shader_constants.count; constant_index++)
				{
					s_shader_pass_constant const *constant = TAG_BLOCK_GET_ELEMENT(&implementation->vertex_shader_constants, constant_index, s_shader_pass_constant);

					if (constant->parameter_name == parameter->name)
					{
						used = true;
						break;
					}
				}

				if (used)
				{
					break;
				}
			}

			if (!used)
			{
				tag_block_delete_element(&pass->parameters, parameter_index);
			}
		}
	}
}

/* ---------- private code */

static s_shader_template_parameter const *shader_postprocess_get_parameter_from_categories(tag_block const *template_category_block, string_id name, long type)
{
	match_assert(THIS_FILE, 970, template_category_block);

	for (long category_index = 0; category_index < template_category_block->count; category_index++)
	{
		s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(template_category_block, category_index, s_shader_template_category);

		for (long parameter_index = 0; parameter_index < category->parameters.count; parameter_index++)
		{
			s_shader_template_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter);

			if (parameter->name == name && (type == parameter->type || type == NONE))
			{
				return parameter;
			}
		}
	}

	return NULL;
}
