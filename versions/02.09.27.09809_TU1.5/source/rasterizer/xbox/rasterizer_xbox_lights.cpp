/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render_layers.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>

/* ---------- constants */

enum
{
	VSH_CONSTANTS__LIGHT_START_INDEX = -65
};

/* ---------- prototypes */

void clip_d3d_rect_to_screen(D3DRECT *rect);

/* ---------- globals */

real_vector3d global_plasma_matrix[3]=
{
	{ 1.0f, 0.0f, 0.0f },
	{ 0.0f, 1.0f, 0.0f },
	{ 0.0f, 0.0f, 1.0f }
};

/* ---------- public code */

void rasterizer_plasma_lights_update(real dt)
{
	real angular_speed1 = 0.5f * rasterizer_debug_options.pad3_scale;
	real angular_speed2 = 0.3f * rasterizer_debug_options.pad3_scale;
	real delta_rotation_roll = dt * angular_speed1;
	real delta_rotation_yaw = dt * angular_speed2;
	real sin_theta1 = sine(delta_rotation_roll);
	real cos_theta1 = cosine(delta_rotation_roll);
	real sin_theta2 = sine(delta_rotation_yaw);
	real cos_theta2 = cosine(delta_rotation_yaw);
	real_vector3d const *axis1 = &global_window_parameters.camera.forward;
	real_vector3d const *axis2 = &global_window_parameters.camera.up;
	real_matrix4x3 matrix_1;
	real_matrix4x3 matrix_2;

	matrix4x3_rotation_from_axis_and_angle(&matrix_1, axis1, sin_theta1, cos_theta1);
	matrix4x3_rotation_from_axis_and_angle(&matrix_2, axis2, sin_theta2, cos_theta2);
	matrix4x3_transform_normal(&matrix_1, &global_plasma_matrix[0], &global_plasma_matrix[0]);
	matrix4x3_transform_normal(&matrix_1, &global_plasma_matrix[1], &global_plasma_matrix[1]);
	matrix4x3_transform_normal(&matrix_1, &global_plasma_matrix[2], &global_plasma_matrix[2]);
	matrix4x3_transform_normal(&matrix_2, &global_plasma_matrix[0], &global_plasma_matrix[0]);
	matrix4x3_transform_normal(&matrix_2, &global_plasma_matrix[1], &global_plasma_matrix[1]);
	matrix4x3_transform_normal(&matrix_2, &global_plasma_matrix[2], &global_plasma_matrix[2]);
}

void clip_d3d_rect_to_screen(D3DRECT *rect)
{
	rect->x1 = MAX(rect->x1, rasterizer_globals.screen_bounds.x0);
	rect->x2 = MIN(rect->x2, rasterizer_globals.screen_bounds.x1);
	rect->y1 = MAX(rect->y1, rasterizer_globals.screen_bounds.y0);
	rect->y2 = MIN(rect->y2, rasterizer_globals.screen_bounds.y1);
}

void rasterizer_light_submit(void)
{
	rasterizer_debug_string_reset();
	rasterizer_shader_signal_new_light();
	rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__LIGHT_START_INDEX, global_rasterizer_state.light.vertex_shader_constants, NUMBEROF(global_rasterizer_state.light.vertex_shader_constants));

	if (global_rasterizer_state.light.definition->shader.index != NONE &&
		global_rasterizer_state.light.definition->shader.index != 0 &&
		global_rasterizer_state.light.definition->shader.group_tag == SHADER_DEFINITION_TAG)
	{
		global_rasterizer_state.light_rendering_shader = true;
		rasterizer_shader_signal_new_extern_info(NULL);
		rasterizer_shader_submit_and_render_to_target(global_rasterizer_state.light.definition->shader.index, _render_layer_texaccum, NONE, 0, _rasterizer_target_auxiliary1, true);
		global_rasterizer_state.light_rendering_shader = false;
	}
}
