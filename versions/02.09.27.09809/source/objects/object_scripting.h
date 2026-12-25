#ifndef __OBJECT_SCRIPTING_H__
#define __OBJECT_SCRIPTING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum string_id;

/* ---------- prototypes */

void object_scripting_initialize(void);
void object_scripting_dispose(void);
void object_scripting_initialize_for_new_map(void);
void object_scripting_dispose_from_old_map(void);
bool object_scripting_get_function_variable(long object_index, string_id function_variable_string, real *value);
void object_scripting_set_function_variable(long object_index, string_id function_variable_string, real value, real interpolation_time_in_ticks);
void object_scripting_clear_function_variable(long object_index, string_id function_variable_string);
void object_scripting_clear_all_function_variables(long object_index);
void object_scripting_dynamic_simulation_disable(long object_index, bool dynamic_simulation_disabled);
void object_scripting_set_phantom_power(long object_index, bool phantom_power_on);
void object_scripting_wake_physics(long object_index);
real object_scripting_get_health(long object_index);
real object_scripting_get_shield(long object_index);
void object_scripting_set_shield_effect(long object_index, real shield_value, real shield_time);
void object_scripting_set_physics(long object_index, bool physics_enabled);
long object_scripting_get_parent(long object_index);
long object_at_marker(long parent_object_index, string_id parent_marker_name_id);
void objects_scripting_attach(long parent_object_index, string_id parent_marker_name_id, long child_object_index, string_id child_marker_name_id);
void objects_scripting_detach(long parent_object_index, long child_object_index);
void objects_scripting_set_scale(long object_index, real scale, short interpolation_hs_tick_count);
void object_scripting_set_velocity(long object_index, real i);
void object_scripting_set_velocity2(long object_index, real i, real j, real k);
void object_scripting_set_deleted_when_deactivated(long object_index);
void object_scripting_copy_player_appearance(long object_index, long player_num);

#endif // __OBJECT_SCRIPTING_H__
