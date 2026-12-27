#ifndef __RASTERIZER_DYNAMIC_REFLECT_H__
#define __RASTERIZER_DYNAMIC_REFLECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct render_camera;

/* ---------- prototypes */

void rasterizer_dynamic_reflect_begin_face(long face, long face_size, real_point3d const *position, render_camera *camera);
long rasterizer_dynamic_reflect_get_camera_object(void);
void rasterizer_dynamic_reflect_set_state(bool rendering_enabled, bool filtering_enabled);
bool rasterizer_dynamic_reflect_initialize(void);

#endif // __RASTERIZER_DYNAMIC_REFLECT_H__
