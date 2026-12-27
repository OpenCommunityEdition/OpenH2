#ifndef __NEW_HUD_DEFINITIONS_H__
#define __NEW_HUD_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/function_definitions.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define NEW_HUD_DEFINITION_TAG 'nhdt'

enum
{
	k_hud_widget_input_count = 4,
#ifdef TAG_BUILD
	k_maximum_hud_bitmap_widgets_per_tag = 256,
	k_maximum_hud_text_widgets_per_tag = 256,
	k_maximum_hud_screen_effect_widgets_per_tag = 4,
	k_maximum_hud_sounds = 6
#endif
};

enum e_hud_widget_anchor
{
	_hud_widget_anchor_health_and_shield = 0,
	_hud_widget_anchor_weapon_hud,
	_hud_widget_anchor_motion_sensor,
	_hud_widget_anchor_scoreboard,
	_hud_widget_anchor_crosshair,
	_hud_widget_anchor_lock_on_target,
	k_hud_widget_anchor_count
};

/* the values of s_hud_widget_inputs_definition */
enum e_hud_widget_input
{
	_hud_widget_input_basic_zero = 0x00,
	_hud_widget_input_basic_one,
	_hud_widget_input_basic_time,
	_hud_widget_input_basic_global_hud_fade,

	_hud_widget_input_unit_shield = 0x10,
	_hud_widget_input_unit_body,
	_hud_widget_input_unit_autoaim,
	_hud_widget_input_unit_has_no_grenades,
	_hud_widget_input_unit_frag_grenade_count,
	_hud_widget_input_unit_plasma_grenade_count,
	_hud_widget_input_unit_time_on_depleted_shield,
	_hud_widget_input_unit_active_camouflage = 0x18,

	_hud_widget_input_parent_shield = 0x20,
	_hud_widget_input_parent_body,

	_hud_widget_input_weapon_clip_ammo = 0x30,
	_hud_widget_input_weapon_heat,
	_hud_widget_input_weapon_battery,
	_hud_widget_input_weapon_total_ammo,
	_hud_widget_input_weapon_barrel_spin,
	_hud_widget_input_weapon_overheated,
	_hud_widget_input_weapon_clip_ammo_fraction,
	_hud_widget_input_weapon_time_on_overheat,
	_hud_widget_input_weapon_battery_fraction,
	_hud_widget_input_weapon_locking_fraction,

	_hud_widget_input_user_score_fraction = 0x40,
	_hud_widget_input_other_user_score_fraction,
	_hud_widget_input_user_winning,
	_hud_widget_input_bomb_arming_amount
};

/* s_hud_widget_state_definition.unit_flags_yes, unit_flags_no */
enum e_hud_widget_unit_flags
{
	_hud_widget_unit_default_bit = 0,
	_hud_widget_unit_grenade_type_none_bit,
	_hud_widget_unit_grenade_type_frag_bit,
	_hud_widget_unit_grenade_type_plasma_bit,
	_hud_widget_unit_single_wielding_bit,
	_hud_widget_unit_dual_wielding_bit,
	_hud_widget_unit_unzoomed_bit,
	_hud_widget_unit_zoomed_level_1_bit,
	_hud_widget_unit_zoomed_level_2_bit,
	_hud_widget_unit_grenades_disabled_bit,
	_hud_widget_unit_binoculars_enabled_bit,
	_hud_widget_unit_motion_sensor_enabled_bit,
	_hud_widget_unit_shield_enabled_bit,
	_hud_widget_unit_elite_bit,
	k_hud_widget_unit_flags_count
};

/* s_hud_widget_state_definition.extra_flags_yes, extra_flags_no */
enum e_hud_widget_extra_flags
{
	_hud_widget_autoaim_friendly_bit = 0,
	_hud_widget_autoaim_plasma_bit,
	_hud_widget_autoaim_headshot_bit,
	_hud_widget_autoaim_vulnerable_bit,
	_hud_widget_autoaim_invincible_bit,
	k_hud_widget_extra_flags_count
};

/* s_hud_widget_state_definition.weapon_flags_yes, weapon_flags_no */
enum e_hud_widget_weapon_flags
{
	_hud_widget_weapon_primary_bit = 0,
	_hud_widget_weapon_secondary_bit,
	_hud_widget_weapon_backpack_bit,
	_hud_widget_weapon_age_below_cutoff_bit,
	_hud_widget_weapon_clip_below_cutoff_bit,
	_hud_widget_weapon_total_below_cutoff_bit,
	_hud_widget_weapon_overheated_bit,
	_hud_widget_weapon_out_of_ammo_bit,
	_hud_widget_weapon_lock_available_bit,
	_hud_widget_weapon_locking_bit,
	_hud_widget_weapon_locked_bit,
	k_hud_widget_weapon_flags_count
};

/* s_hud_widget_state_definition.game_engine_flags_yes, game_engine_flags_no */
enum e_hud_widget_game_engine_flags
{
	_hud_widget_game_engine_campaign_solo_bit = 0,
	_hud_widget_game_engine_campaign_coop_bit,
	_hud_widget_game_engine_free_for_all_bit,
	_hud_widget_game_engine_team_game_bit,
	_hud_widget_game_engine_user_leading_bit,
	_hud_widget_game_engine_user_not_leading_bit,
	_hud_widget_game_engine_timed_game_bit,
	_hud_widget_game_engine_untimed_game_bit,
	_hud_widget_game_engine_other_score_valid_bit,
	_hud_widget_game_engine_other_score_invalid_bit,
	_hud_widget_game_engine_player_arming_bomb_bit,
	_hud_widget_game_engine_player_talking_bit,
	k_hud_widget_game_engine_flags_count
};

enum e_hud_bitmap_widget_flags
{
	_hud_bitmap_widget_flip_horizontally_bit = 0,
	_hud_bitmap_widget_flip_vertically_bit,
	_hud_bitmap_widget_mirror_horizontally_bit,
	_hud_bitmap_widget_mirror_vertically_bit,
	_hud_bitmap_widget_stretch_bit,
	k_hud_bitmap_widget_flags_count
};

enum e_special_hud_type
{
	_special_hud_type_none = 0,
	_special_hud_type_scoreboard_player_emblem,
	_special_hud_type_scoreboard_other_player_emblem,
	_special_hud_type_scoreboard_player_score_meter,
	_special_hud_type_scoreboard_other_player_score_meter,
	_special_hud_type_unit_shield_meter,
	_special_hud_type_motion_sensor,
	_special_hud_type_territory_meter,
	k_special_hud_type_count
};

enum e_hud_text_widget_flags
{
	_hud_text_widget_string_is_a_number_bit = 0,
	_hud_text_widget_force_2_digit_number_bit,
	_hud_text_widget_force_3_digit_number_bit,
	_hud_text_widget_talking_player_bit,
	k_hud_text_widget_flags_count
};

enum e_hud_text_widget_justification
{
	_hud_text_widget_justification_left = 0,
	_hud_text_widget_justification_center,
	_hud_text_widget_justification_right,
	k_hud_text_widget_justification_count
};

enum e_hud_font_type
{
	_hud_font_type_default = 0,
	_hud_font_type_number,
	k_hud_font_type_count
};

enum e_hud_widget_effect_flags
{
	_hud_widget_effect_apply_scale_bit = 0,
	_hud_widget_effect_apply_theta_bit,
	_hud_widget_effect_apply_offset_bit,
	k_hud_widget_effect_flags_count
};

/* ---------- macros */

#define new_hud_definition_get(index) ((struct s_new_hud_definition *)tag_get(NEW_HUD_DEFINITION_TAG, index))

/* ---------- types */

/* e_hud_widget_input */
struct s_hud_widget_inputs_definition
{
	byte inputs[k_hud_widget_input_count];
};

/* A widget is drawn when any of its "yes" flags is set and none of its "no" flags. */
struct s_hud_widget_state_definition
{
	word unit_flags_yes;
	word extra_flags_yes;
	word weapon_flags_yes;
	word game_engine_flags_yes;
	word unit_flags_no;
	word extra_flags_no;
	word weapon_flags_no;
	word game_engine_flags_no;
	byte age_cutoff;
	byte clip_cutoff;
	byte total_cutoff;
	byte pad;
};

struct s_hud_widget_effect_function
{
	string_id input;
	string_id range_input;
	real time_period;
	c_function_definition function;
};

struct s_hud_widget_effect_definition
{
	word flags;
	word pad;
	s_hud_widget_effect_function horizontal_scale;
	s_hud_widget_effect_function vertical_scale;
	s_hud_widget_effect_function theta;
	s_hud_widget_effect_function horizontal_offset;
	s_hud_widget_effect_function vertical_offset;
};

struct s_hud_bitmap_widget_definition
{
	string_id name;
	s_hud_widget_inputs_definition inputs;
	s_hud_widget_state_definition state;
	word anchor;
	word flags;
	tag_reference bitmap;
	tag_reference shader;
	char fullscreen_sequence_index;
	char halfscreen_sequence_index;
	char quarterscreen_sequence_index;
	byte pad;
	point2d fullscreen_offset;
	point2d halfscreen_offset;
	point2d quarterscreen_offset;
	real_point2d fullscreen_registration_point;
	real_point2d halfscreen_registration_point;
	real_point2d quarterscreen_registration_point;
	tag_block effects;                              /* s_hud_widget_effect_definition */
	word special_hud_type;
	word pad2;
};

struct s_hud_text_widget_definition
{
	string_id name;
	s_hud_widget_inputs_definition inputs;
	s_hud_widget_state_definition state;
	word anchor;
	word flags;
	tag_reference shader;
	string_id string;
	word justification;
	word pad;
	char fullscreen_font;
	char halfscreen_font;
	char quarterscreen_font;
	byte pad2;
	real fullscreen_scale;
	real halfscreen_scale;
	real quarterscreen_scale;
	point2d fullscreen_offset;
	point2d halfscreen_offset;
	point2d quarterscreen_offset;
	tag_block effects;                              /* s_hud_widget_effect_definition */
};

struct s_hud_screen_effect_widget_definition
{
	string_id name;
	s_hud_widget_inputs_definition inputs;
	s_hud_widget_state_definition state;
	word anchor;
	word flags;
	tag_reference bitmap;
	tag_reference fullscreen_shader;
	tag_reference halfscreen_shader;
	tag_reference quarterscreen_shader;
	char fullscreen_sequence_index;
	char halfscreen_sequence_index;
	char quarterscreen_sequence_index;
	byte pad;
	point2d fullscreen_offset;
	point2d halfscreen_offset;
	point2d quarterscreen_offset;
};

struct s_new_hud_dashlight_data
{
	short low_clip_cutoff;
	short low_ammo_cutoff;
	real low_battery_cutoff;
};

struct s_new_hud_definition
{
	tag_reference unused;
	tag_block bitmap_widgets;                       /* s_hud_bitmap_widget_definition */
	tag_block text_widgets;                         /* s_hud_text_widget_definition */
	s_new_hud_dashlight_data dashlight_data;
	tag_block screen_effect_widgets;                /* s_hud_screen_effect_widget_definition */
};

/* e_hud_dashlight */
struct s_new_hud_dashlight_definition
{
	tag_reference bitmap;
	tag_reference shader;
	short sequence_index;
	word flags;
	tag_reference sound;
};

/* e_waypoint_arrow */
struct s_new_hud_waypoint_arrow_definition
{
	tag_reference bitmap;
	tag_reference shader;
	short sequence_index;
	word pad;
	real smallest_size;
	real smallest_distance;
	tag_reference border_bitmap;
};

/* e_waypoint_icon */
struct s_new_hud_waypoint_definition
{
	tag_reference bitmap;
	tag_reference shader;
	short onscreen_sequence_index;
	short occluded_sequence_index;
	short offscreen_sequence_index;
	word pad;
};

struct new_hud_sound_element_definition
{
	tag_reference sound;
	long type_flags;
	real scale;
	tag_reference elite_sound;
};

#ifdef TAG_BUILD
struct s_new_hud_globals_constants
{
	tag_reference primary_message_sound;
	tag_reference secondary_message_sound;
	string_id boot_griefer_string;
	string_id cannot_boot_griefer_string;
	tag_reference training_shader;
	tag_reference human_training_top_right;
	tag_reference human_training_top_center;
	tag_reference human_training_top_left;
	tag_reference human_training_middle;
	tag_reference elite_training_top_right;
	tag_reference elite_training_top_center;
	tag_reference elite_training_top_left;
	tag_reference elite_training_middle;
};

struct s_new_hud_globals
{
	tag_reference hud_strings;
	tag_block dashlights;                           /* s_new_hud_dashlight_definition */
	tag_block waypoint_arrows;                      /* s_new_hud_waypoint_arrow_definition */
	tag_block waypoints;                            /* s_new_hud_waypoint_definition */
	tag_block sounds;                               /* new_hud_sound_element_definition */
	tag_block player_training_data;                 /* s_player_training_entry_data */
	s_new_hud_globals_constants constants;
};
#endif

#ifdef TAG_BUILD
/* ---------- globals */

extern tag_reference_definition global_new_hud_definition_reference;
extern tag_struct_definition global_new_hud_globals_struct;
#endif

#endif // __NEW_HUD_DEFINITIONS_H__
