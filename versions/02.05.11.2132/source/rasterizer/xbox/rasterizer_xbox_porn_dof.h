#ifndef __RASTERIZER_XBOX_PORN_DOF_H__
#define __RASTERIZER_XBOX_PORN_DOF_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void rasterizer_dof_blur_near_field(real amount, real z);
void rasterizer_dof_blur_far_field(real amount);
void rasterizer_dof_bloom(real amount, real threshold, real intensity);
void rasterizer_dof_prepare_fake_far_plane(real z);
void rasterizer_dof_begin_far_region(real z);
void rasterizer_dof_end_far_region(void);
void rasterizer_dof_begin_near_region(real z);
void rasterizer_dof_end_near_region(void);
void rasterizer_dof_restore(void);
void rasterizer_dof_composite(void);

#endif // __RASTERIZER_XBOX_PORN_DOF_H__
