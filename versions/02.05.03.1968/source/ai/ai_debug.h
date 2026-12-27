#ifndef __AI_DEBUG_H__
#define __AI_DEBUG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving_flying_vehicle_obstacle_avoidance.h"
#include "ai/ai_communication.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "math/real_math_types.h"
#include "units/dialogue_definitions.h"

/* ---------- constants */

enum
{
	MAXIMUM_LINEOFFIRE_PILLS = 16,
	MAXIMUM_LINEOFSIGHT_POINTS = 16384,
	MAXIMUM_LINEOFSIGHT_RAYS = 8192,
	MAXIMUM_BALLISTIC_PILLS = 16,
	MAXIMUM_BALLISTIC_POINTS = 64,
	MAXIMUM_IDLE_LOOK_PROPS = 32
};

enum
{
	_grenade_vehicle = 0,
	_grenade_unit_busy,
	_grenade_being_hurt,
	_grenade_no_grenades,
	_grenade_random_failed,
	_grenade_encounter_timeout,
	_grenade_target_failed,
	_grenade_not_enough_enemies,
	_grenade_collateral_damage,
	_grenade_trajectory_failed,
	_grenade_success,
	NUMBER_OF_ACTOR_DEBUG_GRENADE_DECISIONS
};

enum
{
	_danger_avoidance_none = 0,
	_danger_avoidance_unnoticed,
	_danger_avoidance_animation_busy,
	_danger_avoidance_vehicle,
	_danger_avoidance_far_away,
	_danger_avoidance_outside_zone,
	_danger_avoidance_evasion_disallowed,
	_danger_avoidance_no_safe_direction,
	_danger_avoidance_no_desire,
	_danger_avoidance_can_avoid,
	_danger_avoidance_imminent_explosion,
	_danger_avoidance_imminent_impact,
	_danger_avoidance_no_animation,
	_danger_avoidance_attached_to_us,
	NUMBER_OF_ACTOR_DEBUG_DANGER_AVOIDANCE_DECISIONS
};

enum
{
	_dive_not_attempted = 0,
	_dive_cannot_move,
	_dive_no_animation,
	_dive_animation_failure,
	_dive_success,
	NUMBER_OF_ACTOR_DEBUG_DIVE_DECISIONS
};

enum
{
	_charge_vehicle_success = 0,
	_charge_vehicle_not_driver,
	_charge_melee_swarm_cant,
	_charge_melee_inhibited,
	_charge_melee_notarget,
	_charge_melee_no_animation,
	_charge_melee_cannot_move,
	_charge_melee_success,
	_charge_stalking_success,
	_charge_close_success,
	NUMBER_OF_ACTOR_DEBUG_CHARGE_DECISIONS
};

enum
{
	_active_cover_wrong_action = 0,
	_active_cover_visible_target,
	_active_cover_repeat_timer,
	_active_cover_visible_timer,
	_active_cover_shielded,
	_active_cover_unavailable,
	_active_cover_success,
	_active_cover_panic,
	NUMBER_OF_ACTOR_DEBUG_ACTIVE_COVER_DECISIONS
};

enum
{
	_vector_avoidance_decision_clear = 0,
	_vector_avoidance_decision_sensed,
	_vector_avoidance_decision_sign_no_danger,
	_vector_avoidance_decision_sign_too_far,
	_vector_avoidance_decision_sign_rotated,
	_vector_avoidance_decision_sharp_new_turn,
	_vector_avoidance_decision_sharp_change_direction,
	_vector_avoidance_decision_sharp_continue
};

/* ---------- macros */

#define AI_BEHAVIOR(behavior) (!game_is_networked() && ai_debug.behavior)

// Release versions have no AI debugging: its settings are constants there.
#ifdef DEBUG
#define AI_DEBUG_ENABLED(setting) (ai_debug.setting)
#else
#define AI_DEBUG_ENABLED(setting) (false)
#define ai_debug_get_path_storage(actor_index) (NULL)
#define ai_debug_actor_deleted(actor_index) ((void)0)
#define ai_debug_dispose() ((void)0)
#define ai_debug_dispose_from_old_map() ((void)0)
#define ai_debug_update() ((void)0)
#define ai_debug_lineoffire_success(success) ((void)0)
#define ai_debug_lineoffire_addpill(base, directedheight, width, hit) ((void)0)
#define ai_debug_lineoffire_new(origin, vector) ((void)0)
#define ai_debug_initialize() ((void)0)
#define ai_debug_lineofsight(p0, p0_cluster_index, p1, p1_cluster_index) ((void)0)
#define ai_debug_sound_point_set() ((void)0)
#endif

/* ---------- forward declarations */

struct actor_datum;
union real_argb_color;

/* ---------- types */

struct actor_debug_info
{
	long last_render_id;
	long last_path_refresh;
	short firing_decision;
	real shooting_rof;
	real_point3d burst_last_known_position;
	real_point3d burst_tracked_position;
	real_vector3d burst_lead_vector;
	long fire_alignment_time;
	bool fire_alignment_aligned;
	bool fire_alignment_ignored;
	real_vector3d fire_alignment_weapon_vector;
	real_vector3d fire_alignment_aim_vector;
	real fire_alignment_threshold;
	real fire_alignment_dot_product;
	long aim_last_time;
	bool aim_last_by_vector;
	real_point3d aim_last_origin;
	real_vector3d aim_last_vector;
	real_point3d aim_last_target;
	bool aim_last_rotated;
	real_vector3d aim_last_rotated_vector;
	real_vector3d aim_last_rotated_original_vector;
	bool audibility_valid;
	short audibility_result;
	real audibility_perception_distance;
	real audibility_straight_distance;
	real audibility_propagation_distance;
	real audibility_final_distance;
	bool active_cover_valid;
	short active_cover_decision;
	short active_cover_target_visible_ticks;
	real active_cover_shield_vitality;
	long vehicle_avoidance_time;
	real_point3d vehicle_avoidance_point;
	real_point3d vehicle_center;
	real vehicle_radius;
	real_point3d vehicle_intended_entry_point;
	real vehicle_intersect_t;
	bool vehicle_modified;
	real_point3d vehicle_modified_point;
	long last_melee_time;
	real_point3d melee_origin;
	real_vector3d melee_facing_vector;
	real_point3d melee_target_position;
	real_vector3d melee_vector_to_target;
	bool melee_attack;
	bool melee_point_blank;
	real_point3d melee_estimated_target_position;
	real melee_minimum_range;
	real melee_maximum_range;
	long grenade_eval_time;
	short grenade_decision;
	short grenade_encounter_timeout_ticks;
	short grenade_enemy_count;
	short grenade_required_enemy_count;
	real grenade_current_damage;
	real grenade_random_value;
	real grenade_random_chance;
	real_point3d last_grenade_attempt;
	bool grenade_attempt_valid;
	long danger_avoidance_time;
	short danger_decision;
	bool danger_abandoned_path;
	real danger_far_dist;
	real danger_far_radius;
	real danger_zone_dist;
	real danger_zone_radius;
	real danger_intersect_time;
	long dive_decision_time;
	short dive_decision;
	long charge_last_time;
	short charge_decision;
	real charge_accept_radius;
	bool charge_leaping;
	long vision_last_time;
	real vision_last_maximum_distance;
	real vision_last_perception_factor;
	short acknowledgement_player_current_state;
	short flying_error_ticks;
	bool action_selection_failed;
	bool no_firing_positions;
	char actor_decisions[300];
};

struct ai_debug_firing_position
{
	bool pursuit_position;
	bool evaluated;
	firing_position last_evaluation;
};

struct vector_avoidance_debug_info
{
	long actor_index;
	long time;
	vector_avoidance_data avoidance_data;
	short sense_ray_result[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS];
	real sense_ray_t[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS];
	real_point3d sense_ray_origin[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS];
	real_vector3d sense_ray_direction[VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS];
	short avoid_ray_result[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS][VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS];
	real avoid_ray_t[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS][VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS];
	real_point3d avoid_ray_origin[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS][VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS];
	real_vector3d avoid_ray_direction[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS][VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS];
	real avoidance_weights[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS];
	byte unknown6360[0x4];                        /* 0x6360 */
	real best_avoidance_weight;
	short best_avoidance_direction;
	real movement_direction_approximation;
	real movement_avoidance_weight_approximation;
	real avoidance_weight_difference;
	real forward_projection;
	real direction_cosangle;
	real rotation_angle;
	real maximum_obstruction;
	real turn_rotation_angle;
	real_vector3d forward;
	real_vector3d movement_direction;
	short decision;
	real_vector3d avoidance_rotation;
	real emergency_amount;
	bool sharp_turn;
	bool turn_valid;
	real turn_weight;
	real turn_speed;
	real_vector3d turn_direction;
	real turn_avoidance_weight_approximation;
};

struct ai_debug_state
{
	bool enter_debugger;
	bool select_this_actor;
	bool fix_defending_guard_firing_positions;
	bool fix_actor_variants;
	bool fast_los;
	bool evaluate_all_positions;
	bool ignore_player;
	bool invisible_player;
	bool flee_always;
	bool force_all_active;
	bool disable_wounded_sounds;
	bool blind;
	bool deaf;
	bool force_vocalizations;
	bool force_crouch;
	bool path_disable_obstacle_avoidance;
	bool path_disable_smoothing;
	bool oversteer_disable;
	char selected_zone_name[32];
	long selected_zone_index;
	char selected_squad_name[32];
	long selected_squad_index;
	long selected_actor_index;
	long selected_clump_index;
	bool pathfinding_generation_verbose;
	bool path_enable;
	bool path_start_freeze;
	bool path_end_freeze;
	bool path_flood;
	real path_maximum_radius;
	bool path_attractor;
	real path_attractor_radius;
	real path_attractor_weight;
	real path_accept_radius;
	unsigned long communication_suppress_flags[BIT_VECTOR_SIZE_IN_LONGS(NUMBER_OF_AI_COMMUNICATION_TYPES)];
	unsigned long communication_ignore_flags[BIT_VECTOR_SIZE_IN_LONGS(NUMBER_OF_AI_COMMUNICATION_TYPES)];
	unsigned long vocalization_focus_flags[BIT_VECTOR_SIZE_IN_LONGS(NUMBER_OF_VOCALIZATION_TYPES)];
	byte unknownAC[0x4];                           /* 0xAC */
	bool communication_focus_enable;
	bool communication_random_disabled;
	bool communication_timeout_disabled;
	bool communication_unit_repeat_disabled;
	bool ballistic_lineoffire_freeze;
	bool print_major_upgrade;
	bool print_pursuit_checks;
	bool print_rules;
	bool print_rule_values;
	bool print_respawn;
	bool print_evaluation_statistics;
	bool print_communication;
	bool print_communication_player;
	bool print_vocalizations;
	bool print_placement;
	bool print_speech;
	bool print_speech_timers;
	bool print_allegiance;
	bool print_lost_speech;
	bool print_migration;
	bool print_automatic_migration;
	bool print_scripting;
	bool print_surprise;
	bool print_command_lists;
	bool print_damage_modifiers;
	bool print_secondary_looking;
	bool print_oversteer;
	bool print_conversations;
	bool print_killing_sprees;
	bool print_acknowledgement;
	bool print_unfinished_paths;
	bool print_bsp_transition;
	bool print_uncovering;
	bool render;
	bool render_all_actors;
	bool render_inactive_actors;
	bool render_lineoffire_crouching;
	bool render_lineoffire;
	bool render_lineofsight;
	bool render_ballistic_lineoffire;
	bool render_encounter_activeregion;
	bool render_vision_cones;
	bool render_current_state;
	bool render_detailed_state;
	bool render_props;
	bool render_props_web;
	bool render_props_no_friends;
	bool render_props_target_weight;
	bool render_props_unreachable;
	bool render_props_unopposable;
	bool render_idle_look;
	bool render_targets;
	bool render_targets_last_visible;
	bool render_states;
	bool render_support_surfaces;
	bool render_recent_damage;
	bool render_threats;
	bool render_emotions;
	bool render_audibility;
	bool render_aiming_vectors;
	bool render_secondary_looking;
	bool render_vitality;
	bool render_active_cover_seeking;
	bool render_evaluations;
	bool render_pursuit;
	bool render_shooting;
	bool render_trigger;
	bool render_projectile_aiming;
	bool render_aiming_validity;
	bool render_speech;
	bool render_teams;
	bool render_player_ratings;
	bool render_spatial_effects;
	bool render_firing_positions;
	bool render_gun_positions;
	bool render_burst_geometry;
	bool render_vehicle_avoidance;
	bool render_vehicles_enterable;
	bool render_melee_check;
	bool render_dialogue_variants;
	bool render_grenades;
	bool render_danger_zones;
	bool render_charge_decisions;
	bool render_control;
	bool render_activation;
	bool render_paths;
	bool render_paths_selected_only;
	bool render_paths_failed;
	bool render_paths_current;
	bool render_paths_raw;
	bool render_paths_smoothed;
	bool render_paths_avoided;
	short render_paths_avoidance_segment;
	bool render_paths_avoidance_obstacles;
	bool render_paths_avoidance_search;
	bool render_paths_destination;
	bool render_paths_nodes;
	bool render_paths_nodes_all;
	bool render_paths_nodes_polygons;
	bool render_paths_nodes_costs;
	bool render_paths_nodes_closest;
	bool render_player_aiming_blocked;
	bool render_vector_avoidance;
	bool render_vector_avoidance_rays;
	bool render_vector_avoidance_sense_t;
	bool render_vector_avoidance_avoid_t;
	bool render_vector_avoidance_clear_time;
	bool render_vector_avoidance_weights;
	bool render_vector_avoidance_objects;
	bool render_vector_avoidance_intermediate;
	bool render_postcombat;
	bool render_clumps;
	bool render_clump_props;
	bool render_sectors;
	long render_sectors_max;
	long render_sectors_min;
	bool render_sector_bsps;
	bool render_sector_link_errors;
	bool render_intersection_links;
	bool render_non_walkable_sectors;
	bool render_sector_geometry_errors;
	long render_link_specific;
	bool render_links;
	bool render_behavior_stack;
	bool render_combat_status;
	bool render_decisions;
	bool debug_tracking_data;
	bool debug_perception_data;
	bool debug_combat_status;
	bool debug_prop_refresh;
	long refreshed_prop_index;
	bool render_tracked_props;
	bool render_joint_behaviors;
	bool render_command_scripts;
	bool hide_actor_errors;
	bool orders_print_entries_verbose;
	bool orders_print_entries;
	bool render_orders;
	bool render_vehicle_turns;
	bool valid_turn_info;
	bool render_action_selection_failure;
	bool render_discarded_firing_positions;
	bool inspect_avoidance_failure;
	long current_render_id;
	bool lineoffire_valid;
	bool lineoffire_success;
	real_point3d lineoffire_origin;
	real_vector3d lineoffire_vector;
	long lineoffire_numpills;
	bool lineoffire_pillhit[MAXIMUM_LINEOFFIRE_PILLS];
	real_point3d lineoffire_pillbase[MAXIMUM_LINEOFFIRE_PILLS];
	real_vector3d lineoffire_pilldirectedheight[MAXIMUM_LINEOFFIRE_PILLS];
	real lineoffire_pillwidth[MAXIMUM_LINEOFFIRE_PILLS];
	bool lineofsight_overflow;
	long lineofsight_numpoints;
	real_point3d lineofsight_points[MAXIMUM_LINEOFSIGHT_POINTS];
	short lineofsight_pointcounts[MAXIMUM_LINEOFSIGHT_POINTS];
	short lineofsight_pointclusters[MAXIMUM_LINEOFSIGHT_POINTS];
	long lineofsight_numrays;
	short lineofsight_rays[MAXIMUM_LINEOFSIGHT_RAYS][3];
	bool ballistic_valid;
	bool ballistic_success;
	real_point3d ballistic_origin;
	real_vector3d ballistic_initial_velocity;
	long ballistic_numpills;
	real_point3d ballistic_pillbase[MAXIMUM_BALLISTIC_PILLS];
	real_vector3d ballistic_pilldirectedheight[MAXIMUM_BALLISTIC_PILLS];
	real ballistic_pillwidth[MAXIMUM_BALLISTIC_PILLS];
	long ballistic_numpoints;
	real_point3d ballistic_points[MAXIMUM_BALLISTIC_POINTS];
	byte unknown4C834[0x10];                       /* 0x4C834 */
	bool path_start_valid;
	real_point3d path_start_point;
	long path_start_surface_index;
	long path_start_sector_index;
	long path_start_unit_index;
	bool path_destination_valid;
	path_destination path_destination;
	bool path_state_valid;
	path_state path_state;
	path_result path;
	path_debug_storage path_debug;
	bool firing_position_context_valid;
	firing_position_evaluation_context firing_position_context;
	ai_debug_firing_position firing_positions[MAXIMUM_FIRING_POSITIONS_PER_ZONE];
	long aiming_validity_actor_index;
	bool aiming_validity_looking_stored;
	bool aiming_validity_aiming_stored;
	real_vector3d aiming_validity_looking_stored_vector;
	real_vector3d aiming_validity_aiming_stored_vector;
	bool idle_look_valid;
	long prop_idle_actor_index;
	short prop_idle_look_count;
	long prop_idle_look_indices[MAXIMUM_IDLE_LOOK_PROPS];
	real prop_idle_look_distances[MAXIMUM_IDLE_LOOK_PROPS];
	bool speak_active;
	bool speak_list;
	bool speak_list_skip_unused;
	long speaking_unit_index;
	short speak_delay_timer;
	short vocalization_type;
	vector_avoidance_debug_info vector_avoidance;
};

/* ---------- prototypes */

void ai_debug_initialize_for_new_map(void);
void ai_debug_clear_storage(void);
path_debug_storage *ai_debug_get_last_path(long actor_index);
void ai_debug_render(void);
void ai_debug_change_selected_squad(bool search_forwards);
void ai_debug_change_selected_actor(bool search_forwards);
void ai_debug_teleport_to(char const *encounter_name);
void ai_debug_select_squad(long squad_index);
void ai_debug_select_zone(long zone_index);
void ai_debug_select_actor(long squad_index, long actor_index);
void ai_debug_drawstack_setup(real_point3d const *drawstack_base);
real_point3d *ai_debug_drawstack(void);
real_point3d *ai_debug_drawstack_offset(real height);
void ai_debug_string(char const *string, short tab_count, short const *tabs, real_argb_color const *color);
bool ai_debug_highlight_cluster(short index, real_argb_color const **highlight_color);
void ai_debug_lineofsight_reset(void);
char *ai_debug_describe_actor(long actor_index, long unit_index, bool include_squad, char *buffer, long bufsize);
long ai_debug_get_this_actor(void);
void ai_debug_vocalize(char const *speech_priority_name, char const *vocalization_type_name);
void ai_debug_speak(char const *vocalization_type_name);
void ai_debug_speak_list(char const *name);
void ai_debug_communication_suppress(long name_count, char const **names);
void ai_debug_communication_ignore(long name_count, char const **names);
void ai_debug_communication_focus(long name_count, char const **names);
void ai_debug_idle_look_clear(long actor_index);
void ai_debug_idle_look_addprop(long prop_index, real distance);
void render_command_scripts_helper(actor_datum *actor, long cs_index);
void render_command_scripts(void);
void debug_render_actor_errors(void);

#ifdef DEBUG
void ai_debug_initialize(void);
void ai_debug_dispose(void);
void ai_debug_dispose_from_old_map(void);
void ai_debug_actor_deleted(long actor_index);
path_debug_storage *ai_debug_get_path_storage(long actor_index);
void ai_debug_update(void);
void ai_debug_sound_point_set(void);
void ai_debug_lineoffire_new(real_point3d *origin, real_vector3d *vector);
void ai_debug_lineoffire_addpill(real_point3d *base, real_vector3d *directedheight, real width, bool hit);
void ai_debug_lineoffire_success(bool success);
void ai_debug_lineofsight(real_point3d const *p0, short p0_cluster_index, real_point3d const *p1, short p1_cluster_index);
#endif

/* ---------- globals */

extern ai_debug_state ai_debug;
extern actor_debug_info *actor_debug_array;
extern path_debug_storage *actor_path_debug_array;
extern real_point3d global_ai_debug_drawstack_last_position;
extern real_point3d global_ai_debug_drawstack_next_position;

#endif // __AI_DEBUG_H__
