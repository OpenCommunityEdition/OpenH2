#ifndef __CREATE_TOOL_HANDLER_H__
#define __CREATE_TOOL_HANDLER_H__
#pragma once

/* ---------- types */

/* The options of the tool that creates and moves objects, as they are kept in the registry. Sizes of the handles are in pixels. */
struct marker_config_definition
{
	real center_handle_size;
	real axis_length;
	real axis_handle_size;
	real unknown_C;
	real unknown_10;
	real selected_plane_scale;
	real collision_radius;
	real hit_test_scale;
	real plane_interpolation;
	real plane_hit_test_size;
	bool center_position;
	bool translation;
	bool rotation;
	bool random_yaw;
	bool random_pitch;
	bool random_roll;
	bool gravity;
	real maximum_nudge_slope_angle;
	bool lock_selection;
	real surface_offset;
	bool local_axes;
	bool dont_draw_objects;
	bool only_draw_selected_objects;
	bool custom;
	bool snap_to_markers;
	real marker_snap_distance;
	real translate_nudge;
	real angular_nudge;
	bool draw_objects_not_created_automatically;
};

/* ---------- prototypes */

void create_tool_initialize(void);
void create_tool_dispose(void);

/* ---------- globals */

extern marker_config_definition marker_config;
extern bool hack_force_align_to_normal;
extern bool hack_force_local_axes;

#endif // __CREATE_TOOL_HANDLER_H__
