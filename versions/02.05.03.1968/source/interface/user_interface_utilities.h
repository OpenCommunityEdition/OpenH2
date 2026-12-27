#ifndef __USER_INTERFACE_UTILITIES_H__
#define __USER_INTERFACE_UTILITIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"
#include "text/font_group.h"

/* ---------- constants */

/* user_interface_global_string_get. The strings from the sixteenth on are those of multiplayer_game_text of Halo 1. */
enum
{
	_string_searching_for_network_games = 16,
	_string_empty_string,
	_string_single_player,
	_string_capture_the_flag,
	_string_slayer,
	_string_oddball,
	_string_king_of_the_hill,
	_string_race,
	_string_unknown_game_type,
	_string_game_colon,
	_string_map_colon,
	_string_number_of_players_colon,
	_string_team_game,
	_string_free_for_all,
	_string_score_limit_colon,
	_string_time_limit_minutes_colon,
	_string_automatic_start,
	_string_red_team,
	_string_blue_team,
	_string_closed_game_prefix,
	_string_game_accepting_players,
	_string_game_in_progress,
	_string_captures,
	_string_minutes,
	_string_frags,
	_string_laps,
	_string_choose_teams_using_dpad,
	_string_need_two_teams,
	_string_single_flag_assault,
	_string_assault,
	_string_single_flag_ctf,
	_string_reverse_tag,
	_string_juggernaut,
	_string_rally,
	_string_waiting_for_another_xbox,
	_string_waiting_for_another_player,
	_string_1st,
	_string_2nd,
	_string_3rd,
	_string_4th,
	_string_5th,
	_string_6th,
	_string_7th,
	_string_8th,
	_string_9th,
	_string_10th,
	_string_11th,
	_string_12th,
	_string_13th,
	_string_14th,
	_string_15th,
	_string_16th,
	_string_no_lives,
	_string_1_life,
	_string_n_lives,
	_string_game_ends_in_a_draw,
	_string_your_team_lost,
	_string_you_lost,
	_string_your_team_won,
	_string_you_won,
	_string_red_leads_blue_score_to_score_lives,
	_string_blue_leads_red_score_to_score_lives,
	_string_teams_tied_lives,
	_string_tied_for_nth_place_with_score_lives,
	_string_in_nth_place_with_score_lives,
	_string_tab_red_team_tab_string,
	_string_tab_blue_team_tab_string,
	_string_place,
	_string_name,
	_string_kills,
	_string_assists,
	_string_deaths,
	_string_server_post_game_stats_footer,
	_string_client_post_game_stats_footer,
	_string_welcome_player_name,
	_string_player_name_died,
	_string_player_name_was_killed_by_the_guardians,
	_string_player_name_was_killed_by_a_vehicle,
	_string_player_name_was_killed_by_player_name,
	_string_player_name_was_betrayed_by_player_name,
	_string_player_name_quit,
	_string_player_name_committed_suicide,
	_string_you_betrayed_player_name,
	_string_killtacular,
	_string_triple_kill,
	_string_double_kill,
	_string_running_riot,
	_string_you_are_on_a_killing_spree,
	_string_you_killed_player_name,
	_string_killtacular_score,
	_string_triple_kill_score,
	_string_double_kill_score,
	_string_running_riot_score,
	_string_you_are_on_a_killing_spree_score,
	_string_you_killed_player_name_score,
	_string_you_are_the_odd_man_out,
	_string_you_are_out_of_lives,
	_string_rejoin_in_seconds,
	_string_waiting_for_space_to_clear,
	_string_you_quit_out_of_game,
	_string_hold_back_for_score,
	_string_teleporter_is_blocked,
	_string_first_place,
	_string_second_place,
	_string_third_place,
	_string_fourth_place,
	_string_fifth_place,
	_string_sixth_place,
	_string_seventh_place,
	_string_eighth_place,
	_string_9th_place,
	_string_10th_place,
	_string_11th_place,
	_string_12th_place,
	_string_13th_place,
	_string_14th_place,
	_string_15th_place,
	_string_16th_place,
	_string_tied_for_first_place,
	_string_tied_for_second_place,
	_string_tied_for_third_place,
	_string_tied_for_fourth_place,
	_string_tied_for_fifth_place,
	_string_tied_for_sixth_place,
	_string_tied_for_seventh_place,
	_string_tied_for_eight_place,
	_string_tied_for_9th_place,
	_string_tied_for_10th_place,
	_string_tied_for_11th_place,
	_string_tied_for_12th_place,
	_string_tied_for_13th_place,
	_string_tied_for_14th_place,
	_string_tied_for_15th_place,
	_string_tied_for_16th_place,
	_string_even,
	_string_winning,
	_string_losing,
	_string_tied,
	_string_dead,
	_string_quit,
	_string_red_team_score_blue_team_score,
	_string_you_scored_score_to_score,
	_string_enemy_scored_score_to_score,
	_string_your_ally_scored_score_to_score,
	_string_you_returned_the_flag,
	_string_the_enemy_has_your_flag,
	_string_the_enemy_returned_the_flag,
	_string_your_ally_has_the_flag,
	_string_your_ally_returned_the_flag,
	_string_your_flag_was_returned,
	_string_the_enemys_flag_was_returned,
	_string_time_expired,
	_string_you_are_on_offense,
	_string_you_are_on_defense,
	_string_score,
	_string_place_score_seconds,
	_string_ally_name_is_on_the_hill_score_seconds,
	_string_enemy_name_is_on_the_hill_score_seconds,
	_string_time,
	_string_you_are_it,
	_string_ally_is_it,
	_string_name_is_it,
	_string_you_have_the_ball,
	_string_an_ally_has_the_ball,
	_string_name_has_the_ball,
	_string_ally_name_has_the_ball_score_seconds,
	_string_enemy_name_has_the_ball_score_seconds,
	_string_you_scored_a_flag,
	_string_ally_name_scored_a_flag,
	_string_enemy_name_scored_a_flag,
	_string_you_completed_lap_n_in_x_seconds,
	_string_ally_name_completed_a_lap_n,
	_string_enemy_name_completed_a_lap,
	_string_new_best_lap_time_x,
	_string_name_1_flag,
	_string_name_n_flags,
	_string_name_all_laps_complete,
	_string_name_lap_n_of_total,
	_string_flags,
	_string_n_team_n,
	_string_new_target_name,
	_string_name_kills_score_n_team_score_of_max,
	_string_name_kills_score_of_max,
	_string_you_were_telefragged,
	_string_chat_all_prompt,
	_string_chat_team_prompt,
	_string_chat_vehicle_prompt,
	_string_chat_all_format,
	_string_chat_team_format,
	_string_time_remaining,
	_string_server_ip_address,
	NUMBER_OF_GLOBAL_STRINGS
};

/* ---------- forward declarations */

struct bitmap_data;
struct rasterizer_dynamic_screen_geometry_parameters;
union real_point2d;
union real_point3d;
union real_rectangle2d;
union rectangle2d;

/* ---------- prototypes */

void center_rectangle2d_horizontal(rectangle2d *a, rectangle2d const *b);
void center_rectangle2d_vertical(rectangle2d *a, rectangle2d const *b);
void center_rectangle2d(rectangle2d *a, rectangle2d const *b);
void frame_rectangle2d(rectangle2d const *rect, real z, real_argb_color const *color, rectangle2d const *viewport_bounds);
void draw_bitmap(bitmap_data *bitmap, real_rectangle2d *source, real_rectangle2d *dest, dword argb_tint, bool stretch_to_fit);
void draw_bitmap_with_animated_uvs(bitmap_data *bitmap, real_rectangle2d *source, real_rectangle2d *dest, dword argb_tint, real_point2d *uv);
void draw_bitmap_in_rect_halo1(bitmap_data *bitmap, rectangle2d *rect, rectangle2d *bitmap_rect, rectangle2d *clip_rect, dword argb, rasterizer_dynamic_screen_geometry_parameters *multitexture_params, bool no_plasma_unused);
void user_interface_transform_real_point3d(real_point3d *point, rectangle2d const *viewport_bounds);
rectangle2d *user_interface_transform_rectangle2d(rectangle2d *rect, real z, rectangle2d const *viewport_bounds);
real_rectangle2d *user_interface_transform_real_rectangle2d(real_rectangle2d *rect, real z, rectangle2d const *viewport_bounds);
bitmap_data *user_interface_global_bitmap_get(short sequence_index, short bitmap_index);
wchar_t const *user_interface_global_string_get(unsigned short string_index);

#endif // __USER_INTERFACE_UTILITIES_H__
