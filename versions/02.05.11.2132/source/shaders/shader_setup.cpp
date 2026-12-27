/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "effects/particle_definitions.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_shaders.h"
#include "shaders/pixel_shader_processing/xbox_pixel_shader.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_setup.h"
#include "shaders/xbox_shader_states.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\shaders\\shader_setup.cpp"

/* s_shader_postprocess_ps_constant */
enum
{
	_ps_constant_register_c0 = 0,
	_ps_constant_register_c1,
	k_ps_final_combiner_stage_index = 8
};

/* the components that an overlay has changed */
enum
{
	_shader_component_x_bit = 0,
	_shader_component_y_bit,
	_shader_component_z_bit,
	_shader_component_w_bit
};

/* ---------- macros */

#define PIXEL32_SET_RED(pixel, red) ((pixel) = ((pixel) & ~(0xff << 16)) | (((red) & 0xff) << 16))
#define PIXEL32_SET_GREEN(pixel, green) ((pixel) = ((pixel) & ~(0xff << 8)) | (((green) & 0xff) << 8))
#define PIXEL32_SET_BLUE(pixel, blue) ((pixel) = ((pixel) & ~0xff) | ((blue) & 0xff))
#define PIXEL32_SET_ALPHA(pixel, alpha) ((pixel) = ((pixel) & 0x00ffffff) | (((alpha) & 0xff) << 24))

/* ---------- prototypes */

static unsigned long shader_setup_evaluate_overlays(tag_block const *overlays, long shader_index, bool vs_ps, real_vector4d *result);
static unsigned long shader_setup_evaluate_overlay_animation(long shader_index, long parameter_index, long component_mask, long animation_type, bool vs_ps, real_vector4d *result);
static unsigned long shader_setup_evaluate_overlay_simple_animation(long shader_index, long parameter_index, long component_mask, long animation_type, bool vs_ps, real_vector4d *result);
static unsigned long shader_setup_evaluate_overlay_bitmap_xform_animation(long shader_index, long parameter_index, long component_mask, real_vector4d *result);
static unsigned long shader_setup_evaluate_overlay_override(long extern_index, string_id name, long component_mask, long animation_type, bool vs_ps, real_vector4d *result);
static real shader_setup_get_object_function(string_id name);
static tag_block const *shader_setup_get_runtime_postprocess_layers(long shader_index, long global_lighting_model_index);
static tag_block const *shader_setup_get_shader_parameters(long shader_index);

/* ---------- public code */

real shader_setup_compute_mipmap_lod(short bitmap_size, real texture_scale, real projected_size)
{
	real const maximum_lod = 4.0f;
	real const scale = 0.5f;
	real lod = 0.0f;

	if (projected_size != 0.0f)
	{
		lod = (real)floor_log2((unsigned long)(bitmap_size * texture_scale * scale / projected_size));
	}

	lod = PIN(lod, 0.0f, maximum_lod);

	return lod;
}

void shader_setup(long shader_index, long global_lighting_model_index, long layer_index, long pass_index, long implementation_index, real projected_size, s_shader_setup_data *result)
{
	static profile_section profile_section_shader_setup = { "shader_setup", NONE, true };

	profile_enter(profile_section_shader_setup);

	tag_block const *postprocess_layers = shader_setup_get_runtime_postprocess_layers(shader_index, global_lighting_model_index);
	s_shader_postprocess_layer const *postprocess_layer = TAG_BLOCK_GET_ELEMENT(postprocess_layers, layer_index, s_shader_postprocess_layer);
	s_shader_postprocess_pass const *postprocess_pass = TAG_BLOCK_GET_ELEMENT(&postprocess_layer->passes, pass_index, s_shader_postprocess_pass);
	s_shader_postprocess_implementation const *postprocess_implementation = TAG_BLOCK_GET_ELEMENT(&postprocess_pass->implementations, implementation_index, s_shader_postprocess_implementation);
	s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, postprocess_pass->shader_pass.index);
	s_shader_pass_postprocess_implementation const *shader_pass_postprocess_implementation = TAG_BLOCK_GET_ELEMENT(&pass->postprocess_implementations, implementation_index, s_shader_pass_postprocess_implementation);

	match_assert(THIS_FILE, 85, result);

	result->vs_Vn_constant_count = shader_pass_postprocess_implementation->vs_Vn_constants.count;
	result->vs_Cn_constant_count = shader_pass_postprocess_implementation->vs_Cn_constants.count;
	match_assert(THIS_FILE, 93, result->vs_Vn_constant_count<=NUMBEROF(result->vs_Vn_constants));
	match_assert(THIS_FILE, 94, result->vs_Cn_constant_count<=NUMBEROF(result->vs_Cn_constants));

	csmemcpy(result->vs_constants, shader_pass_postprocess_implementation->vs_constants.address, shader_pass_postprocess_implementation->vs_constants.count * sizeof(real_vector4d));

	for (long constant_index = 0; constant_index < result->vs_Vn_constant_count; constant_index++)
	{
		s_shader_pass_postprocess_vs_Vn_constant const *pass_constant = TAG_BLOCK_GET_ELEMENT(&shader_pass_postprocess_implementation->vs_Vn_constants, constant_index, s_shader_pass_postprocess_vs_Vn_constant);
		s_shader_setup_vs_Vn_constant *result_constant = &result->vs_Vn_constants[constant_index];

		result_constant->register_index = pass_constant->register_index;
		result_constant->constant_index = pass_constant->data_index;
	}

	for (constant_index = 0; constant_index < result->vs_Cn_constant_count; constant_index++)
	{
		s_shader_pass_postprocess_vs_Cn_constant const *pass_constant = TAG_BLOCK_GET_ELEMENT(&shader_pass_postprocess_implementation->vs_Cn_constants, constant_index, s_shader_pass_postprocess_vs_Cn_constant);
		s_shader_setup_vs_Cn_constant *result_constant = &result->vs_Cn_constants[constant_index];

		result_constant->register_index = pass_constant->register_index;
		result_constant->constant_index = pass_constant->data_index;
		result_constant->count = pass_constant->count;
	}

	for (constant_index = 0; constant_index < postprocess_implementation->vertex_shader_constants.count; constant_index++)
	{
		s_shader_postprocess_vs_constant const *postprocess_constant = TAG_BLOCK_GET_ELEMENT(&postprocess_implementation->vertex_shader_constants, constant_index, s_shader_postprocess_vs_constant);
		real_vector4d *constant_value = &result->vs_constants[postprocess_constant->data_index];

		*constant_value = postprocess_constant->value;
		shader_setup_evaluate_overlays(&postprocess_constant->overlays, shader_index, true, constant_value);
	}

	result->pixel_shader_type = shader_pass_postprocess_implementation->pixel_shader_type;
	result->pixel_shader_data = (XBOX_D3DPixelShaderDef const *)shader_pass_postprocess_implementation->pixel_shader;
	result->ps_constant_count = postprocess_implementation->pixel_shader_constants.count;

	for (long ps_constant_index = 0; ps_constant_index < postprocess_implementation->pixel_shader_constants.count; ps_constant_index++)
	{
		s_shader_postprocess_ps_constant const *postprocess_constant = TAG_BLOCK_GET_ELEMENT(&postprocess_implementation->pixel_shader_constants, ps_constant_index, s_shader_postprocess_ps_constant);
		s_shader_setup_ps_constant *result_constant = &result->ps_constants[ps_constant_index];
		XBOX_D3DPixelShaderDef const *ps_data = (XBOX_D3DPixelShaderDef const *)result->pixel_shader_data;

		if (postprocess_constant->stage_index != k_ps_final_combiner_stage_index)
		{
			if (postprocess_constant->register_index == _ps_constant_register_c0)
			{
				result_constant->offset = (word)((byte const *)&ps_data->PSConstant0[postprocess_constant->stage_index] - (byte const *)ps_data);
				result_constant->render_state = (word)(XBOX_D3DRS_PSCONSTANT0_0 + postprocess_constant->stage_index);
			}
			else if (postprocess_constant->register_index == _ps_constant_register_c1)
			{
				result_constant->offset = (word)((byte const *)&ps_data->PSConstant1[postprocess_constant->stage_index] - (byte const *)ps_data);
				result_constant->render_state = (word)(XBOX_D3DRS_PSCONSTANT1_0 + postprocess_constant->stage_index);
			}
			else
			{
				match_unreachable(THIS_FILE, 179);
			}
		}
		else
		{
			if (postprocess_constant->register_index == _ps_constant_register_c0)
			{
				result_constant->offset = (word)((byte const *)&ps_data->PSFinalCombinerConstant0 - (byte const *)ps_data);
				result_constant->render_state = XBOX_D3DRS_PSFINALCOMBINERCONSTANT0;
			}
			else if (postprocess_constant->register_index == _ps_constant_register_c1)
			{
				result_constant->offset = (word)((byte const *)&ps_data->PSFinalCombinerConstant1 - (byte const *)ps_data);
				result_constant->render_state = XBOX_D3DRS_PSFINALCOMBINERCONSTANT1;
			}
			else
			{
				match_unreachable(THIS_FILE, 196);
			}
		}

		result_constant->value = postprocess_constant->value;

		{
			real_vector4d value = { 0.0f, 0.0f, 0.0f, 0.0f };
			unsigned long constant_color = 0;
			unsigned long valid_components = shader_setup_evaluate_overlays(&postprocess_constant->overlays, shader_index, false, &value);

			value.i = PIN(value.i, 0.0f, 1.0f);
			value.j = PIN(value.j, 0.0f, 1.0f);
			value.k = PIN(value.k, 0.0f, 1.0f);
			value.l = PIN(value.l, 0.0f, 1.0f);
			constant_color = real_a_rgb_color_to_pixel32(value.l, (real_rgb_color const *)&value);

			if (TEST_FLAG(valid_components, _shader_component_x_bit))
			{
				PIXEL32_SET_RED(result_constant->value, PIXEL32_RED(constant_color));
			}
			if (TEST_FLAG(valid_components, _shader_component_y_bit))
			{
				PIXEL32_SET_GREEN(result_constant->value, PIXEL32_GREEN(constant_color));
			}
			if (TEST_FLAG(valid_components, _shader_component_z_bit))
			{
				PIXEL32_SET_BLUE(result_constant->value, PIXEL32_BLUE(constant_color));
			}
			if (TEST_FLAG(valid_components, _shader_component_w_bit))
			{
				PIXEL32_SET_ALPHA(result_constant->value, PIXEL32_ALPHA(constant_color));
			}
		}
	}

	result->texture_count = shader_pass_postprocess_implementation->texture_count;
	match_assert(THIS_FILE, 237, result->texture_count<=NUMBEROF(result->textures));
	match_assert(THIS_FILE, 238, result->texture_count==postprocess_implementation->textures.count);

	for (long texture_index = 0; texture_index < result->texture_count; texture_index++)
	{
		s_shader_postprocess_texture const *postprocess_texture = TAG_BLOCK_GET_ELEMENT(&postprocess_implementation->textures, texture_index, s_shader_postprocess_texture);
		s_shader_setup_texture *result_texture = &result->textures[texture_index];

		result_texture->lod_bias = 0.0f;

		if (postprocess_texture->texture_extern == _shader_texture_extern_none)
		{
			result_texture->bitmap_group_index = postprocess_texture->bitmap.index;
			result_texture->bitmap_index = postprocess_texture->bitmap_index;
			result_texture->texture_extern = NONE;

			if (!TEST_FLAG(postprocess_texture->flags, _shader_postprocess_texture_no_mipmap_lod_bit) &&
				projected_size != 0.0f &&
				result_texture->bitmap_group_index != NONE &&
				result_texture->bitmap_index != NONE)
			{
				bitmap_group const *group = bitmap_group_get(result_texture->bitmap_group_index);
				bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, result_texture->bitmap_index, bitmap_data);

				result_texture->lod_bias = shader_setup_compute_mipmap_lod(MAX(bitmap->width, bitmap->height), 1.0f, projected_size);
			}
		}
		else
		{
			result_texture->bitmap_group_index = NONE;
			result_texture->bitmap_index = NONE;
			result_texture->texture_extern = postprocess_texture->texture_extern;
		}
	}

	result->states = (s_shader_setup_state const *)shader_pass_postprocess_implementation->states.address;
	result->state_count = shader_pass_postprocess_implementation->states.count;
	result->override_state_count = postprocess_implementation->override_states.count;
	match_assert(THIS_FILE, 286, result->override_state_count<=NUMBEROF(result->override_states));

	for (long state_index = 0; state_index < result->override_state_count; state_index++)
	{
		s_shader_postprocess_state const *source_override_state = TAG_BLOCK_GET_ELEMENT(&postprocess_implementation->override_states, state_index, s_shader_postprocess_state);
		s_shader_pass_postprocess_state const *pass_state = TAG_BLOCK_GET_ELEMENT(&shader_pass_postprocess_implementation->states, source_override_state->state_index, s_shader_pass_postprocess_state);
		s_shader_setup_state *result_state = &result->override_states[state_index];

		result_state->state = pass_state->state;
		result_state->texture_stage = pass_state->texture_stage;
		result_state->value = pass_state->value;
	}

	profile_exit(profile_section_shader_setup);
}

/* ---------- private code */

static unsigned long shader_setup_evaluate_overlays(tag_block const *overlays, long shader_index, bool vs_ps, real_vector4d *result)
{
	unsigned long valid_components = 0;

	match_assert(THIS_FILE, 321, overlays);
	match_assert(THIS_FILE, 322, result);

	for (long overlay_index = 0; overlay_index < overlays->count; overlay_index++)
	{
		s_shader_postprocess_overlay const *overlay = TAG_BLOCK_GET_ELEMENT(overlays, overlay_index, s_shader_postprocess_overlay);
		long shader_animation_type = NONE;

		switch (overlay->component_mask)
		{
		case _shader_component_mask_x_value:
		case _shader_component_mask_y_value:
		case _shader_component_mask_z_value:
		case _shader_component_mask_w_value:
			shader_animation_type = _shader_animation_type_value;
			break;
		case _shader_component_mask_xyz_rgb_color:
			shader_animation_type = _shader_animation_type_color;
			break;
		case _shader_component_mask_xy_2d_scale:
		case _shader_component_mask_zw_2d_scale:
		case _shader_component_mask_xyzw_2d_simple_transform:
		case _shader_component_mask_xyw_row1_2d_affine_transform:
		case _shader_component_mask_xyw_row2_2d_affine_transform:
		case _shader_component_mask_xyzw_row1_3d_affine_transform:
		case _shader_component_mask_xyzw_row2_3d_affine_transform:
		case _shader_component_mask_xyzw_row3_3d_affine_transform:
			shader_animation_type = NONE;
			break;
		default:
			match_unreachable(THIS_FILE, 351);
		}

		if (overlay->extern_index != 0)
		{
			string_id name = _string_id_empty_string;

			if (overlay->parameter_index != NONE)
			{
				tag_block const *parameters = shader_setup_get_shader_parameters(shader_index);
				s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(parameters, overlay->parameter_index, s_shader_parameter);

				name = parameter->name;
			}

			valid_components |= shader_setup_evaluate_overlay_override(overlay->extern_index, name, overlay->component_mask, shader_animation_type, vs_ps, result);
		}
		else if (overlay->parameter_index != NONE)
		{
			valid_components |= shader_setup_evaluate_overlay_animation(shader_index, overlay->parameter_index, overlay->component_mask, shader_animation_type, vs_ps, result);
		}
		else
		{
			match_unreachable(THIS_FILE, 386);
		}
	}

	return valid_components;
}

static unsigned long shader_setup_evaluate_overlay_animation(long shader_index, long parameter_index, long component_mask, long animation_type, bool vs_ps, real_vector4d *result)
{
	unsigned long valid_components = 0;

	if (animation_type != NONE)
	{
		valid_components = shader_setup_evaluate_overlay_simple_animation(shader_index, parameter_index, component_mask, animation_type, vs_ps, result);
	}
	else
	{
		match_assert(THIS_FILE, 415, vs_ps);
		valid_components = shader_setup_evaluate_overlay_bitmap_xform_animation(shader_index, parameter_index, component_mask, result);
	}

	return valid_components;
}

static unsigned long shader_setup_evaluate_overlay_simple_animation(long shader_index, long parameter_index, long component_mask, long animation_type, bool vs_ps, real_vector4d *result)
{
	tag_block const *shader_parameter_block = shader_setup_get_shader_parameters(shader_index);
	s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameter_block, parameter_index, s_shader_parameter);
	real_rgb_color color = { 0.0f, 0.0f, 0.0f };
	bool found = false;
	unsigned long valid_components = 0;

	match_assert(THIS_FILE, 441, result);

	for (long property_index = 0; property_index < parameter->animation_properties.count; property_index++)
	{
		s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&parameter->animation_properties, property_index, s_shader_animation_property);

		if (animation_property->type == animation_type)
		{
			c_function_definition const *function = &animation_property->function;
			real input = shader_setup_get_object_function(animation_property->input_name);
			real range = shader_setup_get_object_function(animation_property->range_name);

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

			if (animation_property->type == _shader_animation_type_value)
			{
				real value = function->map_to_output_range(function->evaluate(input, range));

				color.red = value;
				color.green = value;
				color.blue = value;
			}
			else if (animation_property->type == _shader_animation_type_color)
			{
				unsigned long pixel = function->evaluate_color(function->evaluate(input, range));

				pixel32_to_real_rgb_color(pixel, &color);
			}
			else
			{
				match_unreachable(THIS_FILE, 486);
			}

			found = true;
			break;
		}
	}

	if (found)
	{
		switch (component_mask)
		{
		case _shader_component_mask_x_value:
			result->i = color.red;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			break;
		case _shader_component_mask_y_value:
			result->j = color.red;
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			break;
		case _shader_component_mask_z_value:
			result->k = color.red;
			SET_FLAG(valid_components, _shader_component_z_bit, true);
			break;
		case _shader_component_mask_w_value:
			result->l = color.red;
			SET_FLAG(valid_components, _shader_component_w_bit, true);
			break;
		case _shader_component_mask_xyz_rgb_color:
			result->i = color.red;
			result->j = color.green;
			result->k = color.blue;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			SET_FLAG(valid_components, _shader_component_z_bit, true);
			break;
		default:
			match_unreachable(THIS_FILE, 525);
		}
	}

	return valid_components;
}

static unsigned long shader_setup_evaluate_overlay_bitmap_xform_animation(long shader_index, long parameter_index, long component_mask, real_vector4d *result)
{
	tag_block const *shader_parameter_block = shader_setup_get_shader_parameters(shader_index);
	s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameter_block, parameter_index, s_shader_parameter);
	real_matrix4x3 xform = *global_identity4x3;
	bool found = false;
	unsigned long valid_components = 0;

	match_assert(THIS_FILE, 544, result);

	{
		real_vector3d output_scale = { 1.0f, 1.0f, 1.0f };
		real_vector3d output_translation = { 0.0f, 0.0f, 0.0f };
		real rotation_angle = 0.0f;
		real cosine_amount = 1.0f;
		real sine_amount = 0.0f;

		for (long property_index = 0; property_index < parameter->animation_properties.count; property_index++)
		{
			s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&parameter->animation_properties, property_index, s_shader_animation_property);
			c_function_definition const *function = &animation_property->function;
			real input = shader_setup_get_object_function(animation_property->input_name);
			real range = shader_setup_get_object_function(animation_property->range_name);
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
				match_vassert(THIS_FILE, 612, false, "aiieee! talk to bernie");
				break;
			default:
				match_unreachable(THIS_FILE, 615);
			}
		}

		if (rotation_angle != 0.0f)
		{
			cosine_amount = cosine(rotation_angle);
			sine_amount = sine(rotation_angle);
		}

		xform.forward.i = output_scale.i * cosine_amount;
		xform.left.i = -output_scale.i * sine_amount;
		xform.position.x = ((1.0f - cosine_amount + sine_amount) * 0.5f + output_translation.i) * output_scale.i;
		xform.forward.j = output_scale.j * sine_amount;
		xform.left.j = output_scale.j * cosine_amount;
		xform.position.y = ((1.0f - cosine_amount - sine_amount) * 0.5f + output_translation.j) * output_scale.j;
		found = true;
	}

	if (found)
	{
		switch (component_mask)
		{
		case _shader_component_mask_xy_2d_scale:
			result->i = xform.forward.i;
			result->j = xform.left.j;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			break;
		case _shader_component_mask_zw_2d_scale:
			result->k = xform.forward.i;
			result->l = xform.left.j;
			SET_FLAG(valid_components, _shader_component_z_bit, true);
			SET_FLAG(valid_components, _shader_component_w_bit, true);
			break;
		case _shader_component_mask_xyzw_2d_simple_transform:
			result->i = xform.forward.i;
			result->j = xform.left.j;
			result->k = xform.position.x;
			result->l = xform.position.y;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			SET_FLAG(valid_components, _shader_component_z_bit, true);
			SET_FLAG(valid_components, _shader_component_w_bit, true);
			break;
		case _shader_component_mask_xyw_row1_2d_affine_transform:
			result->i = xform.forward.i;
			result->j = xform.left.i;
			result->l = xform.position.x;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			SET_FLAG(valid_components, _shader_component_w_bit, true);
			break;
		case _shader_component_mask_xyw_row2_2d_affine_transform:
			result->i = xform.forward.j;
			result->j = xform.left.j;
			result->l = xform.position.y;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			SET_FLAG(valid_components, _shader_component_w_bit, true);
			break;
		case _shader_component_mask_xyzw_row1_3d_affine_transform:
		case _shader_component_mask_xyzw_row2_3d_affine_transform:
		case _shader_component_mask_xyzw_row3_3d_affine_transform:
			match_vassert(THIS_FILE, 699, false, "aiieee! talk to bernie");
			break;
		default:
			match_unreachable(THIS_FILE, 702);
		}
	}

	return valid_components;
}

static unsigned long shader_setup_evaluate_overlay_override(long extern_index, string_id name, long component_mask, long animation_type, bool vs_ps, real_vector4d *result)
{
	real_rgb_color color = { 0.0f, 0.0f, 0.0f };
	bool found = false;
	unsigned long valid_components = 0;

	if (animation_type == _shader_animation_type_value)
	{
		real value = 0.0f;

		found = rasterizer_shader_get_value_override(extern_index, name, &value);
		color.red = value;
		color.green = value;
		color.blue = value;
	}
	else if (animation_type == _shader_animation_type_color)
	{
		real_rgb_color value = { 0.0f, 0.0f, 0.0f };

		found = rasterizer_shader_get_color_override(extern_index, vs_ps, &value);
		color.red = value.red;
		color.green = value.green;
		color.blue = value.blue;
	}

	if (found)
	{
		switch (component_mask)
		{
		case _shader_component_mask_x_value:
			result->i = color.red;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			break;
		case _shader_component_mask_y_value:
			result->j = color.red;
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			break;
		case _shader_component_mask_z_value:
			result->k = color.red;
			SET_FLAG(valid_components, _shader_component_z_bit, true);
			break;
		case _shader_component_mask_w_value:
			result->l = color.red;
			SET_FLAG(valid_components, _shader_component_w_bit, true);
			break;
		case _shader_component_mask_xyz_rgb_color:
			result->i = color.red;
			result->j = color.green;
			result->k = color.blue;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			SET_FLAG(valid_components, _shader_component_z_bit, true);
			break;
		default:
			match_unreachable(THIS_FILE, 774);
		}
	}

	return valid_components;
}

static real shader_setup_get_object_function(string_id name)
{
	real value = 0.0f;

	if (rasterizer_shader_get_value_override(_shader_value_extern_object_function, name, &value))
	{
		return value;
	}

	return 0.0f;
}

static tag_block const *shader_setup_get_runtime_postprocess_layers(long shader_index, long global_lighting_model_index)
{
	switch (tag_get_group_tag(shader_index))
	{
	case SHADER_DEFINITION_TAG:
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
			s_shader_postprocess_global_lighting_model const *global_lighting_model = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, global_lighting_model_index, s_shader_postprocess_global_lighting_model);
			return &global_lighting_model->layers;
		}
	case PARTICLE_DEFINITION_TAG:
		{
			c_particle_definition const *particle_definition = c_particle_definition::get(shader_index);
			return particle_definition->get_runtime_postprocess_layers(global_lighting_model_index);
		}
	default:
		match_unreachable(THIS_FILE, 813);
	}

	return NULL;
}

static tag_block const *shader_setup_get_shader_parameters(long shader_index)
{
	switch (tag_get_group_tag(shader_index))
	{
	case SHADER_DEFINITION_TAG:
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
			return &shader->parameters;
		}
	case PARTICLE_DEFINITION_TAG:
		{
			c_particle_definition const *particle_definition = c_particle_definition::get_modifiable(shader_index);
			return particle_definition->get_shader_parameters();
		}
	default:
		match_unreachable(THIS_FILE, 834);
	}

	return NULL;
}

long shader_setup_get_global_lighting_model_index(long shader_index, long lighting_model_index)
{
	switch (tag_get_group_tag(shader_index))
	{
	case SHADER_DEFINITION_TAG:
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
			return *TAG_BLOCK_GET_ELEMENT(&shader->lighting_model_indices, lighting_model_index, long);
		}
	case PARTICLE_DEFINITION_TAG:
		{
			c_particle_definition const *particle_definition = c_particle_definition::get(shader_index);
			return particle_definition->get_global_lighting_model_index(lighting_model_index);
		}
	default:
		match_unreachable(THIS_FILE, 855);
	}

	return NONE;
}

