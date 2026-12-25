#ifndef __HUD_DEFINITIONS_H__
#define __HUD_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define HUD_GLOBALS_DEFINITION_TAG 'hudg'

enum
{
	_hud_top_left = 0,
	_hud_top_right,
	_hud_bottom_left,
	_hud_bottom_right,
	_hud_center,
	NUMBER_OF_HUD_ANCHORS,
};

enum
{
	_waypoint_on_screen = 0,
	_waypoint_off_screen,
	_waypoint_occluded,
	NUMBER_OF_WAYPOINT_TYPES,
};

enum
{
	_hud_flash_reverse_colors_bit = 0,
	NUMBER_OF_HUD_FLASH_FLAGS,
};

/* ---------- types */

struct hud_waypoint_arrow
{
	char name[32];
	long unused0[2];
	pixel32 color;
	real opacity;
	real fade;
	short sequence_indices[NUMBER_OF_WAYPOINT_TYPES];
	short pad;
	long unused1[4];
	unsigned long flags;
	long unused2[6];
};

struct hud_absolute_placement_definition
{
	short corner;
	short pad;
	long unused[8];
};

struct hud_placement_definition
{
	point2d offset;
	real_vector2d scale;
	short multiplayer_scaling_flags;
	short pad;
	long unused0[5];
};

struct icon_hud_element_definition
{
	short sequence_index;
	short width_offset;
	point2d offset;
	pixel32 color;
	char frame_rate;
	byte flags;
	short text_index;
};

struct hud_color_definition
{
	pixel32 color;
	pixel32 flash_color;
	real flash_period;
	real flash_delay;
	short number_of_flashes;
	word flash_flags;
	real flash_length;
	pixel32 disabled_color;
	union
	{
		long unused;
		struct
		{
			short up_ticks;
			short fade_ticks;
		} objective;
	} custom;
};

struct hud_messaging_parameters_definition
{
	hud_absolute_placement_definition absolute_placement;
	hud_placement_definition placement;
	tag_reference single_player_font;
	tag_reference multi_player_font;
	real up_time;
	real fade_time;
	real_argb_color state_color;
	real_argb_color text_color;
	real spacing;
	tag_reference hud_item_messages;
	tag_reference messaging_icons;
	tag_reference alternate_icon_text;
	tag_block button_icons; /* icon_hud_element_definition */
	hud_color_definition color;
	tag_reference hud_messages;
	hud_color_definition objective_color;
};

struct hud_waypoint_definition
{
	real top_offset;
	real bottom_offset;
	real left_offset;
	real right_offset;
	long unused0[8];
	tag_reference arrow_bitmap;
	tag_block arrows; /* hud_waypoint_arrow */
	long unused1[20];
};

struct hud_defaults_definition
{
	tag_reference default_weapon_hud;
	real motion_sensor_range;
	real motion_sensor_velocity_sensitivity;
	real motion_sensor_scale;
	rectangle2d default_title_bounds;
	long unused[11];
};

struct hud_damage_indicators_definition
{
	short top_offset;
	short bottom_offset;
	short left_offset;
	short right_offset;
	long unused[8];
	tag_reference indicator_bitmap;
	short sequence_index;
	short multiplayer_sequence_index;
	pixel32 color;
	long unused2[4];
};

struct hud_timer_definition
{
	hud_color_definition color;
	hud_color_definition time_up_color;
	long unused[10];
};

struct hud_globals_definition
{
	hud_messaging_parameters_definition messaging;
	hud_waypoint_definition waypoint;
	byte unknown17C[0x10C];
	hud_defaults_definition defaults;
	hud_damage_indicators_definition damage_indicators;
	hud_timer_definition timer_definition;
	tag_reference carnage_report_bitmap;
	short loading_begin_index;
	short loading_end_index;
	short checkpoint_begin_index;
	short checkpoint_end_index;
	tag_reference checkpoint_sound;
	long unused2[24];
	tag_reference hud_strings;
	tag_block dashlights; /* s_hud_dashlight_definition */
	tag_block waypoint_arrows; /* s_hud_waypoint_arrow_definition */
	tag_block waypoints; /* s_hud_waypoint_definition */
	tag_block sounds; /* sound_hud_element_definition */
	tag_block player_training_data; /* s_player_training_entry_data */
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

/* ---------- globals */

extern char const *global_hud_anchor_names[NUMBER_OF_HUD_ANCHORS];

#endif // __HUD_DEFINITIONS_H__
