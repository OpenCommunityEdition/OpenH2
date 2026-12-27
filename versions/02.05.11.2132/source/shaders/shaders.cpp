/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_shaders.h"
#include "shaders/shaders.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\shaders\\shaders.cpp"

/* ---------- prototypes */

static real get_named_object_function(string_id name);
static void shader_add_bitmap_tag_index(long bitmap_index, long maximum_bitmap_count, long *bitmap_count, long *bitmap_indices);

/* ---------- code */

s_shader_parameter const *shader_get_parameter_by_name(tag_block const *shader_parameter_block, long parameter_type, string_id parameter_name)
{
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

void const *shader_get_parameter_address_by_name(tag_block const *shader_parameters, long shader_template_index, long parameter_type, string_id parameter_name)
{
	void const *result = NULL;

	match_assert(THIS_FILE, 80, shader_parameters);

	if (parameter_name != _string_id_empty_string)
	{
		s_shader_parameter const *parameter = shader_get_parameter_by_name(shader_parameters, parameter_type, parameter_name);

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
				match_unreachable(THIS_FILE, 105);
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
					match_unreachable(THIS_FILE, 132);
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

#ifdef TAG_BUILD

bool shader_transparency_from_template(long shader_template_index)
{
	s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
	bool has_opaque_passes = false;
	bool has_transparent_passes = false;

	for (long lighting_model_index = 0; lighting_model_index < shader_template->global_lighting_models.count; lighting_model_index++)
	{
		s_shader_template_global_lighting_model_reference const *lighting_model = TAG_BLOCK_GET_ELEMENT(&shader_template->global_lighting_models, lighting_model_index, s_shader_template_global_lighting_model_reference);

		for (long pass_index = 0; pass_index < lighting_model->passes.count; pass_index++)
		{
			s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&lighting_model->passes, pass_index, s_shader_template_pass_reference);

			if (pass_reference->layer != _shader_template_layer_transparent)
			{
				has_opaque_passes = true;
			}
			else
			{
				has_transparent_passes = true;
			}
		}
	}

	return has_transparent_passes && !has_opaque_passes;
}

/* The tags are loaded only for the answer. */
bool shader_transparency_from_path(char const *tag_path)
{
	bool transparent = false;

	match_assert(THIS_FILE, 252, tag_path);

	if (*tag_path)
	{
		bool shader_was_loaded = tag_loaded_exact(SHADER_DEFINITION_TAG, tag_path) != NONE;
		long shader_index = tag_load(SHADER_DEFINITION_TAG, tag_path, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

		if (shader_index != NONE)
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);

			if (TEST_FLAG(shader->runtime_flags, _shader_runtime_postprocessed_bit))
			{
				transparent = TEST_FLAG(shader->runtime_flags, _shader_runtime_transparent_bit);
			}
			else if (*shader->shader_template.name)
			{
				bool shader_template_was_loaded = tag_loaded_exact(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.name) != NONE;
				long shader_template_index = tag_load(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

				if (shader_template_index != NONE)
				{
					transparent = shader_transparency_from_template(shader_template_index);

					if (!shader_template_was_loaded)
					{
						tag_unload(shader_template_index);
					}
				}
			}

			if (!shader_was_loaded)
			{
				tag_unload(shader_index);
			}
		}
	}

	return transparent;
}

#endif

void shader_get_bitmap_tag_indices(long shader_index, long maximum_bitmap_count, long *bitmap_count, long *bitmap_indices)
{
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.index);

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

	match_assert(THIS_FILE, 329, bitmap_group_index);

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

	match_assert(THIS_FILE, 403, result);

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

	match_assert(THIS_FILE, 504, result);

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

				*result = parameter->default_color;
				found = true;
			}
		}
	}

	if (!found)
	{
		real value = 0.0f;

		if (shader_get_value_by_name(shader_parameter_block, shader_template_index, shader_pass_index, parameter_name, &value))
		{
			result->red = result->green = result->blue = value;
			found = true;
		}
	}

	return found;
}

bool shader_get_bitmap_animation_xform_by_name(tag_block const *shader_parameter_block, string_id parameter_name, real_matrix4x3 *bitmap_xform)
{
	long parameter_index = shader_find_parameter_by_name(shader_parameter_block, _shader_parameter_type_bitmap, parameter_name);
	bool found = false;

	if (parameter_index != NONE)
	{
		s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameter_block, parameter_index, s_shader_parameter);
		real_vector3d output_scale = { 1.0f, 1.0f, 1.0f };
		real_vector3d output_translation = { 0.0f, 0.0f, 0.0f };
		real rotation_angle = 0.0f;
		real cosine_amount = 1.0f;
		real sine_amount = 0.0f;

		for (long property_index = 0; property_index < parameter->animation_properties.count; property_index++)
		{
			s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&parameter->animation_properties, property_index, s_shader_animation_property);
			c_function_definition const *function = &animation_property->function;
			real input = get_named_object_function(animation_property->input_name);
			real range = get_named_object_function(animation_property->range_name);
			real value = 0.0f;

			if (animation_property->input_name == _string_id_empty_string)
			{
				if (animation_property->time_period > 0.0f)
				{
					input = fmodf(global_frame_parameters.time / animation_property->time_period, 1.0f);
				}
				else
				{
					input = global_frame_parameters.time;
				}
			}

			value = function->map_to_output_range(function->evaluate(input, range));

			switch (animation_property->type)
			{
			case _shader_animation_type_bitmap_scale_uniform:
				output_scale.i = output_scale.j = output_scale.k = value;
				break;
			case _shader_animation_type_bitmap_scale_x:
				output_scale.i = value;
				break;
			case _shader_animation_type_bitmap_scale_y:
				output_scale.j = value;
				break;
			case _shader_animation_type_bitmap_scale_z:
				output_scale.k = value;
				break;
			case _shader_animation_type_bitmap_translation_x:
				output_translation.i = value;
				break;
			case _shader_animation_type_bitmap_translation_y:
				output_translation.j = value;
				break;
			case _shader_animation_type_bitmap_translation_z:
				output_translation.k = value;
				break;
			case _shader_animation_type_bitmap_rotation_angle:
				rotation_angle = value;
				break;
			case _shader_animation_type_bitmap_rotation_axis_x:
			case _shader_animation_type_bitmap_rotation_axis_y:
			case _shader_animation_type_bitmap_rotation_axis_z:
			case _shader_animation_type_value:
			case _shader_animation_type_color:
				match_vassert(THIS_FILE, 689, false, "aiieee! talk to bernie");
				break;
			default:
				match_unreachable(THIS_FILE, 692);
			}
		}

		if (rotation_angle != 0.0f)
		{
			cosine_amount = cosine(rotation_angle);
			sine_amount = sine(rotation_angle);
		}

		*bitmap_xform = *global_identity4x3;
		bitmap_xform->forward.i = output_scale.i * cosine_amount;
		bitmap_xform->left.i = -output_scale.i * sine_amount;
		bitmap_xform->position.x = ((1.0f - cosine_amount + sine_amount) * 0.5f + output_translation.i) * output_scale.i;
		bitmap_xform->forward.j = output_scale.j * sine_amount;
		bitmap_xform->left.j = output_scale.j * cosine_amount;
		bitmap_xform->position.y = ((1.0f - cosine_amount - sine_amount) * 0.5f + output_translation.j) * output_scale.j;
		found = true;
	}

	return found;
}

bool shader_get_value_animation_by_name(tag_block const *shader_parameter_block, string_id parameter_name, real *result)
{
	long parameter_index = shader_find_parameter_by_name(shader_parameter_block, _shader_parameter_type_value, parameter_name);
	bool found = false;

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
				if (animation_property->time_period > 0.0f)
				{
					input = fmodf(global_frame_parameters.time / animation_property->time_period, 1.0f);
				}
				else
				{
					input = global_frame_parameters.time;
				}
			}

			value = function->map_to_output_range(function->evaluate(input, range));

			switch (animation_property->type)
			{
			case _shader_animation_type_value:
				*result = value;
				break;
			default:
				match_unreachable(THIS_FILE, 778);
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
				if (animation_property->time_period > 0.0f)
				{
					input = fmodf(global_frame_parameters.time / animation_property->time_period, 1.0f);
				}
				else
				{
					input = global_frame_parameters.time;
				}
			}

			value = function->evaluate(input, range);
			color = function->evaluate_color(value);

			switch (animation_property->type)
			{
			case _shader_animation_type_color:
				pixel32_to_real_rgb_color(color, result);
				break;
			default:
				match_unreachable(THIS_FILE, 836);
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

	match_assert(THIS_FILE, 857, result);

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
				match_unreachable(THIS_FILE, 913);
			}
		}
	}
}

long shader_build_runtime_constants(tag_block const *shader_parameter_block, long shader_template_index, long shader_pass_index, bool vs_ps, s_shader_runtime_constant *runtime_constants)
{
	s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	s_shader_pass_implementation const *implementation = TAG_BLOCK_GET_ELEMENT(&shader_pass->implementations, 0, s_shader_pass_implementation);
	tag_block const *constants = vs_ps ? &implementation->vertex_shader_constants : &implementation->pixel_shader_constants;
	long runtime_constant_count = 0;
	long constant_index;

	for (constant_index = 0; constant_index < constants->count; constant_index++)
	{
		s_shader_pass_constant const *constant = TAG_BLOCK_GET_ELEMENT(constants, constant_index, s_shader_pass_constant);
		bool valid = true;

		if (vs_ps)
		{
			switch (constant->type)
			{
			case _shader_constant_type_vn:
				if (constant->register_index < 0 || constant->register_index > 16)
				{
					valid = false;
				}
				break;
			case _shader_constant_type_cn:
				if (constant->register_index < -96 || constant->register_index > 95)
				{
					valid = false;
				}
				break;
			default:
				match_unreachable(THIS_FILE, 960);
			}
		}
		else if (constant->register_index < 0 || constant->register_index >= 2)
		{
			valid = false;
		}

		for (long runtime_constant_index = 0; runtime_constant_index < runtime_constant_count; runtime_constant_index++)
		{
			if (runtime_constants[runtime_constant_index].register_index == constant->register_index &&
				runtime_constants[runtime_constant_index].type == constant->type)
			{
				valid = false;
				break;
			}
		}

		if (valid)
		{
			s_shader_runtime_constant *runtime_constant = &runtime_constants[runtime_constant_count++];
			long other_constant_index;

			csmemset(runtime_constant, 0, sizeof(*runtime_constant));
			runtime_constant->register_index = constant->register_index;
			runtime_constant->type = constant->type;

			for (other_constant_index = constant_index; other_constant_index < constants->count; other_constant_index++)
			{
				s_shader_pass_constant const *other_constant = TAG_BLOCK_GET_ELEMENT(constants, other_constant_index, s_shader_pass_constant);

				if (other_constant->type == constant->type && other_constant->register_index == constant->register_index)
				{
					if (other_constant->component_mask == _shader_component_mask_xyz_rgb_color)
					{
						real_rgb_color color = { 0.0f, 0.0f, 0.0f };

						if (rasterizer_shader_get_color_override(other_constant->source_extern, vs_ps, &color) ||
							shader_get_color_by_name(shader_parameter_block, shader_template_index, shader_pass_index, other_constant->parameter_name, &color))
						{
							runtime_constant->values[0] = color.red;
							runtime_constant->values[1] = color.green;
							runtime_constant->values[2] = color.blue;
						}
					}
					else if (other_constant->component_mask == _shader_component_mask_x_value ||
						other_constant->component_mask == _shader_component_mask_y_value ||
						other_constant->component_mask == _shader_component_mask_z_value ||
						other_constant->component_mask == _shader_component_mask_w_value)
					{
						real value = 0.0f;

						if (rasterizer_shader_get_value_override(other_constant->source_extern, other_constant->parameter_name, &value) ||
							shader_get_value_by_name(shader_parameter_block, shader_template_index, shader_pass_index, other_constant->parameter_name, &value))
						{
							switch (other_constant->component_mask)
							{
							case _shader_component_mask_x_value:
								runtime_constant->values[0] = value;
								break;
							case _shader_component_mask_y_value:
								runtime_constant->values[1] = value;
								break;
							case _shader_component_mask_z_value:
								runtime_constant->values[2] = value;
								break;
							case _shader_component_mask_w_value:
								runtime_constant->values[3] = value;
								break;
							default:
								match_unreachable(THIS_FILE, 1057);
							}
						}
					}
					else
					{
						real_matrix4x3 bitmap_xform = *global_identity4x3;

						if (shader_get_bitmap_animation_xform_by_name(shader_parameter_block, other_constant->parameter_name, &bitmap_xform))
						{
							switch (other_constant->component_mask)
							{
							case _shader_component_mask_xy_2d_scale:
								runtime_constant->values[0] = bitmap_xform.forward.i;
								runtime_constant->values[1] = bitmap_xform.left.j;
								break;
							case _shader_component_mask_zw_2d_scale:
								runtime_constant->values[2] = bitmap_xform.forward.i;
								runtime_constant->values[3] = bitmap_xform.left.j;
								break;
							case _shader_component_mask_xyzw_2d_simple_transform:
								runtime_constant->values[0] = bitmap_xform.forward.i;
								runtime_constant->values[1] = bitmap_xform.left.j;
								runtime_constant->values[2] = bitmap_xform.position.x;
								runtime_constant->values[3] = bitmap_xform.position.y;
								break;
							case _shader_component_mask_xyw_row1_2d_affine_transform:
								runtime_constant->values[0] = bitmap_xform.forward.i;
								runtime_constant->values[1] = bitmap_xform.left.i;
								runtime_constant->values[3] = bitmap_xform.position.x;
								break;
							case _shader_component_mask_xyw_row2_2d_affine_transform:
								runtime_constant->values[0] = bitmap_xform.forward.j;
								runtime_constant->values[1] = bitmap_xform.left.j;
								runtime_constant->values[3] = bitmap_xform.position.y;
								break;
							case _shader_component_mask_xyzw_row1_3d_affine_transform:
							case _shader_component_mask_xyzw_row2_3d_affine_transform:
							case _shader_component_mask_xyzw_row3_3d_affine_transform:
								match_vassert(THIS_FILE, 1099, false, "aiieee! talk to bernie");
								break;
							default:
								match_unreachable(THIS_FILE, 1102);
							}
						}
					}
				}
			}
		}
	}

	return runtime_constant_count;
}

long shader_find_parameter_by_name(tag_block const *shader_parameter_block, long parameter_type, string_id parameter_name)
{
	long result = NONE;
	long parameter_index;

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

	match_assert(THIS_FILE, 1149, category_index);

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
	real value = 0.0f;

	if (rasterizer_shader_get_value_override(_shader_value_extern_object_function, name, &value))
	{
		return value;
	}

	return 0.0f;
}

static void shader_add_bitmap_tag_index(long bitmap_index, long maximum_bitmap_count, long *bitmap_count, long *bitmap_indices)
{
	bool found = false;

	match_assert(THIS_FILE, 1253, bitmap_count);
	match_assert(THIS_FILE, 1254, bitmap_indices);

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
