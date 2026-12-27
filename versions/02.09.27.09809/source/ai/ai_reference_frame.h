#ifndef __AI_REFERENCE_FRAME_H__
#define __AI_REFERENCE_FRAME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	k_maximum_reference_frames_per_map = 100
};

/* ---------- forward declarations */

struct collision_bsp;
struct pathfinding_data;
struct scenario;

/* ---------- types */

/* a point in the space of the object that carries it */
struct ai_point3d
{
	real_point3d point;
	short reference_frame;
	short bsp_index;
};

struct ai_reference_frame
{
	long object_index;
	short object_ref_index;
	short node_index;
	short structure_bsp_index;
	char projection_axis;
	bool projection_sign;
	short unknownC;
	short unknownE;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
void ai_reference_frames_build(scenario *scenario, bool assign);
void ai_reference_frames_initialize_for_new_structure_bsp(void);
void ai_reference_frames_rebuild(scenario *scenario, bool pathfinding_regenerated);
#endif
bool environment_object_refresh_reference_frame(pathfinding_data *data, long object_index);
short ai_reference_frame_get(long object_index, dword bsp_reference);
collision_bsp const *ai_reference_frame_get_collision_bsp(short ai_reference_frame_index);
bool ai_reference_frame_verify(short frame_index);
bool ai_point3d_new(real_point3d *world_position, long object_index, dword bsp_reference, ai_point3d *out);
bool ai_reference_frame_transform_ai_point(short reference_frame, ai_point3d const *point_in, ai_point3d *point_out);
bool ai_point_from_world_position(short reference_frame, real_point3d const *world_point, ai_point3d *point_out);
real_point3d *ai_point_get_position(ai_point3d const *position, real_point3d *result);
bool ai_reference_frame_transform_point(short ai_reference_frame_index, real_point3d const *point_in, real_point3d *point_out);
bool ai_reference_frame_inverse_transform_point(short ai_reference_frame_index, real_point3d const *point_in, real_point3d *point_out);
bool ai_reference_frame_inverse_transform_vector(short ai_reference_frame_index, real_vector3d const *vector_in, real_vector3d *vector_out);
bool ai_reference_frame_transform_vector(short ai_reference_frame_index, real_vector3d const *vector_in, real_vector3d *vector_out);
short sector_find_reference_frame(long sector_index);
real ai_distance3d(ai_point3d const *p0, ai_point3d const *p1);
real ai_distance3d(ai_point3d const *p0, real_point3d const *p1);
real ai_distance_squared3d(ai_point3d const *p0, ai_point3d const *p1);
real ai_distance_squared3d(ai_point3d const *p0, real_point3d const *p1);
void ai_vector_from_points3d(ai_point3d const *p0, ai_point3d const *p1, real_vector3d *result);
void ai_vector_from_points3d(real_point3d const *p0, ai_point3d const *p1, real_vector3d *result);
void ai_refresh_reference_frames();
void ai_reference_frame_handle_deleted_object(long object_index);

/* ---------- globals */

extern ai_reference_frame *g_ai_reference_frame_data;

#endif // __AI_REFERENCE_FRAME_H__
