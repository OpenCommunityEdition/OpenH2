#ifndef __DEVICE_MACHINES_H__
#define __DEVICE_MACHINES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_definitions.h"
#include "devices/devices.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MACHINE_DEFINITION_TAG 'mach'

/* machine_definition.machine.type */
enum
{
	_machine_door = 0,
	_machine_platform,
	_machine_gear,
	NUMBER_OF_MACHINE_TYPES
};

/* machine_definition.machine.flags */
enum
{
	_machine_is_pathfinding_obstacle_bit = 0,
	_machine_is_not_pathfinding_obstacle_when_open_bit,
	_machine_is_elevator_bit,
	NUMBER_OF_MACHINE_FLAGS
};

/* machine_definition.machine.pathfinding_policy */
enum
{
	_machine_pathfinding_policy_discs = 0,
	_machine_pathfinding_policy_sectors,
	_machine_pathfinding_policy_cut_out,
	_machine_pathfinding_policy_none,
	NUMBER_OF_MACHINE_PATHFINDING_POLICIES
};

/* machine_datum.machine.flags */
enum
{
	_machine_does_not_operate_automatically_bit = 0,
	_machine_does_not_close_automatically_bit,
	_machine_one_sided_bit,
	_machine_one_sided_for_player_bit,
	_machine_never_appears_locked_bit,
	_machine_opened_by_melee_attack_bit,
	_machine_in_motion_bit,
	NUMBER_OF_MACHINE_DATUM_FLAGS
};

/* s_scenario_machine.machine.flags */
enum
{
	_scenario_machine_does_not_operate_automatically_bit = 0,
	_scenario_machine_one_sided_bit,
	_scenario_machine_never_appears_locked_bit,
	_scenario_machine_opened_by_melee_attack_bit,
	_scenario_machine_one_sided_for_player_bit,
	_scenario_machine_does_not_close_automatically_bit,
	NUMBER_OF_SCENARIO_MACHINE_FLAGS
};

/* ---------- types */

struct _machine_definition
{
	short type;
	word flags;
	real door_open_time;
	real door_occlusion_lower_bound;
	real door_occlusion_upper_bound;
	short collision_response;
	short elevator_node_index;
	short pathfinding_policy;
};

struct machine_definition
{
	_object_definition object;
	_device_definition device;
	_machine_definition machine;
};

struct _machine_datum
{
	unsigned long flags;
	long door_open_ticks;
	short pathfinding_object_index;
	byte unknownA[0x4];
	short door_machine_first_portal_index;
	short door_machine_portal_index_count;
};

struct machine_datum
{
	long definition_index;
	_object_datum object;
	_device_datum device;
	_machine_datum machine;
};

struct s_scenario_machine_datum
{
	unsigned long flags;
	tag_block pathfinding_object_indices; /* pathfinding_object_index_list */
};

struct s_scenario_machine
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_device_datum device;
	s_scenario_machine_datum machine;
};

/* ---------- macros */

#define machine_definition_get(index) ((struct machine_definition *)tag_get(MACHINE_DEFINITION_TAG, index))
#define machine_get(index) ((machine_datum *)object_get_and_verify_type(index, _object_mask_machine))
#define machine_try_and_get(index) ((machine_datum *)object_try_and_get_and_verify_type(index, _object_mask_machine))

/* ---------- prototypes */

void machine_place(long machine_index, s_scenario_machine *scenario_machine);
bool machine_new(long machine_index, object_placement_data *data, bool *out_of_memory);
void machine_delete(long machine_index);
bool machine_update(long machine_index);
bool machine_compute_activation(long machine_index, unsigned long const *cluster_activation, bool *out_active);
bool machine_compute_function_value(long machine_index, string_id function, real *value, bool *active);
void machine_render_debug(long machine_index);
void machine_align_rigid_bodies_to_node_positions(long machine_index);
void machine_try_to_open_with_damage(long machine_index);
bool object_is_elevator(long object_index);
short machine_pathfinding_policy(long machine_definition_index, s_scenario_machine *machine_placement);

/* ---------- globals */

extern bool debug_objects_machines;

#endif // __DEVICE_MACHINES_H__
