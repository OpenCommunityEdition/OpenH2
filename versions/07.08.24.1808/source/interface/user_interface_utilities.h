#ifndef __USER_INTERFACE_UTILITIES_H__
#define __USER_INTERFACE_UTILITIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#include "text/font_group.h"

/* ---------- constants */

enum e_default_error_button
{
	_default_error_button_none = 0,
	_default_error_button_ok,
	_default_error_button_cancel,
	k_default_error_button_count
};

enum e_error_display_data_reason
{
	_error_display_data_reason_ok = 0,
	_error_display_data_reason_ok_cancel
};

/* ---------- forward declarations */

enum e_player_character_type;
struct bitmap_data;
struct rasterizer_dynamic_screen_geometry_parameters;
struct s_machine_identifier;
struct game_player_options;
union real_point2d;
union real_point3d;
union point2d;
union real_rectangle2d;
union rectangle2d;

/* ---------- types */

struct s_displayed_error
{
	e_ui_error error;
	short unknown4;
	c_enum<e_default_error_button, byte, _default_error_button_none, k_default_error_button_count> default_button;
	long string_list_index;
	string_id title;
	string_id message;
	string_id ok;
	string_id cancel;
	short screen_id;
};

/* ---------- prototypes */

void draw_bitmap(bitmap_data *bitmap, real_rectangle2d *source, real_rectangle2d *dest, unsigned long argb_tint, bool stretch_to_fit, long blend_function);
void draw_bitmap_in_rect_halo1(bitmap_data *bitmap, rectangle2d *rect, rectangle2d *bitmap_rect, rectangle2d *clip_rect, dword argb, rasterizer_dynamic_screen_geometry_parameters *multitexture_params, bool no_plasma_unused);
void frame_rectangle2d(rectangle2d const *rect, real z, real_argb_color const *color, rectangle2d const *viewport_bounds);
void user_interface_get_cursor_position(point2d *coords);
void user_interface_splitscreen_title_safe_calculate_render_offsets(rectangle2d const *viewport_bounds, short *horizontal_offset, short *vertical_offset);
real_rectangle2d *user_interface_transform_real_rectangle2d(real_rectangle2d *rect, real z, rectangle2d const *viewport_bounds);
void user_interface_build_local_machine_and_players(s_machine_identifier *local_machine_identifier, long *local_player_count, game_player_options *local_players);
bool user_interface_single_player_level_load_render_magic_in_progress(void);
void user_interface_precache_bitmaps_from_tag(long bitmap_tag_index);
void user_interface_setup_and_launch_campaign_game(void);
bool user_interface_precache_numeric_characters(e_font_id font);
bool user_interface_precache_lowercase_alphabet_characters(e_font_id font);
bool user_interface_precache_uppercase_alphabet_characters(e_font_id font);
bitmap_data *user_interface_global_bitmap_get_from_sequence(short sequence_index, short bitmap_index);
void draw_bitmap_with_animated_uvs(bitmap_data *bitmap, real_rectangle2d *source, real_rectangle2d *dest, dword argb_tint, real_point2d *uv, long blend_function);
bool user_interface_error_display_allowed(void);
void user_interface_test_error_ok(short error_code);
void user_interface_test_error_ok_cancel(short error_code);
void user_interface_test_confirmation(short error_code);
void user_interface_get_error_display_data(e_ui_error error_code, e_error_display_data_reason reason, s_displayed_error *result);
void user_interface_transform_real_point3d(real_point3d *point, rectangle2d const *viewport_bounds);
string_id user_interface_get_player_model_string(e_player_character_type type);
void user_interface_screen_point_to_widget_point(point2d *coords);
void user_interface_screen_rectangle_to_widget_rectangle(rectangle2d *rect);
void user_interface_global_string_get(string_id id, c_static_wchar_string<512> *text);
void user_interface_get_game_engine_type_string(enum e_game_engine_type game_engine_type, c_static_wchar_string<512> *result);

#endif // __USER_INTERFACE_UTILITIES_H__
