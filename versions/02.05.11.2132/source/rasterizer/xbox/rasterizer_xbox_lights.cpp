/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "render/render.h"
#include <xtl.h>

/* ---------- constants */

enum
{
	VSH_CONSTANTS__LIGHT_OFFSET = -81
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
	bool animated_gel;

	rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__LIGHT_OFFSET, global_rasterizer_state.light.vertex_shader_constants, NUMBEROF(global_rasterizer_state.light.vertex_shader_constants));
	animated_gel = TEST_FLAG(global_rasterizer_state.light.definition->flags, _light_animated_gel_bit);

	if (animated_gel)
	{
		real time = render_globals.frame_index / 30.0f;
		real x_offset = time / global_rasterizer_state.light.definition->gel_u_animation_period;
		real y_offset = time / global_rasterizer_state.light.definition->gel_v_animation_period;

		global_d3d_device->SetVertexData2f(9, fmod(x_offset, 1.0f), fmod(y_offset, 1.0f));
	}
	else
	{
		global_d3d_device->SetVertexData2f(9, 0.0f, 0.0f);
	}

	rasterizer_shader_set_render_state(D3DRS_STENCILENABLE, global_rasterizer_state.light.cast_shadows);
}
