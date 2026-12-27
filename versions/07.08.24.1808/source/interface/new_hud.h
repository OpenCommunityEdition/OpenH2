#ifndef __NEW_HUD_H__
#define __NEW_HUD_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/players.h"
#include "interface/new_hud_dashlights.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "text/unicode.h"

/* ---------- forward declarations */

class c_text_entry_widget_in_game;
struct s_event_record;
struct s_hud_text_widget_definition;
struct s_player_appearance;

/* ---------- constants */

enum
{
	k_maximum_hud_territories = 8,
	k_hud_sound_handle_count = 6,
	k_player_rank_index_count = 64
};

enum e_hud_size
{
	_hud_size_fullscreen = 0,
	_hud_size_halfscreen,
	_hud_size_quarterscreen,
	k_hud_size_count
};

/* ---------- types */

struct s_new_hud_persistent_weapon_state
{
	long weapon_index;
	char state;
	word pulse_timer_ticks;
	long unknown8;
};

struct s_new_hud_persistent_dashlight_state
{
	char pulse_ticks;
	char fade_ticks;
	char pulse_count;
	byte pad;
};

/* new in 2007; the names are ours */
struct s_new_hud_persistent_text_chat_state
{
	c_text_entry_widget_in_game *widget;
	s_hud_text_widget_definition *input_definition;
	s_hud_text_widget_definition *display_definition;
};

struct s_new_hud_persistent_user_state
{
	real last_shield;
	real shield_damage_time;
	long last_shield_time;
	byte unknownC[0xC];
	s_new_hud_persistent_weapon_state primary_weapon;
	s_new_hud_persistent_weapon_state secondary_weapon;
	real winning_fraction;
	s_new_hud_persistent_dashlight_state dashlights[k_hud_dashlight_count];
	s_new_hud_persistent_text_chat_state text_chat;
	long sound_handles[k_hud_sound_handle_count];
	word sound_flags;
	word pad;
};

struct s_new_hud_temporary_weapon_state
{
	long weapon_index;
	bool valid;
	short rounds_loaded;
	short rounds_inventory;
	short rounds_loaded_maximum;
	short rounds_inventory_maximum;
	real age;
	real heat;
	real barrel_spin;
	byte unknown1C[0x4];
	bool overheated;
	bool reloading;
	bool fired;
	bool charged_plasma_pistol;
	bool lock_available;
	bool locking;
	bool locked;
	real locking_theta;
	real_point3d lock_point;
};

/* new in 2007; the names are ours */
struct s_new_hud_temporary_text_chat_state
{
	bool team_only;
	bool hidden;
	long unknown4;
	bool has_no_dead_unit;
};

struct s_new_hud_temporary_user_state
{
	long unit_hud_index;
	long seat_hud_index;
	long parent_weapon_hud_index;
	long primary_weapon_hud_index;
	long secondary_weapon_hud_index;
	long backpack_weapon_hud_index;
	long game_engine_hud_index;
	bool has_unit;
	word unit_damage_flags;
	real primary_autoaim_level;
	real secondary_autoaim_level;
	real body_vitality;
	real shield_vitality;
	bool is_single_wielding;
	bool is_dual_wielding;
	bool grenades_disabled;
	short current_grenade_count;
	short current_grenade_type;
	short frag_grenade_count;
	short plasma_grenade_count;
	short zoom_level;
	bool binoculars_enabled;
	bool should_render_motion_sensor;
	bool player_has_shield;
	real arbiter_camouflage_meter;
	s_new_hud_temporary_text_chat_state text_chat;
	bool in_vehicle;
	long autoaim_flags;
	s_new_hud_temporary_weapon_state parent_weapon;
	s_new_hud_temporary_weapon_state primary_weapon;
	s_new_hud_temporary_weapon_state secondary_weapon;
	s_new_hud_temporary_weapon_state backpack_weapon;

	/* what follows is cleared as a whole when no game engine is running */
	bool game_engine_valid;
	char game_mode;
	bool has_teams;
	bool friendly_over_enemy;
	wchar_t variant_name_string[32];
	bool timed_game;
	wchar_t time_left_string[8];
	long friendly_player_index;
	real_rgb_color friendly_color;
	byte unknown198[0x24];
	wchar_t friendly_score_string[8];
	real friendly_score_fraction;
	bool enemy_score_available;
	long enemy_player_index;
	real_rgb_color enemy_color;
	byte unknown1E4[0x24];
	wchar_t enemy_score_string[8];
	real enemy_score_fraction;
	bool arming_meter_available;
	real arming_meter_fraction;
	bool talking_player_available;
	long talking_player_index;
	long territory_count;
	pixel32 territory_colors[k_maximum_hud_territories];
	real territory_thetas[k_maximum_hud_territories];

	/* new in 2007: two text widgets of the game engine's hud, with which the text chat is drawn */
	s_hud_text_widget_definition *text_chat_input_definition;
	s_hud_text_widget_definition *text_chat_display_definition;
	long unknown284;
};

/* What the shaders of the hud read while a widget is drawn. */
struct s_new_hud_global_shader_data
{
	real_rgb_color primary_color;
	real_rgb_color secondary_color;
	real offscreen_amount;
	real alpha;
	real theta;
	real arrow_t;
	long bitmap_group_index;
	long bitmap_index;
	real input_values[4];
	real_rgb_color color0;
	real_rgb_color color1;
	real_rgb_color color2;
	real_rgb_color color3;
	real user_alpha[k_number_of_users];
};

/* ---------- prototypes */

void hud_tick_shield(long player_index, real amount);
bool scripted_show_hud(bool show);
void new_hud_clear_user_last_known_good(long user_index);
real_rgb_color const *default_hud_color(long user_index);
real get_global_hud_fade(long user_index);
void hud_get_string(string_id id, c_static_wchar_string<512> *out_string);
void set_global_hud_betrayer_index(long betrayer_index);
void scripted_hud_set_fade(real alpha, real seconds);
void new_hud_initialize(void);
void new_hud_dispose(void);
void new_hud_initialize_for_new_map(void);
void new_hud_dispose_from_old_map(void);
void new_hud_update(void);
void new_hud_draw_screen(void);
void new_hud_get_anchor_position(long anchor, real_point2d *position);
void set_global_hud_quantity(long quantity);
long new_hud_get_current_user_size(long anchor);
s_new_hud_persistent_user_state *new_hud_get_persistent_user_state(long user_index);
void set_global_hud_player_appearance(s_player_appearance const *new_player_appearance);
long get_global_hud_emblem_player_index(void);
s_player_appearance const *get_global_hud_player_appearance(void);
short get_global_hud_player_rank_index(void);
void set_global_hud_emblem_player_index(long player_index);
void set_global_hud_player_rank_index(short new_rank_index);
long get_global_hud_quantity(void);
long get_global_hud_betrayer_index(void);
void new_hud_get_scoreboard_string(e_utf32 character, c_static_wchar_string<512> *out_string);
void scripted_hud_show_crosshair(bool show);
void scripted_hud_show_ammo(bool show);

/* new in 2007; the names are ours */
c_text_entry_widget_in_game *new_hud_get_text_chat_widget(void);
bool new_hud_text_chat_handle_event(s_event_record *event);

/* ---------- globals */

extern s_new_hud_global_shader_data new_hud_global_shader_data;
extern bool new_hud_debug_dashlights;

#ifndef TAG_BUILD
/* set by rasterizer_globals_unused; the names are ours */
extern real new_hud_screen_scale; /* height of the screen / 960 */
extern real new_hud_scale; /* the same, reduced by the setting for the size of the hud */
extern real new_hud_safe_area_offset;
#endif

#endif // __NEW_HUD_H__
