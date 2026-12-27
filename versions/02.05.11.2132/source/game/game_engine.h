#ifndef __GAME_ENGINE_H__
#define __GAME_ENGINE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "math/color_math.h"
#include "math/real_math_types.h"
#include "saved_games/game_variant.h"
#include "text/unicode.h"

/* ---------- constants */

enum
{
	MAXIMUM_NETGAME_GOALS = 32
};

enum get_score_type
{
	_get_score_individual = 0,
	_get_score_team
};

/* _game_engine_globals.mode */
enum game_engine_mode
{
	game_engine_mode_active = 0,
	game_engine_mode_postgame_delay,
	game_engine_mode_postgame_rasterize_delay,
	game_engine_mode_postgame_rasterize
};

/* _game_engine_globals.flags */
enum
{
	_game_engine_disable_dynamic_light_bit = 0,
	_game_engine_disable_integrated_lights_bit,
	_game_engine_5_or_more_players_bit,
	_game_engine_9_or_more_players_bit,
	_game_engine_game_over_sound_disabled_bit
};

/* game_engine.game_engine_test_flag */
enum
{
	_game_engine_spawn_point_obeys_teams_bit = 0,
	_game_engine_show_kills_with_score_bit,
	NUMBER_OF_GAME_ENGINE_FLAGS
};

/* game_engine.game_engine_test_trait */
enum game_engine_trait
{
	_game_trait_none = 0,
	_game_trait_invisible,
	_game_trait_extra_damage,
	_game_trait_damage_resistant
};

/* game_engine_place.flags */
enum game_engine_place_flags
{
	_place_tied = 0,
	_place_all_tied,
	_place_two_groups,
	_place_team
};

enum postgame_statistic
{
	_postgame_statistic_ranking = 0,
	_postgame_statistic_custom,
	_postgame_statistic_kills,
	_postgame_statistic_assists,
	_postgame_statistic_deaths
};

/* The messages of a game engine begin at game_engine_message_count. */
enum game_engine_message
{
	game_engine_message_welcome = 0,
	game_engine_message_killed_by_unknown,
	game_engine_message_killed_by_biped,
	game_engine_message_killed_by_vehicle,
	game_engine_message_killed_by_player,
	game_engine_message_killed_by_friendly_fire,
	game_engine_message_killed_by_self,
	game_engine_message_double_kill,
	game_engine_message_killed_enemy,
	game_engine_message_triple_kill,
	game_engine_message_multi_kill,
	game_engine_message_five_kills_in_row,
	game_engine_message_ten_kills_in_a_row,
	game_engine_message_killed_friendly,
	game_engine_message_multi_kill_with_score,
	game_engine_message_triple_kill_with_score,
	game_engine_message_double_kill_with_score,
	game_engine_message_ten_kills_in_a_row_with_score,
	game_engine_message_five_kills_in_row_with_score,
	game_engine_message_killed_enemy_with_score,
	game_engine_message_winner,
	game_engine_message_team_winner,
	game_engine_message_show_score,
	game_engine_message_odd_man_out,
	game_engine_message_out_of_lives,
	game_engine_message_respawn_timer,
	game_engine_message_waiting_for_space_to_clear,
	game_engine_message_player_quit_self,
	game_engine_message_quit,
	game_engine_message_press_back_for_score,
	game_engine_message_time_left,
	game_engine_message_count
};

/* ---------- forward declarations */

struct game_statistics;
struct scenario_player;
struct weapon_datum;
union real_argb_color;
union real_point2d;
union real_point3d;
union real_rgb_color;

/* ---------- types */

struct game_engine
{
	char const *name;
	unsigned long type;
	bool (*initialize)(void);
	void (*dispose_from_old_map)(void);
	void (*player_added)(long player_index);
	void (*game_ending)(void);
	void (*game_starting)(void);
	void (*statistics_append)(game_statistics *permanent_statistics, game_statistics *game_statistics);
	void (*handle_client_message)(long player_index, void *encoded_message, short encoded_message_size);
	void (*handle_server_message)(void *encoded_message, short encoded_message_size);
	void (*pregame_post_rasterize)(void);
	void (*post_rasterize)(void);
	void (*player_update)(long player_index);
	void (*weapon_update)(long weapon_index, weapon_datum *weapon);
	bool (*weapon_pickup)(long weapon_index, long player_index);
	void (*weapon_drop)(long weapon_index);
	void (*update)(void);
	long (*get_score)(long player_index, get_score_type get_score_type);
	wchar_t *(*get_score_string)(long player_index, long buffer_size, wchar_t *text_buffer);
	wchar_t *(*get_score_header_string)(long buffer_size, wchar_t *text_buffer);
	wchar_t *(*get_team_score_string)(long team_index, long buffer_size, wchar_t *text_buffer);
	bool (*allow_pick_up)(long unit_index, long item_index);
	void (*player_damaged_player)(long killing_player_index, long dead_player_index, bool friendly_fire);
	void (*player_killed_player)(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire);
	bool (*rasterize_score)(long player_index, long message, long message_data, wchar_t *buffer, long buffer_length);
	real (*starting_location_rating)(long player_index, scenario_player *starting_location);
	void (*prespawn_player_update)(long player_index);
	bool (*postspawn_player_update)(long player_index);
	long (*game_engine_player_get_team_index)(long player_index);
	bool (*goal_matches_player)(long player_index, long goal_index);
	bool (*game_engine_test_flag)(long flag);
	bool (*game_engine_test_trait)(long player_index, long trait);
	long (*game_engine_did_player_win)(long player_index);
};

struct _game_engine_globals
{
	unsigned long flags;
	long current_team_to_add;
	real game_ending_timer;
	real post_game_options_fade;
	game_engine_mode mode;
	real score_alpha[4];                             /* by user */
	game_engine *engine;
	game_variant const *variant;
};

struct netgame_goal
{
	real_point3d position;
	bool in_use;
	long player_index;
	short team_index;
	long ignore_player_index;
	short nav_index;
};

struct statistic_buffer
{
	long player_index;
	long score;
	long custom;
	long kills;
	long deaths;
	long assists;
	long place;
};

struct game_engine_place
{
	short flags;                                     /* game_engine_place_flags */
	short place;
};

/* ---------- prototypes */

void game_engine_initialize(void);
void game_engine_dispose(void);
void game_engine_initialize_for_new_map(void);
void game_engine_dispose_from_old_map(void);
void game_engine_player_added(long player_index);
void game_engine_game_ending(void);
void game_engine_game_starting(void);
long game_engine_get_team_score(long team_index);
long players_in_game(void);
bool multiple_teams_alive(void);
bool team_has_players(long team_index);
bool game_engine_should_end_game(void);
void game_engine_statistics_append(game_statistics *permanent_statistics, game_statistics *game_statistics);
void game_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size);
void game_engine_handle_server_message(void *encoded_message, short encoded_message_size);
int __cdecl sort_statistic_buffer(void const *element_1, void const *element_2);
int __cdecl sort_statistic_buffer_ranking(void const *element_1, void const *element_2);
long populate_statistic_buffer(statistic_buffer *statistic_buffer, postgame_statistic statistic, bool inverse);
wchar_t *game_engine_get_place_string(statistic_buffer *buffer);
void game_engine_get_score_string(long player_index, long buffer_size, wchar_t *text_buffer);
long postgame_statistic_get_rating(long player_index, postgame_statistic statistic, bool inverse);
long game_engine_stats_select_players_to_display(statistic_buffer *out_statistic_buffer, postgame_statistic postgame_statistic, long maximum_count);
void game_engine_post_rasterize_post_game(void);
void game_engine_post_rasterize_objects(void);
void game_engine_post_rasterize(void);
bool match_game_type(long game_engine_type, long count, short const *game_type);
void game_engine_update_player_always_invis(long player_index);
void game_engine_end_game(void);
void game_engine_update_non_deterministic(real seconds_elapsed);
void game_engine_update(void);
bool game_engine_allow_pick_up(long unit_index, long item_index);
void game_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire);
void game_engine_player_killed(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire);
void game_show_score_team(long team_index, long message);
void game_show_score_you_ally_enemy(long player_index, long message_you, long message_ally, long message_enemy, long message_data);
void game_show_score_extended(long player_index, long message, long message_data);
void game_show_score(long player_index, long message);
bool game_engine_player_is_out_of_lives(long player_index);
bool game_engine_should_spawn_player(long player_index);
long find_netgame_flags(real_point3d *location, real distance, real height_delta, short type, short team, long max, long *flags);
long find_netgame_flag(real_point3d *location, real distance, real height_delta, short type, short team);
long game_engine_player_get_team_index(long player_index);
void game_engine_prespawn_player_update(long player_index);
void game_engine_postspawn_player_update(long player_index);
bool game_engine_running(void);
real game_engine_get_damage_multiplier(long attacker_player_index, long defender_player_index);
bool game_engine_can_score(void);
bool game_engine_in_postgame(void);
real get_blink_alpha(void);
void game_engine_nonplayer_post_rasterize(void);
real game_engine_get_distance_rating_for_spawn(long player_index, scenario_player *starting_location);
real game_engine_get_starting_location_rating(long player_index, scenario_player *starting_location);
void game_engine_rasterize_message(wchar_t const *string, real alpha);
bool game_engine_picking_up(long unit_index, long item_index);
short game_engine_player_get_custom_motion_sensor_positions(long player_index, real_point2d *points, char *goal_indices, short max_points);
long get_flag_definition_index(void);
long get_ball_definition_index(void);
void game_engine_switch_to_postgame(void);
game_variant const *game_engine_get_variant(void);
bool game_engine_get_goal_in_use(short index);
real_point3d game_engine_get_goal_position(short index);
void game_engine_set_goal_position(short index, real_point3d *position, real vertical_offset, char *descriptor, long player_index, short team_index, long ignore_player_index);
void game_engine_clear_goal_position(short index);
bool game_engine_get_builtin_variant(char const *name, game_variant *variant);
void game_engine_render_nav_points(long user_index);
bool game_engine_infinite_grenades(long player_index);
bool game_engine_has_teams(void);
bool game_engine_display_team_indicators(void);
bool game_engine_has_shield(long player_index);
long game_engine_remap_object_definition(long definition_index);
bool game_engine_man_out(long player_index);
bool game_engine_get_state_message(long player_index, wchar_t *buffer, long buffer_length);
void game_engine_state_message(long player_index, long message, long message_data);
real_rgb_color game_engine_player_get_change_color(long player_index);
bool game_engine_player_has_flag(long player_index);
void game_engine_player_depower_active_camo(long player_index);
wchar_t *get_place_name(game_engine_place place);
game_engine_place game_engine_get_place(long player_index, get_score_type get_score_type);
bool game_engine_hud_draw_motion_sensor(long player_index);
bool game_engine_test_flag(long flag);
bool game_engine_test_trait(long player_index, long trait);
long game_engine_did_player_win_default(long player_index);
long game_engine_did_player_win(long player_index);
game_variant *build_game_variant_slayer(game_variant *result);
game_variant *build_game_variant_slayer_pro(game_variant *result);
game_variant *build_game_variant_elimination(game_variant *result);
game_variant *build_game_variant_phantoms(game_variant *result);
game_variant *build_game_variant_endurance(game_variant *result);
game_variant *build_game_variant_rockets(game_variant *result);
game_variant *build_game_variant_snipers(game_variant *result);
game_variant *build_game_variant_team_slayer(game_variant *result);
game_variant *build_game_variant_oddball(game_variant *result);
game_variant *build_game_variant_team_oddball(game_variant *result);
game_variant *build_game_variant_reverse_tag(game_variant *result);
game_variant *build_game_variant_accumulation(game_variant *result);
game_variant *build_game_variant_juggernaut(game_variant *result);
game_variant *build_game_variant_stalker(game_variant *result);
game_variant *build_game_variant_king(game_variant *result);
game_variant *build_game_variant_king_pro(game_variant *result);
game_variant *build_game_variant_crazy_king(game_variant *result);
game_variant *build_game_variant_team_king(game_variant *result);
game_variant *build_game_variant_ctf(game_variant *result);
game_variant *build_game_variant_ctf_pro(game_variant *result);
game_variant *build_game_variant_invasion(game_variant *result);
game_variant *build_game_variant_iron_ctf(game_variant *result);
game_variant *build_game_variant_race(game_variant *result);
game_variant *build_game_variant_rally(game_variant *result);
game_variant *build_game_variant_team_race(game_variant *result);
game_variant *build_game_variant_team_rally(game_variant *result);
bool game_engine_hud_draw_messages(long player_index);
bool game_engine_player_has_stealth_weapon(long player_index);
void game_engine_weapon_fired(long player_index);
void ticks_to_unicode_time_string(long ticks, long count, wchar_t *buffer);
void game_engine_flag_reset(long weapon_index, real_point3d const *position);
void game_engine_variant_cleanup(game_variant *variant);
bool game_engine_allow_pause(void);
bool game_engine_draw_object_in_motion_sensor(long unit_index);
bool game_engine_allow_dynamic_lighting(void);
bool game_engine_allow_integrated_lights(long object_index);
bool game_engine_force_autopickup(long unit_index, long weapon_index);
real linear_to_non_linear_alpha(real linear_alpha);
void get_postgame_hilite_colors(real_argb_color *normal, real_argb_color *column_hilite, real_argb_color *winner);

/* ---------- globals */

extern _game_engine_globals game_engine_globals;
extern long timeout_for_endgame_sound;
extern netgame_goal global_goal[MAXIMUM_NETGAME_GOALS];
extern short debug_player_color;

#endif // __GAME_ENGINE_H__
