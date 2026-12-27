#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render_layers.h"
#include "shaders/shaders.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shaders\\shaders.cpp"

enum e_shader_component
{
	_shader_component_x_bit = 0,
	_shader_component_y_bit,
	_shader_component_z_bit,
	_shader_component_w_bit,
	k_shader_component_count
};

/* ---------- prototypes */

static real get_named_object_function(string_id name);
void shader_add_bitmap_tag_index(long bitmap_index, long maximum_bitmap_count, long *bitmap_count, long *bitmap_indices);

/* ---------- code */

long shader_postprocess_layer_to_render_layer(long postprocess_layer)
{
	long render_layer = NONE;

	switch (postprocess_layer)
	{
	case _shader_postprocess_layer_texture_accumulate: render_layer = _render_layer_texaccum; break;
	case _shader_postprocess_layer_environment_map: render_layer = _render_layer_environment_map; break;
	case _shader_postprocess_layer_self_illumination: render_layer = _render_layer_selfillumination; break;
	case _shader_postprocess_layer_overlay: render_layer = _render_layer_overlay; break;
	case _shader_postprocess_layer_transparent: render_layer = _render_layer_transparent; break;
	case _shader_postprocess_layer_lightmap_indirect: render_layer = _render_layer_lightmap_indirect; break;
	case _shader_postprocess_layer_spherical_harmonics_prt: render_layer = _render_layer_sh_prt; break;
	case _shader_postprocess_layer_water_edge_blend: render_layer = _render_layer_water_alpha; break;
	case _shader_postprocess_layer_diffuse: render_layer = _render_layer_lightaccum_diffuse; break;
	case _shader_postprocess_layer_specular: render_layer = _render_layer_lightaccum_specular; break;
	case _shader_postprocess_layer_light_albedo: render_layer = _render_layer_lightaccum_albedo; break;
	case _shader_postprocess_layer_shadow_generate: render_layer = _render_layer_shadow_buffer_generate; break;
	case _shader_postprocess_layer_shadow_apply: render_layer = _render_layer_shadow_buffer_apply; break;
	case _shader_postprocess_layer_boom: render_layer = _render_layer_selfibloomination; break;
	case _shader_postprocess_layer_fog: render_layer = _render_layer_fog; break;
	case _shader_postprocess_layer_active_camo: render_layer = _render_layer_active_camo; break;
	case _shader_postprocess_layer_active_camo_stencil_modulate: render_layer = _render_layer_active_camo_stencil_modulate; break;
	case _shader_postprocess_layer_decal: render_layer = _render_layer_decal; break;
	case _shader_postprocess_layer_hologram: render_layer = _render_layer_hologram; break;
	default: match_unreachable(THIS_FILE, 105);
	}

	return render_layer;
}

s_shader_light_response_definition const *shader_get_light_response_definition(long shader_template_index, long light_response_index)
{
	s_shader_light_response_definition const *light_response = NULL;

	match_assert(THIS_FILE, 117, shader_template_index!=NONE);

	if (light_response_index != NONE)
	{
		light_response = (s_shader_light_response_definition const *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, light_response_index);
	}
	else
	{
		s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);

		match_assert(THIS_FILE, 126, shader_template);

		if (shader_template->light_response.index != NONE)
		{
			light_response = (s_shader_light_response_definition const *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, shader_template->light_response.index);
		}
	}

	return light_response;
}

s_shader_parameter const *shader_get_parameter_by_name(tag_block const *shader_parameter_block, long parameter_type, string_id parameter_name)
{
	match_assert(THIS_FILE, 144, shader_parameter_block);

	for (long parameter_index = 0; parameter_index < shader_parameter_block->count; parameter_index++)
	{
		s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameter_block, parameter_index, s_shader_parameter);

		if (parameter->type == parameter_type && parameter->name == parameter_name)
		{
			return parameter;
		}
	}

	return NULL;
}

s_shader_template_parameter const *shader_template_get_default_parameter_by_name(long shader_template_index, long parameter_type, string_id parameter_name)
{
	s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
	long category_index;

	match_assert(THIS_FILE, 166, shader_template);

	for (category_index = 0; category_index < shader_template->categories.count; category_index++)
	{
		s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);
		long parameter_index;

		for (parameter_index = 0; parameter_index < category->parameters.count; parameter_index++)
		{
			s_shader_template_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter);

			if (parameter->type == parameter_type && parameter->name == parameter_name)
			{
				return parameter;
			}
		}
	}

	return NULL;
}

void const *shader_get_parameter_address_by_name(tag_block const *shader_parameter_block, long shader_template_index, long parameter_type, string_id parameter_name)
{
	void const *result = NULL;

	match_assert(THIS_FILE, 198, shader_parameter_block);

	if (parameter_name != _string_id_empty_string)
	{
		s_shader_parameter const *parameter = shader_get_parameter_by_name(shader_parameter_block, parameter_type, parameter_name);

		if (parameter)
		{
			switch (parameter_type)
			{
			case _shader_parameter_type_bitmap:
				result = &parameter->bitmap;
				break;
			case _shader_parameter_type_value:
				result = &parameter->value;
				break;
			case _shader_parameter_type_color:
				result = &parameter->color;
				break;
			default:
				match_unreachable(THIS_FILE, 223);
			}
		}

		if (!result)
		{
			s_shader_template_parameter const *template_parameter = shader_template_get_default_parameter_by_name(shader_template_index, parameter_type, parameter_name);

			if (template_parameter)
			{
				switch (parameter_type)
				{
				case _shader_parameter_type_bitmap:
					result = &template_parameter->default_bitmap;
					break;
				case _shader_parameter_type_value:
					result = &template_parameter->default_value;
					break;
				case _shader_parameter_type_color:
					result = &template_parameter->default_color;
					break;
				default:
					match_unreachable(THIS_FILE, 250);
				}
			}
		}
	}

	return result;
}

string_id shader_template_get_property_name(long shader_template_index, long property_type)
{
	string_id result = _string_id_empty_string;
	s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
	long property_index;

	match_assert(THIS_FILE, 265, shader_template);

	for (property_index = 0; property_index < shader_template->properties.count; property_index++)
	{
		s_shader_template_property const *property = TAG_BLOCK_GET_ELEMENT(&shader_template->properties, property_index, s_shader_template_property);

		if (property->type == property_type)
		{
			result = property->parameter_name;
		}
	}

	return result;
}

void shader_get_bitmap_tag_indices(long shader_index, long maximum_bitmap_count, long *bitmap_count, long *bitmap_indices)
{
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	s_shader_template_definition const *shader_template;

	match_assert(THIS_FILE, 288, shader);
	shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.index);
	match_assert(THIS_FILE, 290, shader_template);

	for (long parameter_index = 0; parameter_index < shader->parameters.count; parameter_index++)
	{
		s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&shader->parameters, parameter_index, s_shader_parameter);

		if (parameter->type == _shader_parameter_type_bitmap && parameter->bitmap.index != NONE)
		{
			shader_add_bitmap_tag_index(parameter->bitmap.index, maximum_bitmap_count, bitmap_count, bitmap_indices);
		}
	}

	for (long category_index = 0; category_index < shader_template->categories.count; category_index++)
	{
		s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);
		long parameter_index;

		for (parameter_index = 0; parameter_index < category->parameters.count; parameter_index++)
		{
			s_shader_template_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter);

			if (parameter->type == _shader_parameter_type_bitmap && parameter->default_bitmap.index != NONE)
			{
				shader_add_bitmap_tag_index(parameter->default_bitmap.index, maximum_bitmap_count, bitmap_count, bitmap_indices);
			}
		}
	}
}

bool shader_get_bitmap_by_name(tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, string_id parameter_name, long *bitmap_group_index)
{
	bool result = false;

	match_assert(THIS_FILE, 500, shader_parameter_block);
	match_assert(THIS_FILE, 501, bitmap_group_index);

	if (!result)
	{
		long parameter_index = shader_find_parameter_by_name(shader_parameter_block, _shader_parameter_type_bitmap, parameter_name);

		if (parameter_index != NONE)
		{
			s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameter_block, parameter_index, s_shader_parameter);

			if (parameter->bitmap.index != NONE)
			{
				*bitmap_group_index = parameter->bitmap.index;
				result = true;
			}
		}
	}

	if (!result)
	{
		long category_index = NONE;
		long parameter_index = shader_template_find_default_parameter_by_name(shader_template_index, _shader_parameter_type_bitmap, parameter_name, &category_index);

		if (parameter_index != NONE)
		{
			s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
			s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);
			s_shader_template_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter);

			if (parameter->default_bitmap.index != NONE)
			{
				*bitmap_group_index = parameter->default_bitmap.index;
				result = true;
			}
		}
	}

	if (!result && shader_pass_index != NONE)
	{
		long parameter_index = shader_pass_find_default_parameter_by_name(shader_pass_index, _shader_parameter_type_bitmap, parameter_name);

		if (parameter_index != NONE)
		{
			s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
			s_shader_pass_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&shader_pass->parameters, parameter_index, s_shader_pass_parameter);

			match_assert(THIS_FILE, 554, parameter);

			if (parameter->default_bitmap.index != NONE)
			{
				*bitmap_group_index = parameter->default_bitmap.index;
				result = true;
			}
		}
	}

	return result;
}

bool shader_get_value_by_name(tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, string_id parameter_name, real *result)
{
	bool found = false;
	long parameter_index = shader_find_parameter_by_name(shader_parameter_block, _shader_parameter_type_value, parameter_name);

	match_assert(THIS_FILE, 576, shader_parameter_block);
	match_assert(THIS_FILE, 577, result);

	if (parameter_index != NONE)
	{
		s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameter_block, parameter_index, s_shader_parameter);

		if (parameter->animation_properties.count == 0)
		{
			*result = parameter->value;
			found = true;
		}
		else
		{
			found = shader_get_value_animation_by_name(shader_parameter_block, parameter_name, result);
		}
	}
	else
	{
		long category_index = NONE;
		long template_parameter_index = shader_template_find_default_parameter_by_name(shader_template_index, _shader_parameter_type_value, parameter_name, &category_index);

		if (template_parameter_index != NONE)
		{
			s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
			s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);
			s_shader_template_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, template_parameter_index, s_shader_template_parameter);

			*result = parameter->default_value;
			found = true;
		}
		else if (shader_pass_index != NONE)
		{
			parameter_index = shader_pass_find_default_parameter_by_name(shader_pass_index, _shader_parameter_type_value, parameter_name);

			if (parameter_index != NONE)
			{
				s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
				s_shader_pass_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&shader_pass->parameters, parameter_index, s_shader_pass_parameter);

				match_assert(THIS_FILE, 623, parameter);
				*result = parameter->default_value;
				found = true;
			}
		}
	}

	return found;
}

bool shader_get_color_by_name(tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, string_id parameter_name, real_rgb_color *result)
{
	bool found = false;
	long parameter_index = shader_find_parameter_by_name(shader_parameter_block, _shader_parameter_type_color, parameter_name);

	match_assert(THIS_FILE, 643, shader_parameter_block);
	match_assert(THIS_FILE, 644, result);

	if (parameter_index != NONE)
	{
		s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameter_block, parameter_index, s_shader_parameter);

		if (parameter->animation_properties.count == 0)
		{
			*result = parameter->color;
			found = true;
		}
		else
		{
			found = shader_get_color_animation_by_name(shader_parameter_block, parameter_name, result);
		}
	}
	else
	{
		long category_index = NONE;
		long template_parameter_index = shader_template_find_default_parameter_by_name(shader_template_index, _shader_parameter_type_color, parameter_name, &category_index);

		if (template_parameter_index != NONE)
		{
			s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
			s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);
			s_shader_template_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, template_parameter_index, s_shader_template_parameter);

			*result = parameter->default_color;
			found = true;
		}
		else if (shader_pass_index != NONE)
		{
			parameter_index = shader_pass_find_default_parameter_by_name(shader_pass_index, _shader_parameter_type_color, parameter_name);

			if (parameter_index != NONE)
			{
				s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
				s_shader_pass_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&shader_pass->parameters, parameter_index, s_shader_pass_parameter);

				match_assert(THIS_FILE, 690, parameter);
				*result = parameter->default_color;
				found = true;
			}
		}
	}

	return found;
}

bool shader_get_value_animation_by_name(tag_block const *shader_parameter_block, string_id parameter_name, real *result)
{
	long parameter_index = shader_find_parameter_by_name(shader_parameter_block, _shader_parameter_type_value, parameter_name);
	bool found = false;

	match_assert(THIS_FILE, 708, shader_parameter_block);
	match_assert(THIS_FILE, 709, result);

	if (parameter_index != NONE)
	{
		s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameter_block, parameter_index, s_shader_parameter);

		for (long property_index = 0; property_index < parameter->animation_properties.count; property_index++)
		{
			s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&parameter->animation_properties, property_index, s_shader_animation_property);
			c_function_definition const *function = &animation_property->function;
			real input = get_named_object_function(animation_property->input_name);
			real range = get_named_object_function(animation_property->range_name);
			real value = 0.0f;

			if (animation_property->input_name == _string_id_empty_string)
			{
				input = rasterizer_time_get_cyclic(0.0f, animation_property->time_period);
			}

			value = function->map_to_output_range(function->evaluate(input, range));

			switch (animation_property->type)
			{
			case _shader_animation_type_value:
				*result = value;
				break;
			default:
				match_unreachable(THIS_FILE, 741);
			}
		}

		found = true;
	}

	return found;
}

bool shader_get_color_animation_by_name(tag_block const *shader_parameter_block, string_id parameter_name, real_rgb_color *result)
{
	long parameter_index = shader_find_parameter_by_name(shader_parameter_block, _shader_parameter_type_color, parameter_name);
	bool found = false;

	match_assert(THIS_FILE, 760, shader_parameter_block);
	match_assert(THIS_FILE, 761, result);

	if (parameter_index != NONE)
	{
		s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameter_block, parameter_index, s_shader_parameter);

		for (long property_index = 0; property_index < parameter->animation_properties.count; property_index++)
		{
			s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&parameter->animation_properties, property_index, s_shader_animation_property);
			c_function_definition const *function = &animation_property->function;
			real input = get_named_object_function(animation_property->input_name);
			real range = get_named_object_function(animation_property->range_name);
			real value = 0.0f;
			pixel32 color;

			if (animation_property->input_name == _string_id_empty_string)
			{
				input = rasterizer_time_get_cyclic(0.0f, animation_property->time_period);
			}

			value = function->map_to_output_range(function->evaluate(input, range));
			color = function->evaluate_color(value);

			switch (animation_property->type)
			{
			case _shader_animation_type_color:
				pixel32_to_real_rgb_color(color, result);
				break;
			default:
				match_unreachable(THIS_FILE, 795);
			}
		}

		found = true;
	}

	return found;
}

void shader_get_property(tag_block const *shader_parameter_block, long shader_template_index, long parameter_type, long property_type, void *result)
{
	s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
	long property_index;

	match_assert(THIS_FILE, 814, shader_template);
	match_assert(THIS_FILE, 817, shader_parameter_block);
	match_assert(THIS_FILE, 818, result);

	for (property_index = 0; property_index < shader_template->properties.count; property_index++)
	{
		s_shader_template_property const *property = TAG_BLOCK_GET_ELEMENT(&shader_template->properties, property_index, s_shader_template_property);

		if (property->type == property_type)
		{
			switch (parameter_type)
			{
			case _shader_parameter_type_bitmap:
				if (shader_get_bitmap_by_name(shader_parameter_block, shader_template_index, NONE, property->parameter_name, (long *)result))
				{
				}
				else
				{
					*(long *)result = NONE;
				}
				break;
			case _shader_parameter_type_value:
				if (shader_get_value_by_name(shader_parameter_block, shader_template_index, NONE, property->parameter_name, (real *)result))
				{
				}
				else
				{
					*(real *)result = 0.0f;
				}
				break;
			case _shader_parameter_type_color:
				if (shader_get_color_by_name(shader_parameter_block, shader_template_index, NONE, property->parameter_name, (real_rgb_color *)result))
				{
				}
				else
				{
					*(real_rgb_color *)result = global_real_argb_black->rgb;
				}
				break;
			default:
				match_unreachable(THIS_FILE, 874);
			}
		}
	}
}

long shader_find_parameter_by_name(tag_block const *shader_parameter_block, long parameter_type, string_id parameter_name)
{
	long result = NONE;
	long parameter_index;

	match_assert(THIS_FILE, 1216, shader_parameter_block);

	for (parameter_index = 0; parameter_index < shader_parameter_block->count; parameter_index++)
	{
		s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameter_block, parameter_index, s_shader_parameter);

		if (parameter->type == parameter_type && parameter->name == parameter_name)
		{
			result = parameter_index;
			break;
		}
	}

	return result;
}

long shader_template_find_default_parameter_by_name(long shader_template_index, long parameter_type, string_id parameter_name, long *category_index)
{
	long result = NONE;
	s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
	long index;

	match_assert(THIS_FILE, 1242, shader_template);
	match_assert(THIS_FILE, 1245, category_index);

	for (index = 0; index < shader_template->categories.count; index++)
	{
		s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, index, s_shader_template_category);
		long parameter_index;

		for (parameter_index = 0; parameter_index < category->parameters.count; parameter_index++)
		{
			s_shader_template_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter);

			if (parameter->type == parameter_type && parameter->name == parameter_name)
			{
				*category_index = index;
				result = parameter_index;
				break;
			}
		}
	}

	return result;
}

long shader_pass_find_default_parameter_by_name(long shader_pass_index, long parameter_type, string_id parameter_name)
{
	long result = NONE;
	s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	long parameter_index;

	match_assert(THIS_FILE, 1277, shader_pass);

	for (parameter_index = 0; parameter_index < shader_pass->parameters.count; parameter_index++)
	{
		s_shader_pass_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&shader_pass->parameters, parameter_index, s_shader_pass_parameter);

		if (parameter->type == parameter_type && parameter->name == parameter_name)
		{
			result = parameter_index;
			break;
		}
	}

	return result;
}

static real get_named_object_function(string_id name)
{
	real result = 0.0f;

	return result;
}

void shader_add_bitmap_tag_index(long bitmap_index, long maximum_bitmap_count, long *bitmap_count, long *bitmap_indices)
{
	bool found = false;

	match_assert(THIS_FILE, 1322, bitmap_count);
	match_assert(THIS_FILE, 1323, bitmap_indices);

	for (long index = 0; index < *bitmap_count; index++)
	{
		if (bitmap_indices[index] == bitmap_index)
		{
			found = true;
			break;
		}
	}

	if (!found && *bitmap_count < maximum_bitmap_count)
	{
		bitmap_indices[*bitmap_count] = bitmap_index;
		*bitmap_count = *bitmap_count + 1;
	}
}

long shader_runtime_bitmap_type_from_texture_extern(long texture_extern)
{
	long bitmap_type = NONE;

	switch (texture_extern)
	{
	case _shader_texture_extern_none:
		bitmap_type = NONE;
		break;
	case _shader_texture_extern_vector_normalization:
		bitmap_type = _bitmap_type_cube_map;
		break;
	case _shader_texture_extern_bump_accumulation:
	case _shader_texture_extern_target_texture_accumulate:
	case _shader_texture_extern_utility_buffer:
	case _shader_texture_extern_target_frame_buffer:
	case _shader_texture_extern_target_z:
	case _shader_texture_extern_front_buffer:
	case _shader_texture_extern_target_shadow:
	case _shader_texture_extern_light_gel:
	case _shader_texture_extern_lightmap:
	case _shader_texture_extern_gradient_separate:
	case _shader_texture_extern_gradient_product:
	case _shader_texture_extern_hud_bitmap:
	case _shader_texture_extern_active_camo:
	case _shader_texture_extern_texture_camera:
	case _shader_texture_extern_water_reflection:
	case _shader_texture_extern_water_refraction:
	case _shader_texture_extern_auxiliary1:
	case _shader_texture_extern_auxiliary2:
	case _shader_texture_extern_particle_distortion:
	case _shader_texture_extern_convolution1:
	case _shader_texture_extern_convolution2:
	case _shader_texture_extern_active_camo_bump:
	case _shader_texture_extern_first_person_scope:
		bitmap_type = _bitmap_type_2d;
		break;
	case _shader_texture_extern_light_falloff:
	case _shader_texture_extern_shadow_buffer:
		bitmap_type = _bitmap_type_3d;
		break;
	case _shader_texture_extern_light_falloff_or_gel:
		match_vassert(THIS_FILE, 1386, false, "filthy hobbitses are eating the E3 light taco, bleeeach!!");
		__analysis_assume(false);
	default:
		match_unreachable(THIS_FILE, 1389);
	}

	return bitmap_type;
}
