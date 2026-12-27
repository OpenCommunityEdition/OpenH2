/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_models.h"
#include "rasterizer/rasterizer_shaders.h"
#include "render/render.h"

/* ---------- constants */

/* What rasterizer_shader_get_value_override can give a shader. */
enum e_shader_value_extern
{
	_shader_value_extern_none = 0,
	_shader_value_extern_object_function = 6,
	_shader_value_extern_model_alpha = 31,
	_shader_value_extern_model_shadow_alpha
};

/* What rasterizer_shader_get_color_override can give a shader. Directions are colors as well. */
enum e_shader_color_extern
{
	_shader_color_extern_none = 0,
	_shader_color_extern_camera_forward,
	_shader_color_extern_change_color_primary = 4,
	_shader_color_extern_change_color_secondary,
	_shader_color_extern_lightmap_ambient_color = 17,
	_shader_color_extern_lightmap_primary_direction,
	_shader_color_extern_lightmap_primary_color,
	_shader_color_extern_lightmap_secondary_direction,
	_shader_color_extern_lightmap_secondary_color
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_shaders.cpp"

/* ---------- code */

bool rasterizer_shader_get_value_override(long type, string_id function_name, real *value)
{
	bool success = false;

	match_assert(THIS_FILE, 23, value);

	if (type != _shader_value_extern_none)
	{
		switch (type)
		{
		case _shader_value_extern_object_function:
			if (global_rasterizer_state.model)
			{
				long function_index;

				for (function_index = 0; function_index < global_rasterizer_state.model->function_value_count; function_index++)
				{
					if (global_rasterizer_state.model->function_values[function_index].name == function_name)
					{
						*value = global_rasterizer_state.model->function_values[function_index].value;
						success = true;
						break;
					}
				}
			}

			if (!success)
			{
				*value = 0.0f;
				success = true;
			}
			break;
		case _shader_value_extern_model_alpha:
			if (global_rasterizer_state.model)
			{
				*value = global_rasterizer_state.model->model_alpha / 255.0f;
			}
			else
			{
				*value = 1.0f;
			}
			success = true;
			break;
		case _shader_value_extern_model_shadow_alpha:
			if (global_rasterizer_state.model)
			{
				*value = global_rasterizer_state.model->shadow_alpha / 255.0f;
			}
			else
			{
				*value = 1.0f;
			}
			success = true;
			break;
		default:
			match_unreachable(THIS_FILE, 81);
		}
	}

	return success;
}

bool rasterizer_shader_get_color_override(long type, bool keep_vectors, real_rgb_color *color)
{
	bool success = false;

	match_assert(THIS_FILE, 95, color);

	if (type != _shader_color_extern_none)
	{
		bool is_vector = false;

		switch (type)
		{
		case _shader_color_extern_camera_forward:
			color->red = global_window_parameters.camera.forward.i;
			color->green = global_window_parameters.camera.forward.j;
			color->blue = global_window_parameters.camera.forward.k;
			is_vector = true;
			success = true;
			break;
		case _shader_color_extern_change_color_primary:
		case _shader_color_extern_change_color_secondary:
		{
			long change_color_index = type - _shader_color_extern_change_color_primary;

			if (global_rasterizer_state.model && change_color_index < global_rasterizer_state.model->change_color_count)
			{
				pixel32 pixel_color = global_rasterizer_state.model->change_colors[change_color_index];

				color->red = ((pixel_color >> 16) & 0xff) / 255.0f;
				color->green = ((pixel_color >> 8) & 0xff) / 255.0f;
				color->blue = (pixel_color & 0xff) / 255.0f;
			}
			else
			{
				*color = global_real_argb_white->rgb;
			}
			success = true;
			break;
		}
		case _shader_color_extern_lightmap_ambient_color:
			*color = global_rasterizer_state.lighting->ambient_color;
			success = true;
			break;
		case _shader_color_extern_lightmap_primary_direction:
			match_assert(THIS_FILE, 139, global_rasterizer_state.lighting->distant_light_count>=1);
			*color = *(real_rgb_color const *)&global_rasterizer_state.lighting->distant_lights[0].direction;
			is_vector = true;
			success = true;
			break;
		case _shader_color_extern_lightmap_primary_color:
			match_assert(THIS_FILE, 145, global_rasterizer_state.lighting->distant_light_count>=1);
			*color = global_rasterizer_state.lighting->distant_lights[0].color;
			success = true;
			break;
		case _shader_color_extern_lightmap_secondary_direction:
			match_assert(THIS_FILE, 150, global_rasterizer_state.lighting->distant_light_count>=2);
			*color = *(real_rgb_color const *)&global_rasterizer_state.lighting->distant_lights[1].direction;
			is_vector = true;
			success = true;
			break;
		case _shader_color_extern_lightmap_secondary_color:
			match_assert(THIS_FILE, 156, global_rasterizer_state.lighting->distant_light_count>=2);
			*color = global_rasterizer_state.lighting->distant_lights[1].color;
			success = true;
			break;
		default:
			match_unreachable(THIS_FILE, 161);
		}

		if (is_vector && !keep_vectors)
		{
			color->red = color->red * 0.5f + 0.5f;
			color->green = color->green * 0.5f + 0.5f;
			color->blue = color->blue * 0.5f + 0.5f;
		}
	}

	return success;
}
