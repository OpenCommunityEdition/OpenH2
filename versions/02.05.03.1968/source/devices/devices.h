#ifndef __DEVICES_H__
#define __DEVICES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

struct real_orientation;
union real_point3d;
union real_vector3d;

/* ---------- constants */

enum
{
	_device_position_reversed_bit = 0,
	_device_not_usable_bit,
	_device_animation_changed_bit,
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

struct _device_datum
{
	unsigned long flags;
	short power_group_index;
	real power;
	real power_velocity;
	short position_group_index;
	real position;
	real position_velocity;
	short delay_ticks;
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
};

struct scenario_device_group
{
	char name[32];
	real initial_value;
	unsigned long flags;
	long unused[3];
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
bool device_new(long device_index);
void device_delete(long device_index);
bool device_update(long device_index);
void device_export_function_values(long device_index);
void device_preprocess_node_orientations(long device_index, real_orientation *node_orientations);
void device_render_debug(long device_index);
bool device_set_desired_position(long device_index, real desired_value);
real device_get_position(long device_index);
void device_set_power(long device_index, real power);
real device_get_power(long device_index);
bool device_group_set_desired_value(short group_index, real desired_value);
void device_set_actual_position(long device_index, real desired_value);
void device_set_never_appears_locked(long device_index, bool never_appears_locked);
void device_group_set_actual_value(short group_index, real value);
void device_one_sided_set(long device_index, bool one_sided);
void device_operates_automatically_set(long device_index, bool operates_automatically);
void device_group_change_only_once_more_set(long device_group_index, bool change_only_once);
real device_group_get_value(short group_index);
void device_add_scenario_information(long device_index, s_scenario_device_datum *scenario_device);
void device_touched(long device_index, long unit_index);
bool device_can_change_position(long device_index);
bool device_frontfacing(long device_index, real_point3d const *point, real_vector3d const *vector);
void device_effect_new(long device_index, long effect_index);

/* ---------- globals */

extern s_data_array *device_groups_data;
extern bool device_groups_non_gamestate;
extern bool debug_objects_devices;

#endif // __DEVICES_H__
