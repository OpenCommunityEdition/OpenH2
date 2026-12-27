#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "math/color_math.h"
#include "rasterizer/dx9/rasterizer_dx9_fullscreen_passes.h"

enum
{
	_fog_quad_texture1_register = _fullscreen_quad_texture0_register + 1,
	_fog_quad_texture2_register,
	_fog_quad_texture3_register
};

enum
{
	k_patchy_fog_layer_count = 4,
	k_patchy_fog_window_count = 5,
	k_patchy_fog_texture_camera_window_index = k_patchy_fog_window_count - 1
};

/* ---------- structures */

struct s_patchy_fog_wind
{
	real_vector2d direction;
	real_vector2d target_direction;
	real speed;
	real target_speed;
	real change_time;
	real change_period;
};

struct s_patchy_fog_window_data
{
	bool initialized;
	real_matrix4x3 previous_camera;
	long base_layer_index;
	real rotation;
	real base_z;
	real time;
	real_vector2d offsets[k_patchy_fog_layer_count];
	s_patchy_fog_wind wind;
};

struct s_patchy_fog_layer
{
	long frame_index;
	real animation_time;
	real_vector4d color;
	real_vector4d texture_transform_x;
	real_vector4d texture_transform_y;
};

struct s_patchy_fog_globals
{
	long player_window_index;
	s_patchy_fog_window_data data[k_patchy_fog_window_count];
	s_patchy_fog_layer layers[k_patchy_fog_layer_count];
	long rasterizer_target;
	real position_scale;
	real vertical_scale;
	real opacity_scale;
	bool separate_layers;
};

static s_patchy_fog_globals patchy_fog_globals;

bool rasterizer_fog_apply_sky_only_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _fullscreen_quad_texture0_register:
		{
			pixel32 color= NONE;

			output->i= *(real *)&color;
		}
		break;
	default:
		return false;
	}

	return true;
}

bool rasterizer_patchy_fog_composite_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	s_patchy_fog_layer const *layer= &patchy_fog_globals.layers[register_index - 1];

	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		output->i= location->x - 1.0f;
		output->j= 1.0f - location->y;
		output->k= 0.0f;
		output->l= 1.0f;
		break;
	case _fullscreen_quad_texture0_register:
	case _fog_quad_texture1_register:
	case _fog_quad_texture2_register:
	case _fog_quad_texture3_register:
		output->i= (2.0f * location->x - 1.0f) * layer->texture_transform_x.i + -layer->texture_transform_x.j * (2.0f * location->y - 1.0f) * patchy_fog_globals.vertical_scale + layer->texture_transform_x.l;
		output->j= (2.0f * location->x - 1.0f) * layer->texture_transform_y.i + -layer->texture_transform_y.j * (2.0f * location->y - 1.0f) * patchy_fog_globals.vertical_scale + layer->texture_transform_y.l;
		output->k= 0.0f;
		output->l= 1.0f;
		break;
	case _fog_quad_texture3_register + 1:
		{
			pixel32 color= NONE;

			output->i= *(real *)&color;
		}
		break;
	default:
		return false;
	}

	return true;
}
