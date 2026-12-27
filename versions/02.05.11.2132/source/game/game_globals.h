#ifndef __GAME_GLOBALS_H__
#define __GAME_GLOBALS_H__
#pragma once

/* ---------- headers */

#include "game/campaign.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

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

enum
{
	_material_type_dirt = 0,
	_material_type_sand,
	_material_type_stone,
	_material_type_snow,
	_material_type_wood,
	_material_type_metal_hollow,
	_material_type_metal_thin,
	_material_type_metal_thick,
	_material_type_rubber,
	_material_type_glass,
	_material_type_force_field,
	_material_type_grunt,
	_material_type_hunter_armor,
	_material_type_hunter_skin,
	_material_type_elite,
	_material_type_jackal,
	_material_type_jackal_energy_shield,
	_material_type_engineer_skin,
	_material_type_engineer_force_field,
	_material_type_flood_combat_form,
	_material_type_flood_carrier_form,
	_material_type_cyborg_armor,
	_material_type_cyborg_energy_shield,
	_material_type_human_armor,
	_material_type_human_skin,
	_material_type_sentinel,
	_material_type_monitor,
	_material_type_plastic,
	_material_type_water,
	_material_type_leaves,
	_material_type_elite_energy_shield,
	_material_type_ice,
	_material_type_hunter_shield,
	NUMBER_OF_MATERIAL_TYPES
};

/* For game_engine_play_multiplayer_sound. */
enum
{
	_multiplayer_sound_oddball_spawn = 0,
	_multiplayer_sound_game_over,
	_multiplayer_sound_60_seconds,
	_multiplayer_sound_30_seconds,
	_multiplayer_sound_red_60_seconds,
	_multiplayer_sound_red_30_seconds,
	_multiplayer_sound_blue_60_seconds,
	_multiplayer_sound_blue_30_seconds,
	_multiplayer_sound_ctf_blue_took_flag,
	_multiplayer_sound_ctf_blue_returned_flag,
	_multiplayer_sound_ctf_blue_captured_flag,
	_multiplayer_sound_ctf_red_took_flag,
	_multiplayer_sound_ctf_red_returned_flag,
	_multiplayer_sound_ctf_red_captured_flag,
	_multiplayer_sound_double_kill,
	_multiplayer_sound_triple_kill,
	_multiplayer_sound_killtacular_kill,
	_multiplayer_sound_running_riot,
	_multiplayer_sound_killing_spree,
	_multiplayer_sound_oddball,
	_multiplayer_sound_race,
	_multiplayer_sound_slayer,
	_multiplayer_sound_ctf,
	_multiplayer_sound_warthog,
	_multiplayer_sound_ghost,
	_multiplayer_sound_scorpion,
	_multiplayer_sound_countdown_timer,
	_multiplayer_sound_teleporter_activate,
	_multiplayer_sound_flag_failure,
	_multiplayer_sound_countdown_for_respawn,
	_multiplayer_sound_hill_move,
	_multiplayer_sound_respawn,
	_multiplayer_sound_team_king,
	_multiplayer_sound_team_oddball,
	_multiplayer_sound_team_race,
	_multiplayer_sound_team_slayer,
	_multiplayer_sound_king,
	_multiplayer_sound_blue_team_ctf,
	_multiplayer_sound_red_team_ctf,
	_multiplayer_sound_hill_contested,
	_multiplayer_sound_hill_controlled,
	_multiplayer_sound_hill_occupied,
	_multiplayer_sound_countdown_timer_end,
	NUMBER_OF_MULTIPLAYER_SOUNDS
};

/* s_game_globals_multiplayer_information.vehicles */
enum
{
	_multiplayer_vehicle_warthog = 0,
	_multiplayer_vehicle_ghost,
	_multiplayer_vehicle_scorpion,
	NUMBER_OF_MULTIPLAYER_VEHICLES
};

/* ---------- types */

struct s_game_globals_tag_reference
{
	tag_reference reference;
};

struct breakable_surface
{
	real maximum_vitality;
	long unused1[2];
	unsigned long flags;
	tag_reference effect;
	tag_reference sound;
	long unused2[6];
	tag_block particle_effects;
};

struct material_definition
{
	unsigned long flags;
	string_id material_name;                      /* in the list of the new materials */
	long modifiers_unused[23];
	unsigned long biped_flags;
	real biped_maximum_acceleration;
	real biped_slip_angle;
	real biped_slow_angle;
	long biped_unused[8];
	real physics_ground_friction_scale;
	real physics_ground_friction_normal_k1_scale;
	real physics_ground_friction_normal_k0_scale;
	real physics_ground_depth_scale;
	real physics_ground_damp_fraction_scale;
	real physics_unused[19];
	long unused[120];
	breakable_surface breakable_surface;
	long unused2[15];
	tag_reference melee_hit_sound;
};

struct s_game_globals_grenade
{
	short maximum_count;
	short mp_spawn_default;
	tag_reference throwing_effect;
	tag_reference hud_interface;
	tag_reference item;
	tag_reference projectile;
};

struct s_game_globals_camera
{
	tag_reference default_unit_camera_track;
};

struct s_game_globals_player_control
{
	real magnetism_friction;
	real magnetism_adhesion;
	real magnetism_inconsequential_target_scale;
	real magnetism_unused[5];
	real sprint_speed_bonus;
	real sprint_delay;
	real sprint_time;
	real sprint_turning_loss;
	real sprint_decay_rate;
	long sprint_airborne_ticks;
	real sprint_minimum_velocity;
	real sprint_unused2;
	real look_acceleration_time;
	real look_acceleration_scale;
	real look_pegging_threshold;
	real look_default_pitch_rate;
	real look_default_yaw_rate;
	real look_autolevel_scale;
	real look_unused[5];
	short minimum_weapon_swap_ticks;
	short minimum_autolevel_enabled_ticks;
	real minimum_vehicle_flipping_angle;
	tag_block look_function;
};

struct s_game_globals_rasterizer_data
{
	tag_reference distance_attenuation;
	tag_reference vector_normalization;
	tag_reference atmospheric_fog_density;
	tag_reference planar_fog_density;
	tag_reference linear_corner_fade;
	tag_reference active_camouflage_distortion;
	tag_reference glow;
	long unused1[15];
	tag_reference default_textures[3];
	tag_reference test[4];
	tag_reference screen_effect_video_scanline_map;
	tag_reference screen_effect_video_noise_map;
	long unused2[13];
	word active_camouflage_flags;
	word pad;
	real active_camouflage_refraction_amount;
	real active_camouflage_distance_falloff;
	real_rgb_color active_camouflage_tint_color;
	real active_camouflage_hyper_stealth_refraction_amount;
	real active_camouflage_hyper_stealth_distance_falloff;
	real_rgb_color active_camouflage_hyper_stealth_tint_color;
	tag_reference distance_attenuation_2d_for_the_pc;
};

struct s_game_globals_player_information
{
	tag_reference player_unit;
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
	real multiplayer_only_speed_muliplier;
	long movement_unused[3];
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
	long unused_first_person_unused[4];
	tag_reference coop_respawn_effect;
	long unused2[11];
};

struct s_game_globals_first_person_interface
{
	tag_reference hands;
	tag_reference hud_base;
	tag_reference hud_shield_meter;
	point2d hud_shield_meter_origin;
	tag_reference hud_body_meter;
	point2d hud_body_meter_origin;
	tag_reference night_vision_off_on_effect;
	tag_reference night_vision_on_off_effect;
	unsigned long unused[22];
};

struct s_game_globals_multiplayer_information
{
	tag_reference flag;
	tag_reference player_unit;
	tag_block vehicles;
	tag_reference hill_shader;
	tag_reference flag_shader;
	tag_reference ball;
	tag_block sounds;
	long unused[14];
};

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

struct s_game_globals_difficulty_information
{
	real game_difficulty_values[NUMBER_OF_GAME_DIFFICULTY_VALUES][k_campaign_difficulty_levels_count];
	unsigned long unused[21];
};

struct s_ai_globals_definition
{
	real danger_broadly_facing;
	byte unknown04[0x4];
	real danger_shooting_near;
	byte unknown0C[0x4];
	real danger_shooting_at;
	byte unknown14[0x4];
	real danger_extremely_close;
	byte unknown1C[0x4];
	real danger_shield_damage;
	byte unknown24[0x4];
	real danger_body_damage;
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

struct s_game_globals
{
	unsigned long flags;
	long unused0[52];
	tag_block ai_globals;                         /* s_ai_globals_definition */
	tag_block damage_table;                       /* s_damage_globals_definition */
	long unused1[3];
	tag_block sounds;                             /* s_game_globals_tag_reference */
	tag_block camera;                             /* s_game_globals_camera */
	tag_block player_control;                     /* s_game_globals_player_control */
	tag_block difficulty_information;             /* s_game_globals_difficulty_information */
	tag_block grenades;                           /* s_game_globals_grenade */
	tag_block rasterizer_data;                    /* s_game_globals_rasterizer_data */
	tag_block interface_tag_references;           /* s_game_globals_interface_tag_references */
	tag_block weapon_list;                        /* s_game_globals_tag_reference */
	tag_block cheat_powerups;                     /* s_game_globals_tag_reference */
	tag_block multiplayer_information;            /* s_game_globals_multiplayer_information */
	tag_block player_information;                 /* s_game_globals_player_information */
	tag_block first_person_interface;             /* s_game_globals_first_person_interface */
	tag_block falling_damage;                     /* s_game_globals_falling_damage */
	tag_block old_materials;                      /* material_definition */
	tag_block materials;                          /* s_global_material_definition */
};

/* ---------- prototypes */

real game_difficulty_get_value(short value_type);
real game_difficulty_get_team_value(short value_type, short team_index);

char const *material_get_name(short material_type);

/* ---------- globals */

extern char const *global_material_type_strings[NUMBER_OF_MATERIAL_TYPES];

#ifdef TAG_BUILD
struct enum_definition;

void game_globals_discard_unused_resources(long scenario_type, s_game_globals *game_globals);

extern enum_definition global_material_type_enum;
#endif

#endif // __GAME_GLOBALS_H__
