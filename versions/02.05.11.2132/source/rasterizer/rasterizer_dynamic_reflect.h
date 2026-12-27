#ifndef __RASTERIZER_DYNAMIC_REFLECT_H__
#define __RASTERIZER_DYNAMIC_REFLECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct render_camera;

/* ---------- prototypes */

void rasterizer_dynamic_reflect_begin_face(long face, render_camera *camera);
long rasterizer_dynamic_reflect_get_camera_object(void);
void rasterizer_dynamic_reflect_set_state(bool rendering_enabled, bool filtering_enabled);
bool rasterizer_dynamic_reflect_initialize(void);
bool rasterizer_dynamic_reflect_rendering_enabled(void);
bool rasterizer_dynamic_reflect_filtering_enabled(void);
void rasterizer_dynamic_reflect_find_camera_position(void);
void rasterizer_dynamic_reflect_clear_camera_position(void);
void rasterizer_dynamic_reflect_end_face(long face);

#endif // __RASTERIZER_DYNAMIC_REFLECT_H__
