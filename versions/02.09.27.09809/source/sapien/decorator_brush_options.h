#ifndef __DECORATOR_BRUSH_OPTIONS_H__
#define __DECORATOR_BRUSH_OPTIONS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* What the mouse does in the game view. The original names are not known. */
enum e_decorator_paint_mode
{
	_decorator_paint_mode_none = 0,
	_decorator_paint_mode_projected_decals = 4
};

/* s_decorator_brush_options::brush_type */
enum e_decorator_brush_type
{
	_decorator_brush_airbrush_add = 0,
	_decorator_brush_airbrush_erase,
	_decorator_brush_density,
	_decorator_brush_density_replace,
	_decorator_brush_precision_place,
	_decorator_brush_precision_delete,
	_decorator_brush_scale,
	_decorator_brush_scale_additive,
	_decorator_brush_scale_subtractive,
	_decorator_brush_rotate_random,
	_decorator_brush_rotate_clockwise,
	_decorator_brush_rotate_counter_clockwise,
	_decorator_brush_eraser,

	NUMBER_OF_DECORATOR_BRUSH_TYPES
};

/* ---------- types */

/* What one button of the mouse does while decorators are painted. */
struct s_decorator_brush_options
{
	long brush_type;
	real inner_radius;
	real outer_radius;
	real painting_rate;
	real desired_density;
	real_bounds2d scale;
	real noise;
	real_bounds2d scale_delta;
};

/* Which decorator is painted, and how. */
struct s_decorator_paint_options
{
	long mode;
	long decorator_set_index;
	long decorator_class_index;
	long decorator_permutation_index;
	unsigned long decal_flags;
	s_decorator_brush_options left_button_brush;
	s_decorator_brush_options right_button_brush;
};

/* ---------- prototypes */

bool decorator_placements_can_be_edited(void);
bool decorator_paint_option_can_be_displayed(tag_field const *field);
real decorator_brush_get_radius(s_decorator_brush_options const *brush);
bool decorator_brush_affects_all_decorators(s_decorator_brush_options const *brush);
void decorator_brush_apply(real_point3d const *point, real_vector3d const *normal, bool left_button, bool right_button);

/* ---------- globals */

extern tag_field const g_decorator_paint_options_fields[];
extern s_decorator_paint_options g_decorator_paint_options;

#endif // __DECORATOR_BRUSH_OPTIONS_H__
