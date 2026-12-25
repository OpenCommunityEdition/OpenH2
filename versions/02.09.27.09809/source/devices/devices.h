#ifndef __DEVICES_H__
#define __DEVICES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

enum string_id;
class c_animation_manager;
class c_model_animation_graph;
struct object_placement_data;
struct render_model_definition;
struct s_animation_key_event;
struct real_orientation;
union real_point3d;
union real_vector3d;

/* ---------- constants */

enum
{
	_device_position_reversed_bit = 0,
	_device_not_usable_bit,
	_device_animation_changed_bit,
	_device_animation_using_position_track,
	_device_animation_using_overlay_track,
	_device_position_track_animation_complete,
	_device_overlay_track_animation_complete,
	_device_force_update_bit,
	_device_can_move_bit,
	NUMBER_OF_DEVICE_FLAGS
};

enum
{
	_device_group_can_change_only_once_bit = 0,
	_device_group_changed_once_bit,
	_device_group_runtime_bit,
	NUMBER_OF_DEVICE_GROUP_FLAGS
};

enum
{
	_scenario_device_group_can_change_only_once_bit = 0,
	NUMBER_OF_SCENARIO_DEVICE_GROUP_FLAGS
};

enum
{
	_scenario_device_initially_open_bit = 0,
	_scenario_device_initially_off_bit,
	_scenario_device_changes_only_once_bit,
	_scenario_device_position_reversed_bit,
	_scenario_device_not_usable_bit,
	NUMBER_OF_SCENARIO_DEVICE_DATUM_FLAGS
};

/* ---------- types */

struct s_device_animation_control
{
	real current_position;
	real current_velocity;
	real start_position;
	real exit_position;
	real acceleration_distance;
	real deceleration_distance;
	real cruise_velocity;
	real total_time;
};

struct _device_datum
{
	unsigned long flags;
	long power_group_index;
	real power;
	real power_velocity;
	long position_group_index;
	real position;
	real position_velocity;
	short delay_ticks;
	word pad;
	s_device_animation_control position_track;
	s_device_animation_control overlay_track;
	c_animation_channel position_channel;
	c_animation_channel power_and_overlay_track_channel;
};

struct device_datum
{
	long definition_index;
	_object_datum object;
	_device_datum device;
};

struct device_group_datum
{
	short identifier;
	word flags;
	real desired_value;
	real initial_value;
};

struct scenario_device_group
{
	char name[32];
	real initial_value;
	unsigned long flags;
};

struct s_scenario_device_datum
{
	short power_group_index;
	short position_group_index;
	unsigned long flags;
};

struct s_scenario_device
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_device_datum device;
};

/* ---------- macros */

#define device_try_and_get(index) ((device_datum *)object_try_and_get_and_verify_type(index, _object_mask_device))
#define device_get(index) ((device_datum *)object_get_and_verify_type(index, _object_mask_device))
#define device_group_get(index) (DATUM_GET(device_groups_data, index, device_group_datum))

/* ---------- prototypes */

void devices_initialize(void);
void devices_dispose(void);
void devices_initialize_for_new_map(void);
void devices_dispose_from_old_map(void);
bool device_new(long device_index, object_placement_data *data, bool *out_of_memory);
void device_unplace(long device_index);
void device_delete(long device_index);
bool device_update(long device_index);
bool device_compute_function_value(long device_index, string_id function, real *value, bool *active);
void device_preprocess_node_orientations(long device_index, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *node_orientations);
void device_render_debug(long device_index);
long device_group_get_from_scenario_index(short scenario_device_group_index);
bool device_set_desired_position(long device_index, real desired_value);
real device_get_position(long device_index);
void device_set_power(long device_index, real power);
real device_get_power(long device_index);
bool device_group_set_desired_value(long device_index, long group_index, real desired_value);
void device_set_actual_position(long device_index, real desired_value);
void device_set_never_appears_locked(long device_index, bool never_appears_locked);
void device_groups_reset(void);
void device_group_set_actual_value(long group_index, real value);
void device_set_animation_changed(long object_index);
void device_one_sided_set(long device_index, bool one_sided);
void device_one_sided_for_player_set(long device_index, bool one_sided_for_player);
void device_operates_automatically_set(long device_index, bool operates_automatically);
void device_closes_automatically_set(long device_index, bool closes_automatically);
void device_group_change_only_once_more_set(long device_group_index, bool change_only_once);
real device_group_get_value(long group_index);
void device_place(long device_index, s_scenario_device *actual_scenario_device);
void device_touched(long device_index, long unit_index);
bool device_can_change_position(long device_index);
bool device_frontfacing(long device_index, real_point3d const *point, real_vector3d const *vector);
void device_effect_new(long device_index, long effect_index);
bool device_set_position_track(long device_index, string_id animation_name, real interpolation_time);
bool device_set_overlay_track(long device_index, string_id animation_name);
void device_animate_position(long device_index, real target_pos, real travel_time, real acceleration_time, real deceleration_time, bool inherit_current_velocity);
void device_animate_overlay(long device_index, real target_pos, real travel_time, real acceleration_time, real deceleration_time);

/* ---------- globals */

extern s_data_array *device_groups_data;
extern bool debug_objects_devices;

#endif // __DEVICES_H__
