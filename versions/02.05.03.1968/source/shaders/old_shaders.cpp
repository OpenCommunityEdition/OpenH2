/* ---------- headers */

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "render/render.h"
#include "shaders/old_shader_definitions.h"
#include "shaders/old_shaders.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\shaders\\old_shaders.cpp"

#define MILLISECONDS_PER_SECOND 1000
#define SECONDS_PER_MINUTE 60
#define MINUTES_PER_HOUR 60

/* ---------- globals */

long numeric_countdown_timer_milliseconds;
bool numeric_countdown_timer_on;

/* ---------- public code */

bool shader_is_mirror(shader *shader)
{
	bool result = false;

	if (shader)
	{
		switch (shader->base.type)
		{
		case _shader_type_environment:
			result = TEST_FLAG(((shader_environment *)shader_get_and_verify_type(shader, _shader_type_environment))->environment.reflection.flags, _shader_environment_reflection_mirror_bit);
			break;
		case _shader_type_transparent_glass:
			result = ((shader_transparent_glass *)shader_get_and_verify_type(shader, _shader_type_transparent_glass))->glass.reflection_type == _shader_transparent_glass_reflection_type_mirror;
			break;
		}
	}

	return result;
}

bool shader_is_destructable(shader *shader)
{
	return false;
}

bool shader_is_double_sided(shader *shader)
{
	return false;
}

bool shader_is_decal(shader const *shader)
{
	bool result = false;

	if (shader)
	{
		switch (shader->base.type)
		{
		case _shader_type_transparent_generic:
			result = TEST_FLAG(((shader_transparent_generic *)shader_get_and_verify_type(shader, _shader_type_transparent_generic))->generic.flags, _shader_transparent_generic_decal_bit);
			break;
		case _shader_type_transparent_chicago:
			result = TEST_FLAG(((shader_transparent_chicago *)shader_get_and_verify_type(shader, _shader_type_transparent_chicago))->chicago.flags, _shader_transparent_chicago_decal_bit);
			break;
		case _shader_type_transparent_glass:
			result = TEST_FLAG(((shader_transparent_glass *)shader_get_and_verify_type(shader, _shader_type_transparent_glass))->glass.flags, _shader_transparent_glass_decal_bit);
			break;
		case _shader_type_transparent_meter:
			result = TEST_FLAG(((shader_transparent_meter *)shader_get_and_verify_type(shader, _shader_type_transparent_meter))->meter.flags, _shader_transparent_meter_decal_bit);
			break;
		}
	}

	return result;
}

bool shader_is_water_decal(shader const *shader)
{
	bool result = false;

	return result;
}

bool shader_ignores_effect(shader const *shader)
{
	bool result = false;

	return result;
}

bool shader_type_is_transparent(short shader_type)
{
	bool result = false;

	switch (shader_type)
	{
	case _shader_type_effect:
	case _shader_type_transparent_generic:
	case _shader_type_transparent_chicago:
	case _shader_type_transparent_water:
	case _shader_type_transparent_glass:
	case _shader_type_transparent_meter:
	case _shader_type_transparent_plasma:
		result = true;
		break;
	}

	return result;
}

bool shader_type_is_lightmapped(short shader_type)
{
	bool result = false;

	switch (shader_type)
	{
	case _shader_type_environment:
	case _shader_type_model:
	case _shader_type_transparent_glass:
		result = true;
		break;
	}

	return result;
}

bool shader_type_is_vertex_lit(short shader_type)
{
	bool result = false;

	switch (shader_type)
	{
	case _shader_type_model:
	case _shader_type_transparent_glass:
		result = true;
		break;
	}

	return result;
}

bool shader_type_is_valid_for_environment(short shader_type)
{
	bool result = false;

	switch (shader_type)
	{
	case _shader_type_environment:
	case _shader_type_transparent_generic:
	case _shader_type_transparent_chicago:
	case _shader_type_transparent_water:
	case _shader_type_transparent_glass:
	case _shader_type_transparent_meter:
		result = true;
		break;
	}

	return result;
}

bool shader_type_is_valid_for_model(short shader_type)
{
	bool result = false;

	switch (shader_type)
	{
	case _shader_type_environment:
	case _shader_type_model:
	case _shader_type_transparent_generic:
	case _shader_type_transparent_chicago:
	case _shader_type_transparent_water:
	case _shader_type_transparent_glass:
	case _shader_type_transparent_meter:
	case _shader_type_transparent_plasma:
	case _shader_type_stencilshadow:
		result = true;
		break;
	}

	return result;
}

bool shader_type_is_valid_for_modifier(short shader_type)
{
	return shader_type_is_transparent(shader_type);
}

void shader_texture_animation_evaluate(shader_texture_animation const *texture_animation, render_animation const *render_animation, real u_scale, real v_scale, real u_offset, real v_offset, real r_offset, real time_value, real_vector4d *u_transform_reference, real_vector4d *v_transform_reference)
{
	real u_period;
	real v_period;
	real r_period;
	real du;
	real dv;
	real dr;
	real cosine_theta;
	real sin_theta;

	match_assert(THIS_FILE, 238, texture_animation);
	match_assert(THIS_FILE, 239, texture_animation->u_source>=0 && texture_animation->u_source<NUMBER_OF_OBJECT_FUNCTION_REFERENCES);
	match_assert(THIS_FILE, 240, texture_animation->v_source>=0 && texture_animation->v_source<NUMBER_OF_OBJECT_FUNCTION_REFERENCES);
	match_assert(THIS_FILE, 241, texture_animation->r_source>=0 && texture_animation->r_source<NUMBER_OF_OBJECT_FUNCTION_REFERENCES);
	match_assert(THIS_FILE, 242, u_transform_reference);
	match_assert(THIS_FILE, 243, v_transform_reference);

	u_period = texture_animation->u_period == 0.0f ? 1.0f : texture_animation->u_period;
	v_period = texture_animation->v_period == 0.0f ? 1.0f : texture_animation->v_period;
	r_period = texture_animation->r_period == 0.0f ? 1.0f : texture_animation->r_period;

	if (render_animation)
	{
		real const *animation_values = render_animation->values;

		du = texture_animation->u_source == _object_function_reference_none ? 1.0f : animation_values[texture_animation->u_source - 1];
		dv = texture_animation->v_source == _object_function_reference_none ? 1.0f : animation_values[texture_animation->v_source - 1];
		dr = texture_animation->r_source == _object_function_reference_none ? 1.0f : animation_values[texture_animation->r_source - 1];
	}
	else
	{
		du = dv = dr = 1.0f;
	}

	du *= periodic_function_evaluate(texture_animation->u_function, (time_value + texture_animation->u_phase) / u_period) * texture_animation->u_scale;
	dv *= periodic_function_evaluate(texture_animation->v_function, (time_value + texture_animation->v_phase) / v_period) * texture_animation->v_scale;
	dr *= periodic_function_evaluate(texture_animation->r_function, (time_value + texture_animation->r_phase) / r_period) * texture_animation->r_scale;

	du = u_offset - texture_animation->r_center.x + du;
	dv = v_offset - texture_animation->r_center.y + dv;
	dr += r_offset;

	if (dr != 0.0f)
	{
		cosine_theta = cosine(dr * (_pi / 180.0f));
		sin_theta = sine(dr * (_pi / 180.0f));
	}
	else
	{
		cosine_theta = 1.0f;
		sin_theta = 0.0f;
	}

	u_transform_reference->i = cosine_theta * u_scale;
	u_transform_reference->j = -sin_theta * v_scale;
	u_transform_reference->k = 0.0f;
	u_transform_reference->l = cosine_theta * du - sin_theta * dv + texture_animation->r_center.x;
	v_transform_reference->i = sin_theta * u_scale;
	v_transform_reference->j = cosine_theta * v_scale;
	v_transform_reference->k = 0.0f;
	v_transform_reference->l = sin_theta * du + cosine_theta * dv + texture_animation->r_center.y;
}

void shader_environment_texture_animation_evaluate(shader const *shader, real time_value, real *u_offset, real *v_offset)
{
	shader_environment *shader_environment;
	shader_environment_diffuse_properties *diffuse;

	match_assert(THIS_FILE, 308, shader);
	match_assert(THIS_FILE, 309, u_offset);
	match_assert(THIS_FILE, 310, v_offset);

	shader_environment = (struct shader_environment *)shader_get_and_verify_type(shader, _shader_type_environment);
	diffuse = &shader_environment->environment.diffuse;

	match_assert(THIS_FILE, 315, diffuse->u_animation_period!=0.0f);
	match_assert(THIS_FILE, 316, diffuse->v_animation_period!=0.0f);

	*u_offset = periodic_function_evaluate(diffuse->u_animation_function, time_value / diffuse->u_animation_period) * diffuse->u_animation_scale;
	*v_offset = periodic_function_evaluate(diffuse->v_animation_function, time_value / diffuse->v_animation_period) * diffuse->v_animation_scale;
}

bool shader_stencilshadow_get_environment_map_properties(long shader_index, long *out_environment_map_index, real_rgb_color *out_perpendicular_color, real *out_perpendicular_brightness, real_rgb_color *out_parallel_color, real *out_parallel_brightness)
{
	bool success = false;
	shader_stencilshadow *shader_stencilshadow = (struct shader_stencilshadow *)shader_get_and_verify_type((shader *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index), _shader_type_stencilshadow);
	long environment_map_index = shader_stencilshadow->stencilshadow.environment_map.index;
	real_rgb_color perpendicular_tint = shader_stencilshadow->stencilshadow.environment_map_view_perpendicular_color;
	real perpendicular_brightness = shader_stencilshadow->stencilshadow.environment_map_view_perpendicular_brightness;
	real_rgb_color parallel_color = shader_stencilshadow->stencilshadow.environment_map_view_parallel_color;
	real parallel_brightness = shader_stencilshadow->stencilshadow.environment_map_view_parallel_brightness;

	if (TEST_FLAG(shader_stencilshadow->stencilshadow.flags, _shader_stencilshadow_cinematic_environment_map_bit))
	{
		rasterizer_get_cinematic_environment_map_bitmap(&environment_map_index);
		rasterizer_get_cinematic_environment_map_tint(&perpendicular_tint, &perpendicular_brightness, &perpendicular_tint, &perpendicular_brightness);
	}

	if (TEST_FLAG(shader_stencilshadow->stencilshadow.flags, _shader_stencilshadow_attenuate_environment_map_bit))
	{
		real attenuation = rasterizer_get_cinematic_environment_map_attenuation();

		perpendicular_brightness *= attenuation;
		parallel_brightness *= attenuation;
	}

	success = environment_map_index != NONE && (perpendicular_brightness > 0.0f || parallel_brightness > 0.0f);

	if (success)
	{
		if (out_environment_map_index)
		{
			*out_environment_map_index = environment_map_index;
		}

		if (out_perpendicular_color)
		{
			*out_perpendicular_color = perpendicular_tint;
		}

		if (out_perpendicular_brightness)
		{
			*out_perpendicular_brightness = perpendicular_brightness;
		}

		if (out_parallel_color)
		{
			*out_parallel_color = parallel_color;
		}

		if (out_parallel_brightness)
		{
			*out_parallel_brightness = parallel_brightness;
		}
	}

	return success;
}

void numeric_countdown_timer_set(long milliseconds, bool auto_start)
{
	numeric_countdown_timer_milliseconds = milliseconds;
	numeric_countdown_timer_on = auto_start;
}

short numeric_countdown_timer_get(short digit_index)
{
	short digit = 0;

	switch (digit_index)
	{
	case NONE:
		digit = numeric_countdown_timer_milliseconds;
		break;
	case 0:
		digit = numeric_countdown_timer_milliseconds % 10;
		break;
	case 1:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND / 100) % 10;
		break;
	case 2:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND / 10) % 10;
		break;
	case 3:
		digit = numeric_countdown_timer_milliseconds / MILLISECONDS_PER_SECOND % 10;
		break;
	case 4:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND * 10) % 6;
		break;
	case 5:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND * SECONDS_PER_MINUTE) % 10;
		break;
	case 6:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND * SECONDS_PER_MINUTE * 10) % 6;
		break;
	case 7:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND * SECONDS_PER_MINUTE * MINUTES_PER_HOUR) % 10;
		break;
	case 8:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND * SECONDS_PER_MINUTE * MINUTES_PER_HOUR * 10) % 10;
		break;
	}

	return digit;
}

void numeric_countdown_timer_stop(void)
{
	numeric_countdown_timer_on = false;
}

void numeric_countdown_timer_restart(void)
{
	numeric_countdown_timer_on = true;
}

void numeric_countdown_timer_update(void)
{
	static long previous_game_time;

	if (numeric_countdown_timer_on)
	{
		long game_time = game_time_get() * MILLISECONDS_PER_SECOND / TICKS_PER_SECOND;

		if (game_time < previous_game_time)
		{
			previous_game_time = game_time;
		}
		else
		{
			numeric_countdown_timer_milliseconds -= game_time - previous_game_time;

			if (numeric_countdown_timer_milliseconds < 0)
			{
				numeric_countdown_timer_milliseconds = 0;
			}
		}

		previous_game_time = game_time;
	}
}

#ifdef TAG_BUILD

short shader_type_from_tag(unsigned long group_tag)
{
	short shader_type = NONE;

	switch (group_tag)
	{
	case SHADER_SCREEN_DEFINITION_TAG:
		shader_type = _shader_type_screen;
		break;
	case SHADER_EFFECT_DEFINITION_TAG:
		shader_type = _shader_type_effect;
		break;
	case SHADER_DECAL_DEFINITION_TAG:
		shader_type = _shader_type_decal;
		break;
	case SHADER_ENVIRONMENT_DEFINITION_TAG:
		shader_type = _shader_type_environment;
		break;
	case SHADER_MODEL_DEFINITION_TAG:
		shader_type = _shader_type_model;
		break;
	case SHADER_TRANSPARENT_GENERIC_DEFINITION_TAG:
		shader_type = _shader_type_transparent_generic;
		break;
	case SHADER_TRANSPARENT_CHICAGO_DEFINITION_TAG:
		shader_type = _shader_type_transparent_chicago;
		break;
	case SHADER_TRANSPARENT_WATER_DEFINITION_TAG:
		shader_type = _shader_type_transparent_water;
		break;
	case SHADER_TRANSPARENT_GLASS_DEFINITION_TAG:
		shader_type = _shader_type_transparent_glass;
		break;
	case SHADER_TRANSPARENT_METER_DEFINITION_TAG:
		shader_type = _shader_type_transparent_meter;
		break;
	case SHADER_TRANSPARENT_PLASMA_DEFINITION_TAG:
		shader_type = _shader_type_transparent_plasma;
		break;
	case SHADER_STENCILSHADOW_DEFINITION_TAG:
		shader_type = _shader_type_stencilshadow;
		break;
	default:
		match_vassert(THIS_FILE, 488, false, "### ERROR unsupported shader group tag");
	}

	return shader_type;
}

short shader_get_permutation_from_name(char const *name, char *base_name)
{
	short length = (short)strlen(name);
	short base_length = length;
	short permutation = 0;

	match_assert(THIS_FILE, 502, length<TAG_FILE_NAME_LENGTH);

	while (base_length > 0 && isdigit(name[base_length - 1]) || isspace(name[base_length - 1]))
	{
		base_length--;
	}

	if (length - base_length > 0)
	{
		permutation = (short)atoi(&name[base_length]);
	}

	if (base_name)
	{
		strcpy(base_name, name);
		base_name[base_length] = '\0';
	}

	return permutation;
}

char const *shader_name_from_type(short shader_type)
{
	match_assert(THIS_FILE, 526, shader_type>=0 && shader_type<NUMBER_OF_SHADER_TYPES);

	return shader_type_names[shader_type];
}

#endif
