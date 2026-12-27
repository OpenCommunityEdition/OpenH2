#ifndef __CAMERA_SCRIPTING_H__
#define __CAMERA_SCRIPTING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum string_id;
struct real_matrix4x3;
union real_point3d;
union real_vector3d;
struct s_camera_control;
struct s_observer_command;

/* ---------- prototypes */

void scripted_camera_initialize(void);
void scripted_camera_initialize_for_new_map(void);
void scripted_camera_game_tick(void);
void scripted_camera_enable(bool enabled);
void scripted_camera_set_animation_relative(long animation_graph_index, string_id animation_name_id, long unit_index, short flag_index);
void scripted_camera_predict_resources_at_point(short camera_point_index);
void scripted_camera_predict_resources_at_frame(long animation_graph_index, string_id animation_name_id, long unit_index, short flag_index, long frame_index);
void scripted_camera_set_animation(long animation_graph_index, string_id animation_name_id);
void scripted_camera_set_first_person(long unit_index);
long scripted_camera_get_first_person_camera_object(void);
void scripted_camera_set(short camera_point_index, short hs_tick_count, long relative_to_object_index);
void scripted_camera_set_absolute(short camera_point_index, short hs_tick_count);
void scripted_camera_set_pan(short camera_point_index, short hs_tick_count);
void scripted_camera_pan(short start_camera_point_index, short end_camera_point_index, short total_hs_ticks, short ease_in_hs_ticks, real start_velocity_scale, short ease_out_hs_ticks, real end_velocity_scale);
void scripted_camera_get_relative_object_space(long relative_object_index, real_matrix4x3 *out_object_space);
void scripted_camera_set_field_of_view(real fov, short hs_tick_count);
long scripted_camera_object_relative_to(void);
void scripted_camera_update(void *unused_void_camera, s_camera_control const *controls, s_observer_command *result);
short scripted_camera_time_in_hs_ticks(void);
long scripted_camera_get_deterministic_cluster_index(void);
void scripted_camera_cinematic_stop(void);
#ifdef TAG_BUILD
void scripted_camera_set_camera_point_relative(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, short hs_tick_count, long relative_to_object_index, bool update);
void scripted_camera_set_camera_point_absolute(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, short hs_tick_count, bool update);
void scripted_camera_set_camera_point_absolute_adjust_to_relative(real_point3d const *absolute_position, real_vector3d const *absolute_forward, real_vector3d const *absolute_up, short hs_tick_count, long relative_to_object_index, bool update);
void scripted_camera_adjust_placement(real_point3d *position);
void scripted_camera_set_placement_relative(long object_index);
void scripted_camera_set_placement_absolute(void);
#endif

#endif // __CAMERA_SCRIPTING_H__
