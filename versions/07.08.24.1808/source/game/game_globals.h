#ifndef __GAME_GLOBALS_H__
#define __GAME_GLOBALS_H__
#pragma once

/* ---------- headers */

#include "text/text_group.h"
#include "tag_files/tag_groups.h"
#include "math/real_math.h"
#include <stddef.h>

/* ---------- constants */

/* For game_difficulty_get_value. */
enum
{
	_game_difficulty_enemy_damage_scale = 0,
	_game_difficulty_enemy_vitality_scale,
	_game_difficulty_enemy_shield_scale,
	_game_difficulty_enemy_recharge_scale,
	_game_difficulty_friend_damage_scale,
	_game_difficulty_friend_vitality_scale,
	_game_difficulty_friend_shield_scale,
	_game_difficulty_friend_recharge_scale,
	_game_difficulty_infection_form_toughness,
	_game_difficulty_health_unused6,
	_game_difficulty_rate_of_fire_scale,
	_game_difficulty_fire_projectile_error_scale,
	_game_difficulty_burst_error_scale,
	_game_difficulty_new_target_delay_scale,
	_game_difficulty_burst_separation_delay_scale,
	_game_difficulty_target_tracking_bonus,
	_game_difficulty_target_leading_bonus,
	_game_difficulty_overcharge_chance_scale,
	_game_difficulty_special_fire_delay_scale,
	_game_difficulty_projectile_guidance_vs_player_scale,
	_game_difficulty_melee_delay_bonus,
	_game_difficulty_melee_delay_scale,
	_game_difficulty_fire_unused6,
	_game_difficulty_grenade_chance_scale,
	_game_difficulty_grenade_timer_scale,
	_game_difficulty_grenade_unused1,
	_game_difficulty_grenade_unused2,
	_game_difficulty_grenade_unused3,
	_game_difficulty_major_normal_placement,
	_game_difficulty_major_few_placement,
	_game_difficulty_major_many_placement,
	_game_difficulty_player_vehicle_ram_chance,
	_game_difficulty_unused2,
	_game_difficulty_unused3,
	_game_difficulty_unused4,
	NUMBER_OF_GAME_DIFFICULTY_VALUES
};

/* ---------- macros */

#define game_globals_get_camera(globals) TAG_BLOCK_GET_ELEMENT(&(globals)->camera, 0, s_game_globals_camera)
#define game_globals_get_player_control(globals) TAG_BLOCK_GET_ELEMENT(&(globals)->player_control, 0, s_game_globals_player_control)

/* ---------- types */

struct s_game_globals_rasterizer_data
{
	tag_reference light_falloff;
	tag_reference vector_normalization;
	tag_reference gradients;
	tag_reference loading_screen;
	tag_reference loading_screen_sweep;
	tag_reference loading_screen_spinner;
	tag_reference glow;
	tag_reference loading_screen_logos;
	tag_reference loading_screen_ticker;
	long unused1[4];
	tag_block global_vertex_shaders;
	tag_reference default_textures[3];
	tag_reference unused_references[6];
	long unused2[9];
	tag_reference default_shader;
#ifdef TAG_BUILD
	word active_camouflage_flags;
	word pad;
	real active_camouflage_refraction_amount;
	real active_camouflage_distance_falloff;
	real active_camouflage_tint_color[3];         /* real_rgb_color */
	real active_camouflage_hyper_stealth_refraction_amount;
	real active_camouflage_hyper_stealth_distance_falloff;
	real active_camouflage_hyper_stealth_tint_color[3]; /* real_rgb_color */
	tag_reference unused_reference;
#else
	byte unknownD4[0x34];
#endif
};

struct s_game_globals_camera
{
	tag_reference default_unit_camera_track;
	real default_change_pause;
	real first_person_change_pause;
	real following_camera_change_pause;
};

struct s_game_globals_player_control
{
	real magnetism_friction;
	real magnetism_adhesion;
	real magnetism_inconsequential_target_scale;
	real magnetism_unused[3];
	real_point2d crosshair_location;
	real sprint_seconds_to_start;
	real sprint_seconds_to_full_speed;
	real sprint_decay_rate;
	real sprint_full_speed_multiplier;
	real sprint_pegged_magnitude;
	real sprint_pegged_angular_threshold;
	real sprint_unused[2];
	real look_default_pitch_rate;
	real look_default_yaw_rate;
	real look_pegging_threshold;
	real look_yaw_acceleration_time;
	real look_yaw_acceleration_scale;
	real look_pitch_acceleration_time;
	real look_pitch_acceleration_scale;
	real look_autolevel_scale;
	real look_unused[2];
	real gravity_scale;
	short control_unused;
	short minimum_autolevel_enabled_ticks;
	real minimum_vehicle_flipping_angle;
	tag_block look_function;
	real minimum_action_hold_time;
};

struct s_ai_globals_gravemind_definition
{
	real min_retreat_time;
	real ideal_retreat_time;
	real max_retreat_time;
};

struct s_ai_globals_definition
{
	real danger_broadly_facing;
	real pad0;
	real danger_shooting_near;
	real pad1;
	real danger_shooting_at;
	real pad2;
	real danger_extremely_close;
	real pad3;
	real danger_shield_damage;
	real danger_shield_extended_damage;
	real danger_body_damage;
	real danger_body_extended_damage;
	long pad4[12];
	tag_reference global_dialogue;
	string_id default_mission_dialogue_sound_effect_id;
	long pad5[5];
	real jump_speeds[6];
	real jump_down_heights[6];
	real climb_ranges[3][2];
	long pad7[6];
	real vault_ranges[2][2];
	long pad8[12];
	tag_block gravemind;                          /* s_ai_globals_gravemind_definition */
	long pad9[12];
	real scary_target_threshold;
	real scary_weapon_threshold;
	real player_scariness;
	real berserking_actor_scariness;
};

#ifdef TAG_BUILD
struct s_game_globals_collision_damage
{
	tag_reference collision_damage;
	real minimum_game_acceleration;
	real maximum_game_acceleration;
	real minimum_game_scale;
	real maximum_game_scale;
	real minimum_absolute_acceleration;
	real maximum_absolute_acceleration;
	real minimum_absolute_scale;
	real maximum_absolute_scale;
	long unused[8];
};
#endif

struct s_game_globals
{
	long unused0[43];
	e_language language;
	tag_block havok_cleanup_resources;
	tag_block collision_damage;                   /* s_game_globals_collision_damage */
	tag_block sound_globals;
	tag_block ai_globals;                         /* s_ai_globals_definition */
	tag_block damage_table;
	tag_block unused1;
	tag_block sounds;
	tag_block camera;                             /* s_game_globals_camera */
	tag_block player_control;                     /* s_game_globals_player_control */
	tag_block difficulty_information;
	tag_block grenades;                           /* s_game_globals_grenade */
	tag_block rasterizer_data;                    /* s_game_globals_rasterizer_data */
	tag_block interface_tag_references;           /* s_game_globals_interface_tag_references */
	tag_block weapon_list;
	tag_block cheat_powerups;                     /* tag_reference */
	tag_block multiplayer_information;
	tag_block player_information;                 /* s_game_globals_player_information */
	tag_block player_representation;              /* s_game_globals_player_representation, by e_player_character_type */
	tag_block falling_damage;                     /* s_game_globals_falling_damage */
#ifdef TAG_BUILD
	tag_block old_materials;                      /* material_definition */
#else
	tag_block old_materials;
#endif
	tag_block materials;
	tag_block multiplayer_ui;
	tag_block profile_colors;                     /* real_rgb_color */
	tag_reference multiplayer_globals;
	tag_block runtime_levels;
	tag_block ui_levels;
	tag_reference default_global_lighting;
	c_language_pack language_packs[k_language_count];
};

#ifdef TAG_BUILD
/* An element of the materials of old times, in the order of the old material types. */
struct material_definition
{
	string_id material_name;
	string_id general_material_name;
	real ground_friction_scale;
	real ground_friction_normal_k1_scale;
	real ground_friction_normal_k0_scale;
	real ground_depth_scale;
	real ground_damp_fraction_scale;
	tag_reference melee_hit_sound;
};
#endif

struct s_game_globals_falling_damage
{
	long falling_unused[2];
	real falling_distance_lower_bound;
	real falling_distance_upper_bound;
	tag_reference falling_damage;
	long terminal_velocity_unused[2];
	real maximum_distance;
	tag_reference maximum_distance_damage;
	tag_reference vehicle_hit_environment_damage_effect;
	tag_reference vehicle_killed_unit_damage_effect;
	tag_reference vehicle_collision_damage;
	tag_reference flaming_death_damage;
	long unused2[4];
	real runtime_maximum_falling_velocity;
	real runtime_minimum_damage_velocity;
	real runtime_maximum_damage_velocity;
};

struct s_damage_globals_definition
{
	tag_block damage_groups;
};

struct s_damage_group_definition
{
	string_id name;
	tag_block armor_modifiers;
};

struct s_armor_modifier_definition
{
	string_id name;
	real adjustment;
};

struct s_game_globals_player_information
{
	tag_reference unused_reference;
	long unused1[7];
	real walking_speed;
	real double_speed_multiplier;
	real run_forward_speed;
	real run_backward_speed;
	real run_sideways_speed;
	real run_acceleration;
	real sneak_forward_speed;
	real sneak_backward_speed;
	real sneak_sideways_speed;
	real sneak_acceleration;
	real airborne_acceleration;
	long movement_unused[4];
	real_vector3d grenade_origin;
	real grenade_unused[3];
	real stun_movement_penalty;
	real stun_turning_penalty;
	real stun_jumping_penalty;
	real minimum_stun_time;
	real maximum_stun_time;
	real stun_unused[2];
	real first_person_idle_time_lower_bound;
	real first_person_idle_time_upper_bound;
	real first_person_idle_skip_fraction;
	long first_person_unused[4];
	tag_reference coop_respawn_effect;
	long binoculars_zoom_level_count;
	real binoculars_zoom_level_min;
	real binoculars_zoom_level_max;
	tag_reference binoculars_zoom_in_sound;
	tag_reference binoculars_zoom_out_sound;
	long unused2[4];
	tag_reference active_camouflage_on_sound;
	tag_reference active_camouflage_off_sound;
	tag_reference active_camouflage_error_sound;
	tag_reference active_camouflage_ready_sound;
	tag_reference flashlight_on_sound;
	tag_reference flashlight_off_sound;
	tag_reference ice_cream_sound;
};

struct s_game_globals_grenade
{
	short maximum_count;
	word pad;
	tag_reference throwing_effect;
	long unused[4];
	tag_reference item;
	tag_reference projectile;
};

struct s_game_globals_player_representation
{
	tag_reference first_person_hands;
	tag_reference first_person_body;
	long unused[40];
	tag_reference third_person_unit;
	string_id third_person_variant;
};

struct s_game_globals_havok_cleanup_resources
{
	tag_reference object_culling_cleanup_effect;
};

/* ---------- forward declarations */

enum e_scenario_type;

/* ---------- prototypes */

e_language get_map_language(void);
real game_difficulty_get_value(short value_type);
real game_difficulty_get_team_value(short value_type, short team_index);
long game_globals_get_weapon(s_game_globals *globals, long weapon_index);
#ifdef TAG_BUILD
void game_globals_discard_unused_resources(e_scenario_type scenario_type, s_game_globals *game_globals);
#endif

#ifdef TAG_BUILD
enum e_scenario_type;

#endif

/* ---------- inline code */

/* the name is a guess */
template<typename t_type>
t_type *game_globals_get_block_element(s_game_globals *gg, long block_offset, long index)
{
	match_assert("e:\\h2v\\main\\source\\game\\game_globals.h", 755, gg);

	if (((tag_block *)((byte *)gg + block_offset))->count)
	{
		return TAG_BLOCK_GET_ELEMENT((tag_block *)((byte *)gg + block_offset), index, t_type);
	}

	return NULL;
}

#define GAME_GLOBALS_GET_BLOCK_ELEMENT(gg, block, index, type) game_globals_get_block_element<type>(gg, offsetof(s_game_globals, block), index)

#endif // __GAME_GLOBALS_H__
