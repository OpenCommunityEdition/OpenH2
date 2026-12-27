#include "mcc/vista.h"

/*
NEW_HUD.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "game/aim_assist.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/player_training.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_sounds.h"
#include "interface/motion_sensor.h"
#include "interface/new_hud.h"
#include "interface/new_hud_dashlights.h"
#include "interface/new_hud_definitions.h"
#include "interface/new_hud_draw.h"
#include "interface/user_interface.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_text_chat_receiver.h"
#include "interface/user_interface_widget_text_entry.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "networking/network_utilities.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
/* The original had some header with a type aligned to 16 bytes, because no parameter is passed in ebx. Which one is not known. */
#include "physics/havok_component.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_layers.h"
#include "render/shader_extern_info.h"
#include "saved_games/game_state.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <math.h>
#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\new_hud.cpp"

static real const k_player_vitality_hud_beeps = 0.25f;

enum e_hud_role
{
	_hud_role_none = 0,
	_hud_role_primary_weapon,
	_hud_role_secondary_weapon,
	_hud_role_backpack_weapon,
	_hud_role_parent_weapon
};

/* s_new_hud_temporary_user_state.game_mode */
enum e_hud_game_mode
{
	_hud_game_mode_campaign_solo = 0,
	_hud_game_mode_campaign_coop,
	_hud_game_mode_free_for_all,
	_hud_game_mode_team_game
};

/* s_new_hud_temporary_user_state.autoaim_flags */
enum e_autoaim_flags
{
	_autoaim_friendly_bit = 0,
	_autoaim_invincible_bit,
	_autoaim_vulnerable_bit,
	_autoaim_plasma_bit,
	_autoaim_headshot_bit
};

/* s_new_hud_persistent_weapon_state.state */
enum e_hud_weapon_warning
{
	_hud_weapon_warning_none = 0,
	_hud_weapon_warning_low_ammo,
	_hud_weapon_warning_low_battery
};

/* ---------- types */

struct s_new_hud_internal_globals
{
	s_new_hud_persistent_user_state user_states[k_number_of_users];
	long global_hud_quantity;
	long emblem_player_index;
	long betrayer_index;
	s_new_hud_temporary_user_state *current_temporary_user_state;
	s_player_appearance player_appearance;
	short player_rank_index;
	bool show_hud;
	bool show_crosshair;
	bool show_ammo;
	bool text_chat_enabled;
	real cinematic_fade;
	real cinematic_fade_target;
	real cinematic_fade_delta;
};

/* ---------- prototypes */

void new_hud_draw_huds(long user_index, s_new_hud_temporary_user_state *temporary_user_state);
void new_hud_draw_hud(long user_index, long hud_definition_index, s_new_hud_temporary_user_state *temporary_user_state, long hud_role);
void new_hud_prepare_hud(long user_index, long hud_definition_index, s_new_hud_temporary_user_state *temporary_user_state, long hud_role, s_new_hud_temporary_weapon_state **out_weapon_state, word *out_unit_flags, word *out_extra_flags, word *out_weapon_flags, word *out_game_engine_flags);
bool new_hud_should_draw_widget(long user_index, s_new_hud_temporary_weapon_state *weapon_state, s_hud_widget_state_definition *state, word unit_flags, word extra_flags, word weapon_flags, word game_engine_flags);
void set_global_hud_fade(long user_index, real fade);

/* ---------- globals */

real_argb_color defualt_new_hud_human_color = { 1.0f, 117.0f / 255.0f, 186.0f / 255.0f, 1.0f };
real_argb_color defualt_new_hud_elite_color = { 1.0f, 206.0f / 255.0f, 143.0f / 255.0f, 222.0f / 255.0f };
real_rgb_color const *new_hud_human_color = &defualt_new_hud_human_color.rgb;
real_rgb_color const *new_hud_elite_color = &defualt_new_hud_elite_color.rgb;

s_new_hud_global_shader_data new_hud_global_shader_data = {};
s_new_hud_temporary_user_state new_hud_last_known_good_user_states[k_number_of_users] = {};
bool new_hud_debug_dashlights = false;
real new_hud_safe_area_offset = 0.0f;
s_new_hud_internal_globals *new_hud_globals = NULL;

/* ---------- code */

void hud_get_string(string_id id, c_static_wchar_string<512> *out_string)
{
	out_string->clear();
	if (hud_globals != NULL && hud_globals->hud_strings.index != NONE)
	{
		string_list_get_normal_string(hud_globals->hud_strings.index, id, out_string);
	}
}

__declspec(noinline) s_new_hud_persistent_user_state *new_hud_get_persistent_user_state(long user_index)
{
	match_assert(THIS_FILE, 304, user_index>=0 && user_index<k_number_of_users);

	return &new_hud_globals->user_states[user_index];
}

real_rgb_color const *default_hud_color(long user_index)
{
	real_rgb_color const *color = &defualt_new_hud_human_color.rgb;

	if (new_hud_use_elite_hud(user_index))
	{
		color = &defualt_new_hud_elite_color.rgb;
	}

	return color;
}

void set_global_hud_fade(long user_index, real fade)
{
	if (user_index >= 0 && user_index < k_number_of_users)
	{
		new_hud_global_shader_data.user_alpha[user_index] = fade;
	}
}

real get_global_hud_fade(long user_index)
{
	if (user_index >= 0 && user_index < k_number_of_users)
	{
		return new_hud_global_shader_data.user_alpha[user_index];
	}

	return 1.0f;
}

void set_global_hud_emblem_player_index(long player_index)
{
	new_hud_globals->emblem_player_index = player_index;
	if (new_hud_globals->emblem_player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		set_global_hud_player_appearance(&player->configuration.appearance);
	}
}

void set_global_hud_player_appearance(s_player_appearance const *new_player_appearance)
{
	match_assert(THIS_FILE, 398, new_player_appearance);

	real_rgb_color colors[4];
	network_get_player_colors(NONE, false, new_player_appearance, colors);

	for (long i = 0; i < 4; i++)
	{
		new_hud_get_shader_extern_info()->change_colors[i] = real_rgb_color_to_pixel32(&colors[i]);
	}

	new_hud_get_shader_extern_info()->change_color_count = 4;
	new_hud_globals->player_appearance = *new_player_appearance;
}

void set_global_hud_player_rank_index(short new_rank_index)
{
	match_assert(THIS_FILE, 426, new_rank_index==NONE || IN_RANGE(new_rank_index, 0, k_player_rank_index_count-1));

	new_hud_globals->player_rank_index = new_rank_index;
}

short get_global_hud_player_rank_index(void)
{
	return new_hud_globals->player_rank_index;
}

void new_hud_get_scoreboard_string(e_utf32 character, c_static_wchar_string<512> *out_string)
{
	wchar_t const *text = NULL;

	if (new_hud_globals->current_temporary_user_state != NULL)
	{
		switch (character)
		{
		case _unicode_private_use_hud_scoreboard_player_score:
			text = new_hud_globals->current_temporary_user_state->friendly_score_string;
			break;
		case _unicode_private_use_hud_scoreboard_other_player_score:
			text = new_hud_globals->current_temporary_user_state->enemy_score_string;
			break;
		case _unicode_private_use_hud_scoreboard_variant_name:
			text = new_hud_globals->current_temporary_user_state->variant_name_string;
			break;
		case _unicode_private_use_hud_scoreboard_time_left:
			text = new_hud_globals->current_temporary_user_state->time_left_string;
			break;
		default:
			break;
		}
	}

	if (text != NULL)
	{
		out_string->set(text);
	}
	else
	{
		out_string->clear();
	}
}

void new_hud_draw_huds(long user_index, s_new_hud_temporary_user_state *temporary_user_state)
{
	new_hud_globals->current_temporary_user_state = temporary_user_state;

	if (temporary_user_state->backpack_weapon_hud_index != NONE)
	{
		new_hud_draw_hud(user_index, temporary_user_state->backpack_weapon_hud_index, temporary_user_state, _hud_role_backpack_weapon);
	}
	if (temporary_user_state->parent_weapon_hud_index != NONE)
	{
		new_hud_draw_hud(user_index, temporary_user_state->parent_weapon_hud_index, temporary_user_state, _hud_role_parent_weapon);
	}
	if (temporary_user_state->primary_weapon_hud_index != NONE)
	{
		new_hud_draw_hud(user_index, temporary_user_state->primary_weapon_hud_index, temporary_user_state, _hud_role_primary_weapon);
	}
	if (temporary_user_state->secondary_weapon_hud_index != NONE)
	{
		new_hud_draw_hud(user_index, temporary_user_state->secondary_weapon_hud_index, temporary_user_state, _hud_role_secondary_weapon);
	}
	/* an original bug: the hud of the backpack weapon has been drawn above already */
	if (temporary_user_state->backpack_weapon_hud_index != NONE)
	{
		new_hud_draw_hud(user_index, temporary_user_state->backpack_weapon_hud_index, temporary_user_state, _hud_role_backpack_weapon);
	}
	if (temporary_user_state->game_engine_hud_index != NONE)
	{
		new_hud_draw_hud(user_index, temporary_user_state->game_engine_hud_index, temporary_user_state, _hud_role_none);
	}
	if (temporary_user_state->unit_hud_index != NONE)
	{
		new_hud_draw_hud(user_index, temporary_user_state->unit_hud_index, temporary_user_state, _hud_role_none);
	}
	if (temporary_user_state->seat_hud_index != NONE)
	{
		new_hud_draw_hud(user_index, temporary_user_state->seat_hud_index, temporary_user_state, _hud_role_none);
	}
}

void new_hud_prepare_hud(
	long user_index,
	long hud_definition_index,
	s_new_hud_temporary_user_state *temporary_user_state,
	long hud_role,
	s_new_hud_temporary_weapon_state **out_weapon_state,
	word *out_unit_flags,
	word *out_extra_flags,
	word *out_weapon_flags,
	word *out_game_engine_flags)
{
	word unit_hud_flags = 0;
	word extra_flags = 0;
	word weapon_hud_flags = 0;
	word hud_game_engine_flags = 0;
	s_new_hud_temporary_weapon_state *weapon_state;

	switch (hud_role)
	{
	default:
		weapon_state = NULL;
		break;
	case _hud_role_primary_weapon:
		weapon_state = &temporary_user_state->primary_weapon;
		break;
	case _hud_role_secondary_weapon:
		weapon_state = &temporary_user_state->secondary_weapon;
		break;
	case _hud_role_backpack_weapon:
		weapon_state = &temporary_user_state->backpack_weapon;
		break;
	case _hud_role_parent_weapon:
		weapon_state = &temporary_user_state->parent_weapon;
		break;
	}

	SET_FLAG(unit_hud_flags, _hud_widget_unit_default_bit, true);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_grenade_type_none_bit, temporary_user_state->current_grenade_type == NONE);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_grenade_type_frag_bit, temporary_user_state->current_grenade_type == _unit_grenade_human_fragmentation);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_grenade_type_plasma_bit, temporary_user_state->current_grenade_type == _unit_grenade_covenant_plasma);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_single_wielding_bit, temporary_user_state->is_single_wielding);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_dual_wielding_bit, temporary_user_state->is_dual_wielding);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_unzoomed_bit, temporary_user_state->zoom_level == NONE);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_zoomed_level_1_bit, temporary_user_state->zoom_level == 0);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_zoomed_level_2_bit, temporary_user_state->zoom_level == 1);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_zoomed_level_2_bit, temporary_user_state->zoom_level == 1);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_grenades_disabled_bit, temporary_user_state->grenades_disabled);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_binoculars_enabled_bit, temporary_user_state->binoculars_enabled);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_motion_sensor_enabled_bit, temporary_user_state->should_render_motion_sensor);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_shield_enabled_bit, temporary_user_state->player_has_shield);
	SET_FLAG(unit_hud_flags, _hud_widget_unit_elite_bit, new_hud_use_elite_hud(user_index));

	SET_FLAG(extra_flags, _hud_widget_autoaim_friendly_bit, TEST_FLAG(temporary_user_state->autoaim_flags, _autoaim_friendly_bit));
	SET_FLAG(extra_flags, _hud_widget_autoaim_plasma_bit, TEST_FLAG(temporary_user_state->autoaim_flags, _autoaim_plasma_bit));
	SET_FLAG(extra_flags, _hud_widget_autoaim_headshot_bit, TEST_FLAG(temporary_user_state->autoaim_flags, _autoaim_headshot_bit));
	SET_FLAG(extra_flags, _hud_widget_autoaim_vulnerable_bit, TEST_FLAG(temporary_user_state->autoaim_flags, _autoaim_vulnerable_bit));
	SET_FLAG(extra_flags, _hud_widget_autoaim_invincible_bit, TEST_FLAG(temporary_user_state->autoaim_flags, _autoaim_invincible_bit));

	SET_FLAG(weapon_hud_flags, _hud_widget_weapon_primary_bit, hud_role == _hud_role_primary_weapon);
	SET_FLAG(weapon_hud_flags, _hud_widget_weapon_secondary_bit, hud_role == _hud_role_secondary_weapon);
	SET_FLAG(weapon_hud_flags, _hud_widget_weapon_backpack_bit, hud_role == _hud_role_backpack_weapon);
	SET_FLAG(weapon_hud_flags, _hud_widget_weapon_overheated_bit, weapon_state ? weapon_state->overheated : false);
	SET_FLAG(weapon_hud_flags, _hud_widget_weapon_out_of_ammo_bit, false);
	if (weapon_state != NULL && weapon_state->rounds_loaded_maximum != 0 && weapon_state->rounds_loaded == 0 && weapon_state->rounds_inventory_maximum != 0 && weapon_state->rounds_inventory == 0)
	{
		SET_FLAG(weapon_hud_flags, _hud_widget_weapon_out_of_ammo_bit, true);
	}
	if (weapon_state != NULL && weapon_state->age >= 1.0f)
	{
		SET_FLAG(weapon_hud_flags, _hud_widget_weapon_out_of_ammo_bit, true);
	}
	SET_FLAG(weapon_hud_flags, _hud_widget_weapon_lock_available_bit, weapon_state ? weapon_state->lock_available : false);
	SET_FLAG(weapon_hud_flags, _hud_widget_weapon_locking_bit, weapon_state ? weapon_state->locking : false);
	SET_FLAG(weapon_hud_flags, _hud_widget_weapon_locked_bit, weapon_state ? weapon_state->locked : false);

	bool is_netgame = game_is_multiplayer();
	SET_FLAG(hud_game_engine_flags, _hud_widget_game_engine_campaign_solo_bit, temporary_user_state->game_mode == _hud_game_mode_campaign_solo);
	SET_FLAG(hud_game_engine_flags, _hud_widget_game_engine_campaign_coop_bit, temporary_user_state->game_mode == _hud_game_mode_campaign_coop);
	SET_FLAG(hud_game_engine_flags, _hud_widget_game_engine_free_for_all_bit, is_netgame && !temporary_user_state->has_teams);
	SET_FLAG(hud_game_engine_flags, _hud_widget_game_engine_team_game_bit, is_netgame && temporary_user_state->has_teams);
	SET_FLAG(hud_game_engine_flags, _hud_widget_game_engine_user_leading_bit, temporary_user_state->friendly_over_enemy);
	SET_FLAG(hud_game_engine_flags, _hud_widget_game_engine_user_not_leading_bit, !temporary_user_state->friendly_over_enemy);
	SET_FLAG(hud_game_engine_flags, _hud_widget_game_engine_timed_game_bit, temporary_user_state->timed_game);
	SET_FLAG(hud_game_engine_flags, _hud_widget_game_engine_untimed_game_bit, !temporary_user_state->timed_game);
	SET_FLAG(hud_game_engine_flags, _hud_widget_game_engine_other_score_valid_bit, temporary_user_state->enemy_score_available);
	SET_FLAG(hud_game_engine_flags, _hud_widget_game_engine_other_score_invalid_bit, !temporary_user_state->enemy_score_available);
	SET_FLAG(hud_game_engine_flags, _hud_widget_game_engine_player_arming_bomb_bit, temporary_user_state->arming_meter_available);
	SET_FLAG(hud_game_engine_flags, _hud_widget_game_engine_player_talking_bit, temporary_user_state->talking_player_available);

	*out_weapon_state = weapon_state;
	*out_unit_flags = unit_hud_flags;
	*out_extra_flags = extra_flags;
	*out_weapon_flags = weapon_hud_flags;
	*out_game_engine_flags = hud_game_engine_flags;
}

void hud_tick_shield(long player_index, real amount)
{
	long user_index = player_get(player_index)->user_index;
	if (user_index != NONE)
	{
		s_new_hud_persistent_user_state *user_state = new_hud_get_persistent_user_state(user_index);
		user_state->last_shield -= amount;
	}
}

bool new_hud_should_draw_widget(
	long user_index,
	s_new_hud_temporary_weapon_state *weapon_state,
	s_hud_widget_state_definition *state,
	word unit_flags,
	word extra_flags,
	word weapon_flags,
	word game_engine_flags)
{
	bool should_draw = false;

	if (weapon_state != NULL)
	{
		SET_FLAG(weapon_flags, _hud_widget_weapon_age_below_cutoff_bit, weapon_state->age < (real)state->age_cutoff);
		SET_FLAG(weapon_flags, _hud_widget_weapon_clip_below_cutoff_bit, weapon_state->rounds_loaded < state->clip_cutoff);
		SET_FLAG(weapon_flags, _hud_widget_weapon_total_below_cutoff_bit, weapon_state->rounds_inventory < state->total_cutoff);
	}

	should_draw = should_draw || (unit_flags & state->unit_flags_yes) != 0;
	should_draw = should_draw || (extra_flags & state->extra_flags_yes) != 0;
	should_draw = should_draw || (weapon_flags & state->weapon_flags_yes) != 0;
	should_draw = should_draw || (game_engine_flags & state->game_engine_flags_yes) != 0;
	should_draw = should_draw && (unit_flags & state->unit_flags_no) == 0;
	should_draw = should_draw && (extra_flags & state->extra_flags_no) == 0;
	should_draw = should_draw && (weapon_flags & state->weapon_flags_no) == 0;
	should_draw = should_draw && (game_engine_flags & state->game_engine_flags_no) == 0;

	return should_draw;
}

bool scripted_show_hud(bool show)
{
	new_hud_globals->show_hud = show;
	return new_hud_globals->show_hud;
}

void scripted_hud_set_fade(real alpha, real seconds)
{
	if (seconds == 0.0f)
	{
		new_hud_globals->cinematic_fade = alpha;
		new_hud_globals->cinematic_fade_target = alpha;
		new_hud_globals->cinematic_fade_delta = 0.0f;
	}
	else
	{
		long ticks = game_seconds_to_ticks_round(seconds);
		ticks = MAX(ticks, 1);
		new_hud_globals->cinematic_fade_target = alpha;
		new_hud_globals->cinematic_fade_delta = (new_hud_globals->cinematic_fade_target - new_hud_globals->cinematic_fade) / (real)ticks;
	}
}

/* The text chat is new in 2007; the names from here on are ours. */

c_text_entry_widget_in_game *new_hud_get_text_chat_widget(void)
{
	if (new_hud_globals == NULL)
	{
		return NULL;
	}

	return new_hud_globals->user_states[0].text_chat.widget;
}

long get_global_hud_emblem_player_index(void)
{
	return new_hud_globals->emblem_player_index;
}

s_player_appearance const *get_global_hud_player_appearance(void)
{
	return &new_hud_globals->player_appearance;
}

long get_global_hud_quantity(void)
{
	return new_hud_globals->global_hud_quantity;
}

long get_global_hud_betrayer_index(void)
{
	return new_hud_globals->betrayer_index;
}

void set_global_hud_betrayer_index(long betrayer_index)
{
	new_hud_globals->betrayer_index = betrayer_index;
}

void set_global_hud_quantity(long quantity)
{
	new_hud_globals->global_hud_quantity = quantity;
}

void scripted_hud_show_crosshair(bool show)
{
	new_hud_globals->show_crosshair = show;
}

void scripted_hud_show_ammo(bool show)
{
	new_hud_globals->show_ammo = show;
}
