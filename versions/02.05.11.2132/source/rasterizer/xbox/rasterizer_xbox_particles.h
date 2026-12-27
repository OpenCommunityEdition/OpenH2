#ifndef __RASTERIZER_XBOX_PARTICLES_H__
#define __RASTERIZER_XBOX_PARTICLES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_rasterizer_particle_billboard_type
{
	_rasterizer_particle_billboard_camera_facing = 0,
	_rasterizer_particle_billboard_direction_facing,
	_rasterizer_particle_billboard_axis_aligned,
	NUMBER_OF_RASTERIZER_PARTICLE_BILLBOARD_TYPES
};

/* The bits of the flags of rasterizer_particle_group_add_directed. */
enum
{
	_rasterizer_particle_mirror_x_bit = 0,
	_rasterizer_particle_mirror_y_bit
};

/* ---------- forward declarations */

struct real_matrix4x3;
union real_point3d;
union real_vector3d;
union real_rectangle2d;

/* ---------- prototypes */

bool rasterizer_particle_group_begin(long billboard_type, long level_of_detail, long shader_index, long layer_index, long pass_index, real_matrix4x3 const *local_to_world_xform);
void rasterizer_particle_group_add_directionless(real_point3d const *position, real scale, real rotation, unsigned long color, real_rectangle2d const *texcoords);
void rasterizer_particle_group_add_directed(real_point3d const *point, real_vector3d const *direction, real scale, real rotation, unsigned long color, real frame_fade, unsigned long flags, real_rectangle2d const *texture0_bounds, real_rectangle2d const *texture1_bounds, byte center_x, byte center_y);
void rasterizer_particle_group_end(void);

#endif // __RASTERIZER_XBOX_PARTICLES_H__
