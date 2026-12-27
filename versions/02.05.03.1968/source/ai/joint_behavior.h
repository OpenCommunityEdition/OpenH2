#ifndef __JOINT_BEHAVIOR_H__
#define __JOINT_BEHAVIOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_information.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/props.h"
#include "math/real_math_types.h"
#include "memory/data.h"

/* ---------- constants */

enum
{
	MAX_NUMBER_OF_INVITATIONS = 4,
	MAX_JOINT_PARTICIPANTS = 10
};

/* participant_entry.status */
enum
{
	_joint_actor_undecided = 0,
	_joint_actor_refused,
	_joint_actor_rejected,
	_joint_actor_accepted
};

/* joint_state_datum.status */
enum
{
	_joint_status_pending = 0,
	_joint_status_started,
	_joint_status_finished,
	_joint_status_cancelled,
	k_joint_status_count
};

/* ---------- macros */

#define joint_state_get(index) (DATUM_GET(joint_data, index, joint_state_datum))

/* ---------- forward declarations */

struct behavior_state;

/* ---------- types */

struct participant_entry
{
	long actor_index;
	short status;
	short joint_priority;
	real grade;
};

struct surprise_data
{
	long target_object_index;
};

struct joint_scared_by_leader_data
{
	long scared_actor_index;
	long leader_actor_index;
	bool played_berserk;
};

struct joint_formation_data
{
	bool started;
	short formation_type;
	long point_ref;
	long point_ref_destination;
};

struct coordinated_ambush_data
{
	bool launch_attack;
	bool finished;
};

struct joint_vehicle_data
{
	long vehicle_index;
	short claimed_seats;
};

struct joint_vehicle_flip_data
{
	long vehicle_index;
	short num_ready;
	short num_required;
	real_vector3d target_direction;
	short current_position_index;
};

struct joint_crossfire_data
{
	long target_object_index;
	real_vector3d target_vector;
	long fire_ticks;
	long move_ticks;
	bool in_position;
};

struct joint_presearch_data
{
	long start_time;
	short min_presearch_time;
	short max_presearch_time;
	long pref_index;
	bool vocalized_end;
};

struct joint_state_datum
{
	short identifier;
	short status;
	participant_entry participants[MAX_JOINT_PARTICIPANTS];
	short num_members;
	union
	{
		surprise_data surprise;
		joint_formation_data formation;
		joint_scared_by_leader_data scared_by_leader;
		coordinated_ambush_data coordinated_ambush;
		joint_vehicle_data vehicle;
		joint_vehicle_flip_data vehicle_flip;
		joint_presearch_data presearch;
		joint_crossfire_data crossfire;
	};
};

class Joint_primitive_behavior :
	public Primitive_behavior
{
public:
	Joint_primitive_behavior(
		short index,
		long condition_flags,
		short (*get_desire)(long),
		short (*next)(long, behavior_state *, behavior_state *),
		long (*activate)(long, behavior_state *),
		void (*deactivate)(long, behavior_state *, joint_state_datum *),
		short parent,
		bool (*perform)(long, behavior_state *, joint_state_datum *),
		void (*update)(long, behavior_state *, joint_state_datum *),
		void (*control)(long, behavior_state *, joint_state_datum *),
		short (*select_actors)(long, long, behavior_state *, ai_information_data *),
		short min,
		short max,
		long wait_ticks);

	long (*joint_activate)(long, behavior_state *);
	void (*joint_deactivate)(long, behavior_state *, joint_state_datum *);
	bool (*joint_perform)(long, behavior_state *, joint_state_datum *);
	void (*joint_update)(long, behavior_state *, joint_state_datum *);
	void (*joint_control)(long, behavior_state *, joint_state_datum *);
	short (*select_actors)(long, long, behavior_state *, ai_information_data *);
	short min_participants;
	short max_participants;
	long wait_ticks;
};

class Joint_mutex_group :
	public Mutex_group
{
public:
	Joint_mutex_group(
		short index,
		long condition_flags,
		short (*get_desire)(long),
		short (*next)(long, behavior_state *, behavior_state *),
		bool (*activate)(long, behavior_state *, joint_state_datum *),
		void (*deactivate)(long, behavior_state *, joint_state_datum *),
		short parent,
		short (*decide)(long, short, behavior_state *, joint_state_datum *),
		short num_children,
		child_entry *children,
		short (*select_actors)(long, long, behavior_state *, ai_information_data *),
		short min,
		short max,
		long wait_ticks);

	bool (*joint_activate)(long, behavior_state *, joint_state_datum *);
	void (*joint_deactivate)(long, behavior_state *, joint_state_datum *);
	short (*joint_decide)(long, short, behavior_state *, joint_state_datum *);
	short (*select_actors)(long, long, behavior_state *, ai_information_data *);
	short min_participants;
	short max_participants;
	long wait_ticks;
};

struct joint_state_iterator
{
	c_data_iterator<joint_state_datum> iterator;
	long index;
};

struct joint_invitation_iterator
{
	long actor_index;
	short invitation_index;
	short behavior_index;
};

/* ---------- prototypes/JOINT_BEHAVIOR.CPP */

bool joint_state_update(long actor_index, behavior_state *data, joint_state_datum *jstate);
long joint_behavior_activate_helper(long actor_index, behavior_state *data);
bool joint_primitive_behavior_activate(long actor_index, behavior_state *data);
void joint_primitive_behavior_deactivate(long actor_index, behavior_state *data);
bool joint_primitive_behavior_perform(long actor_index, behavior_state *data);
void joint_primitive_behavior_update(long actor_index, behavior_state *data);
void joint_primitive_behavior_control(long actor_index, behavior_state *data);
bool joint_mutex_group_activate(long actor_index, behavior_state *data);
void joint_mutex_group_deactivate(long actor_index, behavior_state *data);
short joint_mutex_group_decide(long actor_index, short layer, behavior_state *new_data);
bool clump_allow_group_behavior(long clump_index, short behavior_index);
short find_invitation_index(long actor_index, long jindex);
short find_empty_invitation_index(long actor_index, short priority);
bool invite_actor(long actor_index, long invited_actor_index, long jindex, short priority, real grade);
void joint_submit_invitation(long actor_index, invitation_data *invitation);
void joint_submit_invitation_all(long inviting_actor_index, invitation_data *invitation);
long joint_new(long actor_index, behavior_state *data);
bool joint_accept(long actor_index, short invitation_index, behavior_state *data);
void joint_withdraw(long actor_index, behavior_state *data);
void choose_participants(joint_state_datum *jstate, short min, short max);
invitation_data *actor_get_invitation(long actor_index, short invitation_index);
bool actor_invited(long actor_index, short behavior_index);
void joint_state_iterator_new(joint_state_iterator *iterator);
joint_state_datum *joint_state_iterator_next(joint_state_iterator *iterator);
void joint_invitation_iterator_new(long actor_index, short behavior_index, joint_invitation_iterator *iterator);
invitation_data *joint_invitation_iterator_next(joint_invitation_iterator *iterator);

/* ---------- globals */

extern s_data_array *joint_data;

#endif // __JOINT_BEHAVIOR_H__
