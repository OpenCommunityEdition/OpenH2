#ifndef __CL_ENGINE_H__
#define __CL_ENGINE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "memory/data.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_ai_atom_pause = 0,
	_ai_atom_go_to,
	_ai_atom_go_by,
	_ai_atom_go_to_and_face,
	_ai_atom_move_direction,
	_ai_atom_grenade,
	_ai_atom_vehicle,
	_ai_atom_jump,
	_ai_atom_targeted_jump,
	_ai_atom_recording,
	_ai_atom_action,
	_ai_atom_vocalize,
	_ai_atom_wait,
	_ai_atom_die,
	_ai_atom_behavior,
	_ai_atom_fly_to,
	_ai_atom_fly_by,
	_ai_atom_fly_to_and_face,
	_ai_atom_formation,
	_ai_atom_switch,
	_ai_atom_finished,
	NUMBER_OF_AI_ATOMS
};

enum
{
	_ai_atom_move_direction_modifier_forward = 0,
	_ai_atom_move_direction_modifier_left,
	_ai_atom_move_direction_modifier_right,
	_ai_atom_move_direction_modifier_backward,
	NUMBER_OF_AI_ATOM_MOVE_DIRECTION_MODIFIERS
};

enum
{
	_ai_atom_die_modifier_normal = 0,
	_ai_atom_die_modifier_silent,
	NUMBER_OF_AI_ATOM_DIE_MODIFIERS
};

/* what a command of a command script returns when it starts, is executed or ends */
enum
{
	_cs_executing = 0,
	_cs_finished,
	_cs_failed,
	NUM_CS_RETURN_VALUES
};

enum
{
	_cs_status_executing = 0,
	_cs_status_sleeping,
	_cs_status_finished,
	_cs_status_interrupted,
	_cs_status_failed,
	NUMBER_OF_CS_STATUSES
};

enum
{
	_cs_transfer_replace = 0,
	_cs_transfer_stack,
	_cs_transfer_queue,
	NUMBER_OF_CS_TRANSFER_MODES
};

enum
{
	_cs_target_specification_none = 0,
	_cs_target_specification_object,
	_cs_target_specification_point
};

/* obey_individual_simple_control.metadata_flags */
enum
{
	_obey_metadata_told_to_advance_bit = 3,
	_obey_metadata_waiting_for_advance_notification_bit
};

/* obey_individual_simple_control.simple_control_flags */
enum
{
	_obey_simple_directmovement_bit = 0,
	_obey_simple_directmovement_update_continuously_bit,
	_obey_simple_jump_bit,
	_obey_simple_jump_jumped_bit,
	_obey_simple_jump_targeted_bit,
	_obey_simple_executing_behavior_bit
};

enum
{
	MAXIMUM_JOINT_CS_MEMBERS = 6
};

/* ---------- macros */

#define CS_POINT_REF_SET_INDEX(point_ref) (((point_ref) >> 16) & 0xFFFF)
#define CS_POINT_REF_POINT_INDEX(point_ref) ((point_ref) & 0xFFFF)
#define valid_point_ref(point_ref) ((point_ref) != NONE && CS_POINT_REF_SET_INDEX(point_ref) >= 0 && CS_POINT_REF_POINT_INDEX(point_ref) >= 0)

#define cs_scenario_get_script_data(scenario) TAG_BLOCK_GET_ELEMENT(&(scenario)->cs_script_data, 0, cs_script_data)
#define cs_get_point_set(set_index) TAG_BLOCK_GET_ELEMENT(&cs_scenario_get_script_data(global_scenario_get())->point_sets, set_index, cs_point_set)
#define cs_point_get(point_ref) TAG_BLOCK_GET_ELEMENT(&cs_get_point_set(CS_POINT_REF_SET_INDEX(point_ref))->point_data, CS_POINT_REF_POINT_INDEX(point_ref), cs_point)

#define command_script_get(index) DATUM_GET(command_script_data, index, command_script_datum)
#define joint_command_script_get(index) DATUM_GET(joint_command_script_data, index, joint_command_script_datum)

/* ---------- forward declarations */

struct behavior_state;

/* ---------- types */

struct cs_command
{
	short atom_type;
	short atom_modifier;
	union
	{
		long integer_parameter1;
		real parameter1;
	};
	real parameter2;
	real_point3d point1;
	real_point3d point2;
	long ref_index;
	long ref_index2;
};

struct cs_target_specification
{
	short type;
	long index;
};

struct command_script_datum
{
	s_datum_header header;
	cs_command command;
	short status;
	long script_index;
	long thread_index;
	long next_cs;
	long joint_cs_index;
	bool waiting_for_joint;
	bool shoot_at_target;
	bool look_at_target;
	cs_target_specification look_target;
	bool face_exactly;
	bool aim_at_target;
	cs_target_specification aim_target;
	bool crouch;
	bool vehicle_speed_valid;
	real vehicle_speed;
	bool turn_urgency_valid;
	real turn_urgency;
	bool ignore_obstacles;
	bool failsafe_pathfinding;
	bool movement_started;
	bool abort_on_alert;
	bool abort_on_damage;
	bool enable_targeting;
	bool enable_looking;
	bool enable_moving;
	short forced_combat_status;
	bool style_index_valid;
	long style_index;
	bool action_pending;
	long action_animation_impulse;
	short action_communication_type;
	bool grenade_throw_depress_trigger;
	bool grenade_throw_started;
	short grenade_throw_trajectory_type;
	real_point3d grenade_target;
};

struct joint_command_script_member
{
	long actor_index;
	long cs_index;
};

struct joint_command_script_datum
{
	s_datum_header header;
	long script_index;
	short member_count;
	long thread_index;
	joint_command_script_member members[MAXIMUM_JOINT_CS_MEMBERS];
	short active_member;
};

struct cs_point
{
	char name[32];
	real_point3d position;
	long sector_index;
	real_euler_angles2d facing;
};

struct cs_point_set
{
	char name[32];
	long pad20[12];
	tag_block point_data;
	word structure_bsp_index;
	word pad5E;
	long pad60[11];
};

struct cs_script_data
{
	tag_block point_sets;
	long pad1[30];
};

/* the actor and the command script that hs is evaluating right now */
struct command_script_globals
{
	long actor_index;
	long cs_index;
};

/* ---------- prototypes/CL_ENGINE.CPP */

void cs_initialize(void);
void cs_initialize_for_new_map(void);
void cs_create_for_new_map(void);
void cs_dispose(void);
void cs_dispose_from_old_map(void);
long cs_attach_command_script(long actor_index, short script_index, long thread_index);
long cs_attach_command_script(long actor_index, short script_index);
long cs_stack_command_script(long actor_index, short script_index, long thread_index);
long cs_stack_command_script(long actor_index, short script_index);
long cs_queue_command_script(long actor_index, short script_index, long thread_index);
long cs_queue_command_script(long actor_index, short script_index);
bool cs_attach_joint_command_script(short script_index, long *actor_indices, short actor_count);
bool cs_transfer(long cs_index, short transfer_mode, long from_actor_index, long to_actor_index);
bool cs_joint_switch(long joint_cs_index, short member_index);
void cs_remove_joint_command_script(long joint_cs_index);
void cs_remove_from_joint_cs(long joint_cs_index, long actor_index);
void cs_remove_command_script(long actor_index, long cs_index);
void cs_remove_all(long actor_index);
void cs_actor_update(long actor_index);
short cs_actor_execute_command_script(long actor_index, long cs_index, short *new_behavior, behavior_state *new_state_data);
void cs_actor_interrupt_command_script(long actor_index, long cs_index);
void cs_apply_persistent_state(long actor_index);
void cs_atom_string(long cs_index, char *buffer, short buffer_size);

/* ---------- globals */

extern char *g_atom_names[NUMBER_OF_AI_ATOMS];
extern s_data_array *command_script_data;
extern s_data_array *joint_command_script_data;
extern command_script_globals cs_globals;

#endif // __CL_ENGINE_H__
