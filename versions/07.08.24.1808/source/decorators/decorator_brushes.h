#ifndef __DECORATOR_BRUSHES_H__
#define __DECORATOR_BRUSHES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

/* how near a decorator must be to the point to be deleted alone; the name is ours */
static real const k_decorator_brush_delete_single_radius = 0.05f;

/* ---------- prototypes */

void decorator_brush_set(byte decorator_set_index, byte class_index, char permutation_index);
void decorator_brush_get(byte *decorator_set_index, byte *class_index, char *permutation_index);
void decorator_brush_clear_undo(void);
void decorator_brush_finish(void);
void decorator_brush_undo(void);
void decorator_rebuild_all(void);

/* Every tool works on the decorators around a point of the structure. */
void decorator_brush_airbrush(real_point3d const *point, real_vector3d const *normal, real inner_radius, real radius);
void decorator_brush_airbrush_erase(real_point3d const *point, real_vector3d const *normal, real inner_radius, real radius);
void decorator_brush_density(real_point3d const *point, real_vector3d const *normal, real radius, real density);
void decorator_brush_change_permutation(real_point3d const *point, real_vector3d const *normal, real radius);
void decorator_brush_add_single(real_point3d const *point, real_vector3d const *normal);
void decorator_brush_delete_single(real_point3d const *point, real_vector3d const *normal);
void decorator_brush_set_scale(real_point3d const *point, real_vector3d const *normal, real inner_radius, real radius, real scale, real unused, real variation);
void decorator_brush_enlarge(real_point3d const *point, real_vector3d const *normal, real inner_radius, real radius, real amount, real unused, real variation);
void decorator_brush_shrink(real_point3d const *point, real_vector3d const *normal, real inner_radius, real radius, real amount, real unused, real variation);
void decorator_brush_rotate_randomly(real_point3d const *point, real_vector3d const *normal, real radius);
void decorator_brush_rotate_left(real_point3d const *point, real_vector3d const *normal, real radius);
void decorator_brush_rotate_right(real_point3d const *point, real_vector3d const *normal, real radius);
void decorator_brush_erase_all(real_point3d const *point, real_vector3d const *normal, real radius);

void decorator_brush_debug_render(real_point3d const *point, real_vector3d const *normal, real radius, real_argb_color const *color, bool all_decorators);
void decorator_brush_debug_render_at_camera(void);

#endif // __DECORATOR_BRUSHES_H__
