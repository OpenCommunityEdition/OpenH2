#ifndef __USER_INTERFACE_WIDGET_GROUP_H__
#define __USER_INTERFACE_WIDGET_GROUP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_screen_widget_definition_flags
{
	_screen_widget_definition_quarter_screen_dialog_bit = 0,
	_screen_widget_definition_multiple_panes_are_for_list_flavor_items_bit,
	_screen_widget_definition_no_header_text_bit,
	_screen_widget_definition_half_screen_dialog_bit,
	_screen_widget_definition_large_dialog_bit,
	_screen_widget_definition_disable_overlay_effect_bit,
	k_number_of_screen_widget_definition_flags
};

/* ---------- forward declarations */

struct s_user_interface_shared_globals;

/* ---------- types */

struct s_screen_local_string_reference
{
	string_id id;
};

struct s_screen_local_string_list
{
	long section_name;

	/* s_screen_local_string_reference */
	tag_block strings;
};

struct s_user_interface_screen_widget_definition
{
	unsigned long flags;
	short screen_id;
	short button_key_type;
	real_argb_color text_color;
	tag_reference string_list;

	/* s_window_pane_reference */
	tag_block panes;

	short shape_group_index;
	short pad2A;
	string_id header_string_id;

	/* s_screen_local_string_list */
	tag_block local_strings;

	/* tag_reference */
	tag_block local_bitmaps;

	real_rgb_color source_color;
	real_rgb_color destination_color;
	real accumulate_zoom_scale_x;
	real accumulate_zoom_scale_y;
	real refraction_scale_x;
	real refraction_scale_y;
	tag_reference mouse_cursor_definition;
};

struct s_single_animation_reference
{
	long flags;
	long period_milliseconds;

	/* s_animation_keyframe_reference */
	tag_block keyframes;
};

struct s_list_item_skin_definition
{
	unsigned long flags;
	tag_reference arrows_bitmap;
	point2d up_arrow_offset;
	point2d down_arrow_offset;

	/* s_single_animation_reference */
	tag_block item_animations;

	/* s_text_block_reference */
	tag_block text_blocks;

	/* s_bitmap_block_reference */
	tag_block bitmap_blocks;

	/* s_hud_block_reference */
	tag_block hud_blocks;

	/* s_player_block_reference */
	tag_block player_blocks;
};

struct s_user_interface_tag_globals
{
	tag_reference shared_globals;

	/* tag_reference */
	tag_block screen_widgets;

	tag_reference multiplayer_variant_settings_interface;
	tag_reference multiplayer_hopper_strings;
};

/* ---------- prototypes */

long user_interface_widget_definition_load(char const *name);
long user_interface_widget_definition_loaded(char const *name);
s_user_interface_tag_globals const *user_interface_globals_definition_get(long index);
s_user_interface_shared_globals const *user_interface_shared_globals_definition_get(long index);
s_user_interface_screen_widget_definition const *user_interface_widget_definition_get(long index);
s_list_item_skin_definition const *user_interface_list_skin_definition_get(long index);

#endif // __USER_INTERFACE_WIDGET_GROUP_H__
