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

#define THIS_FILE "..\\interface\\new_hud.cpp"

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

void new_hud_clear_all_last_known_good(void);
static void new_hud_cinematic_fade_update(void);
static real new_hud_get_cinematic_fade(void);
static void new_hud_update_user(long user_index);
static void new_hud_update_sounds(long user_index, s_new_hud_temporary_user_state *temporary_user_state);
static void new_hud_update_user_weapon_dashlights(long user_index, s_new_hud_temporary_user_state *temporary_user_state, s_new_hud_persistent_weapon_state *persistent_weapon_state, long hud_definition_index, s_new_hud_temporary_weapon_state *temporary_weapon_state);
static void new_hud_create_text_chat_widget(s_new_hud_persistent_user_state *user_state);
static void new_hud_update_text_chat(void);
static void new_hud_build_text_chat_state(s_new_hud_temporary_user_state *temp_state);
static void new_hud_render_text_chat(s_new_hud_persistent_user_state *user_state, s_new_hud_temporary_user_state *temporary_user_state);
static long new_hud_weapon_choose_dashlight_index(long hud_definition_index, s_new_hud_temporary_weapon_state *weapon_state);
void new_hud_build_temporary_user_state(long user_index, s_new_hud_temporary_user_state *temporary_user_state);
void new_hud_build_temporary_user_state_flags(long user_index, s_new_hud_temporary_user_state *temporary_user_state);
static void new_hud_build_temporary_weapon_state(long weapon_index, long *hud_definition_index, s_new_hud_temporary_weapon_state *temporary_weapon_state);
static void new_hud_study_autoaim(long unit_index, s_new_hud_temporary_user_state *temporary_user_state);
static bool new_hud_should_draw_screen(void);
static bool new_hud_are_huds_cached(long user_index, s_new_hud_temporary_user_state *temporary_user_state);
static void new_hud_draw_huds(long user_index, s_new_hud_temporary_user_state *temporary_user_state);
bool new_hud_hud_is_cached(long user_index, long hud_definition_index, s_new_hud_temporary_user_state *temporary_user_state, long hud_role);
void new_hud_draw_hud(long user_index, long hud_definition_index, s_new_hud_temporary_user_state *temporary_user_state, long hud_role);
static void new_hud_prepare_hud(long user_index, long hud_definition_index, s_new_hud_temporary_user_state *temporary_user_state, long hud_role, s_new_hud_temporary_weapon_state **out_weapon_state, word *out_unit_flags, word *out_extra_flags, word *out_weapon_flags, word *out_game_engine_flags);
static bool new_hud_should_draw_widget(long user_index, s_new_hud_temporary_weapon_state *weapon_state, s_hud_widget_state_definition *state, word unit_flags, word extra_flags, word weapon_flags, word game_engine_flags);
static void new_hud_get_inputs(long user_index, s_new_hud_temporary_user_state *temporary_user_state, s_new_hud_temporary_weapon_state *weapon_state, s_hud_widget_state_definition *state, s_hud_widget_inputs_definition *widget_inputs, real *out_inputs);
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

void new_hud_initialize(void)
{
	new_hud_globals = (s_new_hud_internal_globals *)game_state_malloc("new hud globals", "globals", sizeof(s_new_hud_internal_globals));
	match_assert(THIS_FILE, 178, new_hud_globals);
	csmemset(&new_hud_global_shader_data, 0, sizeof(new_hud_global_shader_data));
	new_hud_clear_all_last_known_good();
}

void new_hud_dispose(void)
{
}

void new_hud_initialize_for_new_map(void)
{
	csmemset(new_hud_globals, 0, sizeof(s_new_hud_internal_globals));
	new_hud_globals->emblem_player_index = NONE;
	new_hud_globals->player_rank_index = NONE;
	new_hud_globals->show_hud = true;
	new_hud_globals->show_ammo = true;
	new_hud_globals->show_crosshair = true;
	new_hud_globals->text_chat_enabled = user_interface_guide_get()->has_communications_privilege();
	new_hud_globals->cinematic_fade = 1.0f;
	new_hud_globals->cinematic_fade_target = 1.0f;
	new_hud_globals->cinematic_fade_delta = 0.0f;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		s_new_hud_persistent_user_state *user_state = new_hud_get_persistent_user_state(user_index);
		csmemset(user_state->sound_handles, NONE, sizeof(user_state->sound_handles));
		user_state->last_shield = -1.0f;
		user_state->shield_damage_time = -1.0f;
		user_state->last_shield_time = NONE;
	}

	player_appearance_initialize(&new_hud_globals->player_appearance);
	new_hud_draw_initialize_for_new_map();
	new_hud_clear_all_last_known_good();

	for (long text_chat_user_index = 0; text_chat_user_index < k_number_of_users; text_chat_user_index++)
	{
		new_hud_create_text_chat_widget(new_hud_get_persistent_user_state(text_chat_user_index));
	}
}

void new_hud_dispose_from_old_map(void)
{
}

void new_hud_update(void)
{
	word updated_users = 0;

	new_hud_cinematic_fade_update();

	long user_index;
	for (user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		SET_FLAG(updated_users, user_index, true);
		new_hud_update_user(user_index);
	}

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (!TEST_FLAG(updated_users, user_index))
		{
			s_new_hud_persistent_user_state *user_state = new_hud_get_persistent_user_state(user_index);
			long sound_flags = 0;
			hud_play_sound(user_index, sound_flags, &hud_globals->sounds, user_state->sound_handles, &user_state->sound_flags);
		}
	}
}

void hud_get_string(string_id id, c_static_wchar_string<512> *out_string)
{
	out_string->clear();
	if (hud_globals != NULL && hud_globals->hud_strings.index != NONE)
	{
		string_list_get_normal_string(hud_globals->hud_strings.index, id, out_string);
	}
}

s_new_hud_persistent_user_state *new_hud_get_persistent_user_state(long user_index)
{
	match_assert(THIS_FILE, 298, user_index>=0 && user_index<k_number_of_users);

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

void set_global_hud_quantity(long quantity)
{
	new_hud_globals->global_hud_quantity = quantity;
}

long get_global_hud_quantity(void)
{
	return new_hud_globals->global_hud_quantity;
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

long get_global_hud_emblem_player_index(void)
{
	return new_hud_globals->emblem_player_index;
}

void set_global_hud_betrayer_index(long betrayer_index)
{
	new_hud_globals->betrayer_index = betrayer_index;
}

long get_global_hud_betrayer_index(void)
{
	return new_hud_globals->betrayer_index;
}

void set_global_hud_player_appearance(s_player_appearance const *new_player_appearance)
{
	match_assert(THIS_FILE, 392, new_player_appearance);

	real_rgb_color colors[4];
	network_get_player_colors(NONE, false, new_player_appearance, colors);

	for (long i = 0; i < 4; i++)
	{
		new_hud_get_shader_extern_info()->change_colors[i] = real_rgb_color_to_pixel32(&colors[i]);
	}

	new_hud_get_shader_extern_info()->change_color_count = 4;
	new_hud_globals->player_appearance = *new_player_appearance;
}

s_player_appearance const *get_global_hud_player_appearance(void)
{
	return &new_hud_globals->player_appearance;
}

void set_global_hud_player_rank_index(short new_rank_index)
{
	match_assert(THIS_FILE, 420, new_rank_index==NONE || IN_RANGE(new_rank_index, 0, k_player_rank_index_count-1));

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

void new_hud_draw_screen(void)
{
	if (new_hud_should_draw_screen())
	{
		long user_index = render.user_index;
		long player_index = player_index_from_user_index(user_index);
		set_global_hud_fade(user_index, game_engine_hud_get_fade(user_index) * new_hud_get_cinematic_fade());

		render_layer_begin(_render_layer_hud);

		if (!game_engine_running() || game_engine_hud_should_render_messages(player_index))
		{
			s_new_hud_temporary_user_state temporary_user_state;
			new_hud_build_temporary_user_state(user_index, &temporary_user_state);

			if (new_hud_are_huds_cached(user_index, &temporary_user_state))
			{
				new_hud_draw_huds(user_index, &temporary_user_state);
				if (!game_is_campaign() && new_hud_globals->text_chat_enabled)
				{
					new_hud_render_text_chat(new_hud_get_persistent_user_state(user_index), &temporary_user_state);
				}
				csmemcpy(&new_hud_last_known_good_user_states[user_index], &temporary_user_state, sizeof(temporary_user_state));
			}
			else
			{
				new_hud_draw_huds(user_index, &new_hud_last_known_good_user_states[user_index]);
				if (!game_is_campaign() && new_hud_globals->text_chat_enabled)
				{
					new_hud_render_text_chat(new_hud_get_persistent_user_state(user_index), &temporary_user_state);
				}
			}

			if (game_engine_hud_should_render_motion_sensor(player_index) && temporary_user_state.zoom_level == NONE)
			{
				real_point2d anchor;
				new_hud_get_anchor_position(_hud_widget_anchor_motion_sensor, &anchor);

				point2d screen_position;
				screen_position.x = (short)anchor.x;
				screen_position.y = (short)anchor.y;

				motion_sensor_draw_screen(user_index, false, &screen_position);
			}

			game_engine_render_nav_points(user_index);
			new_hud_render_dashlights(user_index);
			player_training_render_screen(user_index);
		}

		game_engine_render_ui();
		render_layer_end();
		new_hud_globals->current_temporary_user_state = NULL;
	}
	else
	{
		new_hud_clear_user_last_known_good(render.user_index);
	}

	game_engine_render_debug();
}

static bool new_hud_should_draw_screen(void)
{
	long user_index = render.user_index;
	bool should_draw = true;

	if (director_get_perspective(user_index) == _director_perspective_neutral && !director_in_dead_cam(user_index))
	{
		should_draw = false;
	}
	else if (director_get_perspective(user_index) == _director_perspective_scripted)
	{
		should_draw = false;
	}

	should_draw = should_draw && new_hud_globals->show_hud && !ice_cream_flavor_available(_ice_cream_flavor_blind);

	return should_draw;
}

static bool new_hud_are_huds_cached(long user_index, s_new_hud_temporary_user_state *temporary_user_state)
{
	bool cached = true;
	new_hud_globals->current_temporary_user_state = temporary_user_state;

	if (temporary_user_state->backpack_weapon_hud_index != NONE && !new_hud_hud_is_cached(user_index, temporary_user_state->backpack_weapon_hud_index, temporary_user_state, _hud_role_backpack_weapon))
	{
		cached = false;
	}
	if (temporary_user_state->parent_weapon_hud_index != NONE && !new_hud_hud_is_cached(user_index, temporary_user_state->parent_weapon_hud_index, temporary_user_state, _hud_role_parent_weapon))
	{
		cached = false;
	}
	if (temporary_user_state->primary_weapon_hud_index != NONE && !new_hud_hud_is_cached(user_index, temporary_user_state->primary_weapon_hud_index, temporary_user_state, _hud_role_primary_weapon))
	{
		cached = false;
	}
	if (temporary_user_state->secondary_weapon_hud_index != NONE && !new_hud_hud_is_cached(user_index, temporary_user_state->secondary_weapon_hud_index, temporary_user_state, _hud_role_secondary_weapon))
	{
		cached = false;
	}
	if (temporary_user_state->backpack_weapon_hud_index != NONE && !new_hud_hud_is_cached(user_index, temporary_user_state->backpack_weapon_hud_index, temporary_user_state, _hud_role_backpack_weapon))
	{
		cached = false;
	}
	if (temporary_user_state->game_engine_hud_index != NONE && !new_hud_hud_is_cached(user_index, temporary_user_state->game_engine_hud_index, temporary_user_state, _hud_role_none))
	{
		cached = false;
	}
	if (temporary_user_state->unit_hud_index != NONE && !new_hud_hud_is_cached(user_index, temporary_user_state->unit_hud_index, temporary_user_state, _hud_role_none))
	{
		cached = false;
	}
	if (temporary_user_state->seat_hud_index != NONE && !new_hud_hud_is_cached(user_index, temporary_user_state->seat_hud_index, temporary_user_state, _hud_role_none))
	{
		cached = false;
	}

	return cached;
}

static void new_hud_draw_huds(long user_index, s_new_hud_temporary_user_state *temporary_user_state)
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

void new_hud_get_anchor_position(long anchor, real_point2d *position)
{
	switch (anchor)
	{
	case _hud_widget_anchor_health_and_shield:
		set_real_point2d(position, (real)render.camera.window_bounds.x1 - new_hud_safe_area_offset, (real)render.camera.window_bounds.y0 + new_hud_safe_area_offset);
		break;
	case _hud_widget_anchor_weapon_hud:
		set_real_point2d(position, (real)render.camera.window_bounds.x0 + new_hud_safe_area_offset, (real)render.camera.window_bounds.y0 + new_hud_safe_area_offset);
		break;
	case _hud_widget_anchor_motion_sensor:
		set_real_point2d(position, (real)render.camera.window_bounds.x0 + new_hud_safe_area_offset, (real)render.camera.window_bounds.y1 - new_hud_safe_area_offset);
		break;
	case _hud_widget_anchor_scoreboard:
		set_real_point2d(position, (real)render.camera.window_bounds.x1 - new_hud_safe_area_offset, (real)render.camera.window_bounds.y1 - new_hud_safe_area_offset);
		break;
	case _hud_widget_anchor_crosshair:
		{
			long unit_index = USER_GET_UNIT_INDEX(render.user_index);

			position->x = (real)((render.camera.window_bounds.x1 + render.camera.window_bounds.x0) / 2);
			position->y = (real)((render.camera.window_bounds.y1 + render.camera.window_bounds.y0) / 2);

			if (unit_index != NONE && director_get_perspective(render.user_index) == _director_perspective_first_person)
			{
				if (false)
				{
					long y_offsets[4] = { 248, 124, 121, 228 };
					long size = new_hud_get_current_user_size(_hud_widget_anchor_crosshair);
					if (rasterizer_get_is_widescreen() && size == _hud_size_halfscreen)
					{
						size = 3;
					}
					position->y = (real)(render.camera.window_bounds.y0 + y_offsets[size]);
				}

				if (true)
				{
					real offset = observer_get_camera(render.user_index)->magic_crosshair_offset;
					real_point3d world_point;
					real_point3d view_point;
					real_point2d screen_pos;

					point_from_line3d(&render.camera.position, &render.camera.forward, 1.0f, &world_point);
					point_from_line3d(&world_point, &render.camera.up, -offset, &world_point);
					matrix4x3_transform_point(&render.projection.world_to_view, &world_point, &view_point);
					if (render_camera_view_to_screen(&render.camera, &render.projection, NULL, &view_point, &screen_pos))
					{
						position->y = screen_pos.y;
					}
				}

				if (false)
				{
					long local_unit_index = USER_GET_UNIT_INDEX(render.user_index);
					if (local_unit_index != NONE)
					{
						unit_datum *unit = unit_get(local_unit_index);
						real_point3d world_point;
						real_point3d view_point;
						real_point2d screen_pos;

						set_real_point3d(
							&world_point,
							render.camera.position.x + 5.0f * unit->unit.aiming_vector.i,
							render.camera.position.y + 5.0f * unit->unit.aiming_vector.j,
							render.camera.position.z + 5.0f * unit->unit.aiming_vector.k);
						matrix4x3_transform_point(&render.projection.world_to_view, &world_point, &view_point);
						if (render_camera_view_to_screen(&render.camera, &render.projection, NULL, &view_point, &screen_pos))
						{
							long breakpoint = 0;
							breakpoint++;
						}
					}
				}
			}

			position->x = floor(position->x + 0.5f);
			position->y = floor(position->y + 0.5f);
		}
		break;
	case _hud_widget_anchor_lock_on_target:
		if (new_hud_globals->current_temporary_user_state->primary_weapon.locking || new_hud_globals->current_temporary_user_state->primary_weapon.locked)
		{
			real_point3d view_point;
			real_point2d screen_point;

			matrix4x3_transform_point(&render.projection.world_to_view, &new_hud_globals->current_temporary_user_state->primary_weapon.lock_point, &view_point);
			normalize3d((real_vector3d *)&view_point);
			if (render_camera_view_to_screen(&render.camera, &render.projection, NULL, &view_point, &screen_point))
			{
				position->x = floor(screen_point.x + 0.5f);
				position->y = floor(screen_point.y + 0.5f);
			}
			else
			{
				set_real_point2d(position, 10000.0f, 10000.0f);
			}
		}
		else
		{
			set_real_point2d(position, 10000.0f, 10000.0f);
		}
		break;
	default:
		match_unreachable(THIS_FILE, 895);
		break;
	}
}

void new_hud_build_temporary_user_state(long user_index, s_new_hud_temporary_user_state *temporary_user_state)
{
	match_assert(THIS_FILE, 903, temporary_user_state);

	csmemset(temporary_user_state, 0, sizeof(s_new_hud_temporary_user_state));
	temporary_user_state->unit_hud_index = NONE;
	temporary_user_state->seat_hud_index = NONE;
	temporary_user_state->parent_weapon_hud_index = NONE;
	temporary_user_state->primary_weapon_hud_index = NONE;
	temporary_user_state->secondary_weapon_hud_index = NONE;
	temporary_user_state->backpack_weapon_hud_index = NONE;
	temporary_user_state->game_engine_hud_index = NONE;

	long player_index = player_index_from_user_index(user_index);
	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);
			bool disable_unit_weapons = false;
			unit_interface_state unit_state_data;
			unit_build_unit_interface_state(player->unit_index, &unit_state_data);

			s_aim_assist_targeting_result *aim_assist_targeting_data = &unit->unit.aim_assist_data;

			temporary_user_state->has_unit = true;
			temporary_user_state->primary_autoaim_level = aim_assist_targeting_data->primary_autoaim_level;
			temporary_user_state->secondary_autoaim_level = aim_assist_targeting_data->secondary_autoaim_level;
			temporary_user_state->body_vitality = unit->object.body_vitality;
			temporary_user_state->shield_vitality = unit->object.shield_vitality;
			temporary_user_state->current_grenade_type = unit_get_current_grenade_type(player->unit_index);
			temporary_user_state->current_grenade_count = unit_get_grenade_count(player->unit_index, unit_get_current_grenade_type(player->unit_index));
			temporary_user_state->is_single_wielding = unit_state_data.is_single_wielding;
			temporary_user_state->is_dual_wielding = unit_state_data.is_dual_wielding;
			temporary_user_state->zoom_level = unit_get_zoom_level(player->unit_index);
			temporary_user_state->grenades_disabled = unit_state_data.grenades_disabled;
			temporary_user_state->frag_grenade_count = unit_get_grenade_count(player->unit_index, _unit_grenade_human_fragmentation);
			temporary_user_state->plasma_grenade_count = unit_get_grenade_count(player->unit_index, _unit_grenade_covenant_plasma);
			temporary_user_state->unit_damage_flags = unit->object.damage_flags.get_unsafe();
			temporary_user_state->binoculars_enabled = false;

			if (temporary_user_state->zoom_level != NONE)
			{
				if (unit_get_current_primary_weapon(player->unit_index) != NONE &&
					!weapon_can_zoom(unit_get_current_primary_weapon(player->unit_index)))
				{
					temporary_user_state->binoculars_enabled = true;
				}
			}

			temporary_user_state->should_render_motion_sensor = game_engine_hud_should_render_motion_sensor(player_index);
			temporary_user_state->player_has_shield = game_engine_player_has_shield(player_index);
			temporary_user_state->arbiter_camouflage_meter = unit_arbiter_active_camouflage_meter(player->unit_index);

			temporary_user_state->unit_hud_index = unit_definition_get_active_new_hud_index(unit_definition_get(unit->definition_index), game_is_multiplayer());
			temporary_user_state->text_chat.has_no_dead_unit = player->dead_unit_index == NONE;
			temporary_user_state->text_chat.team_only = player->text_chat_destination == 2;
			temporary_user_state->text_chat.hidden = false;

			if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
			{
				unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
				unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
				unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 976, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
				unit_interface_state parent_unit_state_data;
				unit_build_unit_interface_state(unit->object.parent_object_index, &parent_unit_state_data);

				temporary_user_state->in_vehicle = true;
				temporary_user_state->seat_hud_index = unit_definition_get_seat_active_new_hud_index(unit_definition_get(parent_unit->definition_index), unit->unit.parent_seat_index, game_is_multiplayer());

				if (!parent_seat->flags.test(_unit_seat_allows_weapons_bit))
				{
					disable_unit_weapons = true;
				}

				if (parent_seat->flags.test(_unit_seat_gunner_bit))
				{
					long weapon_index = unit_get_current_primary_weapon(unit->object.parent_object_index);
					if (weapon_index == NONE)
					{
						long child_index = parent_unit->object.first_child_object_index;
						while (child_index != NONE)
						{
							object_datum *child = object_get(child_index);
							if (child->object.flags.test(_object_created_with_parent_bit) && TEST_FLAG(_object_mask_unit, child->object.object_identifier.get_type()))
							{
								unit_definition *child_definition = unit_definition_get(child->definition_index);
								if (child_definition->unit.flags.test(_unit_turret_receives_parent_gunner_bit))
								{
									weapon_index = unit_get_current_primary_weapon(child_index);
									if (weapon_index != NONE)
									{
										break;
									}
								}
							}
							child_index = child->object.next_object_index;
						}
					}

					if (weapon_index != NONE)
					{
						new_hud_build_temporary_weapon_state(weapon_index, &temporary_user_state->parent_weapon_hud_index, &temporary_user_state->parent_weapon);
					}
				}
			}

			if (!disable_unit_weapons && unit_get_current_primary_weapon(player->unit_index) != NONE)
			{
				long weapon_index = unit_get_current_primary_weapon(player->unit_index);
				new_hud_build_temporary_weapon_state(weapon_index, &temporary_user_state->primary_weapon_hud_index, &temporary_user_state->primary_weapon);
			}

			if (!disable_unit_weapons && unit_get_current_secondary_weapon(player->unit_index) != NONE)
			{
				long weapon_index = unit_get_current_secondary_weapon(player->unit_index);
				new_hud_build_temporary_weapon_state(weapon_index, &temporary_user_state->secondary_weapon_hud_index, &temporary_user_state->secondary_weapon);
			}

			if (!disable_unit_weapons && unit_get_current_secondary_weapon(player->unit_index) != NONE)
			{
				long weapon_index = unit_get_current_secondary_weapon(player->unit_index);
				new_hud_build_temporary_weapon_state(weapon_index, &temporary_user_state->secondary_weapon_hud_index, &temporary_user_state->secondary_weapon);
			}

			long must_be_readied_weapon_slot = unit_inventory_get_must_be_readied_weapon(player->unit_index);
			long backpack_weapon_index = unit_get_current_backpack_weapon(player->unit_index);
			if (must_be_readied_weapon_slot != NONE)
			{
				long inventory_index;
				long last_used_time = NONE;
				backpack_weapon_index = NONE;
				for (inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
				{
					if (inventory_index != must_be_readied_weapon_slot && unit->unit.weapon_object_indices[inventory_index] != NONE)
					{
						long used_time = unit->unit.weapon_last_used_at_game_time[inventory_index];
						if (used_time > last_used_time)
						{
							last_used_time = used_time;
							backpack_weapon_index = unit->unit.weapon_object_indices[inventory_index];
						}
					}
				}
			}

			if (!disable_unit_weapons && backpack_weapon_index != NONE)
			{
				new_hud_build_temporary_weapon_state(backpack_weapon_index, &temporary_user_state->backpack_weapon_hud_index, &temporary_user_state->backpack_weapon);
			}

			new_hud_study_autoaim(player->unit_index, temporary_user_state);
		}

		if (game_engine_running())
		{
			s_game_globals *game_globals = scenario_get_game_globals();
			s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
			s_multiplayer_runtime_globals_definition *universal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1116, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

			temporary_user_state->game_mode = game_engine_has_teams() ? _hud_game_mode_team_game : _hud_game_mode_free_for_all;

			game_engine_interface_state game_engine_state_data;
			if (game_engine_get_hud_interface_state(user_index, &game_engine_state_data))
			{
				temporary_user_state->game_engine_valid = true;
				temporary_user_state->game_engine_hud_index = universal->hud_definition.index;
				temporary_user_state->timed_game = game_engine_state_data.timed_game;
				ustrnzcpy(temporary_user_state->time_left_string, game_engine_state_data.time_left_string, 8);
				temporary_user_state->has_teams = game_engine_state_data.has_teams;
				temporary_user_state->friendly_over_enemy = game_engine_state_data.friendly_over_enemy;
				temporary_user_state->enemy_score_available = game_engine_state_data.enemy_score_available;
				temporary_user_state->arming_meter_available = game_engine_state_data.arming_meter_available;
				temporary_user_state->arming_meter_fraction = game_engine_state_data.arming_meter_fraction;
				ustrnzcpy(temporary_user_state->variant_name_string, game_engine_state_data.variant_name_string, 32);
				temporary_user_state->friendly_player_index = game_engine_state_data.friendly_player_index;
				temporary_user_state->friendly_color = game_engine_state_data.friendly_color;
				ustrnzcpy(temporary_user_state->friendly_score_string, game_engine_state_data.friendly_score_string, 8);

				temporary_user_state->friendly_score_fraction = game_engine_state_data.score_max == 0
					? (real)game_engine_state_data.friendly_score / (real)MAX(game_engine_state_data.friendly_score, MAX(game_engine_state_data.enemy_score, 1))
					: (real)game_engine_state_data.friendly_score / (real)game_engine_state_data.score_max;

				if (game_engine_state_data.enemy_score_available)
				{
					temporary_user_state->enemy_player_index = game_engine_state_data.enemy_player_index;
					temporary_user_state->enemy_color = game_engine_state_data.enemy_color;
					ustrnzcpy(temporary_user_state->enemy_score_string, game_engine_state_data.enemy_score_string, 8);

					temporary_user_state->enemy_score_fraction = game_engine_state_data.score_max == 0
						? (real)game_engine_state_data.enemy_score / (real)MAX(game_engine_state_data.friendly_score, MAX(game_engine_state_data.enemy_score, 1))
						: (real)game_engine_state_data.enemy_score / (real)game_engine_state_data.score_max;
				}

				temporary_user_state->territory_count = game_engine_state_data.territory_count;
				for (long i = 0; i < temporary_user_state->territory_count; i++)
				{
					temporary_user_state->territory_colors[i] = game_engine_state_data.territory_colors[i];
					temporary_user_state->territory_thetas[i] = game_engine_state_data.territory_thetas[i];
				}
			}
			else
			{
				temporary_user_state->game_engine_valid = false;
			}

			temporary_user_state->talking_player_index = game_engine_get_current_talker(user_index);
			temporary_user_state->talking_player_available = temporary_user_state->talking_player_index != NONE;
			new_hud_build_text_chat_state(temporary_user_state);
		}
		else
		{
			csmemset(&temporary_user_state->game_engine_valid, 0, offsetof(s_new_hud_temporary_user_state, text_chat_input_definition) - offsetof(s_new_hud_temporary_user_state, game_engine_valid));
			temporary_user_state->game_engine_valid = true;
			temporary_user_state->game_mode = game_is_cooperative() ? _hud_game_mode_campaign_coop : _hud_game_mode_campaign_solo;
		}
	}

	new_hud_build_temporary_user_state_flags(user_index, temporary_user_state);
}

bool new_hud_hud_is_cached(long user_index, long hud_definition_index, s_new_hud_temporary_user_state *temporary_user_state, long hud_role)
{
	s_new_hud_definition *definition = new_hud_definition_get(hud_definition_index);
	match_assert(THIS_FILE, 1330, definition);

	bool is_cached = true;
	s_new_hud_temporary_weapon_state *weapon_state;
	word unit_state_flags = 0;
	word extra_flags = 0;
	word weapon_state_flags = 0;
	word game_engine_state_flags = 0;

	new_hud_prepare_hud(user_index, hud_definition_index, temporary_user_state, hud_role, &weapon_state, &unit_state_flags, &extra_flags, &weapon_state_flags, &game_engine_state_flags);

	{
		long screen_effect_widget_index;
		long screen_effect_widget_count = definition->screen_effect_widgets.count;
		for (screen_effect_widget_index = 0; screen_effect_widget_index < screen_effect_widget_count; screen_effect_widget_index++)
		{
			s_hud_screen_effect_widget_definition *widget = TAG_BLOCK_GET_ELEMENT(&definition->screen_effect_widgets, screen_effect_widget_index, s_hud_screen_effect_widget_definition);
			if (new_hud_should_draw_widget(user_index, weapon_state, &widget->state, unit_state_flags, extra_flags, weapon_state_flags, game_engine_state_flags))
			{
				real inputs[k_hud_widget_input_count];
				new_hud_get_inputs(user_index, temporary_user_state, weapon_state, &widget->state, &widget->inputs, inputs);
				if (!new_hud_is_screen_effect_widget_cached(user_index, temporary_user_state, widget, inputs))
				{
					is_cached = false;
				}
			}
		}

		long bitmap_widget_index;
		long bitmap_widget_count = definition->bitmap_widgets.count;
		for (bitmap_widget_index = 0; bitmap_widget_index < bitmap_widget_count; bitmap_widget_index++)
		{
			s_hud_bitmap_widget_definition *widget = TAG_BLOCK_GET_ELEMENT(&definition->bitmap_widgets, bitmap_widget_index, s_hud_bitmap_widget_definition);
			if (new_hud_should_draw_widget(user_index, weapon_state, &widget->state, unit_state_flags, extra_flags, weapon_state_flags, game_engine_state_flags))
			{
				real inputs[k_hud_widget_input_count];
				new_hud_get_inputs(user_index, temporary_user_state, weapon_state, &widget->state, &widget->inputs, inputs);
				if (!new_hud_is_bitmap_widget_cached(user_index, temporary_user_state, widget))
				{
					is_cached = false;
				}
			}
		}

		long text_widget_index;
		long text_widget_count = definition->text_widgets.count;
		for (text_widget_index = 0; text_widget_index < text_widget_count; text_widget_index++)
		{
			s_hud_text_widget_definition *widget = TAG_BLOCK_GET_ELEMENT(&definition->text_widgets, text_widget_index, s_hud_text_widget_definition);
			if (new_hud_should_draw_widget(user_index, weapon_state, &widget->state, unit_state_flags, extra_flags, weapon_state_flags, game_engine_state_flags))
			{
				real inputs[k_hud_widget_input_count];
				new_hud_get_inputs(user_index, temporary_user_state, weapon_state, &widget->state, &widget->inputs, inputs);
				if (!new_hud_is_text_widget_cached(user_index, temporary_user_state, widget, inputs))
				{
					is_cached = false;
				}
			}
		}
	}

	return is_cached;
}

static void new_hud_prepare_hud(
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

void new_hud_draw_hud(long user_index, long hud_definition_index, s_new_hud_temporary_user_state *temporary_user_state, long hud_role)
{
	s_new_hud_definition *definition = new_hud_definition_get(hud_definition_index);
	match_assert(THIS_FILE, 1418, definition);

	s_new_hud_temporary_weapon_state *weapon_state;
	word unit_state_flags = 0;
	word extra_flags = 0;
	word weapon_state_flags = 0;
	word game_engine_state_flags = 0;

	new_hud_prepare_hud(user_index, hud_definition_index, temporary_user_state, hud_role, &weapon_state, &unit_state_flags, &extra_flags, &weapon_state_flags, &game_engine_state_flags);

	{
		long bitmap_widget_index;
		long bitmap_widget_count = definition->bitmap_widgets.count;
		for (bitmap_widget_index = 0; bitmap_widget_index < bitmap_widget_count; bitmap_widget_index++)
		{
			s_hud_bitmap_widget_definition *widget = TAG_BLOCK_GET_ELEMENT(&definition->bitmap_widgets, bitmap_widget_index, s_hud_bitmap_widget_definition);
			if (new_hud_should_draw_widget(user_index, weapon_state, &widget->state, unit_state_flags, extra_flags, weapon_state_flags, game_engine_state_flags))
			{
				real inputs[k_hud_widget_input_count];
				new_hud_get_inputs(user_index, temporary_user_state, weapon_state, &widget->state, &widget->inputs, inputs);
				new_hud_draw_bitmap_widget(user_index, temporary_user_state, widget, inputs);
			}
		}

		long text_widget_index;
		long text_widget_count = definition->text_widgets.count;
		for (text_widget_index = 0; text_widget_index < text_widget_count; text_widget_index++)
		{
			s_hud_text_widget_definition *widget = TAG_BLOCK_GET_ELEMENT(&definition->text_widgets, text_widget_index, s_hud_text_widget_definition);
			if (new_hud_should_draw_widget(user_index, weapon_state, &widget->state, unit_state_flags, extra_flags, weapon_state_flags, game_engine_state_flags))
			{
				real inputs[k_hud_widget_input_count];
				new_hud_get_inputs(user_index, temporary_user_state, weapon_state, &widget->state, &widget->inputs, inputs);
				new_hud_draw_text_widget(user_index, temporary_user_state, widget, inputs);
			}
		}
	}
}

long new_hud_get_current_user_size(long anchor)
{
	long size = _hud_size_fullscreen;

	if (rectangle2d_width(&render.camera.viewport_bounds) < 640 || rectangle2d_height(&render.camera.viewport_bounds) < 480)
	{
		if (rectangle2d_width(&render.camera.viewport_bounds) < 640 && rectangle2d_height(&render.camera.viewport_bounds) < 480)
		{
			size = _hud_size_quarterscreen;
		}
		else
		{
			size = _hud_size_halfscreen;
			if (rasterizer_get_is_widescreen() && anchor == _hud_widget_anchor_scoreboard)
			{
				size = _hud_size_quarterscreen;
			}
		}
	}

	return size;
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

static void new_hud_update_user(long user_index)
{
	s_new_hud_persistent_user_state *user_state = new_hud_get_persistent_user_state(user_index);

	new_hud_update_user_dashlights(user_index);

	s_new_hud_temporary_user_state temporary_user_state;
	new_hud_build_temporary_user_state(user_index, &temporary_user_state);
	new_hud_update_sounds(user_index, &temporary_user_state);
	new_hud_update_text_chat();

	if (temporary_user_state.game_engine_valid)
	{
		real target = temporary_user_state.friendly_over_enemy ? 1.0f : 0.0f;
		if (user_state->winning_fraction != target)
		{
			real step = 2.0f / (real)game_tick_rate();
			if (user_state->winning_fraction < target)
			{
				user_state->winning_fraction = MIN(user_state->winning_fraction + step, 1.0f);
			}
			else
			{
				user_state->winning_fraction = MAX(user_state->winning_fraction - step, 0.0f);
			}
		}
	}

	long unit_index = USER_GET_UNIT_INDEX(user_index);
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		if (user_state->last_shield > unit->object.shield_vitality)
		{
			if (user_state->shield_damage_time < 0.0f || user_state->shield_damage_time > 1.0f)
			{
				user_state->last_shield_time = game_time_get();
			}

			if (game_ticks_to_seconds((real)(game_time_get() - user_state->last_shield_time)) < 0.5f)
			{
				user_state->shield_damage_time = 0.0f;
			}
			else
			{
				user_state->last_shield = unit->object.shield_vitality;
				user_state->shield_damage_time += game_ticks_to_seconds((real)(game_time_get() - user_state->last_shield_time));
				user_state->last_shield_time = game_time_get();
			}
		}
		else if (user_state->last_shield < unit->object.shield_vitality)
		{
			user_state->last_shield = unit->object.shield_vitality;
			user_state->shield_damage_time = -1.0f;
			user_state->last_shield_time = game_time_get();
		}
		else
		{
			user_state->last_shield = unit->object.shield_vitality;
			if (user_state->shield_damage_time > 0.0f)
			{
				user_state->shield_damage_time += game_ticks_to_seconds((real)(game_time_get() - user_state->last_shield_time));
			}
			user_state->last_shield_time = game_time_get();
		}
	}

	if (temporary_user_state.primary_weapon_hud_index != NONE)
	{
		new_hud_update_user_weapon_dashlights(user_index, &temporary_user_state, &user_state->primary_weapon, temporary_user_state.primary_weapon_hud_index, &temporary_user_state.primary_weapon);
	}
	if (temporary_user_state.secondary_weapon_hud_index != NONE)
	{
		new_hud_update_user_weapon_dashlights(user_index, &temporary_user_state, &user_state->secondary_weapon, temporary_user_state.secondary_weapon_hud_index, &temporary_user_state.secondary_weapon);
	}
}

static void new_hud_update_sounds(long user_index, s_new_hud_temporary_user_state *temporary_user_state)
{
	s_new_hud_persistent_user_state *user_state = new_hud_get_persistent_user_state(user_index);
	long sound_flags = 0;

	if (TEST_FLAG(temporary_user_state->unit_damage_flags, _object_dead_bit) || temporary_user_state->body_vitality <= 0.0f)
	{
	}
	else if (!cinematic_in_progress())
	{
		if (user_state->last_shield != -1.0f && game_engine_player_has_shield(player_index_from_user_index(user_index)))
		{
			SET_FLAG(sound_flags, _hud_sound_shield_recharging_bit, TEST_FLAG(temporary_user_state->unit_damage_flags, _object_shield_charging_bit));
			SET_FLAG(sound_flags, _hud_sound_shield_damaged_bit, user_state->last_shield > temporary_user_state->shield_vitality);
			SET_FLAG(sound_flags, _hud_sound_shield_low_bit, temporary_user_state->shield_vitality < k_player_vitality_hud_beeps && temporary_user_state->shield_vitality > 0.0f);
			SET_FLAG(sound_flags, _hud_sound_shield_empty_bit, temporary_user_state->shield_vitality == 0.0f);
			SET_FLAG(sound_flags, _hud_sound_rocket_locking_bit, temporary_user_state->primary_weapon.locking);
			SET_FLAG(sound_flags, _hud_sound_rocket_locked_bit, temporary_user_state->primary_weapon.locked);
		}

		if (game_is_multiplayer() && temporary_user_state->shield_vitality >= 1.0f)
		{
			SET_FLAG(sound_flags, _hud_sound_shield_damaged_bit, false);
		}
	}

	hud_play_sound(user_index, sound_flags, &hud_globals->sounds, user_state->sound_handles, &user_state->sound_flags);
}

static void new_hud_update_user_weapon_dashlights(
	long user_index,
	s_new_hud_temporary_user_state *temporary_user_state,
	s_new_hud_persistent_weapon_state *persistent_weapon_state,
	long hud_definition_index,
	s_new_hud_temporary_weapon_state *temporary_weapon_state)
{
	real repeat_seconds = 5.0f;

	if (temporary_weapon_state->weapon_index != persistent_weapon_state->weapon_index)
	{
		persistent_weapon_state->state = _hud_weapon_warning_none;
		persistent_weapon_state->weapon_index = temporary_weapon_state->weapon_index;
	}

	if (hud_definition_index != NONE)
	{
		s_new_hud_definition *new_hud_definition = new_hud_definition_get(hud_definition_index);
		match_assert(THIS_FILE, 1700, new_hud_definition);

		char old_state = persistent_weapon_state->state;
		char new_state = _hud_weapon_warning_none;

		if (temporary_weapon_state->rounds_loaded_maximum == 0)
		{
			if ((1.0f - temporary_weapon_state->age) * 100.0f <= new_hud_definition->dashlight_data.low_battery_cutoff)
			{
				new_state = _hud_weapon_warning_low_battery;
			}
		}
		else if (temporary_weapon_state->rounds_loaded <= new_hud_definition->dashlight_data.low_clip_cutoff)
		{
			new_state = _hud_weapon_warning_low_ammo;
		}

		if (new_state != old_state && new_state != _hud_weapon_warning_none)
		{
			long dashlight_index = new_hud_weapon_choose_dashlight_index(hud_definition_index, temporary_weapon_state);
			if (dashlight_index != NONE)
			{
				new_hud_pulse_dashlight(user_index, dashlight_index, 3, NONE);
			}
			persistent_weapon_state->pulse_timer_ticks = (word)game_seconds_to_ticks_round(repeat_seconds);
		}

		if (new_state != _hud_weapon_warning_none)
		{
			persistent_weapon_state->pulse_timer_ticks--;
			if (persistent_weapon_state->pulse_timer_ticks <= 0)
			{
				long dashlight_index = new_hud_weapon_choose_dashlight_index(hud_definition_index, temporary_weapon_state);
				persistent_weapon_state->pulse_timer_ticks = (word)game_seconds_to_ticks_round(repeat_seconds);
				if (dashlight_index != NONE)
				{
					new_hud_pulse_dashlight(user_index, dashlight_index, 1, NONE);
				}
			}
		}

		if (new_state != _hud_weapon_warning_none && temporary_weapon_state->rounds_loaded_maximum != 0 && temporary_weapon_state->fired)
		{
			if (temporary_weapon_state->rounds_inventory == 0)
			{
				new_hud_pulse_dashlight(user_index, _hud_dashlight_empty_ammo, 1, NONE);
				persistent_weapon_state->pulse_timer_ticks = (word)game_seconds_to_ticks_round(repeat_seconds);
			}
			else if (temporary_weapon_state->rounds_inventory <= new_hud_definition->dashlight_data.low_ammo_cutoff && !temporary_weapon_state->reloading)
			{
				new_hud_pulse_dashlight(user_index, _hud_dashlight_low_ammo, 1, NONE);
				persistent_weapon_state->pulse_timer_ticks = (word)game_seconds_to_ticks_round(repeat_seconds);
			}
		}

		if (new_state != _hud_weapon_warning_none && temporary_weapon_state->rounds_inventory_maximum == 0 && temporary_weapon_state->fired)
		{
			if (100 - PIN(real_to_long_chop(100.0f * temporary_weapon_state->age), 0, 100) == 0)
			{
				new_hud_pulse_dashlight(user_index, _hud_dashlight_empty_battery, 1, NONE);
				persistent_weapon_state->pulse_timer_ticks = (word)game_seconds_to_ticks_round(repeat_seconds);
			}
			else if ((1.0f - temporary_weapon_state->age) * 100.0f <= new_hud_definition->dashlight_data.low_battery_cutoff)
			{
				new_hud_pulse_dashlight(user_index, _hud_dashlight_low_battery, 1, NONE);
				persistent_weapon_state->pulse_timer_ticks = (word)game_seconds_to_ticks_round(repeat_seconds);
			}
		}

		persistent_weapon_state->state = new_state;
	}
}

void new_hud_clear_all_last_known_good(void)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		new_hud_clear_user_last_known_good(user_index);

		s_new_hud_persistent_text_chat_state *text_chat = &new_hud_globals->user_states[user_index].text_chat;
		if (text_chat->widget != NULL)
		{
			delete text_chat->widget;
		}
		text_chat->widget = NULL;
		text_chat->input_definition = NULL;
		text_chat->display_definition = NULL;
	}
}

void new_hud_clear_user_last_known_good(long user_index)
{
	csmemset(&new_hud_last_known_good_user_states[user_index], 0, sizeof(s_new_hud_temporary_user_state));
	new_hud_last_known_good_user_states[user_index].unit_hud_index = NONE;
	new_hud_last_known_good_user_states[user_index].seat_hud_index = NONE;
	new_hud_last_known_good_user_states[user_index].parent_weapon_hud_index = NONE;
	new_hud_last_known_good_user_states[user_index].primary_weapon_hud_index = NONE;
	new_hud_last_known_good_user_states[user_index].secondary_weapon_hud_index = NONE;
	new_hud_last_known_good_user_states[user_index].backpack_weapon_hud_index = NONE;
	new_hud_last_known_good_user_states[user_index].game_engine_hud_index = NONE;
}

void new_hud_build_temporary_user_state_flags(long user_index, s_new_hud_temporary_user_state *temporary_user_state)
{
}

static bool new_hud_should_draw_widget(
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

static void new_hud_get_inputs(
	long user_index,
	s_new_hud_temporary_user_state *temporary_user_state,
	s_new_hud_temporary_weapon_state *weapon_state,
	s_hud_widget_state_definition *state,
	s_hud_widget_inputs_definition *widget_inputs,
	real *out_inputs)
{
	for (long i = 0; i < k_hud_widget_input_count; i++)
	{
		real value = 0.0f;

		switch (match_assert_return(THIS_FILE, 1877, widget_inputs)->inputs[i])
		{
		case _hud_widget_input_basic_zero:
			value = 0.0f;
			break;
		case _hud_widget_input_basic_one:
			value = 1.0f;
			break;
		case _hud_widget_input_basic_time:
			value = game_ticks_to_seconds((real)game_time_get());
			break;
		case _hud_widget_input_basic_global_hud_fade:
			value = get_global_hud_fade(user_index);
			break;
		case _hud_widget_input_unit_shield:
			value = temporary_user_state->shield_vitality;
			break;
		case _hud_widget_input_unit_body:
			value = temporary_user_state->body_vitality;
			break;
		case _hud_widget_input_unit_autoaim:
			value = temporary_user_state->primary_autoaim_level >= 1.0f ? 1.0f : 0.0f;
			break;
		case _hud_widget_input_unit_has_no_grenades:
			value = temporary_user_state->current_grenade_count == 0 ? 1.0f : 0.0f;
			break;
		case _hud_widget_input_unit_frag_grenade_count:
			value = (real)temporary_user_state->frag_grenade_count;
			break;
		case _hud_widget_input_unit_plasma_grenade_count:
			value = (real)temporary_user_state->plasma_grenade_count;
			break;
		case _hud_widget_input_unit_time_on_depleted_shield:
			if (temporary_user_state->shield_vitality < 0.2f)
			{
				value = game_ticks_to_seconds((real)game_time_get());
			}
			else
			{
				value = 0.0f;
			}
			break;
		case _hud_widget_input_unit_active_camouflage:
			value = 1.0f - temporary_user_state->arbiter_camouflage_meter;
			break;
		case _hud_widget_input_parent_shield:
			value = 0.0f;
			break;
		case _hud_widget_input_parent_body:
			value = 0.0f;
			break;
		case _hud_widget_input_weapon_clip_ammo:
			value = weapon_state != NULL ? (real)weapon_state->rounds_loaded : 0.0f;
			break;
		case _hud_widget_input_weapon_heat:
			value = weapon_state != NULL ? weapon_state->heat : 0.0f;
			break;
		case _hud_widget_input_weapon_battery:
			value = weapon_state != NULL ? 100.0f - 100.0f * weapon_state->age : 0.0f;
			break;
		case _hud_widget_input_weapon_total_ammo:
			value = weapon_state != NULL ? (real)weapon_state->rounds_inventory : 0.0f;
			break;
		case _hud_widget_input_weapon_barrel_spin:
			value = weapon_state != NULL ? weapon_state->barrel_spin : 0.0f;
			break;
		case _hud_widget_input_weapon_overheated:
			value = weapon_state != NULL ? (weapon_state->overheated ? 1.0f : 0.0f) : 0.0f;
			break;
		case _hud_widget_input_weapon_clip_ammo_fraction:
			value = weapon_state != NULL ? (weapon_state->rounds_loaded_maximum == 0 ? 0.0f : (real)weapon_state->rounds_loaded / (real)weapon_state->rounds_loaded_maximum) : 0.0f;
			break;
		case _hud_widget_input_weapon_time_on_overheat:
			if (weapon_state != NULL ? weapon_state->overheated : false)
			{
				value = game_ticks_to_seconds((real)game_time_get());
			}
			else
			{
				value = 0.0f;
			}
			break;
		case _hud_widget_input_weapon_battery_fraction:
			value = weapon_state != NULL ? 1.0f - weapon_state->age : 0.0f;
			break;
		case _hud_widget_input_weapon_locking_fraction:
			value = weapon_state != NULL ? weapon_state->locking_theta : 0.0f;
			break;
		case _hud_widget_input_user_score_fraction:
			value = temporary_user_state->friendly_score_fraction;
			break;
		case _hud_widget_input_other_user_score_fraction:
			value = temporary_user_state->enemy_score_fraction;
			break;
		case _hud_widget_input_user_winning:
			value = new_hud_get_persistent_user_state(user_index)->winning_fraction;
			break;
		case _hud_widget_input_bomb_arming_amount:
			value = temporary_user_state->arming_meter_fraction;
			break;
		default:
			break;
		}

		out_inputs[i] = value;
	}
}

static void new_hud_build_temporary_weapon_state(long weapon_index, long *hud_definition_index, s_new_hud_temporary_weapon_state *temporary_weapon_state)
{
	object_datum *object = (object_datum *)object_get_and_verify_type(weapon_index, _object_mask_weapon);
	weapon_interface_state weapon_state;
	weapon_build_weapon_interface_state(weapon_index, &weapon_state);

	temporary_weapon_state->valid = true;
	temporary_weapon_state->heat = weapon_state.heat;
	temporary_weapon_state->age = weapon_state.age;
	temporary_weapon_state->barrel_spin = weapon_state.barrel_spin;
	temporary_weapon_state->overheated = weapon_state.overheated;
	temporary_weapon_state->rounds_loaded = weapon_state.magazines[_weapon_magazine_primary].rounds_loaded;
	temporary_weapon_state->rounds_loaded_maximum = weapon_state.magazines[_weapon_magazine_primary].rounds_loaded_maximum;
	temporary_weapon_state->rounds_inventory = weapon_state.magazines[_weapon_magazine_primary].rounds_inventory;
	temporary_weapon_state->rounds_inventory_maximum = weapon_state.magazines[_weapon_magazine_primary].rounds_inventory_maximum;
	temporary_weapon_state->reloading = weapon_state.magazines[_weapon_magazine_primary].reloading;
	temporary_weapon_state->fired = weapon_state.fired;
	temporary_weapon_state->weapon_index = weapon_index;
	temporary_weapon_state->charged_plasma_pistol = weapon_state.charged_plasma_pistol;
	temporary_weapon_state->lock_available = weapon_state.lock_available;
	temporary_weapon_state->locking = weapon_state.locking;
	temporary_weapon_state->locked = weapon_state.locked;
	temporary_weapon_state->locking_theta = weapon_state.locking_theta;
	temporary_weapon_state->lock_point = weapon_state.lock_point;

	*hud_definition_index = weapon_definition_get(object->definition_index)->weapon.interface_definition.new_hud_interface.index;
}

static long new_hud_weapon_choose_dashlight_index(
	long hud_definition_index,
	s_new_hud_temporary_weapon_state *weapon_state)
{
	long dashlight_index = NONE;

	if (hud_definition_index != NONE)
	{
		s_new_hud_definition *hud_definition = new_hud_definition_get(hud_definition_index);

		if (match_assert_return(THIS_FILE, 2048, weapon_state)->rounds_inventory_maximum == 0 && 100 - PIN(real_to_long_chop(100.0f * weapon_state->age), 0, 100) == 0)
		{
			dashlight_index = _hud_dashlight_empty_battery;
		}
		else if (weapon_state->rounds_inventory_maximum == 0 && (1.0f - weapon_state->age) * 100.0f <= match_assert_return(THIS_FILE, 2056, hud_definition)->dashlight_data.low_battery_cutoff)
		{
			dashlight_index = _hud_dashlight_low_battery;
		}
		else if (weapon_state->rounds_inventory == 0)
		{
			dashlight_index = _hud_dashlight_empty_ammo;
		}
		else if (weapon_state->rounds_inventory <= match_assert_return(THIS_FILE, 2064, hud_definition)->dashlight_data.low_ammo_cutoff && !weapon_state->reloading)
		{
			dashlight_index = _hud_dashlight_low_ammo;
		}
		else
		{
			dashlight_index = _hud_dashlight_reload;
		}
	}

	return dashlight_index;
}

bool scripted_show_hud(bool show)
{
	new_hud_globals->show_hud = show;
	return new_hud_globals->show_hud;
}

void scripted_hud_show_crosshair(bool show)
{
	new_hud_globals->show_crosshair = show;
}

void scripted_hud_show_ammo(bool show)
{
	new_hud_globals->show_ammo = show;
}

static void new_hud_study_autoaim(long unit_index, s_new_hud_temporary_user_state *temporary_user_state)
{
	unit_datum *unit = unit_get(unit_index);
	s_aim_assist_targeting_result *targeting = &unit->unit.aim_assist_data;

	temporary_user_state->autoaim_flags = 0;

	if (targeting->object_index != NONE)
	{
		object_datum *target_object = object_try_and_get(targeting->object_index);
		if (target_object != NULL)
		{
			object_definition *object_def = object_definition_get(target_object->definition_index);
			match_assert(THIS_FILE, 2119, object_def);

			if (TEST_FLAG(_object_mask_unit, target_object->object.object_identifier.get_type()))
			{
				unit_datum *target_unit = (unit_datum *)target_object;
				if (!game_team_is_enemy(unit->unit.team_index, target_unit->unit.team_index))
				{
					SET_FLAG(temporary_user_state->autoaim_flags, _autoaim_friendly_bit, true);
				}
				else
				{
					/* an original bug: the result is not used, so _autoaim_invincible_bit is never set and that crosshair state never shows */
					target_object->object.damage_flags.test(_object_cannot_die_from_damage_bit);
				}
			}

			if (object_def->object.model.index != NONE && targeting->model_target_index != NONE && targeting->primary_autoaim_level >= 1.0f)
			{
				s_model_definition *model = model_definition_get(object_def->object.model.index);
				if (targeting->model_target_index < model->targets.count)
				{
					s_model_target *target = TAG_BLOCK_GET_ELEMENT(&model->targets, targeting->model_target_index, s_model_target);
					if (TEST_BIT(target->lock_on_data.flags, _model_target_headshot_bit))
					{
						SET_FLAG(temporary_user_state->autoaim_flags, _autoaim_headshot_bit, true);
					}
					if (TEST_BIT(target->lock_on_data.flags, _model_target_vulnerable_bit))
					{
						SET_FLAG(temporary_user_state->autoaim_flags, _autoaim_vulnerable_bit, true);
					}
				}
			}
		}

		if (((temporary_user_state->primary_weapon_hud_index != NONE && temporary_user_state->primary_weapon.charged_plasma_pistol) ||
			(temporary_user_state->secondary_weapon_hud_index != NONE && temporary_user_state->secondary_weapon.charged_plasma_pistol)) &&
			weapons_aim_assist_targeting_is_valid_for_plasma_pistol_lock(targeting) &&
			targeting->primary_autoaim_level >= 1.0f)
		{
			SET_FLAG(temporary_user_state->autoaim_flags, _autoaim_plasma_bit, true);
		}
	}
}

static real new_hud_get_cinematic_fade(void)
{
	return new_hud_globals->cinematic_fade;
}

static void new_hud_cinematic_fade_update(void)
{
	if (new_hud_globals->cinematic_fade < new_hud_globals->cinematic_fade_target)
	{
		new_hud_globals->cinematic_fade += fabs(new_hud_globals->cinematic_fade_delta);
		if (new_hud_globals->cinematic_fade > new_hud_globals->cinematic_fade_target)
		{
			new_hud_globals->cinematic_fade = new_hud_globals->cinematic_fade_target;
			new_hud_globals->cinematic_fade_delta = 0.0f;
		}
	}
	else if (new_hud_globals->cinematic_fade > new_hud_globals->cinematic_fade_target)
	{
		new_hud_globals->cinematic_fade -= fabs(new_hud_globals->cinematic_fade_delta);
		if (new_hud_globals->cinematic_fade < new_hud_globals->cinematic_fade_target)
		{
			new_hud_globals->cinematic_fade = new_hud_globals->cinematic_fade_target;
			new_hud_globals->cinematic_fade_delta = 0.0f;
		}
	}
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

static void new_hud_create_text_chat_widget(s_new_hud_persistent_user_state *user_state)
{
	if (user_state->text_chat.widget != NULL)
	{
		delete user_state->text_chat.widget;
	}

	user_state->text_chat.widget = new c_text_entry_widget_in_game(2, NONE);
	user_interface_get_text_chat_receiver()->set_changed();
}

static void new_hud_update_text_chat(void)
{
	user_interface_get_text_chat_receiver()->update();
}

static void new_hud_build_text_chat_state(s_new_hud_temporary_user_state *temp_state)
{
	{
		match_assert(THIS_FILE, 2246, temp_state);
	}

	temp_state->text_chat_input_definition = NULL;
	long widget_index;
	long text_widget_count;
	temp_state->text_chat_display_definition = NULL;

	if (temp_state->game_engine_hud_index == NONE)
	{
		return;
	}
	s_new_hud_definition *definition = new_hud_definition_get(temp_state->game_engine_hud_index);

	if (definition == NULL)
	{
		return;
	}
	text_widget_count = definition->text_widgets.count;
	c_static_wchar_string<512> name;

	for (widget_index = 0; widget_index < text_widget_count; widget_index++)
	{
		s_hud_text_widget_definition *text_widget = TAG_BLOCK_GET_ELEMENT(&definition->text_widgets, widget_index, s_hud_text_widget_definition);

		if (widget_index == 5)
		{
			temp_state->text_chat_input_definition = text_widget;
		}
		else if (widget_index == 6)
		{
			temp_state->text_chat_display_definition = text_widget;
		}
	}

	long bitmap_widget_count = definition->bitmap_widgets.count;
	bool found = false;
	s_hud_bitmap_widget_definition *bitmap_widget;

	for (widget_index = 0, bitmap_widget = NULL; widget_index < bitmap_widget_count && !found; widget_index++)
	{
		bitmap_widget = TAG_BLOCK_GET_ELEMENT(&definition->bitmap_widgets, widget_index, s_hud_bitmap_widget_definition);
		hud_get_string(match_assert_return(THIS_FILE, 2285, bitmap_widget)->name, &name);
		if (widget_index == 10)
		{
			found = true;
		}
	}

	if (found)
	{
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_widget->bitmap.index);
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2295, bitmap_group)->bitmaps, 0, bitmap_data);
		real inputs[k_hud_widget_input_count];

		new_hud_get_inputs(render.user_index, temp_state, NULL, &bitmap_widget->state, &bitmap_widget->inputs, inputs);
		csmemcpy(new_hud_global_shader_data.input_values, inputs, sizeof(inputs));

		s_hud_widget_effect_definition *effect = TAG_BLOCK_GET_ELEMENT(&bitmap_widget->effects, 0, s_hud_widget_effect_definition);
		real x_scale = 1.0f;
		real y_scale = 1.0f;

		if (TEST_BIT(effect->flags, _hud_widget_effect_apply_scale_bit))
		{
			real horizontal_value = new_hud_get_function_value(NONE, effect->horizontal_scale.input);
			x_scale = effect->horizontal_scale.function.map_to_output_range(effect->horizontal_scale.function.evaluate(horizontal_value, 1.0f));
			real vertical_value = new_hud_get_function_value(NONE, effect->vertical_scale.input);
			y_scale = effect->vertical_scale.function.map_to_output_range(effect->vertical_scale.function.evaluate(vertical_value, 1.0f));
		}

		new_hud_globals->user_states[0].text_chat.widget->set_prompt_size((long)((real)bitmap->width * x_scale), (long)((real)bitmap->height * y_scale));
	}

	new_hud_globals->user_states[0].text_chat.input_definition = temp_state->text_chat_input_definition;
	new_hud_globals->user_states[0].text_chat.display_definition = temp_state->text_chat_display_definition;
	new_hud_globals->user_states[0].text_chat.widget->set_ime_enabled(temp_state->text_chat.team_only);
}

static void new_hud_render_text_chat(s_new_hud_persistent_user_state *user_state, s_new_hud_temporary_user_state *temporary_user_state)
{
	s_new_hud_persistent_text_chat_state *text_chat = &user_state->text_chat;

	if (text_chat != NULL && !temporary_user_state->text_chat.hidden)
	{
		text_chat->widget->set_definitions(text_chat->input_definition, text_chat->display_definition);
		text_chat->widget->set_user_state(temporary_user_state, 0);

		if (temporary_user_state->unit_hud_index != NONE)
		{
			c_text_entry_widget_in_game::set_without_unit(false);
			c_text_entry_widget_in_game::set_input_hidden(!temporary_user_state->text_chat.team_only);
		}
		else
		{
			player_datum *player = player_get(player_index_from_user_index(0));

			bool to_everyone = match_assert_return(THIS_FILE, 2367, player)->text_chat_destination != 2;

			c_text_entry_widget_in_game::set_without_unit(true);
			c_text_entry_widget_in_game::set_input_hidden(to_everyone);
		}

		text_chat->widget->render(NULL);
	}
}

bool new_hud_text_chat_handle_event(s_event_record *event)
{
	return new_hud_globals->user_states[0].text_chat.widget->handle_event(event);
}

c_text_entry_widget_in_game *new_hud_get_text_chat_widget(void)
{
	if (new_hud_globals == NULL)
	{
		return NULL;
	}

	return new_hud_globals->user_states[0].text_chat.widget;
}
