/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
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

#define THIS_FILE "..\\shaders\\shader_validation.cpp"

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
	s_shader_template_definition *shader_template;
	long template_light_response_index;
	bool valid;
	bool skip_validation;

	match_assert(THIS_FILE, 63, shader);
	shader_template = NULL;
	template_light_response_index = NONE;
	valid = true;
	skip_validation = false;

	if (shader->shader_template.index != NONE)
	{
		shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.index);

		if (TEST_FLAG(shader_template->runtime_flags, _shader_template_runtime_invalid_bit))
		{
			error(_error_category_shaders, _error_silent, c_string_resource(2463).c_str(), c_string_converter(tag_get_name(shader_index)).get_wide(), c_string_converter(tag_get_name(shader->shader_template.index)).get_wide());
			valid = false;
			skip_validation = true;
		}

		template_light_response_index = shader_template->light_response.index;
	}
	else
	{
		error(_error_category_shaders, _error_silent, c_string_resource(2464).c_str(), c_string_converter(tag_get_name(shader_index)).get_wide());
		valid = false;
		skip_validation = true;
	}

	if (shader->light_response.index != NONE)
	{
		s_shader_light_response_definition const *light_response = (s_shader_light_response_definition const *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, shader->light_response.index);

		if (TEST_FLAG(light_response->runtime_flags, _shader_template_runtime_invalid_bit))
		{
			error(_error_category_shaders, _error_silent, c_string_resource(2465).c_str(), c_string_converter(tag_get_name(shader_index)).get_wide(), c_string_converter(tag_get_name(shader->light_response.index)).get_wide());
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

			match_assert(THIS_FILE, 138, shader_template);

			for (index = 0; index < shader_template->external_light_responses[_external_light_responses_invalid].count; index++)
			{
				long light_response_index = *TAG_BLOCK_GET_ELEMENT(&shader_template->external_light_responses[_external_light_responses_invalid], index, long);

				match_assert(THIS_FILE, 144, light_response_index!=NONE);
				if (light_response_index == shader->light_response.index)
				{
					invalid_pair = true;
					break;
				}
			}

			for (index = 0; index < shader_template->external_light_responses[_external_light_responses_valid].count; index++)
			{
				long light_response_index = *TAG_BLOCK_GET_ELEMENT(&shader_template->external_light_responses[_external_light_responses_valid], index, long);

				match_assert(THIS_FILE, 157, light_response_index!=NONE);
				if (light_response_index == shader->light_response.index)
				{
					valid_pair = true;
					break;
				}
			}

			match_assert(THIS_FILE, 166, !(invalid_pair && valid_pair));

			if (!invalid_pair && !valid_pair)
			{
				s_shader_light_response_definition const *light_response = (s_shader_light_response_definition const *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, shader->light_response.index);

				if (shader_validate_parameters(shader_index, "shader", NULL, &shader_template->categories, &shader_template->levels_of_detail, &light_response->categories, &light_response->levels_of_detail))
				{
					long new_index = tag_block_add_element(&shader_template->external_light_responses[_external_light_responses_valid]);
					long *new_light_response_index = TAG_BLOCK_GET_ELEMENT(&shader_template->external_light_responses[_external_light_responses_valid], new_index, long);

					*new_light_response_index = shader->light_response.index;
				}
				else
				{
					error(_error_category_shaders, _error_silent, c_string_resource(2466).c_str(), c_string_resource(2467), c_string_resource(2468),
						tag_get_name(shader_index), tag_get_name(shader->shader_template.index), tag_get_name(shader->light_response.index));
					valid = false;
					skip_validation = true;
					invalid_pair = true;
					long new_index = tag_block_add_element(&shader_template->external_light_responses[_external_light_responses_invalid]);
					long *new_light_response_index = TAG_BLOCK_GET_ELEMENT(&shader_template->external_light_responses[_external_light_responses_invalid], new_index, long);

					*new_light_response_index = shader->light_response.index;
				}
			}
			else if (invalid_pair)
			{
				error(_error_category_shaders, _error_silent, c_string_resource(2469).c_str(), c_string_converter(tag_get_name(shader_index)).get_wide());
				valid = false;
				skip_validation = true;
			}
		}
	}

	if (!skip_validation)
	{
		match_assert(THIS_FILE, 238, shader_template);

		for (long parameter_index = 0; parameter_index < shader->parameters.count; parameter_index++)
		{
			s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, parameter_index, s_shader_parameter);

			for (long other_parameter_index = parameter_index + 1; other_parameter_index < shader->parameters.count; other_parameter_index++)
			{
				s_shader_parameter const *other_parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, other_parameter_index, s_shader_parameter);

				if (other_parameter->name == parameter->name && other_parameter->type == parameter->type)
				{
					error(_error_category_shaders, _error_silent, c_string_resource(2470).c_str(), c_string_converter(tag_get_name(shader_index)).get_wide(), c_string_converter(string_id_get_string_const(parameter->name)).get_wide(), c_string_converter(shader_parameter_type_get_string(parameter->type)).get_wide());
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
						error(_error_category_shaders, _error_silent, c_string_resource(2471).c_str(), c_string_converter(tag_get_name(shader_index)).get_wide(), c_string_converter(string_id_get_string_const(parameter->name)).get_wide());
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
	s_shader_light_response_definition const *light_response;
	bool valid;
	bool skip_validation;

	match_assert(THIS_FILE, 310, shader_template);
	light_response = NULL;
	valid = true;
	skip_validation = false;

	if (shader_template->light_response.index != NONE)
	{
		light_response = (s_shader_light_response_definition const *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, shader_template->light_response.index);
		match_assert(THIS_FILE, 321, TEST_BIT(light_response->runtime_flags, _shader_template_runtime_postprocessed_bit));

		if (TEST_FLAG(light_response->runtime_flags, _shader_template_runtime_invalid_bit))
		{
			error(_error_category_shaders, _error_silent, c_string_resource(2472).c_str(), c_string_converter(tag_get_name(shader_template_index)).get_wide(), c_string_converter(tag_get_name(shader_template->light_response.index)).get_wide());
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

			/* every layer is valid: the test ends in "true" */
			if (pass_reference->layer == _shader_postprocess_layer_texture_accumulate
				|| pass_reference->layer == _shader_postprocess_layer_environment_map
				|| pass_reference->layer == _shader_postprocess_layer_self_illumination
				|| pass_reference->layer == _shader_postprocess_layer_overlay
				|| pass_reference->layer == _shader_postprocess_layer_transparent
				|| pass_reference->layer == _shader_postprocess_layer_lightmap_indirect
				|| pass_reference->layer == _shader_postprocess_layer_boom
				|| pass_reference->layer == _shader_postprocess_layer_fog
				|| true)
			{
				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 369, layer_bitvector), pass_reference->layer) && pass_reference->layer != _shader_postprocess_layer_transparent)
				{
					error(_error_category_shaders, _error_silent, c_string_resource(2473).c_str(), c_string_converter(tag_get_name(shader_template_index)).get_wide(), c_string_converter(shader_layer_get_string(pass_reference->layer)).get_wide(), level_of_detail_index);
					valid = false;
				}
				else
				{
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 385, layer_bitvector), pass_reference->layer, true);
				}
			}
			else
			{
				error(_error_category_shaders, _error_silent, c_string_resource(2474).c_str(), c_string_converter(tag_get_name(shader_template_index)).get_wide(), pass_reference->shader_pass.index != NONE ? c_string_resource(tag_get_name(pass_reference->shader_pass.index)) : c_string_resource(2475), c_string_converter(shader_layer_get_string(pass_reference->layer)).get_wide(), level_of_detail_index);
				valid = false;
			}

			if (pass_reference->shader_pass.index != NONE)
			{
				s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass_reference->shader_pass.index);

				match_assert(THIS_FILE, 409, TEST_BIT(pass->runtime_flags, _shader_pass_runtime_postprocessed_bit));

				if (TEST_FLAG(pass->runtime_flags, _shader_pass_runtime_invalid_bit))
				{
					error(_error_category_shaders, _error_silent, c_string_resource(2476).c_str(), c_string_converter(tag_get_name(shader_template_index)).get_wide(), c_string_converter(tag_get_name(pass_reference->shader_pass.index)).get_wide(), level_of_detail_index);
					valid = false;
					skip_validation = true;
				}
			}
			else
			{
				error(_error_category_shaders, _error_silent, c_string_resource(2477).c_str(), c_string_converter(tag_get_name(shader_template_index)).get_wide(), pass_index, level_of_detail_index);
				valid = false;
			}
		}
	}

	if (!skip_validation)
	{
		if (shader_validate_parameters(shader_template_index, "shader template", &shader_template->properties, &shader_template->categories, &shader_template->levels_of_detail, light_response ? &light_response->categories : NULL, light_response ? &light_response->levels_of_detail : NULL))
		{
		}
		else
		{
			valid = false;
		}
	}

	return valid;
}

bool shader_light_response_validate(long light_response_index)
{
	s_shader_light_response_definition const *light_response = (s_shader_light_response_definition const *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, light_response_index);
	bool valid;
	bool skip_validation;

	match_assert(THIS_FILE, 471, light_response);
	valid = true;
	skip_validation = false;

	for (long level_of_detail_index = 0; level_of_detail_index < light_response->levels_of_detail.count; level_of_detail_index++)
	{
		s_shader_template_level_of_detail const *level_of_detail = TAG_BLOCK_GET_ELEMENT(&light_response->levels_of_detail, level_of_detail_index, s_shader_template_level_of_detail);

		for (long pass_index = 0; pass_index < level_of_detail->passes.count; pass_index++)
		{
			s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&level_of_detail->passes, pass_index, s_shader_template_pass_reference);
			unsigned long layer_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_shader_postprocess_layer_count)];

			/* cleared for each pass: two passes of one layer are never found */
			csmemset(layer_bitvector, 0, sizeof(layer_bitvector));

			if (pass_reference->layer == _shader_postprocess_layer_diffuse
				|| pass_reference->layer == _shader_postprocess_layer_specular
				|| pass_reference->layer == _shader_postprocess_layer_light_albedo
				|| pass_reference->layer == _shader_postprocess_layer_shadow_generate
				|| pass_reference->layer == _shader_postprocess_layer_shadow_apply)
			{
				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 498, layer_bitvector), pass_reference->layer))
				{
					error(_error_category_shaders, _error_silent, c_string_resource(2478).c_str(), c_string_converter(tag_get_name(light_response_index)).get_wide(), c_string_converter(shader_layer_get_string(pass_reference->layer)).get_wide(), level_of_detail_index);
					valid = false;
				}
				else
				{
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 514, layer_bitvector), pass_reference->layer, true);
				}
			}
			else
			{
				error(_error_category_shaders, _error_silent, c_string_resource(2479).c_str(), c_string_converter(tag_get_name(light_response_index)).get_wide(), pass_reference->shader_pass.index != NONE ? c_string_resource(tag_get_name(pass_reference->shader_pass.index)) : c_string_resource(2475), c_string_converter(shader_layer_get_string(pass_reference->layer)).get_wide(), level_of_detail_index);
				valid = false;
			}

			if (pass_reference->shader_pass.index != NONE)
			{
				s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass_reference->shader_pass.index);

				match_assert(THIS_FILE, 538, TEST_BIT(pass->runtime_flags, _shader_pass_runtime_postprocessed_bit));

				if (TEST_FLAG(pass->runtime_flags, _shader_pass_runtime_invalid_bit))
				{
					error(_error_category_shaders, _error_silent, c_string_resource(2480).c_str(), c_string_converter(tag_get_name(light_response_index)).get_wide(), c_string_converter(tag_get_name(pass_reference->shader_pass.index)).get_wide(), level_of_detail_index);
					valid = false;
					skip_validation = true;
				}
			}
			else
			{
				error(_error_category_shaders, _error_silent, c_string_resource(2481).c_str(), c_string_converter(tag_get_name(light_response_index)).get_wide(), pass_index, level_of_detail_index);
				valid = false;
			}
		}
	}

	if (!skip_validation)
	{
		if (shader_validate_parameters(light_response_index, "light response", NULL, &light_response->categories, &light_response->levels_of_detail, NULL, NULL))
		{
		}
		else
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
	long temp_parameter_count;

	match_assert(THIS_FILE, 601, pass);
	temp_parameter_count = 0;

	for (long parameter_index = 0; parameter_index < pass->parameters.count; parameter_index++)
	{
		s_shader_pass_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&pass->parameters, parameter_index, s_shader_pass_parameter);
		s_temp_parameter *temp_parameter = &temp_parameters[temp_parameter_count++];

		match_vassert(THIS_FILE, 615, temp_parameter_count<NUMBEROF(temp_parameters), "must increase the size of the temp_parameter array");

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

	for (long temp_parameter_index = 0; temp_parameter_index < temp_parameter_count; temp_parameter_index++)
	{
		if (temp_parameters[temp_parameter_index].name == _string_id_empty_string)
		{
			error(_error_category_shaders, _error_silent, c_string_resource(2482).c_str(), c_string_converter(tag_get_name(shader_pass_index)).get_wide());
			temp_parameters[temp_parameter_index].valid = false;
			valid = false;
		}
		else if (temp_parameter_index > 0 && temp_parameters[temp_parameter_index - 1].name == temp_parameters[temp_parameter_index].name)
		{
			error(_error_category_shaders, _error_silent, c_string_resource(2483).c_str(), c_string_converter(tag_get_name(shader_pass_index)).get_wide(), c_string_converter(string_id_get_string_const(temp_parameters[temp_parameter_index - 1].name)).get_wide());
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
			long texture_bitmap_type = NONE;
			long texture_source = NONE;

			if (texture->source_extern == _shader_texture_extern_none)
			{
				if (texture->source_parameter_name == _string_id_empty_string)
				{
					if (shader_bitmap_type_from_texture_mode(texture->mode) != NONE)
					{
						error(_error_category_shaders, _error_silent, c_string_resource(2484).c_str(), c_string_converter(tag_get_name(shader_pass_index)).get_wide(), texture_index, implementation_index);
						valid = false;
					}
				}
				else
				{
					bool found = false;
					long temp_parameter_index;

					for (temp_parameter_index = 0; temp_parameter_index < temp_parameter_count; temp_parameter_index++)
					{
						s_temp_parameter *temp_parameter = &temp_parameters[temp_parameter_index];

						if (temp_parameter->valid && temp_parameter->name == texture->source_parameter_name && temp_parameter->type == _shader_parameter_type_bitmap)
						{
							found = true;
							temp_parameters[temp_parameter_index].referenced = true;
							break;
						}
					}

					if (found)
					{
						long parameter_index = temp_parameters[temp_parameter_index].parameter_index;
						s_shader_pass_parameter *parameter = TAG_BLOCK_GET_ELEMENT(&pass->parameters, parameter_index, s_shader_pass_parameter);

						texture_bitmap_type = shader_bitmap_type_from_texture_mode(texture->mode);
						texture_source = 0;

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
								match_unreachable(THIS_FILE, 757);
							}

							if (bitmap_type != texture_bitmap_type)
							{
								error(_error_category_shaders, _error_silent, c_string_resource(2485).c_str(), c_string_converter(tag_get_name(shader_pass_index)).get_wide(), texture_index, implementation_index, c_string_converter(string_id_get_string_const(parameter->name)).get_wide(), c_string_converter(tag_get_name(parameter->default_bitmap.index)).get_wide(), c_string_converter(bitmap_type_get_string((short)bitmap_type)).get_wide(), c_string_converter(shader_texture_mode_get_string(texture->mode)).get_wide(), c_string_converter(bitmap_type_get_string((short)texture_bitmap_type)).get_wide());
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
								match_unreachable(THIS_FILE, 801);
							}

							if (!resolve_tag_reference(&parameter->default_bitmap))
							{
								valid = false;
							}

							if (!valid)
							{
								error(_error_category_shaders, _error_silent, c_string_resource(2486).c_str(), c_string_converter(tag_get_name(shader_pass_index)).get_wide(), texture_index, implementation_index, c_string_converter(string_id_get_string_const(parameter->name)).get_wide());
							}
						}
					}
					else
					{
						error(_error_category_shaders, _error_silent, c_string_resource(2487).c_str(), c_string_converter(tag_get_name(shader_pass_index)).get_wide(), texture_index, implementation_index, c_string_converter(string_id_get_string_const(texture->source_parameter_name)).get_wide());
						valid = false;
					}
				}
			}
			else
			{
				if (texture->source_parameter_name != _string_id_empty_string)
				{
					error(_error_category_shaders, _error_silent, c_string_resource(2488).c_str(), c_string_converter(tag_get_name(shader_pass_index)).get_wide(), texture_index, implementation_index, c_string_converter(string_id_get_string_const(texture->source_parameter_name)).get_wide());
				}

				texture_bitmap_type = shader_runtime_bitmap_type_from_texture_extern(texture->source_extern);
				texture_source = 1;

				if (shader_bitmap_type_from_texture_mode(texture->mode) != texture_bitmap_type)
				{
					error(_error_category_shaders, _error_silent, c_string_resource(2489).c_str(), c_string_converter(tag_get_name(shader_pass_index)).get_wide(), texture_index, implementation_index, c_string_converter(shader_texture_extern_get_string(texture->source_extern)).get_wide(), c_string_converter(bitmap_type_get_string((short)shader_bitmap_type_from_texture_mode(texture->mode))).get_wide(), c_string_converter(shader_texture_mode_get_string(texture->mode)).get_wide(), c_string_converter(bitmap_type_get_string((short)texture_bitmap_type)).get_wide());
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
	switch (property_type)
	{
	case _shader_template_property_unused:
		if (parameter_type)
		{
			*parameter_type = NONE;
		}
		return "UNUSED";
	case _shader_template_property_diffuse_map:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_bitmap;
		}
		return "DIFFUSE MAP";
	case _shader_template_property_lightmap_emissive_map:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_bitmap;
		}
		return "LIGHTMAP EMISSIVE MAP";
	case _shader_template_property_lightmap_emissive_color:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_color;
		}
		return "LIGHTMAP EMISSIVE COLOR";
	case _shader_template_property_lightmap_emissive_power:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_value;
		}
		return "LIGHTMAP EMISSIVE POWER";
	case _shader_template_property_lightmap_resolution_scale:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_value;
		}
		return "LIGHTMAP RESOLUTION SCALE";
	case _shader_template_property_lightmap_half_life:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_value;
		}
		return "LIGHTMAP HALF LIFE";
	case _shader_template_property_lightmap_diffuse_scale:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_value;
		}
		return "LIGHTMAP DIFFUSE SCALE";
	case _shader_template_property_lightmap_foliage_scale:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_value;
		}
		return "LIGHTMAP FOLIAGE SCALE";
	case _shader_template_property_lightmap_alphatest_map:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_bitmap;
		}
		return "LIGHTMAP ALPHATEST MAP";
	case _shader_template_property_lightmap_translucent_map:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_bitmap;
		}
		return "LIGHTMAP TRANSLUCENT MAP";
	case _shader_template_property_lightmap_translucent_color:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_color;
		}
		return "LIGHTMAP TRANSLUCENT COLOR";
	case _shader_template_property_lightmap_translucent_alpha:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_value;
		}
		return "LIGHTMAP TRANSLUCENT ALPHA";
	case _shader_template_property_active_camo_map:
		if (parameter_type)
		{
			*parameter_type = _shader_parameter_type_bitmap;
		}
		return "ACTIVE CAMO MAP";
	default:
		return "UNKNOWN";
	}
}

static char const *shader_layer_get_string(long layer)
{
	switch (layer)
	{
	case _shader_postprocess_layer_texture_accumulate:
		return "TEXACCUM";
	case _shader_postprocess_layer_environment_map:
		return "ENVMAP";
	case _shader_postprocess_layer_self_illumination:
		return "SELFILLUMINATION";
	case _shader_postprocess_layer_overlay:
		return "OVERLAY";
	case _shader_postprocess_layer_transparent:
		return "TRANSPARENT";
	case _shader_postprocess_layer_lightmap_indirect:
		return "LIGHTMAP-INDIRECT";
	case _shader_postprocess_layer_diffuse:
		return "LIGHT-DIFFUSE";
	case _shader_postprocess_layer_specular:
		return "LIGHT-SPECULAR";
	case _shader_postprocess_layer_light_albedo:
		return "LIGHT-ALBEDO";
	case _shader_postprocess_layer_shadow_generate:
		return "SHADOW-GENERATE";
	case _shader_postprocess_layer_shadow_apply:
		return "SHADOW-APPLY";
	default:
		return "UNKNOWN";
	}
}

static char const *shader_texture_mode_get_string(long texture_mode)
{
	switch (texture_mode)
	{
	case _pixel_shader_texture_mode_2d:
		return "2D";
	case _pixel_shader_texture_mode_3d:
		return "3D";
	case _pixel_shader_texture_mode_cube_map:
		return "CUBE MAP";
	case _pixel_shader_texture_mode_passthrough:
		return "PASSTHROUGH";
	case _pixel_shader_texture_mode_texkill:
		return "PASSTHROUGH_DIVW";
	case _pixel_shader_texture_mode_2d_dependent_ar:
		return "DEPENDENT AR";
	case _pixel_shader_texture_mode_2d_dependent_gb:
		return "DEPENDENT GB";
	case _pixel_shader_texture_mode_2d_bumpenv:
		return "BUMPENV";
	case _pixel_shader_texture_mode_2d_bumpenv_luminance:
		return "BUMPENV LUMINANCE";
	case _pixel_shader_texture_mode_3d_brdf:
		return "BRDF";
	case _pixel_shader_texture_mode_dot_product:
		return "DOT";
	case _pixel_shader_texture_mode_dot_product_2d:
		return "DOT 2D";
	case _pixel_shader_texture_mode_dot_product_3d:
		return "DOT 3D";
	case _pixel_shader_texture_mode_dot_product_cube_map:
		return "DOT CUBE MAP";
	case _pixel_shader_texture_mode_dot_product_zw:
		return "DOT ZW";
	case _pixel_shader_texture_mode_dot_reflect_diffuse:
		return "DOT REFLECT DIFFUSE";
	case _pixel_shader_texture_mode_dot_reflect_specular:
		return "DOT REFLECT SPECULAR";
	case _pixel_shader_texture_mode_dot_reflect_specular_const:
		return "DOT REFLECT SPECULAR CONST";
	case _pixel_shader_texture_mode_none:
		return "NONE";
	default:
		return "UNKNOWN";
	}
}

static char const *shader_texture_extern_get_string(long texture_extern)
{
	switch (texture_extern)
	{
	case _shader_texture_extern_none:
		return "NONE";
	case _shader_texture_extern_vector_normalization:
		return "VECTOR NORMALIZATION";
	case _shader_texture_extern_bump_accumulation:
		return "BUMPACCUM";
	case _shader_texture_extern_target_texture_accumulate:
		return "TEXACCUM";
	case _shader_texture_extern_utility_buffer:
		return "UTILITY";
	case _shader_texture_extern_target_frame_buffer:
		return "LIGHTACCUM";
	case _shader_texture_extern_target_z:
		return "Z";
	case _shader_texture_extern_front_buffer:
		return "FRONTBUFFER";
	case _shader_texture_extern_target_shadow:
		return "SHADOW";
	case _shader_texture_extern_light_falloff:
		return "LIGHT FALLOFF";
	case _shader_texture_extern_light_gel:
		return "LIGHT GEL";
	case _shader_texture_extern_lightmap:
		return "LIGHTMAP";
	case _shader_texture_extern_light_falloff_or_gel:
		return "E3 LIGHT TACO - do not use!";
	case _shader_texture_extern_shadow_buffer:
		return "SHADOW BUFFER";
	case _shader_texture_extern_gradient_separate:
		return "GRADIENT-SEPARATE";
	case _shader_texture_extern_gradient_product:
		return "GRADIENT-PRODUCT";
	case _shader_texture_extern_hud_bitmap:
		return "HUD-BITMAP";
	case _shader_texture_extern_active_camo:
		return "ACTIVE CAMO";
	case _shader_texture_extern_texture_camera:
		return "TEXTURE CAMERA";
	case _shader_texture_extern_water_reflection:
		return "WATER REFLECTION";
	case _shader_texture_extern_water_refraction:
		return "WATER REFRACTION";
	case _shader_texture_extern_auxiliary1:
		return "AUX1";
	case _shader_texture_extern_auxiliary2:
		return "AUX2";
	case _shader_texture_extern_particle_distortion:
		return "PARTICLE DISTORTION";
	case _shader_texture_extern_convolution1:
		return "CONVOLUTION1";
	case _shader_texture_extern_convolution2:
		return "CONVOLUTION2";
	case _shader_texture_extern_active_camo_bump:
		return "ACTIVE CAMO";
	case _shader_texture_extern_first_person_scope:
		return "FIRST-PERSON SCOPE";
	default:
		return "UNKNOWN";
	}
}

static char const *shader_parameter_type_get_string(long parameter_type)
{
	switch (parameter_type)
	{
	case _shader_parameter_type_bitmap:
		return "BITMAP";
	case _shader_parameter_type_value:
		return "VALUE";
	case _shader_parameter_type_color:
		return "COLOR";
	case _shader_parameter_type_switch:
		return "SWITCH";
	default:
		return "UNKNOWN";
	}
}

static bool compare_temp_constants(void const *a, void const *b, void const *compare_data)
{
	s_temp_parameter const *parameter_a = (s_temp_parameter const *)a;
	s_temp_parameter const *parameter_b = (s_temp_parameter const *)b;

	return parameter_a->name > parameter_b->name;
}

/* The external blocks are the ones of a light response that is used together with a template. */
static bool shader_validate_parameters(long tag_index, char const *tag_group_string, tag_block const *properties_block, tag_block const *categories_block, tag_block const *levels_of_detail_block, tag_block const *external_categories_block, tag_block const *external_levels_of_detail_block)
{
	bool valid = true;
	s_temp_parameter temp_parameters[k_maximum_temp_parameters];
	long temp_parameter_count = 0;

	match_assert(THIS_FILE, 925, tag_group_string);
	match_assert(THIS_FILE, 926, categories_block);
	match_assert(THIS_FILE, 927, levels_of_detail_block);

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

					match_vassert(THIS_FILE, 953, temp_parameter_count<NUMBEROF(temp_parameters), "must increase the size of the temp_parameter array");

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

	for (long temp_parameter_index = 0; temp_parameter_index < temp_parameter_count; temp_parameter_index++)
	{
		s_temp_parameter *temp_parameter = &temp_parameters[temp_parameter_index];

		if (temp_parameter->name == _string_id_empty_string && temp_parameter->internal)
		{
			error(_error_category_shaders, _error_silent, c_string_resource(2490).c_str(), c_string_converter(tag_group_string).get_wide(), c_string_converter(tag_get_name(tag_index)).get_wide());
			temp_parameter->valid = false;
			valid = false;
		}
		else if (temp_parameter_index > 0 && temp_parameters[temp_parameter_index - 1].name == temp_parameter->name)
		{
			error(_error_category_shaders, _error_silent, c_string_resource(2491).c_str(), c_string_converter(tag_group_string).get_wide(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(string_id_get_string_const(temp_parameters[temp_parameter_index - 1].name)).get_wide());
			temp_parameters[temp_parameter_index - 1].valid = false;
			valid = false;

			if (!temp_parameters[temp_parameter_index - 1].internal || !temp_parameter->internal)
			{
				error(_error_category_shaders, _error_silent, c_string_resource(2492).c_str());
			}
		}
		else if (temp_parameter->type == _shader_parameter_type_bitmap && temp_parameter->animated && (real)temp_parameter->bitmap_scale == 0.0f)
		{
			error(_error_category_shaders, _error_silent, c_string_resource(2493).c_str(), c_string_converter(tag_group_string).get_wide(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(string_id_get_string_const(temp_parameter->name)).get_wide());
			temp_parameter->valid = false;
			valid = false;
		}
	}

	for (long temp_parameter_index = 0; temp_parameter_index < temp_parameter_count; temp_parameter_index++)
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

								match_assert(THIS_FILE, 1088, pass);

								for (long pass_parameter_index = 0; pass_parameter_index < pass->parameters.count; pass_parameter_index++)
								{
									s_shader_pass_parameter const *pass_parameter = TAG_BLOCK_GET_ELEMENT(&pass->parameters, pass_parameter_index, s_shader_pass_parameter);

									if (pass_parameter->name == temp_parameter->name)
									{
										if (pass_parameter->type != temp_parameter->type)
										{
											error(_error_category_shaders, _error_silent, c_string_resource(2494).c_str(), c_string_converter(tag_group_string).get_wide(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(string_id_get_string_const(temp_parameter->name)).get_wide(), c_string_converter(shader_parameter_type_get_string(temp_parameter->type)).get_wide(), c_string_converter(tag_get_name(pass_reference->shader_pass.index)).get_wide(), c_string_converter(shader_parameter_type_get_string(pass_parameter->type)).get_wide());
											valid = false;
										}
										else if (pass_parameter->source_extern != 0)
										{
											error(_error_category_shaders, _error_silent, c_string_resource(2495).c_str(), c_string_converter(tag_group_string).get_wide(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(string_id_get_string_const(temp_parameter->name)).get_wide(), c_string_converter(tag_get_name(pass_reference->shader_pass.index)).get_wide());
											valid = false;
										}

										temp_parameter->referenced = true;
										SET_FLAG(*temp_parameter->flags, _shader_template_parameter_runtime_referenced_bit, true);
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
						SET_FLAG(*temp_parameter->flags, _shader_template_parameter_runtime_referenced_bit, true);
					}
				}
			}
		}
	}

	if (properties_block)
	{
		long property_index;
		unsigned long property_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_shader_template_property_count)];

		csmemset(property_bitvector, 0, sizeof(property_bitvector));

		for (property_index = 0; property_index < properties_block->count; property_index++)
		{
			s_shader_template_property const *property = TAG_BLOCK_GET_ELEMENT(properties_block, property_index, s_shader_template_property);

			bool found = false;

			for (long temp_parameter_index = 0; temp_parameter_index < temp_parameter_count; temp_parameter_index++)
			{
				s_temp_parameter const *temp_parameter = &temp_parameters[temp_parameter_index];

				if (temp_parameter->name == property->parameter_name && temp_parameter->internal)
				{
					long expected_type = NONE;
					char const *property_name = shader_property_get_string(property->type, &expected_type);

					if (temp_parameter->type != expected_type)
					{
						error(_error_category_shaders, _error_silent, c_string_resource(2496).c_str(), c_string_converter(tag_group_string).get_wide(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(property_name).get_wide(), c_string_converter(string_id_get_string_const(property->parameter_name)).get_wide(), c_string_converter(shader_parameter_type_get_string(temp_parameter->type)).get_wide(), c_string_converter(shader_parameter_type_get_string(expected_type)).get_wide());
						valid = false;
					}

					string_id_get_string_const(property->parameter_name);
					found = true;
					break;
				}
			}

			if (!found)
			{
				error(_error_category_shaders, _error_silent, c_string_resource(2498).c_str(), c_string_converter(tag_group_string).get_wide(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(shader_property_get_string(property->type, NULL)).get_wide(), string_id_get_string_const(property->parameter_name));
				valid = false;
			}

			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1256, property_bitvector), property->type))
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1258, property_bitvector), property->type, true);
			}
			else
			{
				error(_error_category_shaders, _error_silent, c_string_resource(2499).c_str(), c_string_converter(tag_group_string).get_wide(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(shader_property_get_string(property->type, NULL)).get_wide());
				valid = false;
			}
		}
	}

	return valid;
}
