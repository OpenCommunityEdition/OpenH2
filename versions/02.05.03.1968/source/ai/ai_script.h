#ifndef __AI_SCRIPT_H__
#define __AI_SCRIPT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/squads.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum e_ai_index_type
{
	_ai_index_squad = 0,
	_ai_index_squad_group,
	_ai_index_actor,
	_ai_index_starting_location,
	NUMBER_OF_AI_INDEX_TYPES
};

/* ---------- macros */

#define AI_INDEX_GET_TYPE(ai_index) (((unsigned long)(ai_index) & 0xC0000000) >> 30)

/* ---------- forward declarations */

struct actor_datum;
struct ai_vehicle_enterable;

/* ---------- types */

struct ai_script_context
{
	long current_actor_index;
	long current_squad_index;
};

struct ai_index_squad_iterator
{
	squad_group_squad_iterator iterator;
	long squad_group_index;
	long squad_index;
	long next_squad_index;
};

struct ai_index_actor_iterator
{
	long squad_index;
	long squad_group_index;
	long actor_index;
	bool one_time_return;
	squad_actor_iterator actor_iterator;
	squad_group_squad_iterator squad_group_iterator;
};

/* ---------- prototypes/AI_SCRIPT.CPP */

void ai_script_initialize(void);
void ai_script_dispose(void);
void ai_script_initialize_for_new_map(void);
void ai_script_dispose_from_old_map(void);
bool ai_index_from_string(scenario *scenario, char const *ai_string, long *ai_index_reference);
void ai_index_to_string(long ai_index, scenario *scenario, char *buffer, long bufsize);
long ai_index_get_actor(long ai_index);
void ai_index_squad_iterator_new(long ai_index, ai_index_squad_iterator *iterator);
squad_datum *ai_index_squad_iterator_next(ai_index_squad_iterator *iterator);
void ai_index_actor_iterator_new(long ai_index, ai_index_actor_iterator *iterator);
actor_datum *ai_index_actor_iterator_next(ai_index_actor_iterator *iterator);
long object_list_from_ai_reference(long ai_index);
void ai_scripting_attach_unit(long unit_index, long ai_index);
void ai_scripting_attach_units(long object_list_index, long ai_index);
void ai_scripting_detach_unit(long unit_index);
void ai_scripting_detach_units(long object_list_index);
void ai_scripting_place(long ai_index);
void ai_scripting_place_in_vehicle(long ai_index, long parent_ai_index);
long ai_scripting_get_unit(long ai_index);
long ai_scripting_get_object(long ai_index);
void ai_scripting_kill(long ai_index);
void ai_scripting_kill_silent(long ai_index);
void ai_scripting_erase(long ai_index);
void ai_scripting_erase_all(void);
void ai_scripting_deselect(void);
void ai_scripting_select_squad(long ai_index);
void ai_scripting_set_deaf(long ai_index, bool deaf);
void ai_scripting_set_blind(long ai_index, bool blind);
void ai_scripting_magically_see_squads(long ai_index, long target_ai_index);
void ai_scripting_magically_see_players(long ai_index);
void ai_scripting_magically_see_unit(long ai_index, long unit_index);
void ai_scripting_magically_see_units(long ai_index, long object_list_index);
void ai_magically_see_squad(long ai_index, long target_ai_index);
void ai_magically_see_object(long ai_index, long object_index);
void ai_scripting_timer_start(long ai_index);
void ai_scripting_timer_expire(long ai_index);
long ai_scripting_swarm_count(long ai_index);
long ai_scripting_nonswarm_count(long ai_index);
long ai_scripting_living_count(long ai_index);
real ai_scripting_living_fraction(long ai_index);
real ai_scripting_strength(long ai_index);
bool ai_scripting_is_attacking(long ai_index);
void ai_scripting_migrate(long source_index, long target_index);
void ai_scripting_migrate_by_unit(long object_list_index, long ai_index);
void ai_scripting_migrate_and_speak(long source_index, long target_index, char const *speech_type);
void ai_scripting_allegiance(short team1_index, short team2_index);
void ai_scripting_allegiance_remove(short team1_index, short team2_index);
bool ai_scripting_allegiance_broken(short team1_index, short team2_index);
void ai_scripting_go_to_vehicle(long ai_index, long unit_index, char const *seat_substring_name);
void ai_scripting_go_to_vehicle_override(long ai_index, long unit_index, char const *seat_substring_name);
short ai_scripting_going_to_vehicle(long unit_index);
void ai_scripting_exit_vehicle(long ai_index);
void ai_scripting_braindead(long ai_index, bool braindead);
void ai_scripting_braindead_by_unit(long object_list_index, bool braindead);
void ai_scripting_ignore(long object_list_index, bool ignore);
void ai_scripting_prefer_target(long object_list_index, bool prefer);
void ai_scripting_teleport_starting_location_if_unsupported(long ai_index);
void ai_scripting_teleport_starting_location(long ai_index);
void ai_scripting_renew(long ai_index);
void ai_scripting_force_active(long ai_index, bool active);
void ai_scripting_force_active_by_unit(long unit_index, bool active);
void ai_scripting_reconnect(void);
void ai_scripting_playfight(long ai_index, bool playfight);
ai_vehicle_enterable *ai_scripting_find_vehicle_enterable(long vehicle_index);
void ai_scripting_vehicle_enterable_distance(long unit_index, real distance);
void ai_scripting_vehicle_enterable_team(long unit_index, short team_index);
void ai_scripting_vehicle_enterable_actor_type(long unit_index, short actor_type);
void ai_scripting_vehicle_enterable_actors(long unit_index, long ai_index);
void ai_scripting_vehicle_enterable_disable(long unit_index);
void ai_scripting_look_at_object(long unit_index, long object_index);
void ai_scripting_stop_looking(long unit_index);
void ai_scripting_automatic_migration_target(long ai_index, bool enable);
bool ai_scripting_conversation(short conversation_index);
void ai_scripting_conversation_stop(short conversation_index);
void ai_scripting_conversation_advance(short conversation_index);
short ai_scripting_conversation_line(short conversation_index);
short ai_scripting_conversation_status(short conversation_index);
void ai_scripting_berserk(long ai_index, bool berserk);
void ai_scripting_set_team(long ai_index, short team_index);
void ai_scripting_allow_dormant(long ai_index, bool allow_dormant);
void ai_scripting_set_orders(long ai_index, short order_index);
bool ai_vehicle_overturned(long vehicle_index);
void ai_vehicle_flip(long vehicle_index);
long ai_vehicle_get(long ai_index);
void ai_queue_cs(long ai_index, short script_index);
void ai_stack_cs(long ai_index, short script_index);
void ai_attach_cs(long ai_index, short script_index);
bool ai_attach_joint_cs2(short script_index, long ai_index_0, long ai_index_1);
bool ai_attach_joint_cs3(short script_index, long ai_index_0, long ai_index_1, long ai_index_2);
void ai_scripting_render_paths_all(void);
void ai_scripting_load_magic(long vehicle_index, char const *seat_substring_name, long ai_index);
bool cs_command_script_running(long ai_index, long script_index);
bool cs_command_script_queued(long ai_index, long script_index);
short cs_number_queued(long ai_index);
void cs_transfer_helper(long ai_index, short mode);
void cs_transfer_replace(long ai_index);
void cs_transfer_stack(long ai_index);
void cs_transfer_queue(long ai_index);
void cs_switch(short member_index);
void cs_fly_to(long point_ref);
void cs_fly_to2(long point_ref, real tolerance);
void cs_fly_to_and_face(long point_ref, long point_ref2);
void cs_fly_to_and_face2(long point_ref, long point_ref2, real tolerance);
void cs_fly_by(long point_ref);
void cs_fly_by2(long point_ref, real tolerance);
void cs_go_to(long point_ref);
void cs_go_to2(long point_ref, real throttle_scale);
void cs_go_by(long p1, long p2);
void cs_go_by2(long p1, long p2, real throttle_scale);
void cs_go_to_and_face(long p1, long p2);
long cs_find_player_unit(long actor_index);
void cs_face(bool face, long point_ref);
void cs_face_object(bool face, long object_index);
void cs_face_player(bool face);
void cs_aim(bool aim, long point_ref);
void cs_aim_player(bool aim);
void cs_aim_object(bool aim, long object_index);
void cs_look(bool look, long point_ref);
void cs_look_player(bool look);
void cs_look_object(bool look, long object_index);
void cs_move_in_direction(real angle, real distance, real facing);
void cs_shoot_at_target(bool shoot);
void cs_shoot_at_target2(bool shoot, long object_index);
void cs_pause(real time);
void cs_grenade(long point, short mod);
void cs_jump(real angle, real velocity);
void cs_jump_to_point(real hor_vel, real vert_vel);
void cs_vocalize(short type);
void cs_play_sound(long sound_definition_index);
void cs_play_sound2(long sound_definition_index, real blocking_fraction);
void cs_play_sound3(long sound_definition_index, real blocking_fraction, real scale);
void cs_stop_sound(long sound_definition_index);
void cs_start_custom_animation(long animation_graph_index, char const *animation_name, real blocking_fraction, bool interpolate);
void cs_stop_custom_animation(void);
void cs_die(short type);
void cs_teleport(long point1, long point2);
void cs_animate(long animation_graph_index, short animation_index);
void cs_animation_mode(short mode);
void cs_crouch(bool crouch);
void cs_set_pathfinding_radius(real radius);
void cs_go_to_vehicle(long vehicle_index);
void cs_set_behavior(short behavior);
void cs_formation(short formation_type, long ai_index, long point_ref, long point_ref_destination);
void cs_ignore_obstacles(bool ignore);
void cs_turn_sharpness(bool valid, real sharpness);
void cs_vehicle_speed(real speed);
void cs_vehicle_speed_instantaneous(real speed);
void cs_abort_on_alert(bool abort);
void cs_abort_on_damage(bool abort);
void cs_enable_targeting(bool enable);
void cs_enable_looking(bool enable);
void cs_enable_moving(bool enable);
void cs_set_style(long style_index);
void cs_force_combat_status(short combat_status);
void cs_enable_pathfinding_failsafe(bool enable);

/* ---------- globals */

extern ai_script_context global_script_context;

#endif // __AI_SCRIPT_H__
