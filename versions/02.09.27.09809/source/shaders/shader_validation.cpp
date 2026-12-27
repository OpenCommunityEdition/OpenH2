/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "shaders/pixel_shader_processing/pixel_shader_builder.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_validation.h"
#include "shaders/shaders.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\shaders\\shader_validation.cpp"

enum
{
	k_maximum_temp_parameters = 256
};

/* s_shader_template_property.type */
enum
{
	_shader_template_property_unused = 0,
	_shader_template_property_diffuse_map,
	_shader_template_property_lightmap_emissive_map,
	_shader_template_property_lightmap_emissive_color,
	_shader_template_property_lightmap_emissive_power,
	_shader_template_property_lightmap_resolution_scale,
	_shader_template_property_lightmap_half_life,
	_shader_template_property_lightmap_diffuse_scale,
	_shader_template_property_lightmap_alphatest_map,
	_shader_template_property_lightmap_translucent_map,
	_shader_template_property_lightmap_translucent_color,
	_shader_template_property_lightmap_translucent_alpha,
	_shader_template_property_active_camo_map,
	_shader_template_property_lightmap_foliage_scale,
	k_shader_template_property_count
};

enum
{
	_shader_template_parameter_runtime_referenced_bit = 15
};

/* s_shader_template_definition.external_light_responses: the ones that were already compared with the template */
enum
{
	_external_light_responses_invalid = 0,
	_external_light_responses_valid
};

/* ---------- types */

struct s_temp_parameter
{
	string_id name;
	long category_index;
	long parameter_index;
	long type;
	word *flags;
	bool valid;
	bool referenced;
	bool internal;
	bool animated;
	long bitmap_scale;
};

/* ---------- prototypes */

static char const *shader_property_get_string(long property_type, long *parameter_type);
static char const *shader_layer_get_string(long layer);
static char const *shader_texture_mode_get_string(long texture_mode);
static char const *shader_texture_extern_get_string(long texture_extern);
static char const *shader_parameter_type_get_string(long parameter_type);
static bool compare_temp_constants(void const *a, void const *b, void const *compare_data);
static bool shader_validate_parameters(long tag_index, char const *tag_group_string, tag_block const *properties_block, tag_block const *categories_block, tag_block const *levels_of_detail_block, tag_block const *external_categories_block, tag_block const *external_levels_of_detail_block);

/* ---------- public code */

bool shader_validate(long shader_index)
{
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	s_shader_template_definition *shader_template = NULL;
	long template_light_response_index = NONE;
	bool skip_validation = false;
	bool valid = true;

	if (shader->shader_template.index != NONE)
	{
		shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.index);

		if (TEST_FLAG(shader_template->runtime_flags, _shader_template_runtime_invalid_bit))
		{
			error(_error_category_shaders, _error_silent, "### ERROR shader '%s' references invalid template '%s' (skipping validation)", tag_get_name(shader_index), tag_get_name(shader->shader_template.index));
			valid = false;
			skip_validation = true;
		}

		template_light_response_index = shader_template->light_response.index;
	}
	else
	{
		error(_error_category_shaders, _error_silent, "### ERROR shader '%s' has no template!! (skipping validation)", tag_get_name(shader_index));
		valid = false;
		skip_validation = true;
	}

	if (shader->light_response.index != NONE)
	{
		s_shader_light_response_definition const *light_response = (s_shader_light_response_definition const *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, shader->light_response.index);

		if (TEST_FLAG(light_response->runtime_flags, _shader_template_runtime_invalid_bit))
		{
			error(_error_category_shaders, _error_silent, "### ERROR shader '%s' references invalid light response '%s' (skipping validation)", tag_get_name(shader_index), tag_get_name(shader->light_response.index));
			valid = false;
			skip_validation = true;
		}
	}

	if (!skip_validation)
	{
		if (shader->light_response.index != NONE && shader->light_response.index != template_light_response_index)
		{
			/* the answer is kept in the template: it is asked for by every shader that has this pair */
			bool invalid_pair = false;
			bool valid_pair = false;
			long index;

			match_assert(THIS_FILE, 115, shader_template);

			for (index = 0; index < shader_template->external_light_responses[_external_light_responses_invalid].count; index++)
			{
				long light_response_index = *TAG_BLOCK_GET_ELEMENT(&shader_template->external_light_responses[_external_light_responses_invalid], index, long);

				match_assert(THIS_FILE, 121, light_response_index!=NONE);
				if (light_response_index == shader->light_response.index)
				{
					invalid_pair = true;
					break;
				}
			}

			for (index = 0; index < shader_template->external_light_responses[_external_light_responses_valid].count; index++)
			{
				long light_response_index = *TAG_BLOCK_GET_ELEMENT(&shader_template->external_light_responses[_external_light_responses_valid], index, long);

				match_assert(THIS_FILE, 134, light_response_index!=NONE);
				if (light_response_index == shader->light_response.index)
				{
					valid_pair = true;
					break;
				}
			}

			match_assert(THIS_FILE, 143, !(invalid_pair && valid_pair));

			if (!invalid_pair)
			{
				if (!valid_pair)
				{
					s_shader_light_response_definition const *light_response = (s_shader_light_response_definition const *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, shader->light_response.index);

					if (shader_validate_parameters(shader_index, "shader", NULL, &shader_template->categories, &shader_template->levels_of_detail, &light_response->categories, &light_response->levels_of_detail))
					{
						index = tag_block_add_element(&shader_template->external_light_responses[_external_light_responses_valid]);
						*TAG_BLOCK_GET_ELEMENT(&shader_template->external_light_responses[_external_light_responses_valid], index, long) = shader->light_response.index;
					}
					else
					{
						error(_error_category_shaders, _error_silent, "### ERROR invalid shader template/light-response pair referenced from shader '%s' (skipping validation):   shader template '%s'   light response '%s'",
							tag_get_name(shader_index), tag_get_name(shader->shader_template.index), tag_get_name(shader->light_response.index));
						valid = false;
						skip_validation = true;
						index = tag_block_add_element(&shader_template->external_light_responses[_external_light_responses_invalid]);
						*TAG_BLOCK_GET_ELEMENT(&shader_template->external_light_responses[_external_light_responses_invalid], index, long) = shader->light_response.index;
					}
				}
			}
			else
			{
				error(_error_category_shaders, _error_silent, "### ERROR shader '%s' invalid shader template/light-response pair (skipping validation)", tag_get_name(shader_index));
				valid = false;
				skip_validation = true;
			}

		}
	}

	if (!skip_validation)
	{
		match_assert(THIS_FILE, 202, shader_template);

		for (long parameter_index = 0; parameter_index < shader->parameters.count; parameter_index++)
		{
			s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, parameter_index, s_shader_parameter);

			for (long other_parameter_index = parameter_index + 1; other_parameter_index < shader->parameters.count; other_parameter_index++)
			{
				s_shader_parameter const *other_parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, other_parameter_index, s_shader_parameter);

				if (other_parameter->name == parameter->name && other_parameter->type == parameter->type)
				{
					error(_error_category_shaders, _error_silent, "### ERROR shader '%s' has conflicting parameter \"%s\" of type %s", tag_get_name(shader_index), string_id_get_string_const(parameter->name), shader_parameter_type_get_string(parameter->type));
					valid = false;
				}
			}

			for (long animation_index = 0; animation_index < parameter->animation_properties.count; animation_index++)
			{
				s_shader_animation_property const *animation = TAG_BLOCK_GET_ELEMENT(&parameter->animation_properties, animation_index, s_shader_animation_property);

				for (long other_animation_index = animation_index + 1; other_animation_index < parameter->animation_properties.count; other_animation_index++)
				{
					s_shader_animation_property const *other_animation = TAG_BLOCK_GET_ELEMENT(&parameter->animation_properties, other_animation_index, s_shader_animation_property);

					if (animation->type == other_animation->type)
					{
						error(_error_category_shaders, _error_silent, "### ERROR shader '%s' parameter \"%s\" has conflicting animation properties", tag_get_name(shader_index), string_id_get_string_const(parameter->name));
						valid = false;
					}
				}
			}
		}
	}

	return valid;
}

bool shader_template_validate(long shader_template_index)
{
	s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
	s_shader_light_response_definition const *light_response = NULL;
	bool valid = true;
	bool skip_validation = false;

	if (shader_template->light_response.index != NONE)
	{
		light_response = (s_shader_light_response_definition const *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, shader_template->light_response.index);
		match_assert(THIS_FILE, 270, TEST_BIT(light_response->runtime_flags, _shader_template_runtime_postprocessed_bit));

		if (TEST_FLAG(light_response->runtime_flags, _shader_template_runtime_invalid_bit))
		{
			error(_error_category_shaders, _error_silent, "### ERROR shader template '%s' references invalid light response '%s' (skipping validation)", tag_get_name(shader_template_index), tag_get_name(shader_template->light_response.index));
			valid = false;
			skip_validation = true;
		}
	}

	for (long level_of_detail_index = 0; level_of_detail_index < shader_template->levels_of_detail.count; level_of_detail_index++)
	{
		s_shader_template_level_of_detail const *level_of_detail = TAG_BLOCK_GET_ELEMENT(&shader_template->levels_of_detail, level_of_detail_index, s_shader_template_level_of_detail);
		unsigned long layer_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_shader_postprocess_layer_count)];

		csmemset(layer_bitvector, 0, sizeof(layer_bitvector));

		for (long pass_index = 0; pass_index < level_of_detail->passes.count; pass_index++)
		{
			s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&level_of_detail->passes, pass_index, s_shader_template_pass_reference);

			if (BIT_VECTOR_TEST_FLAG(layer_bitvector, pass_reference->layer) && pass_reference->layer != _shader_postprocess_layer_transparent)
			{
				error(_error_category_shaders, _error_silent, "### ERROR shader template '%s' multiple passes assigned to %s layer in LOD #%d", tag_get_name(shader_template_index), shader_layer_get_string(pass_reference->layer), level_of_detail_index);
				valid = false;
			}
			else
			{
				BIT_VECTOR_SET_FLAG(layer_bitvector, pass_reference->layer, true);
			}

			if (pass_reference->shader_pass.index != NONE)
			{
				s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass_reference->shader_pass.index);

				match_assert(THIS_FILE, 339, TEST_BIT(pass->runtime_flags, _shader_pass_runtime_postprocessed_bit));

				if (TEST_FLAG(pass->runtime_flags, _shader_pass_runtime_invalid_bit))
				{
					error(_error_category_shaders, _error_silent, "### ERROR shader template '%s' references invalid pass '%s' in LOD #%d (skipping validation)", tag_get_name(shader_template_index), tag_get_name(pass_reference->shader_pass.index), level_of_detail_index);
					skip_validation = true;
					valid = false;
				}
			}
			else
			{
				error(_error_category_shaders, _error_silent, "### ERROR shader template '%s' has no pass defined in #%d (LOD #%d)", tag_get_name(shader_template_index), pass_index, level_of_detail_index);
				valid = false;
			}
		}
	}

	if (!skip_validation)
	{
		if (!shader_validate_parameters(shader_template_index, "shader template", &shader_template->properties, &shader_template->categories, &shader_template->levels_of_detail, light_response ? &light_response->categories : NULL, light_response ? &light_response->levels_of_detail : NULL))
		{
			valid = false;
		}
	}

	return valid;
}

bool shader_light_response_validate(long light_response_index)
{
	s_shader_light_response_definition const *light_response = (s_shader_light_response_definition const *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, light_response_index);
	bool valid = true;
	bool skip_validation = false;

	for (long level_of_detail_index = 0; level_of_detail_index < light_response->levels_of_detail.count; level_of_detail_index++)
	{
		s_shader_template_level_of_detail const *level_of_detail = TAG_BLOCK_GET_ELEMENT(&light_response->levels_of_detail, level_of_detail_index, s_shader_template_level_of_detail);

		for (long pass_index = 0; pass_index < level_of_detail->passes.count; pass_index++)
		{
			s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&level_of_detail->passes, pass_index, s_shader_template_pass_reference);
			unsigned long layer_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_shader_postprocess_layer_count)];

			/* cleared for each pass: two passes of one layer are never found */
			csmemset(layer_bitvector, 0, sizeof(layer_bitvector));

			if (pass_reference->layer != _shader_postprocess_layer_diffuse
				&& pass_reference->layer != _shader_postprocess_layer_specular
				&& pass_reference->layer != _shader_postprocess_layer_light_albedo
				&& pass_reference->layer != _shader_postprocess_layer_shadow_generate
				&& pass_reference->layer != _shader_postprocess_layer_shadow_apply)
			{
				char const *pass_name;

				if (pass_reference->shader_pass.index != NONE)
				{
					pass_name = tag_get_name(pass_reference->shader_pass.index);
				}
				else
				{
					pass_name = "???";
				}

				error(_error_category_shaders, _error_silent, "### ERROR light response '%s' pass '%s' assigned to invalid layer (%s) in LOD #%d", tag_get_name(light_response_index), pass_name, shader_layer_get_string(pass_reference->layer), level_of_detail_index);
				valid = false;
			}
			else if (BIT_VECTOR_TEST_FLAG(layer_bitvector, pass_reference->layer))
			{
				error(_error_category_shaders, _error_silent, "### ERROR light response '%s' multiple passes assigned to %s layer in LOD #%d", tag_get_name(light_response_index), shader_layer_get_string(pass_reference->layer), level_of_detail_index);
				valid = false;
			}
			else
			{
				BIT_VECTOR_SET_FLAG(layer_bitvector, pass_reference->layer, true);
			}

			if (pass_reference->shader_pass.index != NONE)
			{
				s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass_reference->shader_pass.index);

				match_assert(THIS_FILE, 441, TEST_BIT(pass->runtime_flags, _shader_pass_runtime_postprocessed_bit));

				if (TEST_FLAG(pass->runtime_flags, _shader_pass_runtime_invalid_bit))
				{
					error(_error_category_shaders, _error_silent, "### ERROR light response '%s' references invalid pass '%s' in LOD #%d (skipping validation)", tag_get_name(light_response_index), tag_get_name(pass_reference->shader_pass.index), level_of_detail_index);
					skip_validation = true;
					valid = false;
				}
			}
			else
			{
				error(_error_category_shaders, _error_silent, "### ERROR light response '%s' has no pass defined in #%d (LOD #%d)", tag_get_name(light_response_index), pass_index, level_of_detail_index);
				valid = false;
			}
		}
	}

	if (!skip_validation)
	{
		if (!shader_validate_parameters(light_response_index, "light response", NULL, &light_response->categories, &light_response->levels_of_detail, NULL, NULL))
		{
			valid = false;
		}
	}

	return valid;
}

bool shader_pass_validate(long shader_pass_index)
{
	bool valid = true;
	s_shader_pass_definition *pass = (s_shader_pass_definition *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	s_temp_parameter temp_parameters[k_maximum_temp_parameters];
	long temp_parameter_count = 0;
	long temp_parameter_index;

	for (long parameter_index = 0; parameter_index < pass->parameters.count; parameter_index++)
	{
		s_shader_pass_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&pass->parameters, parameter_index, s_shader_pass_parameter);
		s_temp_parameter *temp_parameter = &temp_parameters[temp_parameter_count++];

		match_vassert(THIS_FILE, 504, temp_parameter_count<NUMBEROF(temp_parameters), "must increase the size of the temp_parameter array");

		temp_parameter->name = parameter->name;
		temp_parameter->type = parameter->type;
		temp_parameter->category_index = NONE;
		temp_parameter->parameter_index = parameter_index;
		temp_parameter->flags = NULL;
		temp_parameter->valid = true;
		temp_parameter->referenced = false;
		temp_parameter->internal = true;
		temp_parameter->animated = false;
	}

	qsort_elements(temp_parameters, temp_parameter_count, sizeof(s_temp_parameter), compare_temp_constants, NULL);

	for (temp_parameter_index = 0; temp_parameter_index < temp_parameter_count; temp_parameter_index++)
	{
		s_temp_parameter *temp_parameter = &temp_parameters[temp_parameter_index];

		if (temp_parameter->name == _string_id_empty_string)
		{
			error(_error_category_shaders, _error_silent, "### ERROR shader pass '%s' has unnamed parameter", tag_get_name(shader_pass_index));
			temp_parameter->valid = false;
			valid = false;
		}
		else if (temp_parameter_index > 0 && temp_parameters[temp_parameter_index - 1].name == temp_parameter->name)
		{
			error(_error_category_shaders, _error_silent, "### ERROR shader pass '%s' has duplicate parameter name \"%s\"", tag_get_name(shader_pass_index), string_id_get_string_const(temp_parameters[temp_parameter_index - 1].name));
			temp_parameters[temp_parameter_index - 1].valid = false;
			valid = false;
		}
	}

	for (long implementation_index = 0; implementation_index < pass->implementations.count; implementation_index++)
	{
		s_shader_pass_implementation const *implementation = TAG_BLOCK_GET_ELEMENT(&pass->implementations, implementation_index, s_shader_pass_implementation);

		for (long texture_index = 0; texture_index < implementation->textures.count; texture_index++)
		{
			s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&implementation->textures, texture_index, s_shader_pass_texture);

			if (texture->source_extern == _shader_texture_extern_none)
			{
				if (texture->source_parameter_name == _string_id_empty_string)
				{
					if (shader_bitmap_type_from_texture_mode(texture->mode) != NONE)
					{
						error(_error_category_shaders, _error_silent, "### ERROR shader pass '%s' texture #%d (implementation #%d) has no parameter name or source extern", tag_get_name(shader_pass_index), texture_index, implementation_index);
						valid = false;
					}
				}
				else
				{
					bool found = false;

					for (temp_parameter_index = 0; temp_parameter_index < temp_parameter_count; temp_parameter_index++)
					{
						s_temp_parameter *temp_parameter = &temp_parameters[temp_parameter_index];

						if (temp_parameter->valid && temp_parameter->name == texture->source_parameter_name && temp_parameter->type == _shader_parameter_type_bitmap)
						{
							found = true;
							break;
						}
					}

					if (found)
					{
						s_shader_pass_parameter *parameter;
						long texture_bitmap_type;

						temp_parameters[temp_parameter_index].referenced = true;
						long parameter_index = temp_parameters[temp_parameter_index].parameter_index;
						parameter = TAG_BLOCK_GET_ELEMENT(&pass->parameters, parameter_index, s_shader_pass_parameter);
						texture_bitmap_type = shader_bitmap_type_from_texture_mode(texture->mode);

						if (parameter->default_bitmap.index != NONE)
						{
							struct bitmap_group const *group = bitmap_group_get(parameter->default_bitmap.index);
							long bitmap_type = NONE;

							switch (group->type)
							{
							case _bitmap_group_type_2d_textures:
							case _bitmap_group_type_sprites:
							case _bitmap_group_type_interface_bitmaps:
								bitmap_type = _bitmap_type_2d;
								break;
							case _bitmap_group_type_3d_textures:
								bitmap_type = _bitmap_type_3d;
								break;
							case _bitmap_group_type_cube_maps:
								bitmap_type = _bitmap_type_cube_map;
								break;
							default:
								match_unreachable(THIS_FILE, 629);
							}

							if (bitmap_type != texture_bitmap_type)
							{
								error(_error_category_shaders, _error_silent, "### ERROR shader pass '%s' texture #%d (implementation #%d) parameter \"%s\" bitmap '%s' (type= %s) is incompatible with the designated texture mode %s (type= %s)",
									tag_get_name(shader_pass_index), texture_index, implementation_index, string_id_get_string_const(parameter->name),
									tag_get_name(parameter->default_bitmap.index), bitmap_type_get_string((short)bitmap_type),
									shader_texture_mode_get_string(texture->mode), bitmap_type_get_string((short)texture_bitmap_type));
								valid = false;
							}
						}
						else
						{
							switch (texture_bitmap_type)
							{
							case _bitmap_type_2d:
								tag_reference_set(&parameter->default_bitmap, BITMAP_GROUP_TAG, "shaders\\default_bitmaps\\bitmaps\\default_additive");
								break;
							case _bitmap_type_3d:
								valid = false;
								break;
							case _bitmap_type_cube_map:
								tag_reference_set(&parameter->default_bitmap, BITMAP_GROUP_TAG, "shaders\\default_bitmaps\\bitmaps\\default_additive_cube_map");
								break;
							default:
								match_unreachable(THIS_FILE, 661);
							}

							if (!resolve_tag_reference(&parameter->default_bitmap))
							{
								valid = false;
							}

							if (!valid)
							{
								error(_error_category_shaders, _error_silent, "### ERROR shader pass '%s' texture #%d (implementation #%d) parameter \"%s\" has no default bitmap", tag_get_name(shader_pass_index), texture_index, implementation_index, string_id_get_string_const(parameter->name));
							}
						}
					}
					else
					{
						error(_error_category_shaders, _error_silent, "### ERROR shader pass '%s' texture #%d (implementation #%d) parameter name \"%s\" not found", tag_get_name(shader_pass_index), texture_index, implementation_index, string_id_get_string_const(texture->source_parameter_name));
						valid = false;
					}
				}
			}
			else
			{
				long extern_bitmap_type;

				if (texture->source_parameter_name != _string_id_empty_string)
				{
					error(_error_category_shaders, _error_silent, "### WARNING shader pass '%s' texture #%d (implementation #%d) has source extern - ignoring parameter name \"%s\"", tag_get_name(shader_pass_index), texture_index, implementation_index, string_id_get_string_const(texture->source_parameter_name));
				}

				extern_bitmap_type = shader_runtime_bitmap_type_from_texture_extern(texture->source_extern);
				if (shader_bitmap_type_from_texture_mode(texture->mode) != extern_bitmap_type)
				{
					error(_error_category_shaders, _error_silent, "### ERROR shader pass '%s' texture #%d (implementation #%d) extern bitmap %s (type= %s) is incompatible with the designated texture mode %s (type= %s)",
						tag_get_name(shader_pass_index), texture_index, implementation_index, shader_texture_extern_get_string(texture->source_extern),
						bitmap_type_get_string((short)shader_bitmap_type_from_texture_mode(texture->mode)), shader_texture_mode_get_string(texture->mode), bitmap_type_get_string((short)extern_bitmap_type));
					valid = false;
				}
			}
		}
	}

	return valid;
}

/* ---------- private code */

static char const *shader_property_get_string(long property_type, long *parameter_type)
{
	char const *result;

	switch (property_type)
	{
	case _shader_template_property_unused:
		if (parameter_type)
		{
			*parameter_type = NONE;
		}
		result = "UNUSED";
		break;
	case _shader_template_property_diffuse_map:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_bitmap;
		}
		result = "DIFFUSE MAP";
		break;
	case _shader_template_property_lightmap_emissive_map:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_bitmap;
		}
		result = "LIGHTMAP EMISSIVE MAP";
		break;
	case _shader_template_property_lightmap_emissive_color:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_color;
		}
		result = "LIGHTMAP EMISSIVE COLOR";
		break;
	case _shader_template_property_lightmap_emissive_power:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_value;
		}
		result = "LIGHTMAP EMISSIVE POWER";
		break;
	case _shader_template_property_lightmap_resolution_scale:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_value;
		}
		result = "LIGHTMAP RESOLUTION SCALE";
		break;
	case _shader_template_property_lightmap_half_life:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_value;
		}
		result = "LIGHTMAP HALF LIFE";
		break;
	case _shader_template_property_lightmap_diffuse_scale:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_value;
		}
		result = "LIGHTMAP DIFFUSE SCALE";
		break;
	case _shader_template_property_lightmap_foliage_scale:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_value;
		}
		result = "LIGHTMAP FOLIAGE SCALE";
		break;
	case _shader_template_property_lightmap_alphatest_map:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_bitmap;
		}
		result = "LIGHTMAP ALPHATEST MAP";
		break;
	case _shader_template_property_lightmap_translucent_map:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_bitmap;
		}
		result = "LIGHTMAP TRANSLUCENT MAP";
		break;
	case _shader_template_property_lightmap_translucent_color:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_color;
		}
		result = "LIGHTMAP TRANSLUCENT COLOR";
		break;
	case _shader_template_property_lightmap_translucent_alpha:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_value;
		}
		result = "LIGHTMAP TRANSLUCENT ALPHA";
		break;
	case _shader_template_property_active_camo_map:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_bitmap;
		}
		result = "ACTIVE CAMO MAP";
		break;
	default:
		result = "UNKNOWN";
		break;
	}

	return result;
}

static char const *shader_layer_get_string(long layer)
{
	char const *result;

	switch (layer)
	{
	case _shader_postprocess_layer_texture_accumulate:
		result = "TEXACCUM";
		break;
	case _shader_postprocess_layer_environment_map:
		result = "ENVMAP";
		break;
	case _shader_postprocess_layer_self_illumination:
		result = "SELFILLUMINATION";
		break;
	case _shader_postprocess_layer_overlay:
		result = "OVERLAY";
		break;
	case _shader_postprocess_layer_transparent:
		result = "TRANSPARENT";
		break;
	case _shader_postprocess_layer_lightmap_indirect:
		result = "LIGHTMAP-INDIRECT";
		break;
	case _shader_postprocess_layer_diffuse:
		result = "LIGHT-DIFFUSE";
		break;
	case _shader_postprocess_layer_specular:
		result = "LIGHT-SPECULAR";
		break;
	case _shader_postprocess_layer_light_albedo:
		result = "LIGHT-ALBEDO";
		break;
	case _shader_postprocess_layer_shadow_generate:
		result = "SHADOW-GENERATE";
		break;
	case _shader_postprocess_layer_shadow_apply:
		result = "SHADOW-APPLY";
		break;
	default:
		result = "UNKNOWN";
		break;
	}

	return result;
}

static char const *shader_texture_mode_get_string(long texture_mode)
{
	char const *result;

	switch (texture_mode)
	{
	case _pixel_shader_texture_mode_2d:
		result = "2D";
		break;
	case _pixel_shader_texture_mode_3d:
		result = "3D";
		break;
	case _pixel_shader_texture_mode_cube_map:
		result = "CUBE MAP";
		break;
	case _pixel_shader_texture_mode_passthrough:
		result = "PASSTHROUGH";
		break;
	case _pixel_shader_texture_mode_texkill:
		result = "TEXKILL";
		break;
	case _pixel_shader_texture_mode_2d_dependent_ar:
		result = "DEPENDENT AR";
		break;
	case _pixel_shader_texture_mode_2d_dependent_gb:
		result = "DEPENDENT GB";
		break;
	case _pixel_shader_texture_mode_2d_bumpenv:
		result = "BUMPENV";
		break;
	case _pixel_shader_texture_mode_2d_bumpenv_luminance:
		result = "BUMPENV LUMINANCE";
		break;
	case _pixel_shader_texture_mode_3d_brdf:
		result = "BRDF";
		break;
	case _pixel_shader_texture_mode_dot_product:
		result = "DOT";
		break;
	case _pixel_shader_texture_mode_dot_product_2d:
		result = "DOT 2D";
		break;
	case _pixel_shader_texture_mode_dot_product_3d:
		result = "DOT 3D";
		break;
	case _pixel_shader_texture_mode_dot_product_cube_map:
		result = "DOT CUBE MAP";
		break;
	case _pixel_shader_texture_mode_dot_product_zw:
		result = "DOT ZW";
		break;
	case _pixel_shader_texture_mode_dot_reflect_diffuse:
		result = "DOT REFLECT DIFFUSE";
		break;
	case _pixel_shader_texture_mode_dot_reflect_specular:
		result = "DOT REFLECT SPECULAR";
		break;
	case _pixel_shader_texture_mode_dot_reflect_specular_const:
		result = "DOT REFLECT SPECULAR CONST";
		break;
	case _pixel_shader_texture_mode_none:
		result = "NONE";
		break;
	default:
		result = "UNKNOWN";
		break;
	}

	return result;
}

static char const *shader_texture_extern_get_string(long texture_extern)
{
	char const *result;

	switch (texture_extern)
	{
	case _shader_texture_extern_none:
		result = "NONE";
		break;
	case _shader_texture_extern_vector_normalization:
		result = "VECTOR NORMALIZATION";
		break;
	case _shader_texture_extern_bump_accumulation:
		result = "BUMPACCUM";
		break;
	case _shader_texture_extern_target_texture_accumulate:
		result = "TEXACCUM";
		break;
	case _shader_texture_extern_utility_buffer:
		result = "UTILITY";
		break;
	case _shader_texture_extern_target_frame_buffer:
		result = "LIGHTACCUM";
		break;
	case _shader_texture_extern_target_z:
		result = "Z";
		break;
	case _shader_texture_extern_front_buffer:
		result = "FRONTBUFFER";
		break;
	case _shader_texture_extern_target_shadow:
		result = "SHADOW";
		break;
	case _shader_texture_extern_light_falloff:
		result = "LIGHT FALLOFF";
		break;
	case _shader_texture_extern_light_gel:
		result = "LIGHT GEL";
		break;
	case _shader_texture_extern_lightmap:
		result = "LIGHTMAP";
		break;
	case _shader_texture_extern_light_falloff_or_gel:
		result = "E3 LIGHT TACO - do not use!";
		break;
	case _shader_texture_extern_shadow_buffer:
		result = "SHADOW BUFFER";
		break;
	case _shader_texture_extern_gradient_separate:
		result = "GRADIENT-SEPARATE";
		break;
	case _shader_texture_extern_gradient_product:
		result = "GRADIENT-PRODUCT";
		break;
	case _shader_texture_extern_hud_bitmap:
		result = "HUD-BITMAP";
		break;
	case _shader_texture_extern_active_camo:
	case _shader_texture_extern_active_camo_bump:
		result = "ACTIVE CAMO";
		break;
	case _shader_texture_extern_texture_camera:
		result = "TEXTURE CAMERA";
		break;
	case _shader_texture_extern_water_reflection:
		result = "WATER REFLECTION";
		break;
	case _shader_texture_extern_water_refraction:
		result = "WATER REFRACTION";
		break;
	case _shader_texture_extern_auxiliary1:
		result = "AUX1";
		break;
	case _shader_texture_extern_auxiliary2:
		result = "AUX2";
		break;
	case _shader_texture_extern_particle_distortion:
		result = "PARTICLE DISTORTION";
		break;
	case _shader_texture_extern_convolution1:
		result = "CONVOLUTION1";
		break;
	case _shader_texture_extern_convolution2:
		result = "CONVOLUTION2";
		break;
	case _shader_texture_extern_first_person_scope:
		result = "FIRST-PERSON SCOPE";
		break;
	default:
		result = "UNKNOWN";
		break;
	}

	return result;
}

static char const *shader_parameter_type_get_string(long parameter_type)
{
	char const *result;

	switch (parameter_type)
	{
	case _shader_parameter_type_bitmap:
		result = "BITMAP";
		break;
	case _shader_parameter_type_value:
		result = "VALUE";
		break;
	case _shader_parameter_type_color:
		result = "COLOR";
		break;
	case _shader_parameter_type_switch:
		result = "SWITCH";
		break;
	default:
		result = "UNKNOWN";
		break;
	}

	return result;
}

static bool compare_temp_constants(void const *a, void const *b, void const *compare_data)
{
	return ((s_temp_parameter const *)a)->name > ((s_temp_parameter const *)b)->name;
}

/* The external blocks are the ones of a light response that is used together with a template. */
static bool shader_validate_parameters(long tag_index, char const *tag_group_string, tag_block const *properties_block, tag_block const *categories_block, tag_block const *levels_of_detail_block, tag_block const *external_categories_block, tag_block const *external_levels_of_detail_block)
{
	s_temp_parameter temp_parameters[k_maximum_temp_parameters];
	bool valid = true;
	long temp_parameter_index;
	long temp_parameter_count = 0;

	match_assert(THIS_FILE, 750, tag_group_string);
	match_assert(THIS_FILE, 751, categories_block);
	match_assert(THIS_FILE, 752, levels_of_detail_block);

	for (long source_index = 0; source_index < 2; source_index++)
	{
		tag_block const *categories = source_index == 0 ? categories_block : external_categories_block;

		if (categories)
		{
			for (long category_index = 0; category_index < categories->count; category_index++)
			{
				s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(categories, category_index, s_shader_template_category);

				for (long parameter_index = 0; parameter_index < category->parameters.count; parameter_index++)
				{
					s_shader_template_parameter *parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter);
					s_temp_parameter *temp_parameter = &temp_parameters[temp_parameter_count++];

					match_vassert(THIS_FILE, 778, temp_parameter_count<NUMBEROF(temp_parameters), "must increase the size of the temp_parameter array");

					temp_parameter->name = parameter->name;
					temp_parameter->type = parameter->type;
					temp_parameter->category_index = category_index;
					temp_parameter->parameter_index = parameter_index;
					temp_parameter->flags = &parameter->flags;
					temp_parameter->valid = true;
					temp_parameter->referenced = false;
					temp_parameter->internal = source_index == 0;
					temp_parameter->animated = TEST_FLAG(parameter->flags, 0);
					temp_parameter->bitmap_scale = (long)parameter->bitmap_scale;
				}
			}
		}
	}

	qsort_elements(temp_parameters, temp_parameter_count, sizeof(s_temp_parameter), compare_temp_constants, NULL);

	for (temp_parameter_index = 0; temp_parameter_index < temp_parameter_count; temp_parameter_index++)
	{
		s_temp_parameter *temp_parameter = &temp_parameters[temp_parameter_index];

		if (temp_parameter->name == _string_id_empty_string && temp_parameter->internal)
		{
			error(_error_category_shaders, _error_silent, "### ERROR %s '%s' has unnamed parameter", tag_group_string, tag_get_name(tag_index));
			temp_parameter->valid = false;
			valid = false;
		}
		else if (temp_parameter_index > 0 && temp_parameters[temp_parameter_index - 1].name == temp_parameter->name)
		{
			error(_error_category_shaders, _error_silent, "### ERROR %s '%s' has duplicate parameter name \"%s\"", tag_group_string, tag_get_name(tag_index), string_id_get_string_const(temp_parameters[temp_parameter_index - 1].name));
			temp_parameters[temp_parameter_index - 1].valid = false;
			valid = false;

			if (!temp_parameters[temp_parameter_index - 1].internal || !temp_parameter->internal)
			{
				error(_error_category_shaders, _error_silent, "(the preceeding error may be caused by conflicts between the shader template and light response)");
			}
		}
		else if (temp_parameter->type == _shader_parameter_type_bitmap && temp_parameter->animated && (real)temp_parameter->bitmap_scale == 0.0f)
		{
			error(_error_category_shaders, _error_silent, "### ERROR %s '%s' has animated bitmap parameter '%s' with default scale zero", tag_group_string, tag_get_name(tag_index), string_id_get_string_const(temp_parameter->name));
			temp_parameter->valid = false;
			valid = false;
		}
	}

	for (temp_parameter_index = 0; temp_parameter_index < temp_parameter_count; temp_parameter_index++)
	{
		s_temp_parameter *temp_parameter = &temp_parameters[temp_parameter_index];

		if (temp_parameter->valid)
		{
			for (long source_index = 0; source_index < 2; source_index++)
			{
				tag_block const *levels_of_detail = source_index == 0 ? levels_of_detail_block : external_levels_of_detail_block;

				if (levels_of_detail)
				{
					for (long level_of_detail_index = 0; level_of_detail_index < levels_of_detail->count; level_of_detail_index++)
					{
						s_shader_template_level_of_detail const *level_of_detail = TAG_BLOCK_GET_ELEMENT(levels_of_detail, level_of_detail_index, s_shader_template_level_of_detail);

						for (long pass_index = 0; pass_index < level_of_detail->passes.count; pass_index++)
						{
							s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&level_of_detail->passes, pass_index, s_shader_template_pass_reference);

							if (pass_reference->shader_pass.index != NONE)
							{
								s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass_reference->shader_pass.index);

								for (long pass_parameter_index = 0; pass_parameter_index < pass->parameters.count; pass_parameter_index++)
								{
									s_shader_pass_parameter const *pass_parameter = TAG_BLOCK_GET_ELEMENT(&pass->parameters, pass_parameter_index, s_shader_pass_parameter);

									if (pass_parameter->name == temp_parameter->name)
									{
										word pass_parameter_type = pass_parameter->type;

										if (pass_parameter_type != temp_parameter->type)
										{
											error(_error_category_shaders, _error_silent, "### ERROR %s '%s' parameter \"%s\" is type %s but references pass '%s' parameter of type '%s'",
												tag_group_string, tag_get_name(tag_index), string_id_get_string_const(temp_parameter->name), shader_parameter_type_get_string(temp_parameter->type),
												tag_get_name(pass_reference->shader_pass.index), shader_parameter_type_get_string(pass_parameter_type));
											valid = false;
										}
										else if (pass_parameter->source_extern != 0)
										{
											error(_error_category_shaders, _error_silent, "### ERROR %s '%s' parameter \"%s\" overrides pass '%s' parameter with source extern",
												tag_group_string, tag_get_name(tag_index), string_id_get_string_const(temp_parameter->name), tag_get_name(pass_reference->shader_pass.index));
											valid = false;
										}

										temp_parameter->referenced = true;
										*temp_parameter->flags |= FLAG(_shader_template_parameter_runtime_referenced_bit);
									}
								}
							}
						}
					}
				}
			}

			if (properties_block)
			{
				for (long property_index = 0; property_index < properties_block->count; property_index++)
				{
					s_shader_template_property const *property = TAG_BLOCK_GET_ELEMENT(properties_block, property_index, s_shader_template_property);

					if (property->parameter_name == temp_parameter->name)
					{
						temp_parameter->referenced = true;
						*temp_parameter->flags |= FLAG(_shader_template_parameter_runtime_referenced_bit);
					}
				}
			}
		}
	}

	if (properties_block)
	{
		unsigned long property_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_shader_template_property_count)];

		csmemset(property_bitvector, 0, sizeof(property_bitvector));

		for (long property_index = 0; property_index < properties_block->count; property_index++)
		{
			s_shader_template_property const *property = TAG_BLOCK_GET_ELEMENT(properties_block, property_index, s_shader_template_property);

			s_temp_parameter const *temp_parameter;
			bool found = false;

			for (temp_parameter_index = 0; temp_parameter_index < temp_parameter_count; temp_parameter_index++)
			{
				temp_parameter = &temp_parameters[temp_parameter_index];

				if (temp_parameter->name == property->parameter_name && temp_parameter->internal)
				{
					found = true;
					break;
				}
			}

			if (found)
			{
				long expected_type = NONE;
				char const *property_name = shader_property_get_string(property->type, &expected_type);

				if (temp_parameter->type != expected_type)
				{
					error(_error_category_shaders, _error_silent, "### ERROR %s '%s' has %s property associated with \"%s\", parameter of type %s, expected type %s",
						tag_group_string, tag_get_name(tag_index), property_name, string_id_get_string_const(property->parameter_name),
						shader_parameter_type_get_string(temp_parameter->type), shader_parameter_type_get_string(expected_type));
					valid = false;
				}
			}
			else
			{
				error(_error_category_shaders, _error_silent, "### ERROR %s '%s' has %s property with unknown parameter name \"%s\"",
					tag_group_string, tag_get_name(tag_index), shader_property_get_string(property->type, NULL), string_id_get_string_const(property->parameter_name));
				valid = false;
			}

			if (!BIT_VECTOR_TEST_FLAG(property_bitvector, property->type))
			{
				BIT_VECTOR_SET_FLAG(property_bitvector, property->type, true);
			}
			else
			{
				error(_error_category_shaders, _error_silent, "### ERROR %s '%s' has %s property associated with multiple parameters", tag_group_string, tag_get_name(tag_index), shader_property_get_string(property->type, NULL));
				valid = false;
			}
		}
	}

	return valid;
}
