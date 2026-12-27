#ifndef __RASTERIZER_XBOX_PARTICLES_H__
#define __RASTERIZER_XBOX_PARTICLES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct real_matrix4x3;
union real_point3d;
union real_rectangle2d;
union real_vector3d;
union real_vector4d;

/* ---------- prototypes */

bool rasterizer_particle_group_begin(long billboard_type, long level_of_detail, long shader_index, long layer_index, long pass_index, real_matrix4x3 const *local_to_world_xform);
void rasterizer_particle_group_add_directionless(real_point3d const *position, real scale, real rotation, unsigned long color, real_rectangle2d const *texcoords);
void rasterizer_particle_group_setup(void);
void rasterizer_particle_group_add_directed(real_point3d const *position, real_vector3d const *direction, real scale, real rotation, unsigned long color, real frame_fade, unsigned long flags, real_vector4d const *primary_texcoords, real_vector4d const *secondary_texcoords, real_vector4d const *corner_expand);
void rasterizer_particle_group_end(void);
void rasterizer_upload_particle_system_constants(void);

#endif // __RASTERIZER_XBOX_PARTICLES_H__
