/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/sort.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "render/render_layers.h"
#include "shaders/pixel_shader_processing/pixel_shader_builder.h"
#include "shaders/pixel_shader_processing/pixel_shader_parser.h"
#include "shaders/pixel_shader_processing/xbox_pixel_shader.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_light_response_definitions.h"
#include "shaders/shader_postprocess.h"
#include "shaders/xbox_shader_states.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\shaders\\shader_postprocess.cpp"

/* ---------- types */

struct s_temp_constant
{
	long register_index;
	real_vector4d value;
};

/* the channels of a pixel32 */
struct s_pixel32_channels
{
	unsigned long blue : 8;
	unsigned long green : 8;
	unsigned long red : 8;
	unsigned long alpha : 8;
};

/* ---------- prototypes */

static bool shader_postprocess_build_lighting_model(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, s_shader_template_global_lighting_model_reference const *src_lighting_model, s_shader_postprocess_global_lighting_model *new_lighting_model);
static bool shader_postprocess_build_layer(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, long render_layer, bool utility, bool light_response, s_shader_template_pass_reference const *pass_reference, s_shader_postprocess_layer *result);
static bool shader_postprocess_build_implementation(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, long shader_pass_index, long implementation_index, s_shader_postprocess_implementation *result);
static bool shader_postprocess_build_constant(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, s_shader_pass_constant const *constant, unsigned long valid_parameter_type_flags, real_vector3d *out_data);
static bool shader_postprocess_build_vs_constants(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, long shader_pass_index, long implementation_index, s_shader_postprocess_implementation *result);
static bool shader_postprocess_build_ps_constants(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, long shader_pass_index, long implementation_index, s_shader_postprocess_implementation *result);
static bool shader_postprocess_build_textures(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, long shader_pass_index, long implementation_index, s_shader_postprocess_implementation *result);
static bool shader_postprocess_build_states(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, long shader_pass_index, long implementation_index, s_shader_postprocess_implementation *result);
static unsigned long shader_postprocess_build_valid_parameter_type_flags_from_component_mask(long component_mask);
static long shader_postprocess_layer_to_render_layer(long layer, bool utility, bool light_response);
static s_shader_postprocess_vs_constant *shader_postprocess_get_or_add_vs_constant(s_shader_postprocess_implementation *postprocess_implementation, long shader_pass_index, long implementation_index, long register_bank, long register_index);
static s_shader_postprocess_ps_constant *shader_postprocess_get_or_add_ps_constant(s_shader_postprocess_implementation *postprocess_implementation, long shader_pass_index, long implementation_index, long stage_index, long register_index);
static s_shader_parameter const *shader_postprocess_get_parameter_from_shader(tag_block const *shader_parameters, string_id name, long *parameter_index);
static s_shader_template_parameter const *shader_postprocess_get_parameter_from_template(s_shader_template_definition const *shader_template, string_id name);
static s_shader_pass_parameter const *shader_postprocess_get_parameter_from_pass(s_shader_pass_definition const *pass, string_id name);
static bool shader_pass_postprocess_build_constant(long shader_pass_index, s_shader_pass_constant const *constant, unsigned long valid_parameter_type_flags, real_vector3d *out_data);
static bool shader_pass_postprocess_build_vs_Vn_constants(long shader_pass_index, long implementation_index, s_shader_pass_postprocess_implementation *result);
static bool shader_pass_postprocess_build_vs_Cn_constants(long shader_pass_index, long implementation_index, s_shader_pass_postprocess_implementation *result);
static bool shader_pass_postprocess_build_pixel_shader(long shader_pass_index, long implementation_index, s_shader_pass_postprocess_implementation *result);
static bool shader_pass_postprocess_build_texture_states(long shader_pass_index, long implementation_index, s_shader_pass_postprocess_implementation *result);
static bool shader_pass_postprocess_build_states(long shader_pass_index, long implementation_index, s_shader_pass_postprocess_implementation *result);
static void shader_pass_postprocess_add_state(s_shader_pass_postprocess_implementation *postprocess_implementation, long texture_stage, unsigned long d3d_state, unsigned long value);
static s_shader_pass_postprocess_vs_Vn_constant *shader_pass_postprocess_get_or_add_vs_Vn_constant(s_shader_pass_postprocess_implementation *postprocess_implementation, long register_index);
static s_temp_constant *shader_pass_postprocess_get_or_add_temp_constant(s_temp_constant *temp_constants, long *temp_constant_count, long register_index);
static bool compare_temp_constants(void const *a, void const *b, void const *data);

/* ---------- globals */

/* What to draw with when a template lacks a lighting model, best first. */
static long const legacy_fallback_lighting_models[] =
{
	_shader_global_lighting_model_bump_lightmap_separate_envmap,
	_shader_global_lighting_model_bump_lightmap_integrated_envmap,
	_shader_global_lighting_model_lightmap_integrated_envmap,
	_shader_global_lighting_model_lightmap,
	NONE
};

static long const bump_lightmap_separate_envmap_fallback_lighting_models[] =
{
	_shader_global_lighting_model_bump_lightmap_integrated_envmap,
	_shader_global_lighting_model_lightmap_integrated_envmap,
	_shader_global_lighting_model_lightmap,
	_shader_global_lighting_model_legacy,
	NONE
};

static long const bump_lightmap_integrated_envmap_fallback_lighting_models[] =
{
	_shader_global_lighting_model_bump_lightmap_separate_envmap,
	_shader_global_lighting_model_lightmap_integrated_envmap,
	_shader_global_lighting_model_lightmap,
	_shader_global_lighting_model_legacy,
	NONE
};

static long const lightmap_integrated_envmap_fallback_lighting_models[] =
{
	_shader_global_lighting_model_bump_lightmap_integrated_envmap,
	_shader_global_lighting_model_bump_lightmap_separate_envmap,
	_shader_global_lighting_model_lightmap,
	_shader_global_lighting_model_legacy,
	NONE
};

static long const lightmap_fallback_lighting_models[] =
{
	_shader_global_lighting_model_lightmap_integrated_envmap,
	_shader_global_lighting_model_bump_lightmap_integrated_envmap,
	_shader_global_lighting_model_bump_lightmap_separate_envmap,
	_shader_global_lighting_model_legacy,
	NONE
};

static long const *fallback_lighting_models[k_shader_global_lighting_model_count] =
{
	legacy_fallback_lighting_models,
	bump_lightmap_separate_envmap_fallback_lighting_models,
	bump_lightmap_integrated_envmap_fallback_lighting_models,
	lightmap_integrated_envmap_fallback_lighting_models,
	lightmap_fallback_lighting_models
};

/* ---------- public code */

bool shader_postprocess_build(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, tag_block *lighting_models, tag_block *lighting_model_indices)
{
	bool success;
	long template_index;
	long lighting_model;
	long *lighting_model_index;

	success = shader_parameters && shader_template && lighting_models && lighting_model_indices;
	if (success)
	{
		tag_block_resize(lighting_models, 0);
		tag_block_resize(lighting_model_indices, k_shader_global_lighting_model_count);

		for (template_index = 0; success && template_index < shader_template->global_lighting_models.count; template_index++)
		{
			s_shader_template_global_lighting_model_reference const *src_lighting_model = TAG_BLOCK_GET_ELEMENT(&shader_template->global_lighting_models, template_index, s_shader_template_global_lighting_model_reference);

			for (long index = 0; index < lighting_models->count; index++)
			{
				if (TAG_BLOCK_GET_ELEMENT(lighting_models, index, s_shader_postprocess_global_lighting_model)->lighting_model == src_lighting_model->lighting_model)
				{
					success = false;
					break;
				}
			}

			if (success)
			{
				long new_index = tag_block_add_element(lighting_models);
				s_shader_postprocess_global_lighting_model *new_lighting_model = TAG_BLOCK_GET_ELEMENT(lighting_models, new_index, s_shader_postprocess_global_lighting_model);

				success = shader_postprocess_build_lighting_model(shader_parameters, shader_template, src_lighting_model, new_lighting_model);
			}
		}

		lighting_model_index = TAG_BLOCK_GET_ELEMENT(lighting_model_indices, 0, long);

		for (lighting_model = 0; lighting_model < k_shader_global_lighting_model_count; lighting_model++)
		{
			long index;

			lighting_model_index[lighting_model] = NONE;

			for (index = 0; index < lighting_models->count; index++)
			{
				if (TAG_BLOCK_GET_ELEMENT(lighting_models, index, s_shader_postprocess_global_lighting_model)->lighting_model == lighting_model)
				{
					lighting_model_index[lighting_model] = index;
					break;
				}
			}

			if (lighting_model_index[lighting_model] == NONE)
			{
				long const *fallback;

				for (fallback = fallback_lighting_models[lighting_model]; *fallback != NONE; fallback++)
				{
					for (index = 0; index < lighting_models->count; index++)
					{
						if (TAG_BLOCK_GET_ELEMENT(lighting_models, index, s_shader_postprocess_global_lighting_model)->lighting_model == *fallback)
						{
							lighting_model_index[lighting_model] = *fallback;
							break;
						}
					}
				}
			}
		}

		if (!success)
		{
			tag_block_resize(lighting_models, 0);
		}
	}

	return success;
}

bool shader_pass_postprocess_build_runtime_implementations(long shader_pass_index)
{
	bool success = true;
	s_shader_pass_definition *pass = (s_shader_pass_definition *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);

	if (tag_block_resize(&pass->postprocess_implementations, pass->implementations.count))
	{
		for (long implementation_index = 0; success && implementation_index < pass->implementations.count; implementation_index++)
		{
			s_shader_pass_postprocess_implementation *implementation = TAG_BLOCK_GET_ELEMENT(&pass->postprocess_implementations, implementation_index, s_shader_pass_postprocess_implementation);

			if (!shader_pass_postprocess_build_vs_Vn_constants(shader_pass_index, implementation_index, implementation) ||
				!shader_pass_postprocess_build_vs_Cn_constants(shader_pass_index, implementation_index, implementation) ||
				!shader_pass_postprocess_build_pixel_shader(shader_pass_index, implementation_index, implementation) ||
				!shader_pass_postprocess_build_texture_states(shader_pass_index, implementation_index, implementation) ||
				!shader_pass_postprocess_build_states(shader_pass_index, implementation_index, implementation))
			{
				error(_error_silent, "### ERROR shader pass '%s' postprocess failed", tag_get_name(shader_pass_index));
				success = false;
			}
		}
	}
	else
	{
		error(_error_silent, "### ERROR shader pass '%s' postprocess failed to resize implementations block", tag_get_name(shader_pass_index));
		success = false;
	}

	return success;
}

/* ---------- private code */

static bool shader_postprocess_build_lighting_model(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, s_shader_template_global_lighting_model_reference const *src_lighting_model, s_shader_postprocess_global_lighting_model *new_lighting_model)
{
	bool success = true;

	match_assert(THIS_FILE, 186, shader_parameters!=NULL);
	match_assert(THIS_FILE, 187, shader_template!=NULL);
	match_assert(THIS_FILE, 188, src_lighting_model!=NULL);
	match_assert(THIS_FILE, 189, new_lighting_model!=NULL);

	tag_block_resize(&new_lighting_model->layers, k_number_of_render_layers);
	new_lighting_model->lighting_model = src_lighting_model->lighting_model;

	for (long render_layer = 0; success && render_layer < k_number_of_render_layers; render_layer++)
	{
		s_shader_postprocess_layer *layer = TAG_BLOCK_GET_ELEMENT(&new_lighting_model->layers, render_layer, s_shader_postprocess_layer);
		long pass_index;

		for (pass_index = 0; success && pass_index < src_lighting_model->passes.count; pass_index++)
		{
			s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&src_lighting_model->passes, pass_index, s_shader_template_pass_reference);

			success = shader_postprocess_build_layer(shader_parameters, shader_template, render_layer, false, false, pass_reference, layer);
		}

		if (shader_template->light_response.index != NONE)
		{
			s_shader_light_response_definition const *light_response = (s_shader_light_response_definition const *)tag_get(SHADER_LIGHT_RESPONSE_DEFINITION_TAG, shader_template->light_response.index);
			long lighting_model_index;

			for (lighting_model_index = 0; lighting_model_index < light_response->global_lighting_models.count; lighting_model_index++)
			{
				s_shader_template_global_lighting_model_reference const *lighting_model = TAG_BLOCK_GET_ELEMENT(&light_response->global_lighting_models, lighting_model_index, s_shader_template_global_lighting_model_reference);

				if (lighting_model->lighting_model == src_lighting_model->lighting_model)
				{
					for (pass_index = 0; success && pass_index < lighting_model->passes.count; pass_index++)
					{
						s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&lighting_model->passes, pass_index, s_shader_template_pass_reference);

						if (!shader_postprocess_build_layer(shader_parameters, shader_template, render_layer, false, true, pass_reference, layer))
						{
							success = false;
						}
					}
					break;
				}
			}

			if (success)
			{
				for (lighting_model_index = 0; lighting_model_index < light_response->dynamic_lighting_models.count; lighting_model_index++)
				{
					s_shader_template_global_lighting_model_reference const *lighting_model = TAG_BLOCK_GET_ELEMENT(&light_response->dynamic_lighting_models, lighting_model_index, s_shader_template_global_lighting_model_reference);

					if (lighting_model->lighting_model == src_lighting_model->lighting_model)
					{
						for (pass_index = 0; success && pass_index < lighting_model->passes.count; pass_index++)
						{
							s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&lighting_model->passes, pass_index, s_shader_template_pass_reference);

							if (!shader_postprocess_build_layer(shader_parameters, shader_template, render_layer, false, true, pass_reference, layer))
							{
								success = false;
							}
						}
					}
				}
			}
		}
	}

	return success;
}

static bool shader_postprocess_build_layer(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, long render_layer, bool utility, bool light_response, s_shader_template_pass_reference const *pass_reference, s_shader_postprocess_layer *result)
{
	bool success = true;

	if (render_layer == shader_postprocess_layer_to_render_layer(pass_reference->layer, utility, light_response) && pass_reference->shader_pass.index != NONE)
	{
		s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass_reference->shader_pass.index);
		long pass_index = tag_block_add_element(&result->passes);
		s_shader_postprocess_pass *pass = TAG_BLOCK_GET_ELEMENT(&result->passes, pass_index, s_shader_postprocess_pass);

		tag_reference_set(&pass->shader_pass, SHADER_PASS_DEFINITION_TAG, pass_reference->shader_pass.name);
		resolve_tag_reference(&pass->shader_pass);

		if (tag_block_resize(&pass->implementations, shader_pass->implementations.count))
		{
			for (long implementation_index = 0; implementation_index < shader_pass->implementations.count; implementation_index++)
			{
				s_shader_postprocess_implementation *implementation = TAG_BLOCK_GET_ELEMENT(&pass->implementations, implementation_index, s_shader_postprocess_implementation);

				if (!shader_postprocess_build_implementation(shader_parameters, shader_template, pass_reference->shader_pass.index, implementation_index, implementation))
				{
					error(_error_silent, "### ERROR shader postprocess failed to build implementation");
					success = false;
					break;
				}
			}
		}
		else
		{
			error(_error_silent, "### ERROR shader postprocess failed to resize implementations block");
			success = false;
		}
	}

	return success;
}

static bool shader_postprocess_build_implementation(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, long shader_pass_index, long implementation_index, s_shader_postprocess_implementation *result)
{
	if (shader_postprocess_build_vs_constants(shader_parameters, shader_template, shader_pass_index, implementation_index, result) &&
		shader_postprocess_build_ps_constants(shader_parameters, shader_template, shader_pass_index, implementation_index, result) &&
		shader_postprocess_build_textures(shader_parameters, shader_template, shader_pass_index, implementation_index, result) &&
		shader_postprocess_build_states(shader_parameters, shader_template, shader_pass_index, implementation_index, result))
	{
		return true;
	}

	return false;
}

static bool shader_postprocess_build_constant(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, s_shader_pass_constant const *constant, unsigned long valid_parameter_type_flags, real_vector3d *out_data)
{
	bool success = false;
	s_shader_parameter const *shader_parameter;

	match_assert(THIS_FILE, 444, constant);
	match_assert(THIS_FILE, 445, out_data);

	shader_parameter = shader_postprocess_get_parameter_from_shader(shader_parameters, constant->parameter_name, NULL);
	if (shader_parameter && TEST_FLAG(valid_parameter_type_flags, shader_parameter->type) && shader_parameter->type != _shader_parameter_type_bitmap)
	{
		if (shader_parameter->type == _shader_parameter_type_value)
		{
			out_data->i = shader_parameter->value;
			out_data->j = shader_parameter->value;
			out_data->k = shader_parameter->value;
		}
		else if (shader_parameter->type == _shader_parameter_type_color)
		{
			out_data->i = shader_parameter->color.red;
			out_data->j = shader_parameter->color.green;
			out_data->k = shader_parameter->color.blue;
		}
		else
		{
			match_unreachable(THIS_FILE, 472);
		}

		success = true;
	}

	if (!success)
	{
		s_shader_template_parameter const *template_parameter = shader_postprocess_get_parameter_from_template(shader_template, constant->parameter_name);

		if (template_parameter && TEST_FLAG(valid_parameter_type_flags, template_parameter->type) && template_parameter->type != _shader_parameter_type_bitmap)
		{
			if (template_parameter->type == _shader_parameter_type_value)
			{
				out_data->i = template_parameter->default_value;
				out_data->j = template_parameter->default_value;
				out_data->k = template_parameter->default_value;
			}
			else if (template_parameter->type == _shader_parameter_type_color)
			{
				out_data->i = template_parameter->default_color.red;
				out_data->j = template_parameter->default_color.green;
				out_data->k = template_parameter->default_color.blue;
			}
			else
			{
				match_unreachable(THIS_FILE, 504);
			}

			success = true;
		}
	}

	return success;
}

static bool shader_postprocess_build_vs_constants(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, long shader_pass_index, long implementation_index, s_shader_postprocess_implementation *result)
{
	s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	s_shader_pass_implementation const *implementation = TAG_BLOCK_GET_ELEMENT(&pass->implementations, implementation_index, s_shader_pass_implementation);

	match_assert(THIS_FILE, 526, result);
	match_assert(THIS_FILE, 527, TEST_FLAG(pass->runtime_flags, _shader_pass_runtime_postprocessed_bit));

	for (long constant_index = 0; constant_index < implementation->vertex_shader_constants.count; constant_index++)
	{
		s_shader_pass_constant const *constant = TAG_BLOCK_GET_ELEMENT(&implementation->vertex_shader_constants, constant_index, s_shader_pass_constant);
		unsigned long valid_parameter_type_flags = shader_postprocess_build_valid_parameter_type_flags_from_component_mask(constant->component_mask);
		real_vector3d data = { 0.0f, 0.0f, 0.0f };

		if (shader_postprocess_build_constant(shader_parameters, shader_template, constant, valid_parameter_type_flags, &data))
		{
			s_shader_postprocess_vs_constant *postprocess_constant = shader_postprocess_get_or_add_vs_constant(result, shader_pass_index, implementation_index, constant->type, constant->register_index);

			switch (constant->component_mask)
			{
			case _shader_component_mask_x_value:
				postprocess_constant->value.i = data.i;
				break;
			case _shader_component_mask_y_value:
				postprocess_constant->value.j = data.i;
				break;
			case _shader_component_mask_z_value:
				postprocess_constant->value.k = data.i;
				break;
			case _shader_component_mask_w_value:
				postprocess_constant->value.l = data.i;
				break;
			case _shader_component_mask_xyz_rgb_color:
				postprocess_constant->value.i = data.i;
				postprocess_constant->value.j = data.j;
				postprocess_constant->value.k = data.k;
				break;
			default:
				match_unreachable(THIS_FILE, 570);
			}
		}

		if (constant->source_extern != 0)
		{
			long parameter_index = NONE;
			s_shader_postprocess_vs_constant *postprocess_constant = shader_postprocess_get_or_add_vs_constant(result, shader_pass_index, implementation_index, constant->type, constant->register_index);
			long overlay_index = tag_block_add_element(&postprocess_constant->overlays);
			s_shader_postprocess_overlay *overlay = TAG_BLOCK_GET_ELEMENT(&postprocess_constant->overlays, overlay_index, s_shader_postprocess_overlay);

			shader_postprocess_get_parameter_from_shader(shader_parameters, constant->parameter_name, &parameter_index);
			overlay->parameter_index = (char)parameter_index;
			overlay->extern_index = (byte)constant->source_extern;
			overlay->component_mask = (byte)constant->component_mask;
		}
		else
		{
			long parameter_index = NONE;
			s_shader_parameter const *shader_parameter = shader_postprocess_get_parameter_from_shader(shader_parameters, constant->parameter_name, &parameter_index);
			s_shader_template_parameter const *template_parameter = shader_postprocess_get_parameter_from_template(shader_template, constant->parameter_name);

			if (shader_parameter && template_parameter && TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit) && TEST_FLAG(valid_parameter_type_flags, shader_parameter->type))
			{
				s_shader_postprocess_vs_constant *postprocess_constant = shader_postprocess_get_or_add_vs_constant(result, shader_pass_index, implementation_index, constant->type, constant->register_index);
				long overlay_index = tag_block_add_element(&postprocess_constant->overlays);
				s_shader_postprocess_overlay *overlay = TAG_BLOCK_GET_ELEMENT(&postprocess_constant->overlays, overlay_index, s_shader_postprocess_overlay);

				overlay->parameter_index = (char)parameter_index;
				overlay->extern_index = 0;
				overlay->component_mask = (byte)constant->component_mask;
			}
		}
	}

	return true;
}

static bool shader_postprocess_build_ps_constants(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, long shader_pass_index, long implementation_index, s_shader_postprocess_implementation *result)
{
	s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	s_shader_pass_implementation const *implementation = TAG_BLOCK_GET_ELEMENT(&pass->implementations, implementation_index, s_shader_pass_implementation);

	match_assert(THIS_FILE, 642, result);
	match_assert(THIS_FILE, 643, TEST_FLAG(pass->runtime_flags, _shader_pass_runtime_postprocessed_bit));

	for (long constant_index = 0; constant_index < implementation->pixel_shader_constants.count; constant_index++)
	{
		s_shader_pass_constant const *constant = TAG_BLOCK_GET_ELEMENT(&implementation->pixel_shader_constants, constant_index, s_shader_pass_constant);
		unsigned long valid_parameter_type_flags = shader_postprocess_build_valid_parameter_type_flags_from_component_mask(constant->component_mask);
		real_vector3d data = { 0.0f, 0.0f, 0.0f };

		if (shader_postprocess_build_constant(shader_parameters, shader_template, constant, valid_parameter_type_flags, &data))
		{
			s_shader_postprocess_ps_constant *postprocess_constant = shader_postprocess_get_or_add_ps_constant(result, shader_pass_index, implementation_index, constant->type, constant->register_index);
			pixel32 pixel;

			data.i = PIN(data.i, 0.0f, 1.0f);
			data.j = PIN(data.j, 0.0f, 1.0f);
			data.k = PIN(data.k, 0.0f, 1.0f);
			pixel = real_rgb_color_to_pixel32((real_rgb_color const *)&data);

			switch (constant->component_mask)
			{
			case _shader_component_mask_x_value:
				((s_pixel32_channels *)&postprocess_constant->value)->red = pixel >> 16;
				break;
			case _shader_component_mask_y_value:
				((s_pixel32_channels *)&postprocess_constant->value)->green = pixel >> 16;
				break;
			case _shader_component_mask_z_value:
				((s_pixel32_channels *)&postprocess_constant->value)->blue = pixel >> 16;
				break;
			case _shader_component_mask_w_value:
				((s_pixel32_channels *)&postprocess_constant->value)->alpha = pixel >> 16;
				break;
			case _shader_component_mask_xyz_rgb_color:
				((s_pixel32_channels *)&postprocess_constant->value)->red = pixel >> 16;
				((s_pixel32_channels *)&postprocess_constant->value)->green = pixel >> 8;
				((s_pixel32_channels *)&postprocess_constant->value)->blue = pixel;
				break;
			default:
				match_unreachable(THIS_FILE, 695);
			}
		}

		if (constant->source_extern != 0)
		{
			long parameter_index = NONE;
			s_shader_postprocess_ps_constant *postprocess_constant = shader_postprocess_get_or_add_ps_constant(result, shader_pass_index, implementation_index, constant->type, constant->register_index);
			long overlay_index = tag_block_add_element(&postprocess_constant->overlays);
			s_shader_postprocess_overlay *overlay = TAG_BLOCK_GET_ELEMENT(&postprocess_constant->overlays, overlay_index, s_shader_postprocess_overlay);

			shader_postprocess_get_parameter_from_shader(shader_parameters, constant->parameter_name, &parameter_index);
			overlay->parameter_index = (char)parameter_index;
			overlay->extern_index = (byte)constant->source_extern;
			overlay->component_mask = (byte)constant->component_mask;
		}
		else
		{
			long parameter_index = NONE;
			s_shader_parameter const *shader_parameter = shader_postprocess_get_parameter_from_shader(shader_parameters, constant->parameter_name, &parameter_index);
			s_shader_template_parameter const *template_parameter = shader_postprocess_get_parameter_from_template(shader_template, constant->parameter_name);

			if (shader_parameter && template_parameter && TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit) && TEST_FLAG(valid_parameter_type_flags, shader_parameter->type))
			{
				s_shader_postprocess_ps_constant *postprocess_constant = shader_postprocess_get_or_add_ps_constant(result, shader_pass_index, implementation_index, constant->type, constant->register_index);
				long overlay_index = tag_block_add_element(&postprocess_constant->overlays);
				s_shader_postprocess_overlay *overlay = TAG_BLOCK_GET_ELEMENT(&postprocess_constant->overlays, overlay_index, s_shader_postprocess_overlay);

				overlay->parameter_index = (char)parameter_index;
				overlay->extern_index = 0;
				overlay->component_mask = (byte)constant->component_mask;
			}
		}
	}

	return true;
}

static bool shader_postprocess_build_textures(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, long shader_pass_index, long implementation_index, s_shader_postprocess_implementation *result)
{
	bool success = true;
	s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	s_shader_pass_implementation const *implementation = TAG_BLOCK_GET_ELEMENT(&pass->implementations, implementation_index, s_shader_pass_implementation);

	match_assert(THIS_FILE, 766, result);
	match_assert(THIS_FILE, 767, TEST_FLAG(pass->runtime_flags, _shader_pass_runtime_postprocessed_bit));

	if (tag_block_resize(&result->textures, implementation->textures.count))
	{
		for (long texture_index = 0; texture_index < implementation->textures.count; texture_index++)
		{
			s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&implementation->textures, texture_index, s_shader_pass_texture);
			s_shader_postprocess_texture *postprocess_texture = TAG_BLOCK_GET_ELEMENT(&result->textures, texture_index, s_shader_postprocess_texture);
			s_shader_pass_parameter const *pass_parameter = shader_postprocess_get_parameter_from_pass(pass, texture->source_parameter_name);
			s_shader_template_parameter const *template_parameter;

			if (pass_parameter && pass_parameter->type == _shader_parameter_type_bitmap && pass_parameter->default_bitmap.index != NONE)
			{
				postprocess_texture->flags = pass_parameter->flags;
			}

			if (texture->source_extern != _shader_texture_extern_none)
			{
				SET_FLAG(postprocess_texture->flags, _shader_postprocess_texture_no_mipmap_lod_bit, true);
			}

			if (texture->mode != _pixel_shader_texture_mode_2d)
			{
				SET_FLAG(postprocess_texture->flags, _shader_postprocess_texture_no_mipmap_lod_bit, true);
			}

			template_parameter = shader_postprocess_get_parameter_from_template(shader_template, texture->source_parameter_name);
			if (template_parameter && template_parameter->type == _shader_parameter_type_bitmap && template_parameter->default_bitmap.index != NONE && TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
			{
				SET_FLAG(postprocess_texture->flags, _shader_postprocess_texture_no_mipmap_lod_bit, true);
			}

			if (texture->source_extern != _shader_texture_extern_none)
			{
				postprocess_texture->texture_extern = texture->source_extern;
			}
			else
			{
				char const *bitmap_name = NULL;
				long parameter_index = NONE;
				s_shader_parameter const *shader_parameter = shader_postprocess_get_parameter_from_shader(shader_parameters, texture->source_parameter_name, NULL);

				if (shader_parameter && shader_parameter->type == _shader_parameter_type_bitmap && shader_parameter->bitmap.index != NONE)
				{
					bitmap_name = shader_parameter->bitmap.name;
				}

				if (!bitmap_name)
				{
					s_shader_template_parameter const *template_parameter = shader_postprocess_get_parameter_from_template(shader_template, texture->source_parameter_name);

					if (template_parameter && template_parameter->type == _shader_parameter_type_bitmap && template_parameter->default_bitmap.index != NONE)
					{
						bitmap_name = template_parameter->default_bitmap.name;
					}
				}

				if (!bitmap_name)
				{
					s_shader_pass_parameter const *pass_parameter = shader_postprocess_get_parameter_from_pass(pass, texture->source_parameter_name);

					if (pass_parameter && pass_parameter->type == _shader_parameter_type_bitmap && pass_parameter->default_bitmap.index != NONE)
					{
						bitmap_name = pass_parameter->default_bitmap.name;
					}
				}

				if (bitmap_name)
				{
					tag_reference_set(&postprocess_texture->bitmap, BITMAP_GROUP_TAG, bitmap_name);
					resolve_tag_reference(&postprocess_texture->bitmap);
				}
			}
		}
	}
	else
	{
		success = false;
	}

	return success;
}

static bool shader_postprocess_build_states(tag_block const *shader_parameters, s_shader_template_definition const *shader_template, long shader_pass_index, long implementation_index, s_shader_postprocess_implementation *result)
{
	return true;
}

static unsigned long shader_postprocess_build_valid_parameter_type_flags_from_component_mask(long component_mask)
{
	unsigned long valid_parameter_type_flags = 0;

	switch (component_mask)
	{
	case _shader_component_mask_x_value:
	case _shader_component_mask_y_value:
	case _shader_component_mask_z_value:
	case _shader_component_mask_w_value:
		valid_parameter_type_flags = FLAG(_shader_parameter_type_value);
		break;
	case _shader_component_mask_xyz_rgb_color:
		valid_parameter_type_flags = FLAG(_shader_parameter_type_value) | FLAG(_shader_parameter_type_color);
		break;
	case _shader_component_mask_xy_2d_scale:
	case _shader_component_mask_zw_2d_scale:
	case _shader_component_mask_xyzw_2d_simple_transform:
	case _shader_component_mask_xyw_row1_2d_affine_transform:
	case _shader_component_mask_xyw_row2_2d_affine_transform:
	case _shader_component_mask_xyzw_row1_3d_affine_transform:
	case _shader_component_mask_xyzw_row2_3d_affine_transform:
	case _shader_component_mask_xyzw_row3_3d_affine_transform:
		valid_parameter_type_flags = FLAG(_shader_parameter_type_bitmap);
		break;
	default:
		match_unreachable(THIS_FILE, 935);
	}

	return valid_parameter_type_flags;
}

static long shader_postprocess_layer_to_render_layer(long layer, bool utility, bool light_response)
{
	long render_layer = NONE;

	if (!light_response)
	{
		switch (layer)
		{
		case _shader_template_layer_bump_accumulate:
			render_layer = utility ? _render_layer_bumpaccum_utility : _render_layer_bumpaccum;
			break;
		case _shader_template_layer_texture_accumulate:
			render_layer = utility ? _render_layer_texaccum_utility : _render_layer_texaccum;
			break;
		case _shader_template_layer_environment_map:
			render_layer = utility ? _render_layer_environment_map_utility : _render_layer_environment_map;
			break;
		case _shader_template_layer_self_illumination:
			render_layer = utility ? _render_layer_self_illumination_utility : _render_layer_self_illumination;
			break;
		case _shader_template_layer_overlay:
			render_layer = utility ? _render_layer_overlay_utility : _render_layer_overlay;
			break;
		case _shader_template_layer_transparent:
			render_layer = _render_layer_transparent;
			break;
		default:
			match_unreachable(THIS_FILE, 971);
		}
	}
	else
	{
		switch (layer)
		{
		case _shader_light_response_layer_accumulate:
			render_layer = utility ? _render_layer_lightaccum_utility : _render_layer_lightaccum;
			break;
		case _shader_light_response_layer_utility:
			render_layer = _render_layer_lightaccum_utility;
			break;
		case _shader_light_response_layer_lightmap_indirect:
			render_layer = _render_layer_lightmap_indirect;
			break;
		case _shader_light_response_layer_lightmap_diffuse:
			render_layer = _render_layer_lightmap_diffuse;
			break;
		case _shader_light_response_layer_lightmap_specular:
			render_layer = _render_layer_lightmap_specular;
			break;
		default:
			match_unreachable(THIS_FILE, 994);
		}
	}

	return render_layer;
}

static s_shader_postprocess_vs_constant *shader_postprocess_get_or_add_vs_constant(s_shader_postprocess_implementation *postprocess_implementation, long shader_pass_index, long implementation_index, long register_bank, long register_index)
{
	s_shader_postprocess_vs_constant *postprocess_constant;
	s_shader_pass_definition const *pass;
	s_shader_pass_postprocess_implementation const *pass_implementation;
	long constant_index;

	match_assert(THIS_FILE, 1012, postprocess_implementation);

	for (constant_index = 0; constant_index < postprocess_implementation->vertex_shader_constants.count; constant_index++)
	{
		postprocess_constant = TAG_BLOCK_GET_ELEMENT(&postprocess_implementation->vertex_shader_constants, constant_index, s_shader_postprocess_vs_constant);

		if (postprocess_constant->register_bank == register_bank && postprocess_constant->register_index == register_index)
		{
			return postprocess_constant;
		}
	}

	constant_index = tag_block_add_element(&postprocess_implementation->vertex_shader_constants);
	postprocess_constant = TAG_BLOCK_GET_ELEMENT(&postprocess_implementation->vertex_shader_constants, constant_index, s_shader_postprocess_vs_constant);
	postprocess_constant->register_bank = (byte)register_bank;
	postprocess_constant->register_index = (char)register_index;

	pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	pass_implementation = TAG_BLOCK_GET_ELEMENT(&pass->postprocess_implementations, implementation_index, s_shader_pass_postprocess_implementation);

	if (register_bank == _shader_constant_type_vn)
	{
		for (constant_index = 0; constant_index < pass_implementation->vs_Vn_constants.count; constant_index++)
		{
			s_shader_pass_postprocess_vs_Vn_constant const *pass_constant = TAG_BLOCK_GET_ELEMENT(&pass_implementation->vs_Vn_constants, constant_index, s_shader_pass_postprocess_vs_Vn_constant);

			if (pass_constant->register_index == register_index)
			{
				postprocess_constant->data_index = pass_constant->data_index;
				return postprocess_constant;
			}
		}
	}
	else if (register_bank == _shader_constant_type_cn)
	{
		for (constant_index = 0; constant_index < pass_implementation->vs_Cn_constants.count; constant_index++)
		{
			s_shader_pass_postprocess_vs_Cn_constant const *pass_constant = TAG_BLOCK_GET_ELEMENT(&pass_implementation->vs_Cn_constants, constant_index, s_shader_pass_postprocess_vs_Cn_constant);

			if (register_index >= pass_constant->register_index && register_index < pass_constant->register_index + pass_constant->count)
			{
				postprocess_constant->data_index = (byte)(pass_constant->data_index + postprocess_constant->register_index - pass_constant->register_index);
				return postprocess_constant;
			}
		}
	}
	else
	{
		match_unreachable(THIS_FILE, 1079);
	}

	postprocess_constant->data_index = (byte)NONE;

	return postprocess_constant;
}

static s_shader_postprocess_ps_constant *shader_postprocess_get_or_add_ps_constant(s_shader_postprocess_implementation *postprocess_implementation, long shader_pass_index, long implementation_index, long stage_index, long register_index)
{
	s_shader_postprocess_ps_constant *postprocess_constant;
	long constant_index;

	match_assert(THIS_FILE, 1104, postprocess_implementation);

	for (constant_index = 0; constant_index < postprocess_implementation->pixel_shader_constants.count; constant_index++)
	{
		postprocess_constant = TAG_BLOCK_GET_ELEMENT(&postprocess_implementation->pixel_shader_constants, constant_index, s_shader_postprocess_ps_constant);

		if (postprocess_constant->stage_index == stage_index && postprocess_constant->register_index == register_index)
		{
			return postprocess_constant;
		}
	}

	constant_index = tag_block_add_element(&postprocess_implementation->pixel_shader_constants);
	postprocess_constant = TAG_BLOCK_GET_ELEMENT(&postprocess_implementation->pixel_shader_constants, constant_index, s_shader_postprocess_ps_constant);
	postprocess_constant->stage_index = (byte)stage_index;
	postprocess_constant->register_index = (char)register_index;
	postprocess_constant->data_index = (byte)NONE;

	return postprocess_constant;
}

static s_shader_parameter const *shader_postprocess_get_parameter_from_shader(tag_block const *shader_parameters, string_id name, long *parameter_index)
{
	match_assert(THIS_FILE, 1142, shader_parameters);

	for (long index = 0; index < shader_parameters->count; index++)
	{
		s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(shader_parameters, index, s_shader_parameter);

		if (parameter->name == name)
		{
			if (parameter_index)
			{
				*parameter_index = index;
			}

			return parameter;
		}
	}

	if (parameter_index)
	{
		*parameter_index = NONE;
	}

	return NULL;
}

static s_shader_template_parameter const *shader_postprocess_get_parameter_from_template(s_shader_template_definition const *shader_template, string_id name)
{
	match_assert(THIS_FILE, 1173, shader_template);

	for (long category_index = 0; category_index < shader_template->categories.count; category_index++)
	{
		s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);

		for (long parameter_index = 0; parameter_index < category->parameters.count; parameter_index++)
		{
			s_shader_template_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter);

			if (parameter->name == name)
			{
				return parameter;
			}
		}
	}

	return NULL;
}

static s_shader_pass_parameter const *shader_postprocess_get_parameter_from_pass(s_shader_pass_definition const *pass, string_id name)
{
	match_assert(THIS_FILE, 1200, pass);

	for (long parameter_index = 0; parameter_index < pass->parameters.count; parameter_index++)
	{
		s_shader_pass_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&pass->parameters, parameter_index, s_shader_pass_parameter);

		if (parameter->name == name)
		{
			return parameter;
		}
	}

	return NULL;
}

static bool shader_pass_postprocess_build_constant(long shader_pass_index, s_shader_pass_constant const *constant, unsigned long valid_parameter_type_flags, real_vector3d *out_data)
{
	s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	bool success = false;
	s_shader_pass_parameter const *parameter;

	match_assert(THIS_FILE, 1227, constant);
	match_assert(THIS_FILE, 1228, out_data);

	parameter = shader_postprocess_get_parameter_from_pass(pass, constant->parameter_name);
	if (parameter && TEST_FLAG(valid_parameter_type_flags, parameter->type) && parameter->type != _shader_parameter_type_bitmap)
	{
		if (parameter->type == _shader_parameter_type_value)
		{
			out_data->i = parameter->default_value;
			out_data->j = parameter->default_value;
			out_data->k = parameter->default_value;
		}
		else if (parameter->type == _shader_parameter_type_color)
		{
			out_data->i = parameter->default_color.red;
			out_data->j = parameter->default_color.green;
			out_data->k = parameter->default_color.blue;
		}
		else
		{
			match_unreachable(THIS_FILE, 1252);
		}

		success = true;
	}

	return success;
}

static bool shader_pass_postprocess_build_vs_Vn_constants(long shader_pass_index, long implementation_index, s_shader_pass_postprocess_implementation *result)
{
	s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	s_shader_pass_implementation const *implementation = TAG_BLOCK_GET_ELEMENT(&pass->implementations, implementation_index, s_shader_pass_implementation);

	match_assert(THIS_FILE, 1270, result);

	if (implementation->vertex_shader_constants.count > 0)
	{
		for (long constant_index = 0; constant_index < implementation->vertex_shader_constants.count; constant_index++)
		{
			s_shader_pass_constant const *constant = TAG_BLOCK_GET_ELEMENT(&implementation->vertex_shader_constants, constant_index, s_shader_pass_constant);
			unsigned long valid_parameter_type_flags = shader_postprocess_build_valid_parameter_type_flags_from_component_mask(constant->component_mask);

			if (constant->type == _shader_constant_type_vn)
			{
				s_shader_pass_postprocess_vs_Vn_constant *postprocess_constant = shader_pass_postprocess_get_or_add_vs_Vn_constant(result, constant->register_index);

				if (constant->source_extern == 0)
				{
					s_shader_pass_parameter const *parameter = shader_postprocess_get_parameter_from_pass(pass, constant->parameter_name);

					if (parameter && TEST_FLAG(valid_parameter_type_flags, parameter->type))
					{
						real_vector3d data = { 0.0f, 0.0f, 0.0f };

						if (shader_pass_postprocess_build_constant(shader_pass_index, constant, valid_parameter_type_flags, &data))
						{
							real_vector4d *value = TAG_BLOCK_GET_ELEMENT(&result->vs_constants, postprocess_constant->data_index, real_vector4d);

							switch (constant->component_mask)
							{
							case _shader_component_mask_x_value:
								value->i = data.i;
								break;
							case _shader_component_mask_y_value:
								value->j = data.i;
								break;
							case _shader_component_mask_z_value:
								value->k = data.i;
								break;
							case _shader_component_mask_w_value:
								value->l = data.i;
								break;
							case _shader_component_mask_xyz_rgb_color:
								value->i = data.i;
								value->j = data.j;
								value->k = data.k;
								break;
							default:
								match_unreachable(THIS_FILE, 1326);
							}
						}
					}
				}
			}
		}
	}

	return true;
}

/* Neighboring registers share an element, so that the game can set them at once. */
static bool shader_pass_postprocess_build_vs_Cn_constants(long shader_pass_index, long implementation_index, s_shader_pass_postprocess_implementation *result)
{
	s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	s_shader_pass_implementation const *implementation = TAG_BLOCK_GET_ELEMENT(&pass->implementations, implementation_index, s_shader_pass_implementation);

	if (implementation->vertex_shader_constants.count > 0)
	{
		s_temp_constant *temp_constants = (s_temp_constant *)match_malloc(THIS_FILE, 1358, implementation->vertex_shader_constants.count * sizeof(s_temp_constant));
		long temp_constant_count = 0;
		s_shader_pass_postprocess_vs_Cn_constant *postprocess_constant;
		long constant_index;

		match_assert(THIS_FILE, 1361, result);
		match_assert(THIS_FILE, 1362, temp_constants);

		for (constant_index = 0; constant_index < implementation->vertex_shader_constants.count; constant_index++)
		{
			s_shader_pass_constant const *constant = TAG_BLOCK_GET_ELEMENT(&implementation->vertex_shader_constants, constant_index, s_shader_pass_constant);
			unsigned long valid_parameter_type_flags = shader_postprocess_build_valid_parameter_type_flags_from_component_mask(constant->component_mask);

			if (constant->type == _shader_constant_type_cn)
			{
				s_temp_constant *temp_constant = shader_pass_postprocess_get_or_add_temp_constant(temp_constants, &temp_constant_count, constant->register_index);

				if (constant->source_extern == 0)
				{
					s_shader_pass_parameter const *parameter = shader_postprocess_get_parameter_from_pass(pass, constant->parameter_name);

					if (parameter && TEST_FLAG(valid_parameter_type_flags, parameter->type))
					{
						real_vector3d data = { 0.0f, 0.0f, 0.0f };

						if (shader_pass_postprocess_build_constant(shader_pass_index, constant, valid_parameter_type_flags, &data))
						{
							switch (constant->component_mask)
							{
							case _shader_component_mask_x_value:
								temp_constant->value.i = data.i;
								break;
							case _shader_component_mask_y_value:
								temp_constant->value.j = data.i;
								break;
							case _shader_component_mask_z_value:
								temp_constant->value.k = data.i;
								break;
							case _shader_component_mask_w_value:
								temp_constant->value.l = data.i;
								break;
							case _shader_component_mask_xyz_rgb_color:
								temp_constant->value.i = data.i;
								temp_constant->value.j = data.j;
								temp_constant->value.k = data.k;
								break;
							default:
								match_unreachable(THIS_FILE, 1417);
							}
						}
					}
				}
			}
		}

		qsort_elements(temp_constants, temp_constant_count, sizeof(s_temp_constant), compare_temp_constants, NULL);

		postprocess_constant = NULL;

		for (constant_index = 0; constant_index < temp_constant_count; constant_index++)
		{
			s_temp_constant const *temp_constant = &temp_constants[constant_index];
			real_vector4d *value;
			long value_index;

			if (constant_index == 0 || temp_constant->register_index > temp_constants[constant_index - 1].register_index + 1)
			{
				long postprocess_constant_index = tag_block_add_element(&result->vs_Cn_constants);

				postprocess_constant = TAG_BLOCK_GET_ELEMENT(&result->vs_Cn_constants, postprocess_constant_index, s_shader_pass_postprocess_vs_Cn_constant);
				postprocess_constant->register_index = (char)temp_constant->register_index;
				postprocess_constant->data_index = (byte)result->vs_constants.count;
				postprocess_constant->count = 0;
			}

			value_index = tag_block_add_element(&result->vs_constants);
			value = TAG_BLOCK_GET_ELEMENT(&result->vs_constants, value_index, real_vector4d);

			match_assert(THIS_FILE, 1460, postprocess_constant);
			*value = temp_constant->value;
			postprocess_constant->count++;
		}

		match_free(THIS_FILE, 1467, temp_constants);
	}

	return true;
}

static bool shader_pass_postprocess_build_pixel_shader(long shader_pass_index, long implementation_index, s_shader_pass_postprocess_implementation *result)
{
	s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	s_shader_pass_implementation *implementation = TAG_BLOCK_GET_ELEMENT(&pass->implementations, implementation_index, s_shader_pass_implementation);
	XBOX_D3DPixelShaderDef *pixel_shader;

	match_assert(THIS_FILE, 1483, result);

	result->texture_count = (word)implementation->textures.count;
	result->pixel_shader_type = implementation->hack_pixel_shader;

	pixel_shader = (XBOX_D3DPixelShaderDef *)result->pixel_shader;
	csmemset(pixel_shader, 0, sizeof(*pixel_shader));

	if (implementation->pixel_shader_code.size > 1)
	{
		s_parse_combiner combiners[k_maximum_parse_combiners];
		long combiner_count = 0;

		if (parse_pixel_shader((char const *)implementation->pixel_shader_code.address, combiners, &combiner_count, false))
		{
			long texture_modes[k_pixel_shader_texture_stage_count] = { NONE, NONE, NONE, NONE };
			long dot_mappings[k_pixel_shader_texture_stage_count] = { 0, 0, 0, 0 };
			long input_stages[k_pixel_shader_texture_stage_count] = { 0, 0, 0, 0 };

			for (long texture_index = 0; texture_index < implementation->textures.count; texture_index++)
			{
				s_shader_pass_texture *texture = TAG_BLOCK_GET_ELEMENT(&implementation->textures, texture_index, s_shader_pass_texture);

				texture_modes[texture_index] = texture->mode;
				dot_mappings[texture_index] = texture->dot_mapping;
				input_stages[texture_index] = texture->input_stage;

				switch (texture->mode)
				{
				case _pixel_shader_texture_mode_2d:
					texture->bitmap_type = _shader_bitmap_type_2d;
					break;
				case _pixel_shader_texture_mode_3d:
					texture->bitmap_type = _shader_bitmap_type_3d;
					break;
				case _pixel_shader_texture_mode_cube_map:
					texture->bitmap_type = _shader_bitmap_type_cube_map;
					break;
				case _pixel_shader_texture_mode_passthrough:
					texture->bitmap_type = NONE;
					break;
				case _pixel_shader_texture_mode_texkill:
					texture->bitmap_type = NONE;
					break;
				case _pixel_shader_texture_mode_2d_dependent_ar:
					texture->bitmap_type = _shader_bitmap_type_2d;
					break;
				case _pixel_shader_texture_mode_2d_dependent_gb:
					texture->bitmap_type = _shader_bitmap_type_2d;
					break;
				case _pixel_shader_texture_mode_2d_bumpenv:
					texture->bitmap_type = _shader_bitmap_type_2d;
					break;
				case _pixel_shader_texture_mode_2d_bumpenv_luminance:
					texture->bitmap_type = _shader_bitmap_type_2d;
					break;
				case _pixel_shader_texture_mode_3d_brdf:
					texture->bitmap_type = _shader_bitmap_type_3d;
					break;
				case _pixel_shader_texture_mode_dot_product:
					texture->bitmap_type = NONE;
					break;
				case _pixel_shader_texture_mode_dot_product_2d:
					texture->bitmap_type = _shader_bitmap_type_2d;
					break;
				case _pixel_shader_texture_mode_dot_product_3d:
					texture->bitmap_type = _shader_bitmap_type_3d;
					break;
				case _pixel_shader_texture_mode_dot_product_cube_map:
					texture->bitmap_type = _shader_bitmap_type_cube_map;
					break;
				case _pixel_shader_texture_mode_dot_product_zw:
					texture->bitmap_type = _shader_bitmap_type_2d;
					break;
				case _pixel_shader_texture_mode_dot_reflect_diffuse:
					texture->bitmap_type = _shader_bitmap_type_cube_map;
					break;
				case _pixel_shader_texture_mode_dot_reflect_specular:
					texture->bitmap_type = _shader_bitmap_type_cube_map;
					break;
				case _pixel_shader_texture_mode_dot_reflect_specular_const:
					texture->bitmap_type = _shader_bitmap_type_cube_map;
					break;
				case _pixel_shader_texture_mode_none:
					texture->bitmap_type = NONE;
					break;
				default:
					match_unreachable(THIS_FILE, 1576);
				}
			}

			build_pixel_shader(combiners, combiner_count, texture_modes, dot_mappings, input_stages, pixel_shader);
			return true;
		}
	}

	build_default_pixel_shader(pixel_shader);

	return true;
}

static bool shader_pass_postprocess_build_texture_states(long shader_pass_index, long implementation_index, s_shader_pass_postprocess_implementation *result)
{
	s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	s_shader_pass_implementation const *implementation = TAG_BLOCK_GET_ELEMENT(&pass->implementations, implementation_index, s_shader_pass_implementation);

	match_assert(THIS_FILE, 1609, result);

	for (long texture_index = 0; texture_index < implementation->textures.count; texture_index++)
	{
		s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&implementation->textures, texture_index, s_shader_pass_texture);
		s_shader_texture_state const *texture_state = &texture->state;
		bool clamp = false;
		long coordinate_count = 0;
		long coordinate_index;

		switch (texture->mode)
		{
		case _pixel_shader_texture_mode_2d:
		case _pixel_shader_texture_mode_2d_dependent_ar:
		case _pixel_shader_texture_mode_2d_dependent_gb:
		case _pixel_shader_texture_mode_2d_bumpenv:
		case _pixel_shader_texture_mode_2d_bumpenv_luminance:
		case _pixel_shader_texture_mode_dot_product_2d:
		case _pixel_shader_texture_mode_dot_product_zw:
			result->bitmap_types[texture_index] = _shader_bitmap_type_2d;
			coordinate_count = 2;
			break;
		case _pixel_shader_texture_mode_3d:
		case _pixel_shader_texture_mode_3d_brdf:
		case _pixel_shader_texture_mode_dot_product_3d:
			result->bitmap_types[texture_index] = _shader_bitmap_type_3d;
			coordinate_count = 3;
			break;
		case _pixel_shader_texture_mode_cube_map:
		case _pixel_shader_texture_mode_dot_product_cube_map:
		case _pixel_shader_texture_mode_dot_reflect_diffuse:
		case _pixel_shader_texture_mode_dot_reflect_specular:
		case _pixel_shader_texture_mode_dot_reflect_specular_const:
			result->bitmap_types[texture_index] = _shader_bitmap_type_cube_map;
			coordinate_count = 3;
			break;
		case _pixel_shader_texture_mode_passthrough:
		case _pixel_shader_texture_mode_texkill:
		case _pixel_shader_texture_mode_dot_product:
		case _pixel_shader_texture_mode_none:
			result->bitmap_types[texture_index] = NONE;
			coordinate_count = 0;
			break;
		default:
			match_unreachable(THIS_FILE, 1653);
		}

		if (result->bitmap_types[texture_index] == _shader_bitmap_type_cube_map)
		{
			clamp = true;
		}
		else if (texture->source_extern != _shader_texture_extern_none)
		{
			switch (texture->source_extern)
			{
			case _shader_texture_extern_vector_normalization:
			case _shader_texture_extern_target_bump_accumulate:
			case _shader_texture_extern_target_texture_accumulate:
			case _shader_texture_extern_target_utility:
			case _shader_texture_extern_target_light_accumulate:
			case _shader_texture_extern_target_z:
			case _shader_texture_extern_target_frontbuffer:
			case _shader_texture_extern_target_shadow:
				clamp = true;
				break;
			case _shader_texture_extern_light_falloff:
			case _shader_texture_extern_light_gel:
			case _shader_texture_extern_lightmap:
				break;
			default:
				match_unreachable(THIS_FILE, 1681);
			}
		}

		for (coordinate_index = 0; coordinate_index < coordinate_count; coordinate_index++)
		{
			if (clamp)
			{
				shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_ADDRESSU + coordinate_index, XBOX_D3DTADDRESS_CLAMP);
			}
			else if (texture_state->address_state.count > 0)
			{
				s_shader_texture_state_address_state const *address_state = TAG_BLOCK_GET_ELEMENT(&texture_state->address_state, 0, s_shader_texture_state_address_state);
				unsigned long d3d_state = NONE;
				unsigned long d3d_value = NONE;
				long address_mode;

				switch (coordinate_index)
				{
				case 0:
					d3d_state = XBOX_D3DTSS_ADDRESSU;
					address_mode = address_state->u_address_mode;
					break;
				case 1:
					d3d_state = XBOX_D3DTSS_ADDRESSV;
					address_mode = address_state->v_address_mode;
					break;
				case 2:
					d3d_state = XBOX_D3DTSS_ADDRESSW;
					address_mode = address_state->w_address_mode;
					break;
				default:
					match_unreachable(THIS_FILE, 1713);
					address_mode = NONE;
				}

				switch (address_mode)
				{
				case _shader_texture_state_address_mode_wrap:
					d3d_value = XBOX_D3DTADDRESS_WRAP;
					break;
				case _shader_texture_state_address_mode_mirror:
					d3d_value = XBOX_D3DTADDRESS_MIRROR;
					break;
				case _shader_texture_state_address_mode_clamp:
					d3d_value = XBOX_D3DTADDRESS_CLAMP;
					break;
				case _shader_texture_state_address_mode_border:
					d3d_value = XBOX_D3DTADDRESS_BORDER;
					break;
				case _shader_texture_state_address_mode_clamp_to_edge:
					d3d_value = XBOX_D3DTADDRESS_CLAMPTOEDGE;
					break;
				default:
					match_unreachable(THIS_FILE, 1734);
				}

				shader_pass_postprocess_add_state(result, texture_index, d3d_state, d3d_value);
			}
			else
			{
				shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_ADDRESSU + coordinate_index, XBOX_D3DTADDRESS_WRAP);
			}
		}

		if (texture_state->filter_state.count > 0)
		{
			s_shader_texture_state_filter_state const *filter_state = TAG_BLOCK_GET_ELEMENT(&texture_state->filter_state, 0, s_shader_texture_state_filter_state);
			unsigned long d3d_anisotropy;

			for (long filter_index = 0; filter_index < 3; filter_index++)
			{
				unsigned long d3d_state = NONE;
				unsigned long d3d_value = NONE;
				long filter;

				switch (filter_index)
				{
				case 0:
					d3d_state = XBOX_D3DTSS_MAGFILTER;
					filter = filter_state->mag_filter;
					break;
				case 1:
					d3d_state = XBOX_D3DTSS_MINFILTER;
					filter = filter_state->min_filter;
					break;
				case 2:
					d3d_state = XBOX_D3DTSS_MIPFILTER;
					filter = filter_state->mip_filter;
					break;
				default:
					match_unreachable(THIS_FILE, 1774);
					filter = NONE;
				}

				switch (filter)
				{
				case _shader_texture_state_filter_none:
					d3d_value = XBOX_D3DTEXF_NONE;
					break;
				case _shader_texture_state_filter_point:
					d3d_value = XBOX_D3DTEXF_POINT;
					break;
				case _shader_texture_state_filter_linear:
					d3d_value = XBOX_D3DTEXF_LINEAR;
					break;
				case _shader_texture_state_filter_anisotropic:
					d3d_value = XBOX_D3DTEXF_ANISOTROPIC;
					break;
				case _shader_texture_state_filter_quincunx:
					d3d_value = XBOX_D3DTEXF_QUINCUNX;
					break;
				case _shader_texture_state_filter_gaussian_cubic:
					d3d_value = XBOX_D3DTEXF_GAUSSIANCUBIC;
					break;
				default:
					match_unreachable(THIS_FILE, 1798);
				}

				shader_pass_postprocess_add_state(result, texture_index, d3d_state, d3d_value);
			}

			shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_MIPMAPLODBIAS, *(unsigned long const *)&filter_state->mipmap_bias);
			shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_MAXMIPLEVEL, (word)filter_state->maximum_mipmap_index);

			d3d_anisotropy = 0;

			switch (filter_state->anisotropy)
			{
			case _shader_texture_state_anisotropy_none:
				d3d_anisotropy = 1;
				break;
			case _shader_texture_state_anisotropy_2_tap:
				d3d_anisotropy = 2;
				break;
			case _shader_texture_state_anisotropy_3_tap:
				d3d_anisotropy = 3;
				break;
			case _shader_texture_state_anisotropy_4_tap:
				d3d_anisotropy = 4;
				break;
			default:
				match_unreachable(THIS_FILE, 1826);
			}

			shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_MAXANISOTROPY, d3d_anisotropy);
		}
		else
		{
			unsigned long mag_filter = XBOX_D3DTEXF_LINEAR;
			unsigned long min_filter = XBOX_D3DTEXF_LINEAR;
			unsigned long mip_filter = XBOX_D3DTEXF_LINEAR;

			if (texture->source_extern != _shader_texture_extern_none)
			{
				switch (texture->source_extern)
				{
				case _shader_texture_extern_vector_normalization:
				case _shader_texture_extern_light_falloff:
				case _shader_texture_extern_light_gel:
					break;
				case _shader_texture_extern_target_bump_accumulate:
				case _shader_texture_extern_target_texture_accumulate:
				case _shader_texture_extern_target_utility:
				case _shader_texture_extern_target_light_accumulate:
				case _shader_texture_extern_target_z:
				case _shader_texture_extern_target_frontbuffer:
					mag_filter = XBOX_D3DTEXF_POINT;
					min_filter = XBOX_D3DTEXF_POINT;
					mip_filter = XBOX_D3DTEXF_NONE;
					break;
				case _shader_texture_extern_target_shadow:
				case _shader_texture_extern_lightmap:
					mip_filter = XBOX_D3DTEXF_NONE;
					break;
				default:
					match_unreachable(THIS_FILE, 1865);
				}
			}

			shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_MAGFILTER, mag_filter);
			shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_MINFILTER, min_filter);
			shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_MIPFILTER, mip_filter);
			shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_MAXMIPLEVEL, 0);
			shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_MIPMAPLODBIAS, 0);
			shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_MAXANISOTROPY, 0);
		}

		if (texture_state->kill_state.count > 0)
		{
			s_shader_texture_state_kill_state const *kill_state = TAG_BLOCK_GET_ELEMENT(&texture_state->kill_state, 0, s_shader_texture_state_kill_state);

			shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_ALPHAKILL, TEST_FLAG(kill_state->flags, _shader_texture_state_alpha_kill_bit) ? XBOX_D3DTALPHAKILL_ENABLE : XBOX_D3DTALPHAKILL_DISABLE);
		}
		else
		{
			shader_pass_postprocess_add_state(result, texture_index, XBOX_D3DTSS_ALPHAKILL, XBOX_D3DTALPHAKILL_DISABLE);
		}
	}

	return true;
}

static bool shader_pass_postprocess_build_states(long shader_pass_index, long implementation_index, s_shader_pass_postprocess_implementation *result)
{
	s_shader_pass_definition const *pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
	s_shader_state const *state = &TAG_BLOCK_GET_ELEMENT(&pass->implementations, implementation_index, s_shader_pass_implementation)->state;

	match_assert(THIS_FILE, 1908, result);

	if (state->channels != _shader_state_channels_custom)
	{
		switch (state->channels)
		{
		case _shader_state_channels_all:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_COLORWRITEENABLE, XBOX_D3DCOLORWRITEENABLE_ALL);
			break;
		case _shader_state_channels_color_only:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_COLORWRITEENABLE, XBOX_D3DCOLORWRITEENABLE_COLOR);
			break;
		case _shader_state_channels_alpha_only:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_COLORWRITEENABLE, XBOX_D3DCOLORWRITEENABLE_ALPHA);
			break;
		default:
			match_unreachable(THIS_FILE, 1924);
		}
	}
	else if (state->channels_state.count > 0)
	{
		s_shader_state_channels_state const *channels_state = TAG_BLOCK_GET_ELEMENT(&state->channels_state, 0, s_shader_state_channels_state);
		unsigned long d3d_channels = 0;

		if (TEST_FLAG(channels_state->flags, _shader_state_channel_red_bit))
		{
			d3d_channels |= XBOX_D3DCOLORWRITEENABLE_RED;
		}

		if (TEST_FLAG(channels_state->flags, _shader_state_channel_green_bit))
		{
			d3d_channels |= XBOX_D3DCOLORWRITEENABLE_GREEN;
		}

		if (TEST_FLAG(channels_state->flags, _shader_state_channel_blue_bit))
		{
			d3d_channels |= XBOX_D3DCOLORWRITEENABLE_BLUE;
		}

		if (TEST_FLAG(channels_state->flags, _shader_state_channel_alpha_bit))
		{
			d3d_channels |= XBOX_D3DCOLORWRITEENABLE_ALPHA;
		}

		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_COLORWRITEENABLE, d3d_channels);
	}
	else
	{
		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_COLORWRITEENABLE, XBOX_D3DCOLORWRITEENABLE_ALL);
	}

	if (state->alpha_blend_mode != _shader_state_alpha_blend_mode_custom)
	{
		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_NONE);

		switch (state->alpha_blend_mode)
		{
		case _shader_state_alpha_blend_mode_disabled:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHABLENDENABLE, FALSE);
			break;
		case _shader_state_alpha_blend_mode_add:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHABLENDENABLE, TRUE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_ONE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_DESTBLEND, XBOX_D3DBLEND_ONE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_ADD);
			break;
		case _shader_state_alpha_blend_mode_multiply:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHABLENDENABLE, TRUE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_DESTCOLOR);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_DESTBLEND, XBOX_D3DBLEND_ZERO);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_ADD);
			break;
		case _shader_state_alpha_blend_mode_add_source_times_destination_alpha:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHABLENDENABLE, TRUE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_DESTALPHA);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_DESTBLEND, XBOX_D3DBLEND_ONE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_ADD);
			break;
		case _shader_state_alpha_blend_mode_add_source_times_source_alpha:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHABLENDENABLE, TRUE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_SRCALPHA);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_DESTBLEND, XBOX_D3DBLEND_ONE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_ADD);
			break;
		case _shader_state_alpha_blend_mode_add_destination_times_inverse_source_alpha:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHABLENDENABLE, TRUE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_ONE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_DESTBLEND, XBOX_D3DBLEND_INVSRCALPHA);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_ADD);
			break;
		case _shader_state_alpha_blend_mode_alpha_blend:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHABLENDENABLE, TRUE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_SRCALPHA);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_DESTBLEND, XBOX_D3DBLEND_INVSRCALPHA);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_ADD);
			break;
		default:
			match_unreachable(THIS_FILE, 1991);
		}
	}
	else if (state->alpha_blend_state.count > 0)
	{
		s_shader_state_alpha_blend_state const *alpha_blend_state = TAG_BLOCK_GET_ELEMENT(&state->alpha_blend_state, 0, s_shader_state_alpha_blend_state);

		if (alpha_blend_state->blend_function != _shader_state_blend_function_logic_op)
		{
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_NONE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHABLENDENABLE, TRUE);

			switch (alpha_blend_state->blend_function)
			{
			case _shader_state_blend_function_add:
				shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_ADD);
				break;
			case _shader_state_blend_function_subtract:
				shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_SUBTRACT);
				break;
			case _shader_state_blend_function_reverse_subtract:
				shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_REVSUBTRACT);
				break;
			case _shader_state_blend_function_min:
				shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_MIN);
				break;
			case _shader_state_blend_function_max:
				shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_MAX);
				break;
			case _shader_state_blend_function_add_signed:
				shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_ADDSIGNED);
				break;
			case _shader_state_blend_function_reverse_subtract_signed:
				shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_REVSUBTRACTSIGNED);
				break;
			default:
				match_unreachable(THIS_FILE, 2029);
			}

			for (long factor_index = 0; factor_index < 2; factor_index++)
			{
				word factor = factor_index ? alpha_blend_state->destination_blend_factor : alpha_blend_state->source_blend_factor;

				switch (factor)
				{
				case _shader_state_blend_factor_zero:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_ZERO);
					break;
				case _shader_state_blend_factor_one:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_ONE);
					break;
				case _shader_state_blend_factor_source_color:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_SRCCOLOR);
					break;
				case _shader_state_blend_factor_inverse_source_color:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_INVSRCCOLOR);
					break;
				case _shader_state_blend_factor_source_alpha:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_SRCALPHA);
					break;
				case _shader_state_blend_factor_inverse_source_alpha:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_INVSRCALPHA);
					break;
				case _shader_state_blend_factor_destination_color:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_DESTCOLOR);
					break;
				case _shader_state_blend_factor_inverse_destination_color:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_INVDESTCOLOR);
					break;
				case _shader_state_blend_factor_destination_alpha:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_DESTALPHA);
					break;
				case _shader_state_blend_factor_inverse_destination_alpha:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_INVDESTALPHA);
					break;
				case _shader_state_blend_factor_source_alpha_saturate:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_SRCALPHASAT);
					break;
				case _shader_state_blend_factor_constant_color:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_CONSTANTCOLOR);
					break;
				case _shader_state_blend_factor_inverse_constant_color:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_INVCONSTANTCOLOR);
					break;
				case _shader_state_blend_factor_constant_alpha:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_CONSTANTALPHA);
					break;
				case _shader_state_blend_factor_inverse_constant_alpha:
					shader_pass_postprocess_add_state(result, NONE, factor_index ? XBOX_D3DRS_DESTBLEND : XBOX_D3DRS_SRCBLEND, XBOX_D3DBLEND_INVCONSTANTALPHA);
					break;
				default:
					match_unreachable(THIS_FILE, 2082);
				}
			}

			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_BLENDCOLOR, alpha_blend_state->blend_color);
		}
		else
		{
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHABLENDENABLE, FALSE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_CLEAR | alpha_blend_state->logic_op_flags);
		}
	}
	else
	{
		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHABLENDENABLE, FALSE);
		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_NONE);
	}

	if (state->depth_mode != _shader_state_depth_mode_custom)
	{
		switch (state->depth_mode)
		{
		case _shader_state_depth_mode_disabled:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZENABLE, FALSE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZBIAS, 0);
			break;
		case _shader_state_depth_mode_default_opaque:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZENABLE, TRUE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZFUNC, XBOX_D3DCMP_EQUAL);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZWRITEENABLE, FALSE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZBIAS, 0);
			break;
		case _shader_state_depth_mode_default_opaque_write:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZENABLE, TRUE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZFUNC, XBOX_D3DCMP_LESSEQUAL);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZWRITEENABLE, TRUE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZBIAS, 0);
			break;
		case _shader_state_depth_mode_default_transparent:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZENABLE, TRUE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZFUNC, XBOX_D3DCMP_LESSEQUAL);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZWRITEENABLE, FALSE);
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZBIAS, 0);
			break;
		default:
			match_unreachable(THIS_FILE, 2130);
		}
	}
	else if (state->depth_state.count > 0)
	{
		match_halt(THIS_FILE, 2135);
	}
	else
	{
		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZENABLE, FALSE);
		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ZBIAS, 0);
	}

	if (state->alpha_test_state.count > 0)
	{
		s_shader_state_alpha_test_state const *alpha_test_state = TAG_BLOCK_GET_ELEMENT(&state->alpha_test_state, 0, s_shader_state_alpha_test_state);
		unsigned long d3d_sample_alpha = 0;

		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHATESTENABLE, TEST_FLAG(alpha_test_state->flags, _shader_state_alpha_test_enabled_bit));
		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHAREF, alpha_test_state->reference);

		switch (alpha_test_state->compare_function)
		{
		case _shader_state_compare_function_never:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHAFUNC, XBOX_D3DCMP_NEVER);
			break;
		case _shader_state_compare_function_less:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHAFUNC, XBOX_D3DCMP_LESS);
			break;
		case _shader_state_compare_function_equal:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHAFUNC, XBOX_D3DCMP_EQUAL);
			break;
		case _shader_state_compare_function_less_or_equal:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHAFUNC, XBOX_D3DCMP_LESSEQUAL);
			break;
		case _shader_state_compare_function_greater:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHAFUNC, XBOX_D3DCMP_GREATER);
			break;
		case _shader_state_compare_function_not_equal:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHAFUNC, XBOX_D3DCMP_NOTEQUAL);
			break;
		case _shader_state_compare_function_greater_or_equal:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHAFUNC, XBOX_D3DCMP_GREATEREQUAL);
			break;
		case _shader_state_compare_function_always:
			shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHAFUNC, XBOX_D3DCMP_ALWAYS);
			break;
		default:
			match_unreachable(THIS_FILE, 2179);
		}

		if (TEST_FLAG(alpha_test_state->flags, _shader_state_sample_alpha_to_coverage_bit))
		{
			d3d_sample_alpha |= XBOX_D3DSAMPLEALPHA_TOCOVERAGE;
		}

		if (TEST_FLAG(alpha_test_state->flags, _shader_state_sample_alpha_to_one_bit))
		{
			d3d_sample_alpha |= XBOX_D3DSAMPLEALPHA_TOONE;
		}

		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_SAMPLEALPHA, d3d_sample_alpha);
	}
	else
	{
		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_ALPHATESTENABLE, FALSE);
		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_SAMPLEALPHA, 0);
	}

	if (state->cull_state.count > 0)
	{
		s_shader_state_cull_state const *cull_state = TAG_BLOCK_GET_ELEMENT(&state->cull_state, 0, s_shader_state_cull_state);
		unsigned long d3d_cull_mode = 0;
		unsigned long d3d_front_face = 0;

		switch (cull_state->mode)
		{
		case _shader_state_cull_mode_none:
			d3d_cull_mode = XBOX_D3DCULL_NONE;
			break;
		case _shader_state_cull_mode_cw:
			d3d_cull_mode = XBOX_D3DCULL_CW;
			break;
		case _shader_state_cull_mode_ccw:
			d3d_cull_mode = XBOX_D3DCULL_CCW;
			break;
		default:
			match_unreachable(THIS_FILE, 2212);
		}

		switch (cull_state->front_face)
		{
		case _shader_state_front_face_cw:
			d3d_front_face = XBOX_D3DFRONT_CW;
			break;
		case _shader_state_front_face_ccw:
			d3d_front_face = XBOX_D3DFRONT_CCW;
			break;
		default:
			match_unreachable(THIS_FILE, 2224);
		}

		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_CULLMODE, d3d_cull_mode);
		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_FRONTFACE, d3d_front_face);
	}
	else
	{
		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_CULLMODE, XBOX_D3DCULL_CW);
		shader_pass_postprocess_add_state(result, NONE, XBOX_D3DRS_FRONTFACE, XBOX_D3DFRONT_CW);
	}

	return true;
}

/* The texture stage is NONE for a render state. */
static void shader_pass_postprocess_add_state(s_shader_pass_postprocess_implementation *postprocess_implementation, long texture_stage, unsigned long d3d_state, unsigned long value)
{
	long state_index;
	s_shader_pass_postprocess_state *state;

	match_assert(THIS_FILE, 2246, postprocess_implementation);

	state_index = tag_block_add_element(&postprocess_implementation->states);
	state = TAG_BLOCK_GET_ELEMENT(&postprocess_implementation->states, state_index, s_shader_pass_postprocess_state);

	match_assert(THIS_FILE, 2253, d3d_state<=UNSIGNED_SHORT_MAX);
	state->state = (word)d3d_state;
	state->texture_stage = (short)texture_stage;
	state->value = value;
}

static s_shader_pass_postprocess_vs_Vn_constant *shader_pass_postprocess_get_or_add_vs_Vn_constant(s_shader_pass_postprocess_implementation *postprocess_implementation, long register_index)
{
	s_shader_pass_postprocess_vs_Vn_constant *postprocess_constant;
	long constant_index;

	match_assert(THIS_FILE, 2271, postprocess_implementation);

	for (constant_index = 0; constant_index < postprocess_implementation->vs_Vn_constants.count; constant_index++)
	{
		postprocess_constant = TAG_BLOCK_GET_ELEMENT(&postprocess_implementation->vs_Vn_constants, constant_index, s_shader_pass_postprocess_vs_Vn_constant);

		if (postprocess_constant->register_index == register_index)
		{
			return postprocess_constant;
		}
	}

	constant_index = tag_block_add_element(&postprocess_implementation->vs_Vn_constants);
	postprocess_constant = TAG_BLOCK_GET_ELEMENT(&postprocess_implementation->vs_Vn_constants, constant_index, s_shader_pass_postprocess_vs_Vn_constant);
	postprocess_constant->register_index = (char)register_index;
	postprocess_constant->data_index = (byte)tag_block_add_element(&postprocess_implementation->vs_constants);
	match_assert(THIS_FILE, 2293, postprocess_constant->data_index!=NONE);

	return postprocess_constant;
}

static s_temp_constant *shader_pass_postprocess_get_or_add_temp_constant(s_temp_constant *temp_constants, long *temp_constant_count, long register_index)
{
	s_temp_constant *temp_constant;

	match_assert(THIS_FILE, 2308, temp_constants);
	match_assert(THIS_FILE, 2309, temp_constant_count);

	for (long constant_index = 0; constant_index < *temp_constant_count; constant_index++)
	{
		if (temp_constants[constant_index].register_index == register_index)
		{
			return &temp_constants[constant_index];
		}
	}

	temp_constant = &temp_constants[(*temp_constant_count)++];
	temp_constant->value.i = 0.0f;
	temp_constant->value.j = 0.0f;
	temp_constant->value.k = 0.0f;
	temp_constant->value.l = 0.0f;
	temp_constant->register_index = register_index;

	return temp_constant;
}

static bool compare_temp_constants(void const *a, void const *b, void const *data)
{
	return ((s_temp_constant const *)a)->register_index > ((s_temp_constant const *)b)->register_index;
}
