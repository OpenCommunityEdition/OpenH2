#ifndef __RASTERIZER_DX9_PORN_DOF_H__
#define __RASTERIZER_DX9_PORN_DOF_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/dx9/d3d9_interfaces.h"

/* ---------- forward declarations */

union real_point2d;
union real_rectangle2d;

/* ---------- prototypes */

void rasterizer_porn_dof_initialize(void);
void rasterizer_porn_dof_dispose(void);
void rasterizer_draw_target_sized_quad(unsigned long width, unsigned long height, D3DCOLOR color);
void rasterizer_draw_quad(real_rectangle2d const *bounds, real z, D3DCOLOR color);

#endif // __RASTERIZER_DX9_PORN_DOF_H__
