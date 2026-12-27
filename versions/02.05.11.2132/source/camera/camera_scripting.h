#ifndef __CAMERA_SCRIPTING_H__
#define __CAMERA_SCRIPTING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct real_matrix4x3;
union real_point3d;
union real_vector3d;
struct camera_control;
struct observer_command;

/* ---------- prototypes */

void scripted_camera_enable(bool enabled);
void scripted_camera_set_animation_relative(long animation_graph_index, char const *animation_name, long unit_index, short flag_index);
void scripted_camera_set_animation(long animation_graph_index, char const *animation_name);
void scripted_camera_set_first_person(long unit_index);
void scripted_camera_set_dead(long unit_index);
long scripted_camera_get_first_person_camera_object(void);
void scripted_camera_set(short camera_point_index, short hs_tick_count, long relative_to_object_index);
void scripted_camera_set_absolute(short camera_point_index, short hs_tick_count);
void scripted_camera_set_pan(short camera_point_index, short hs_tick_count);
void scripted_camera_predict(short camera_point_index);
void scripted_camera_pan(short start_camera_point_index, short end_camera_point_index, short total_hs_ticks, short ease_in_hs_ticks, real start_velocity_scale, short ease_out_hs_ticks, real end_velocity_scale);
void scripted_camera_set_camera_point_relative(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real field_of_view, short hs_tick_count, long relative_to_object_index, bool update);
void scripted_camera_set_camera_point_absolute(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real field_of_view, short hs_tick_count, bool update);
void scripted_camera_set_camera_point_absolute_adjust_to_relative(real_point3d const *absolute_position, real_vector3d const *absolute_forward, real_vector3d const *absolute_up, real field_of_view, short hs_tick_count, long relative_to_object_index, bool update);
void scripted_camera_get_relative_object_space(long relative_object_index, real_matrix4x3 *out_object_space);
#ifndef _XBOX
void scripted_camera_adjust_placement(real_point3d *position);
void scripted_camera_set_placement_relative(long object_index);
void scripted_camera_set_placement_absolute(void);
#endif
short scripted_camera_next_camera_point(void);
long scripted_camera_object_relative_to(void);
void scripted_camera_update(void *unused_void_camera, camera_control const *controls, observer_command *result);
short scripted_camera_time(void);

#ifdef TAG_BUILD
void scripted_camera_set_placement_relative(long object_index);
void scripted_camera_set_placement_absolute(void);
#endif

#endif // __CAMERA_SCRIPTING_H__
