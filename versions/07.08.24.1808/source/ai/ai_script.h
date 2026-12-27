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

/* a starting location that no scenario has: the ai of an object without an actor */
#define AI_INDEX_NONE_ACTOR 0xC3E703E7

/* ---------- forward declarations */

struct actor_datum;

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

/* ---------- prototypes */

void ai_script_initialize(void);
void ai_script_dispose(void);
void ai_script_initialize_for_new_map(void);
void ai_script_dispose_from_old_map(void);
bool ai_index_from_string(scenario *scenario, char const *ai_string, long *ai_index_reference);
long ai_index_get_actor(long ai_index);
void ai_index_actor_iterator_new(long ai_index, ai_index_actor_iterator *iterator);
actor_datum *ai_index_actor_iterator_next(ai_index_actor_iterator *iterator);
long object_list_from_ai_reference(long ai_index);
long object_get_ai(long object_index);
void ai_scripting_attach_unit(long unit_index, long ai_index);
void ai_scripting_attach_units(long object_list_index, long ai_index);
void ai_scripting_detach_unit(long unit_index);
void ai_scripting_detach_units(long object_list_index);
void ai_scripting_cannot_die(long ai_index, bool cannot_die);
#ifndef TAG_BUILD
void ai_scripting_overcomes_oversteer(long ai_index, bool overcomes_oversteer);
#endif
bool ai_scripting_vitality_pinned(long ai_index);
void ai_scripting_place(long ai_index);
void ai_scripting_place2(long ai_index, short count);
void ai_scripting_place_in_vehicle(long ai_index, long parent_ai_index);
long ai_scripting_get_unit(long ai_index);
long ai_scripting_get_object(long ai_index);
void ai_scripting_kill(long ai_index);
void ai_scripting_kill_silent(long ai_index);
void ai_scripting_erase(long ai_index);
void ai_scripting_disposable(long ai_index, bool disposable);
void ai_scripting_erase_all(void);
void ai_scripting_deselect(void);
void ai_scripting_select_squad(long ai_index);
void ai_scripting_set_deaf(long ai_index, bool deaf);
void ai_scripting_set_blind(long ai_index, bool blind);
void ai_magically_see(long ai_index, long target_ai_index);
void ai_magically_see_object(long ai_index, long object_index);
void ai_scripting_set_active_camo(long ai_index, bool camo);
void ai_scripting_suppress_combat(long ai_index, bool suppress);
long ai_scripting_swarm_count(long ai_index);
long ai_scripting_nonswarm_count(long ai_index);
long ai_scripting_living_count(long ai_index);
real ai_scripting_living_fraction(long ai_index);
real ai_scripting_strength(long ai_index);
bool ai_scripting_is_attacking(long ai_index);
short ai_fighting_count(long ai_index);
void ai_scripting_migrate(long source_index, long target_index);
void ai_scripting_allegiance(short team1_index, short team2_index);
void ai_scripting_allegiance_remove(short team1_index, short team2_index);
bool ai_scripting_allegiance_broken(short team1_index, short team2_index);
short ai_enter_squad_vehicles(long ai_index);
void ai_vehicle_enter(long ai_index, long unit_index, long hs_unit_seat_designator);
void ai_vehicle_enter2(long ai_index, long unit_index);
void ai_vehicle_enter_immediate(long ai_index, long vehicle_index, long hs_unit_seat_designator);
void ai_vehicle_enter_immediate2(long ai_index, long vehicle_index);
void ai_scripting_exit_vehicle(long ai_index, long hs_unit_seat_designator);
void ai_scripting_exit_vehicle2(long ai_index);
void ai_scripting_braindead(long ai_index, bool braindead);
void ai_scripting_braindead_by_unit(long object_list_index, bool braindead);
void ai_scripting_ignore(long object_list_index, bool ignore);
void ai_scripting_prefer_target(long object_list_index, bool prefer);
void ai_scripting_teleport_to_starting_location_if_outside_bsp(long ai_index);
void ai_scripting_renew(long ai_index);
void ai_scripting_force_active(long ai_index, bool active);
void ai_scripting_force_active_by_unit(long unit_index, bool active);
void ai_scripting_reconnect(void);
void ai_scripting_playfight(long ai_index, bool playfight);
void ai_scripting_berserk(long ai_index, bool berserk);
void ai_scripting_set_team(long ai_index, short team_index);
void ai_scripting_allow_dormant(long ai_index, bool allow_dormant);
void ai_scripting_set_orders(long ai_index, short order_index);
bool ai_scripting_trigger_test(char const *trigger_name, long ai_index);
short ai_spawn_count(long ai_index);
void ai_scripting_verify_tags(void);
bool ai_vehicle_overturned(long vehicle_index);
void ai_vehicle_flip(long vehicle_index);
long ai_vehicle_get(long ai_index);
long ai_vehicle_get_from_starting_location(long ai_index);
bool ai_vehicle_reserve_seat(long vehicle_index, string_id hs_unit_seat_designator, bool reserve);
bool ai_vehicle_reserve(long vehicle_index, bool reserve);
short ai_scripting_combat_status(long ai_index);
real ai_scripting_play_sound_internal(long actor_index, long cs_index, long sound_definition_index, string_id sound_effect_id, real blocking_fraction, real scale);
short ai_play_line(long ai_index, string_id line_name);
short ai_play_line_at_player(long ai_index, string_id line_name);
short ai_play_line_on_object(long object_index, string_id line_name);
bool ai_scripting_wall_lean(long ai_index);
bool ai_scripting_pathfinding_generate_all(void);
bool flock_start(string_id flock_name);
bool flock_stop(string_id flock_name);
bool ai_scripting_flock_create(string_id flock_name);
bool ai_scripting_flock_delete(string_id flock_name);
void ai_queue_cs(long ai_index, short script_index);
void ai_stack_cs(long ai_index, short script_index);
void ai_attach_cs(long ai_index, short script_index);
bool ai_attach_joint_cs2(short script_index, long ai_index_0, long ai_index_1);
bool ai_attach_joint_cs3(short script_index, long ai_index_0, long ai_index_1, long ai_index_2);
bool ai_scene_start1(string_id scene_name, long cs_index, long ai_index0);
bool ai_scene_start2(string_id scene_name, long cs_index, long ai_index0, long ai_index1);
bool ai_scene_start3(string_id scene_name, long cs_index, long ai_index0, long ai_index1, long ai_index2);
void ai_scripting_render_paths_all(void);
bool ai_index_player_nearby(long ai_index, real radius);
bool cs_command_script_running(long ai_index, long script_index);
bool cs_command_script_queued(long ai_index, long script_index);
short cs_number_queued(long ai_index);
void cs_transfer_replace(long ai_index);
void cs_transfer_stack(long ai_index);
void cs_transfer_queue(long ai_index);
void cs_switch_by_index(short switch_index);
void cs_switch(string_id switch_name);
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
void cs_start_to(long point_ref);
void cs_go_to_nearest(long point_set_ref);
bool cs_moving(void);
void cs_approach(long object_index, real distance, real max_distance, real follow_distance);
void cs_start_approach(long object_index, real distance, real max_distance, real follow_distance);
void cs_approach_player(real distance, real max_distance, real follow_distance);
void cs_start_approach_player(real distance, real max_distance, real follow_distance);
void cs_approach_stop(void);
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
void cs_shoot_at_point(bool shoot, long point_ref);
void cs_pause(real time);
void cs_grenade(long point, short mod);
void cs_jump(real angle, real velocity);
void cs_jump_to_point(real hor_vel, real vert_vel);
void cs_vocalize(short type);
void cs_play_sound(long sound_definition_index);
void cs_play_sound2(long sound_definition_index, real blocking_fraction);
void cs_play_sound3(long sound_definition_index, real blocking_fraction, real scale);
void cs_stop_sound(long sound_definition_index);
void cs_play_line(string_id line_name);
void cs_start_custom_animation(long animation_graph_index, string_id animation_name_id, real blocking_fraction, bool interpolate);
void cs_stop_custom_animation(void);
void cs_die(short type);
void cs_teleport(long point1, long point2);
void cs_animate(long animation_graph_index, short animation_index);
void cs_movement_mode(short mode);
void cs_crouch(bool crouch);
void cs_crouch2(bool crouch, real interval);
void cs_set_pathfinding_radius(real radius);
void cs_go_to_vehicle(long vehicle_index);
void cs_set_behavior(short behavior);
void cs_formation(short formation_type, long ai_index, long point_ref, long point_ref_destination);
void cs_deploy_turret(long point_ref);
void cs_ignore_obstacles(bool ignore);
void cs_turn_sharpness(bool valid, real sharpness);
void cs_vehicle_speed(real speed);
void cs_vehicle_speed_instantaneous(real speed);
void cs_boost(bool boost);
void cs_abort_on_alert(bool abort);
void cs_abort_on_damage(bool abort);
void cs_abort_on_combat_status(short combat_status);
void cs_enable_targeting(bool enable);
void cs_enable_looking(bool enable);
void cs_enable_moving(bool enable);
void cs_enable_dialogue(bool enable);
void cs_suppress_dialogue_global(bool suppress);
void cs_set_style(long style_index);
void cs_force_combat_status(short combat_status);
void cs_enable_pathfinding_failsafe(bool enable);

/* ---------- globals */

extern ai_script_context global_script_context;

#endif // __AI_SCRIPT_H__
