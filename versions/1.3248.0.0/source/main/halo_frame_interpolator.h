#ifndef __HALO_FRAME_INTERPOLATOR_H__
#define __HALO_FRAME_INTERPOLATOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	S3D_INTERPOLATION_POSITIONS_COUNT = 2,
	S3D_INTERPOLATION_FIRST_PERSON_WEAPON_SLOT_COUNT = 4
};

/* ---------- prototypes */

void halo_frame_interpolator_initialize(void);
void halo_frame_interpolator_dispose(void);
void halo_frame_interpolator_clear(void);
void halo_frame_interpolator_update_begin(void);
void halo_frame_interpolator_update_end(void);
void halo_frame_interpolator_update_delta(void);
real halo_frame_interpolator_get_delta(void);
bool halo_frame_interpolator_is_updating(void);
void halo_frame_interpolator_invalidate_object(long object_index);
void halo_frame_interpolator_store_object_data(long object_index, real_matrix4x3 const *node_matrices, long nodes_count, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_point3d const *center, real_point3d const *bounding_sphere_center);
void halo_frame_interpolator_store_first_person_weapon_nodes(long local_player_index, long weapon_object_index, long slot, real_matrix4x3 const *node_matrices, long nodes_count);
void halo_frame_interpolator_reset_first_person_weapon_nodes(long local_player_index, long slot);
bool halo_frame_interpolator_get_interpolated_object_node_matrices(long object_index, real_matrix4x3 *node_matrices, long *out_node_count);
bool halo_frame_interpolator_get_object_node_matrices(long object_index, real_matrix4x3 const **out_node_matrices, long *out_node_count);
bool object_get_interpolated_node_matrix(long object_index, long node_index, real_matrix4x3 *out_matrix);
bool halo_frame_interpolator_get_object_origin(long object_index, real_point3d *out_origin);
bool halo_frame_interpolator_get_object_center(long object_index, real_point3d *out_center);
bool halo_frame_interpolator_get_object_bounding_sphere_center(long object_index, real_point3d *out_center);
bool halo_frame_interpolator_get_object_matrix(long object_index, real_matrix4x3 *out_matrix);
bool halo_frame_interpolator_get_first_person_weapon_node_matrices(long local_player_index, long weapon_object_index, long slot, real_matrix4x3 const **out_node_matrices, long *out_node_count);
void halo_frame_interpolator_set_position(long user_index, long position_index, real_point3d const *position);
bool halo_frame_interpolator_get_position(long user_index, long position_index, real_point3d *out_position);
void halo_frame_interpolator_set_position(long user_index, long position_index, real_matrix4x3 const *matrix);
bool halo_frame_interpolator_get_position(long user_index, long position_index, real_matrix4x3 *out_matrix);

#endif // __HALO_FRAME_INTERPOLATOR_H__
