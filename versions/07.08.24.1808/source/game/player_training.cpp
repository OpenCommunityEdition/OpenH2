/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cutscene/cinematics.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_grief.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_training.h"
#include "game/player_training_definitions.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/motion_sensor.h"
#include "interface/new_hud.h"
#include "interface/new_hud_draw.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_text.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/online/voice_xbox.h"
#include "objects/damage_reporting.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"
#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\game\\player_training.cpp"

#ifdef TAG_BUILD
#define HUD_SCREEN_SCALE 1.0f
#else
#define HUD_SCREEN_SCALE new_hud_screen_scale
#endif

enum
{
	_player_training_flashlight = 0,
	_player_training_crouch,
	_player_training_look_stick_long,
	_player_training_vehicle_driving_long,
	_player_training_exit_stationary_vehicle_passenger,
	_player_training_activate_device_hold,
	_player_training_enter_vehicle_hold,
	_player_training_weapon_swap_hold,
	_player_training_dual_wield_hold,
	_player_training_fire_both_weapons,
	_player_training_vehicle_look_stick,
	_player_training_vehicle_move_stick,
	_player_training_look_stick,
	_player_training_move_stick,
	_player_training_unzoom,
	_player_training_primary_trigger,
	_player_training_zoom,
	_player_training_grenades,
	_player_training_melee_attack,
	_player_training_rear_melee,
	_player_training_board_vehicle,
	_player_training_shields_recharging_take_cover,
	_player_training_low_shields_take_cover,
	_player_training_reload_when_safe,
	_player_training_warthog_slide,
	_player_training_ghost_guns,
	_player_training_banshee_boost,
	_player_training_banshee_bomb,
	_player_training_ghost_boost,
	_player_training_banshee_trick,
	_player_training_team_chat,
	_player_training_stealth,
	k_player_training_count
};

enum
{
	_player_training_state_idle = 0,
	_player_training_state_triggered_predisplay,
	_player_training_state_triggered_display,
	_player_training_state_untriggered_display,
	_player_training_state_postdisplay,
	_player_training_state_complete,
	k_player_training_state_count
};

enum
{
	_scripted_training_flashlight_bit = 0,
	_scripted_training_crouch_bit,
	_scripted_training_stealth_bit,
	k_scripted_training_count
};

enum
{
	_player_training_not_in_multiplayer_bit = 0,
	k_player_training_flag_count
};

enum
{
	_player_training_vehicle_type_none = 0,
	_player_training_vehicle_type_warthog,
	_player_training_vehicle_type_warthog_turret,
	_player_training_vehicle_type_ghost,
	_player_training_vehicle_type_banshee,
	_player_training_vehicle_type_tank,
	_player_training_vehicle_type_wraith,
	k_player_training_vehicle_type_count
};

enum
{
	k_maximum_training_completion_count = 3,
	k_hold_fails_before_training = 3
};

enum e_training_data_save
{
	_training_data_save_to_profile_only = 0,
	_training_data_save_to_profile_and_disk
};

/* ---------- types */

class c_hold_watcher
{
public:
	void check_action(long user_index, player_action const *action);

	word m_current_interaction_type;
	long m_current_interaction_object_index;
	word m_primary_hold_fails;
	word m_secondary_hold_fails;
	word m_current_interaction_flags;
};

class c_recent_actions
{
public:
	void submit_action(long action_index, bool result);
	bool did_player_recently_perform_action(long action_index, long max_time_ago);

private:
	static long const k_recent_action_count = 4;

	struct s_recent_action
	{
		long time;
		word action;
		word result;
	};

	long action_replace_index(void);

	s_recent_action m_recent_actions[k_recent_action_count];
};

struct s_player_training_state
{
	word state;
	short timer;
};

struct s_player_training_user
{
	s_player_training_state training_state[k_player_training_count];
	long current_active_training_index;
	long current_active_training_display_time;
	player_action current_action;
	player_action previous_action;
	c_hold_watcher hold_watcher;
	c_recent_actions recent_actions;
	s_player_training_profile_data user_profile_data;
	long profile_index;
	byte scripted_training;
	byte recently_touched_device_timer;
	byte recently_switched_weapons_timer;
	byte recently_switched_weapons_count;
	byte recent_grenade_kill_timer;
	byte recent_melee_kill_timer;
	byte recent_weapon_kill_timer;
	byte recent_grenade_pickup_timer;
	byte unknown19C;
	bool training_is_dirty_and_should_be_saved_to_disk_on_map_dispose;
	union
	{
		struct
		{
			bool initialized;
			real initial_yaw;
			real initial_pitch;
			bool enough_right;
			bool enough_left;
		} look_stick;
		struct
		{
			bool initialized;
			real_point3d initial_origin;
		} move_stick;
		struct
		{
			bool initialized;
			long zoom_ticks;
		} zoom;
	} runtime_data;
};

struct s_player_training_globals
{
	s_player_training_user users[k_number_of_users];
	string_id scripted_training_string;
	bool show_scripted_training_string;
	bool player_training_enabled;
};

/* ---------- prototypes */

void player_training_profile_data_set_completion_count_all(s_player_training_profile_data *data, bool completed);
void player_training_profile_data_set_completion_count(s_player_training_profile_data *data, long training_index, long value);
long player_training_profile_data_get_completion_count(s_player_training_profile_data const *data, long training_index);
void player_training_load_profiles(void);
void player_training_save_changes_to_profiles(e_training_data_save save_type);

static bool training_is_completed(long user_index, long training_index);
static bool training_is_triggerable(long user_index, long training_index);
static long training_get_completion_count(long user_index, long training_index);
static bool training_is_satisfied(long user_index, long training_index);
static bool training_can_be_satisfied_when_not_triggered(long user_index, long training_index);
static string_id get_training_text(long training_index);
static s_player_training_entry_data *get_player_training_entry_data(long training_index);
static bool increment_training_completion(long training_index, s_player_training_user *user_data, s_player_training_entry_data const *training_data, s_player_training_state *training_state);
static char *player_training_get_debug_string(long training_index);
static bool unit_in_driving_seat(long unit_index, long desired_vehicle_type, bool any_valid_vehicle_type);
static bool player_training_draw_box(rectangle2d const *bounds);
#ifndef TAG_BUILD
static void corners_from_rect(rectangle2d const *rect, real_point2d *corners, long first_corner);
#endif

/* ---------- globals */

#ifdef TAG_BUILD

TAG_FLAGS(player_training_entry_data_flags, 1)
{
	"not in multiplayer"
};

GLOBAL_TAG_BLOCK(player_training_entry_data_block, k_player_training_count, sizeof(struct s_player_training_entry_data), NULL, player_training_entry_data_format_proc, NULL)
{
	{ _field_string_id, "display string#comes out of the HUD text globals" },
	{ _field_string_id, "display string2#comes out of the HUD text globals, used for grouped prompt" },
	{ _field_string_id, "display string3#comes out of the HUD text globals, used for ungrouped prompt" },
	{ _field_short_integer, "max display time#how long the message can be on screen before being hidden" },
	{ _field_short_integer, "display count#how many times a training message will get displayed (0-3 only!)" },
	{ _field_short_integer, "dissapear delay#how long a displayed but untriggered message stays up" },
	{ _field_short_integer, "redisplay delay#how long after display this message will stay hidden" },
	{ _field_real, "display delay (s)#how long the event can be triggered before it's displayed" },
	{ _field_word_flags, "flags", &player_training_entry_data_flags },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(player_training_vehicle_type_enum, 7)
{
	"none",
	"warthog",
	"warthog turret",
	"ghost",
	"banshee",
	"tank",
	"wraith"
};

#endif // TAG_BUILD

s_player_training_globals *player_training_globals;
bool player_training_debug;
bool player_training_disable = true;

long const c_recent_actions::k_recent_action_count;

/* ---------- code */

void player_training_profile_data_set_completion_count_all(s_player_training_profile_data *data, bool completed)
{
	match_assert(THIS_FILE, 318, data);

	csmemset(data, completed ? 0xff : 0, sizeof(s_player_training_profile_data));
}

void player_training_profile_data_set_completion_count(s_player_training_profile_data *data, long training_index, long value)
{
	match_assert(THIS_FILE, 328, data);
	match_assert(THIS_FILE, 329, training_index>=0 && training_index<k_player_training_count);
	match_assert(THIS_FILE, 330, value>=0 && value<4);

	bool low_bit = TEST_BIT(value, 0);
	bool high_bit = TEST_BIT(value, 1);

	SET_BIT(data->training_blob_bitvector_low, training_index, low_bit);
	SET_BIT(data->training_blob_bitvector_high, training_index, high_bit);
}

long player_training_profile_data_get_completion_count(s_player_training_profile_data const *data, long training_index)
{
	match_assert(THIS_FILE, 345, data);
	match_assert(THIS_FILE, 346, training_index>=0 && training_index<k_player_training_count);

	long result = 0;
	bool low_bit = TEST_BIT(data->training_blob_bitvector_low, training_index);
	bool high_bit = TEST_BIT(data->training_blob_bitvector_high, training_index);

	result = (low_bit ? 1 : 0) + (high_bit ? 2 : 0);
	return result;
}

void player_training_initialize(void)
{
	player_training_globals = (s_player_training_globals *)game_state_malloc("player training globals", "globals", sizeof(s_player_training_globals));
}

void player_training_dispose(void)
{
}

void player_training_initialize_for_new_map(void)
{
	csmemset(player_training_globals, 0, sizeof(s_player_training_globals));
	player_training_globals->player_training_enabled = true;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		player_training_globals->users[user_index].current_active_training_index = NONE;
		player_training_globals->users[user_index].profile_index = NONE;
	}

	player_training_globals->scripted_training_string = _string_id_empty_string;
	player_training_globals->show_scripted_training_string = false;
}

void player_training_dispose_from_old_map(void)
{
	player_training_save_changes_to_profiles(_training_data_save_to_profile_and_disk);
}

void player_training_notify_players_created(void)
{
	player_training_load_profiles();
}

void player_training_handle_saved_game(long game_state_proc_flags)
{
	player_training_save_changes_to_profiles(_training_data_save_to_profile_only);
}

void player_training_examine_action(long player_index, player_action const *action)
{
	player_datum *player = player_get(player_index);
	long user_index = player->user_index;

	if (user_index != NONE)
	{
		player_training_globals->users[user_index].previous_action = player_training_globals->users[user_index].current_action;
		player_training_globals->users[user_index].current_action = *action;

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			if (unit->unit.parent_seat_index == NONE
				&& action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] != NONE
				&& action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] != unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary])
			{
				player_training_globals->users[user_index].recently_switched_weapons_count++;
				player_training_globals->users[user_index].recently_switched_weapons_timer = 2 * game_tick_rate();
			}
		}

		player_training_globals->users[user_index].hold_watcher.check_action(user_index, action);
	}
}

void player_training_update_player(long player_index)
{
	player_datum *player = player_get(player_index);
	long user_index = player->user_index;
	bool playing_campaign_on_hard_or_impossible = game_is_campaign()
		&& (game_difficulty_level_get() == _campaign_difficulty_level_impossible || game_difficulty_level_get() == _campaign_difficulty_level_hard);

	if (user_index != NONE && (!player_training_disable || player_training_globals->player_training_enabled) && !playing_campaign_on_hard_or_impossible)
	{
		s_player_training_user *user_data = &player_training_globals->users[user_index];
		long training_index;
		long new_training_index = user_data->current_active_training_index;

		if (user_data->recently_touched_device_timer > 0)
		{
			user_data->recently_touched_device_timer--;
		}

		if (user_data->recently_switched_weapons_timer > 0)
		{
			user_data->recently_switched_weapons_timer--;

			if (user_data->recently_switched_weapons_timer == 0)
			{
				user_data->recently_switched_weapons_count = 0;
			}
		}

		if (user_data->recent_grenade_kill_timer > 0)
		{
			user_data->recent_grenade_kill_timer--;
		}

		if (user_data->recent_melee_kill_timer > 0)
		{
			user_data->recent_melee_kill_timer--;
		}

		if (user_data->recent_weapon_kill_timer > 0)
		{
			user_data->recent_weapon_kill_timer--;
		}

		if (user_data->recent_grenade_pickup_timer > 0)
		{
			user_data->recent_grenade_pickup_timer--;
		}

		for (training_index = 0; training_index < k_player_training_count; training_index++)
		{
			s_player_training_state *training_state = &user_data->training_state[training_index];

			switch (training_state->state)
			{
			case _player_training_state_idle:
				if ((new_training_index == NONE || new_training_index > training_index || training_index == _player_training_stealth)
					&& training_is_triggerable(user_index, training_index))
				{
					new_training_index = training_index;
				}
				break;

			case _player_training_state_triggered_predisplay:
				break;

			case _player_training_state_triggered_display:
				break;

			case _player_training_state_untriggered_display:
				break;

			case _player_training_state_postdisplay:
				training_state->timer--;

				if (training_state->timer <= 0)
				{
					training_state->timer = 0;
					training_state->state = _player_training_state_idle;
				}
				break;
			}
		}

		if (new_training_index != NONE)
		{
			s_player_training_entry_data *training_data = get_player_training_entry_data(new_training_index);
			s_player_training_state *training_state = &user_data->training_state[new_training_index];

			if (new_training_index != user_data->current_active_training_index)
			{
				if (user_data->current_active_training_index != NONE)
				{
					s_player_training_state *old_training_state = &user_data->training_state[user_data->current_active_training_index];

					old_training_state->timer = 0;
					old_training_state->state = _player_training_state_idle;
				}

				user_data->current_active_training_index = new_training_index;
				user_data->current_active_training_display_time = 0;
			}

			switch (training_state->state)
			{
			case _player_training_state_idle:
				training_state->state = _player_training_state_triggered_predisplay;
				training_state->timer = training_data ? game_seconds_to_ticks_round(training_data->display_delay) : 0;
				break;

			case _player_training_state_triggered_predisplay:
				if (training_is_satisfied(user_index, new_training_index))
				{
					increment_training_completion(new_training_index, user_data, training_data, training_state);
					user_data->current_active_training_index = NONE;
				}
				else if (training_is_triggerable(user_index, new_training_index))
				{
					training_state->timer--;

					if (training_state->timer <= 0)
					{
						training_state->state = _player_training_state_triggered_display;
						training_state->timer = 0;
					}
				}
				else
				{
					training_state->state = _player_training_state_idle;
					training_state->timer = 0;
					user_data->current_active_training_index = NONE;
				}
				break;

			case _player_training_state_triggered_display:
				user_data->current_active_training_display_time++;

				if (training_is_satisfied(user_index, new_training_index))
				{
					increment_training_completion(new_training_index, user_data, training_data, training_state);
					user_data->current_active_training_index = NONE;
					user_data->current_active_training_display_time = 0;
				}
				else if (!training_is_triggerable(user_index, new_training_index))
				{
					training_state->state = _player_training_state_untriggered_display;
					training_state->timer = training_data ? game_seconds_integer_to_ticks(training_data->dissapear_delay) : 0;
				}
				break;

			case _player_training_state_untriggered_display:
				user_data->current_active_training_display_time++;

				if (training_is_satisfied(user_index, new_training_index))
				{
					increment_training_completion(new_training_index, user_data, training_data, training_state);
					user_data->current_active_training_index = NONE;
					user_data->current_active_training_display_time = 0;
				}
				else if (training_is_triggerable(user_index, new_training_index))
				{
					training_state->state = _player_training_state_triggered_display;
					training_state->timer = 0;
				}
				else
				{
					training_state->timer--;

					if (training_state->timer <= 0)
					{
						training_state->timer = 0;
						training_state->state = _player_training_state_idle;
						user_data->current_active_training_index = NONE;
						user_data->current_active_training_display_time = 0;
					}
				}
				break;

			case _player_training_state_postdisplay:
				training_state->timer--;

				if (training_state->timer <= 0)
				{
					training_state->timer = 0;
					training_state->state = _player_training_state_idle;
				}
				break;
			}
		}

		for (training_index = 0; training_index < k_player_training_count; training_index++)
		{
			if (training_index != user_data->current_active_training_index
				&& !training_is_completed(user_index, training_index)
				&& training_can_be_satisfied_when_not_triggered(user_index, training_index)
				&& training_is_satisfied(user_index, training_index))
			{
				s_player_training_entry_data *training_data = get_player_training_entry_data(training_index);
				s_player_training_state *training_state = &user_data->training_state[training_index];

				increment_training_completion(training_index, user_data, training_data, training_state);
			}
		}
	}
}

void player_training_render_screen(long user_index)
{
	if (player_training_globals->player_training_enabled)
	{
		wchar_t buffer[256];
		bool handled = false;

		buffer[0] = 0;

		{
			long player_index = player_index_from_user_index(user_index);
			long griefer_player_index;

			if (player_index != NONE && game_engine_player_is_dead_and_betrayed_by_griefer(player_index, &griefer_player_index))
			{
#ifndef TAG_BUILD
				set_global_hud_betrayer_index(griefer_player_index);

				c_static_wchar_string<512> betrayal_text;

				if (game_grief_can_eject(player_index))
				{
					hud_get_string(hud_globals->boot_griefer_string, &betrayal_text);
				}
				else
				{
					hud_get_string(hud_globals->cannot_boot_griefer_string, &betrayal_text);
				}

				ustrnzcpy(buffer, betrayal_text.get_string(), NUMBEROF(buffer));
				user_interface_parse_string(buffer, NUMBEROF(buffer));
				set_global_hud_betrayer_index(NONE);
#endif
				handled = true;
			}
		}

		if (!handled)
		{
			string_id training_string = _string_id_empty_string;

			if (player_training_globals->show_scripted_training_string
				&& player_training_globals->scripted_training_string != _string_id_empty_string
				&& player_training_globals->scripted_training_string != _string_id_invalid)
			{
				handled = true;
				training_string = player_training_globals->scripted_training_string;
			}
			else if (player_training_globals->users[user_index].current_active_training_index != NONE
				&& (player_training_globals->player_training_enabled || !player_training_disable))
			{
				s_player_training_state *training_state = &player_training_globals->users[user_index].training_state[player_training_globals->users[user_index].current_active_training_index];

				if (training_state->state == _player_training_state_triggered_display
					|| training_state->state == _player_training_state_untriggered_display)
				{
					s_player_training_entry_data *training_data = get_player_training_entry_data(player_training_globals->users[user_index].current_active_training_index);

					if (training_data)
					{
						if (training_data->maximum_display_time == 0
							|| training_data->maximum_display_time * game_tick_rate() > player_training_globals->users[user_index].current_active_training_display_time)
						{
							handled = true;
							training_string = get_training_text(player_training_globals->users[user_index].current_active_training_index);
						}
					}
				}
			}

			if (handled)
			{
				c_static_wchar_string<512> training_text;

				training_text.clear();
#ifndef TAG_BUILD
				hud_get_string(training_string, &training_text);
				ustrnzcpy(buffer, training_text.get_string(), NUMBEROF(buffer));
				user_interface_parse_string(buffer, NUMBEROF(buffer));
#endif
			}
		}

		if (handled && buffer[0] != 0)
		{
			rectangle2d dumb_bounds;
			rectangle2d text_bounds;
			rectangle2d cursor_bounds;
			rectangle2d drawn_bounds;
			real_argb_color color;
			real_argb_color shadow_color = *global_real_argb_black;
			bool split_screen = render_globals.player_window_count > 1;
			e_font_id font = split_screen ? _split_screen_hud_message_font : _full_screen_hud_message_font;

#ifdef TAG_BUILD
			color.red = 0.964705884f;
			color.green = 0.8627451f;
			color.blue = 1.0f;
#else
			if (new_hud_use_elite_hud(render.user_index))
			{
				color.alpha = get_global_hud_fade(render.user_index);
				color.red = 0.964705884f;
				color.green = 0.8627451f;
				color.blue = 1.0f;
			}
			else
			{
				color.alpha = get_global_hud_fade(render.user_index);
				color.red = 0.7137255f;
				color.green = 0.85882354f;
				color.blue = 1.0f;
			}

			shadow_color.alpha = get_global_hud_fade(render.user_index);
#endif
			draw_string_set_draw_mode(font, _text_style_plain, _text_justification_center, 0, &color, &shadow_color, 0);
			draw_string_set_color(&color);
			set_rectangle2d(&dumb_bounds, SHORT_MIN, SHORT_MIN, SHORT_MAX, SHORT_MAX);
			draw_wchar_string_compute_bounds(&dumb_bounds, buffer, &text_bounds, &cursor_bounds, HUD_SCREEN_SCALE);

			{
				long x_center = (render.camera.window_bounds.x0 + render.camera.window_bounds.x1) / 2 - render.camera.viewport_bounds.x0;
				long y_center = (render.camera.window_bounds.y0 + render.camera.window_bounds.y1) / 2 - render.camera.viewport_bounds.y0;
				long box_width = rectangle2d_width(&text_bounds) / 2 + 5;
				long box_height = rectangle2d_height(&text_bounds) / 2 + 1;

				set_rectangle2d(&drawn_bounds, x_center - box_width, y_center - box_height, x_center + box_width, y_center + box_height);
			}

			if (player_training_draw_box(&drawn_bounds))
			{
				rasterizer_draw_wchar_string_lite(&drawn_bounds, buffer);
			}
		}

		if (player_training_debug)
		{
			rectangle2d bounds = render.camera.window_bounds;
			char textstring[2048];
			long training_index;

			textstring[0] = 0;

			for (training_index = 0; training_index < k_player_training_count; training_index++)
			{
				s_player_training_state *training_state = &player_training_globals->users[user_index].training_state[training_index];

				switch (training_state->state)
				{
				case _player_training_state_idle:
					break;

				case _player_training_state_triggered_predisplay:
					csnzappendf(textstring, sizeof(textstring), "%s (t.prdisp), %d|n", player_training_get_debug_string(training_index), training_state->timer);
					break;

				case _player_training_state_triggered_display:
					csnzappendf(textstring, sizeof(textstring), "%s (t.disp), %d|n", player_training_get_debug_string(training_index), training_state->timer);
					break;

				case _player_training_state_untriggered_display:
					csnzappendf(textstring, sizeof(textstring), "%s (ut.disp), %d|n", player_training_get_debug_string(training_index), training_state->timer);
					break;

				case _player_training_state_postdisplay:
					csnzappendf(textstring, sizeof(textstring), "%s (psdisp), %d|n", player_training_get_debug_string(training_index), training_state->timer);
					break;

				case _player_training_state_complete:
					csnzappendf(textstring, sizeof(textstring), "%s (comp)|n", player_training_get_debug_string(training_index));
					break;
				}
			}

			bounds.x0 += 220;
			draw_string_set_font(_terminal_font);
			draw_string_set_format(_text_style_plain, _text_justification_left, 0, 0);
			draw_string_set_color(global_real_argb_white);
			draw_string_set_shadow_color(global_real_argb_black);
			rasterizer_draw_string(&bounds, NULL, NULL, 0, textstring);
		}
	}
}

void player_training_load_profiles(void)
{
#ifndef TAG_BUILD
	for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			player_datum *player = player_get(player_index);

			if (player->controller_index != k_no_controller)
			{
				s_player_profile profile;
				long profile_index;
				long training_index;

				user_interface_controller_get_player_profile(player->controller_index, &profile, &profile_index);
				player_training_globals->users[user_index].user_profile_data = profile.training_profile_data;
				player_training_globals->users[user_index].profile_index = profile_index;

				console_printf("loaded a training profile");

				for (training_index = 0; training_index < k_player_training_count; training_index++)
				{
					s_player_training_state *training_state = &player_training_globals->users[user_index].training_state[training_index];

					training_state->timer = 0;

					if (training_is_completed(user_index, training_index))
					{
						training_state->state = _player_training_state_complete;
					}
					else
					{
						training_state->state = _player_training_state_idle;
					}
				}
			}
		}
	}
#endif
}

void player_training_save_changes_to_profiles(e_training_data_save save_type)
{
#ifndef TAG_BUILD
	for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			player_datum *player = player_get(player_index);

			if (player->controller_index != k_no_controller)
			{
				s_player_profile profile;
				long profile_index;

				user_interface_controller_get_player_profile(player->controller_index, &profile, &profile_index);

				if (profile_index != NONE && player_training_globals->users[user_index].profile_index == profile_index)
				{
					bool changed = false;

					if (0 != csmemcmp(&profile.training_profile_data, &player_training_globals->users[user_index].user_profile_data, sizeof(s_player_training_profile_data)))
					{
						profile.training_profile_data = player_training_globals->users[user_index].user_profile_data;
						player_training_globals->users[user_index].training_is_dirty_and_should_be_saved_to_disk_on_map_dispose = true;
						changed = true;
					}

					if (save_type == _training_data_save_to_profile_only)
					{
						if (changed)
						{
							user_interface_controller_update_player_profile(player->controller_index, &profile, profile_index);
							console_printf("saved a training profile to memory");
						}
					}
					else if (player_training_globals->users[user_index].training_is_dirty_and_should_be_saved_to_disk_on_map_dispose)
					{
						user_interface_controller_update_and_save_player_profile(player->controller_index, &profile, profile_index);
						player_training_globals->users[user_index].training_is_dirty_and_should_be_saved_to_disk_on_map_dispose = false;
						console_printf("saved a training profile to disk");
					}
				}
			}
		}
	}
#endif
}

void player_training_unit_submitted_action(long player_index, long unit_index, long action_index, bool action_result)
{
	player_datum *player = player_get(player_index);

	if (player->user_index != NONE)
	{
		s_player_training_user *user_data = &player_training_globals->users[player->user_index];

		user_data->recent_actions.submit_action(action_index, action_result);
	}
}

inline void c_recent_actions::submit_action(long action_index, bool result)
{
	long target_index = action_replace_index();

	m_recent_actions[target_index].time = game_time_get();
	m_recent_actions[target_index].action = action_index;
	m_recent_actions[target_index].result = result;
}

inline long c_recent_actions::action_replace_index(void)
{
	long replace_index = 0;
	long replace_time = m_recent_actions[0].time;

	for (long other_index = 1; other_index < k_recent_action_count; other_index++)
	{
		if (m_recent_actions[other_index].time < replace_time)
		{
			replace_index = other_index;
			replace_time = m_recent_actions[other_index].time;
		}
	}

	return replace_index;
}

void player_training_activate_flashlight(void)
{
	for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			long training_user_index = player_get(player_index)->user_index;

			if (training_user_index != NONE)
			{
				s_player_training_user *user_data = &player_training_globals->users[training_user_index];

				SET_BIT(user_data->scripted_training, _scripted_training_flashlight_bit, true);
			}
		}
	}
}

void player_training_activate_crouch(void)
{
	for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			long training_user_index = player_get(player_index)->user_index;

			if (training_user_index != NONE)
			{
				s_player_training_user *user_data = &player_training_globals->users[training_user_index];

				SET_BIT(user_data->scripted_training, _scripted_training_crouch_bit, true);
			}
		}
	}
}

void player_training_activate_stealth(void)
{
	for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			long training_user_index = player_get(player_index)->user_index;

			if (training_user_index != NONE)
			{
				s_player_training_user *user_data = &player_training_globals->users[training_user_index];

				SET_BIT(user_data->scripted_training, _scripted_training_stealth_bit, true);
			}
		}
	}
}

void player_training_show_scripted_training_text(bool show)
{
	player_training_globals->show_scripted_training_string = show;
}

void player_training_set_scripted_training_text(string_id string_id_text)
{
	player_training_globals->scripted_training_string = string_id_text;
}

void player_training_enable_scripted(bool enable)
{
	player_training_globals->player_training_enabled = enable;
}

static bool training_is_completed(long user_index, long training_index)
{
	bool complete = false;

	match_assert(THIS_FILE, 1122, user_index!=NONE);

	if (user_index != NONE)
	{
		s_player_training_user *user_data = &player_training_globals->users[user_index];

		complete = player_training_profile_data_get_completion_count(&user_data->user_profile_data, training_index) == k_maximum_training_completion_count;
	}

	return complete;
}

static bool training_is_triggerable(long user_index, long training_index)
{
	bool triggerable = false;

#ifndef TAG_BUILD
	s_player_training_user *user_data = &player_training_globals->users[user_index];
	long player_index = player_index_from_user_index(user_index);
	s_player_training_entry_data *training_data = get_player_training_entry_data(training_index);

	if (player_index != NONE
		&& training_data
		&& (!TEST_BIT(training_data->flags, _player_training_not_in_multiplayer_bit) || !game_is_multiplayer()))
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			switch (training_index)
			{
			case _player_training_vehicle_look_stick:
				if (!cinematic_in_progress()
					&& unit->unit.parent_seat_index != NONE
					&& unit->object.parent_object_index != NONE
					&& unit_in_driving_seat(player->unit_index, NONE, true))
				{
					triggerable = true;

					if (user_data->current_active_training_index != _player_training_vehicle_look_stick)
					{
						user_data->runtime_data.look_stick.initialized = false;
					}
				}
				break;

			case _player_training_vehicle_move_stick:
				if (!cinematic_in_progress()
					&& unit->unit.parent_seat_index != NONE
					&& unit->object.parent_object_index != NONE
					&& unit_in_driving_seat(player->unit_index, NONE, true))
				{
					triggerable = true;

					if (user_data->current_active_training_index != _player_training_vehicle_move_stick)
					{
						user_data->runtime_data.move_stick.initialized = false;
					}
				}
				break;

			case _player_training_look_stick:
				if (!cinematic_in_progress() && unit->object.parent_object_index == NONE)
				{
					triggerable = true;

					if (user_data->current_active_training_index != _player_training_look_stick)
					{
						user_data->runtime_data.look_stick.initialized = false;
					}
				}
				break;

			case _player_training_move_stick:
				if (!cinematic_in_progress() && unit->object.parent_object_index == NONE)
				{
					triggerable = true;

					if (user_data->current_active_training_index != _player_training_move_stick)
					{
						user_data->runtime_data.move_stick.initialized = false;
					}
				}
				break;

			case _player_training_unzoom:
				if (training_get_completion_count(user_index, _player_training_zoom) == 0
					&& unit_get_zoom_level(player->unit_index) != NONE)
				{
					triggerable = true;
				}
				break;

			case _player_training_look_stick_long:
				if (!cinematic_in_progress()
					&& training_is_completed(user_index, _player_training_look_stick)
					&& unit->object.parent_object_index == NONE)
				{
					triggerable = true;

					if (user_data->current_active_training_index != _player_training_look_stick_long)
					{
						user_data->runtime_data.look_stick.initialized = false;
					}
				}
				break;

			case _player_training_exit_stationary_vehicle_passenger:
				if (!cinematic_in_progress()
					&& unit->object.parent_object_index != NONE
					&& unit->unit.parent_seat_index != NONE)
				{
					unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
					unit_definition *parent_unit_def = unit_definition_get(parent_unit->definition_index);
					::unit_seat *unit_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1263, parent_unit_def)->unit.seats, unit->unit.parent_seat_index, ::unit_seat);

					if (!unit_seat->flags.test(_unit_seat_driver_bit)
						&& !unit_seat->flags.test(_unit_seat_gunner_bit)
						&& !unit_seat->flags.test(_unit_seat_boarding_bit))
					{
						bool has_driver = false;
						unit_passenger_iterator passenger_iterator;

						unit_passenger_iterator_new(unit->object.parent_object_index, &passenger_iterator);
						while (unit_passenger_iterator_next(&passenger_iterator))
						{
							if (passenger_iterator.passenger_seat_index != NONE && passenger_iterator.passenger_unit_index != player->unit_index)
							{
								::unit_seat *other_unit_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1280, parent_unit_def)->unit.seats, passenger_iterator.passenger_seat_index, ::unit_seat);

								if (other_unit_seat->flags.test(_unit_seat_driver_bit))
								{
									has_driver = true;
									break;
								}
							}
						}

						if (!has_driver)
						{
							triggerable = true;
						}
					}
				}
				break;

			case _player_training_primary_trigger:
				if (unit_get_current_primary_weapon(player->unit_index) != NONE
					&& !motion_sensor_enemies_nearby(user_index))
				{
					triggerable = true;
				}
				break;

			case _player_training_melee_attack:
				if (unit_get_current_primary_weapon(player->unit_index) != NONE
					&& !motion_sensor_enemies_nearby(user_index)
					&& training_is_completed(user_index, _player_training_primary_trigger))
				{
					triggerable = true;
				}
				break;

			case _player_training_flashlight:
				triggerable = TEST_BIT(user_data->scripted_training, _scripted_training_flashlight_bit);
				break;

			case _player_training_crouch:
				triggerable = TEST_BIT(user_data->scripted_training, _scripted_training_crouch_bit);
				break;

			case _player_training_stealth:
				triggerable = TEST_BIT(user_data->scripted_training, _scripted_training_stealth_bit);
				break;

			case _player_training_grenades:
				if (user_data->recent_grenade_pickup_timer > 0 && unit->unit.parent_seat_index == NONE)
				{
					triggerable = true;
				}
				break;

			case _player_training_team_chat:
				if (game_is_multiplayer()
					&& player->unit_index != NONE
					&& game_engine_has_teams()
					&& game_engine_get_current_talker(user_index) != NONE
					&& voice_device_is_connected())
				{
					triggerable = true;
				}
				break;

			case _player_training_zoom:
				if (!motion_sensor_enemies_nearby(user_index)
					&& unit_get_current_primary_weapon(player->unit_index) != NONE
					&& unit_get_current_secondary_weapon(player->unit_index) == NONE
					&& weapon_is_zoomable(unit_get_current_primary_weapon(player->unit_index))
					&& weapon_rotate_zoom_level(unit_get_current_primary_weapon(player->unit_index), 0) != NONE)
				{
					triggerable = true;

					if (user_data->current_active_training_index != _player_training_zoom)
					{
						user_data->runtime_data.zoom.initialized = false;
					}
				}
				break;

			case _player_training_board_vehicle:
				if (motion_sensor_slow_moving_boardable_enemy_vehicles_nearby(user_index) && unit->unit.parent_seat_index == NONE)
				{
					triggerable = true;
				}
				break;

			case _player_training_reload_when_safe:
				if (!motion_sensor_enemies_nearby(user_index)
					&& unit_get_current_primary_weapon(player->unit_index) != NONE)
				{
					weapon_interface_state weapon_state;

					weapon_build_weapon_interface_state(unit_get_current_primary_weapon(player->unit_index), &weapon_state);

					if (weapon_state.magazine_count > 0
						&& weapon_state.magazines[0].rounds_loaded_maximum != 0
						&& 2 * weapon_state.magazines[0].rounds_loaded <= weapon_state.magazines[0].rounds_loaded_maximum
						&& weapon_state.magazines[0].rounds_inventory_maximum != 0
						&& weapon_state.magazines[0].rounds_inventory > 0)
					{
						triggerable = true;
					}
				}
				break;

			case _player_training_fire_both_weapons:
				if (unit_get_current_secondary_weapon(player->unit_index) != NONE
					&& weapon_can_be_fired(unit_get_current_secondary_weapon(player->unit_index)))
				{
					triggerable = true;
				}
				break;

			case _player_training_ghost_guns:
				if (unit_in_driving_seat(player->unit_index, _player_training_vehicle_type_ghost, false))
				{
					triggerable = true;
				}
				break;

			case _player_training_banshee_trick:
				if (unit_in_driving_seat(player->unit_index, _player_training_vehicle_type_banshee, false))
				{
					triggerable = true;
				}
				break;

			case _player_training_banshee_bomb:
				if (unit_in_driving_seat(player->unit_index, _player_training_vehicle_type_banshee, false))
				{
					triggerable = true;
				}
				break;

			case _player_training_warthog_slide:
				if (unit_in_driving_seat(player->unit_index, _player_training_vehicle_type_warthog, false))
				{
					triggerable = true;
				}
				break;

			case _player_training_ghost_boost:
				if (unit_in_driving_seat(player->unit_index, _player_training_vehicle_type_ghost, false))
				{
					triggerable = true;
				}
				break;

			case _player_training_banshee_boost:
				if (unit_in_driving_seat(player->unit_index, _player_training_vehicle_type_banshee, false))
				{
					triggerable = true;
				}
				break;

			case _player_training_low_shields_take_cover:
			{
				unit_datum *player_unit = unit_get(player->unit_index);
				real shield_threshold = 0.25f;

				if (player_unit->object.shield_vitality < shield_threshold
					|| (user_data->current_active_training_index == _player_training_low_shields_take_cover
						&& training_is_completed(user_index, _player_training_shields_recharging_take_cover)))
				{
					triggerable = true;
				}
				break;
			}

			case _player_training_shields_recharging_take_cover:
			{
				unit_datum *player_unit = unit_get(player->unit_index);

				if (player_unit->object.damage_flags.test(_object_shield_charging_bit)
					&& (player_unit->object.shield_vitality < 0.25f || user_data->current_active_training_index == _player_training_shields_recharging_take_cover))
				{
					triggerable = true;
				}
				break;
			}

			case _player_training_activate_device_hold:
				if (user_data->hold_watcher.m_current_interaction_type == _player_interaction_touch_device
					&& user_data->hold_watcher.m_primary_hold_fails >= k_hold_fails_before_training)
				{
					triggerable = true;
				}
				break;

			case _player_training_enter_vehicle_hold:
				if (user_data->hold_watcher.m_current_interaction_type == _player_interaction_enter_vehicle
					&& user_data->hold_watcher.m_primary_hold_fails >= k_hold_fails_before_training)
				{
					vehicle_datum *vehicle = vehicle_try_and_get(user_data->hold_watcher.m_current_interaction_object_index);

					if (vehicle)
					{
						::vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

						if (vehicle_definition->vehicle.training_type != _player_training_vehicle_type_none)
						{
							triggerable = true;
						}
					}
				}
				break;

			case _player_training_weapon_swap_hold:
				if (user_data->hold_watcher.m_current_interaction_type == _player_interaction_pick_up_weapon
					&& (TEST_BIT(user_data->hold_watcher.m_current_interaction_flags, _player_pick_up_weapon_primary_add_bit) || TEST_BIT(user_data->hold_watcher.m_current_interaction_flags, _player_pick_up_weapon_primary_swap_bit))
					&& user_data->hold_watcher.m_primary_hold_fails >= k_hold_fails_before_training)
				{
					triggerable = true;
				}
				break;

			case _player_training_dual_wield_hold:
				if (user_data->hold_watcher.m_current_interaction_type == _player_interaction_pick_up_weapon
					&& (TEST_BIT(user_data->hold_watcher.m_current_interaction_flags, _player_pick_up_weapon_secondary_add_bit) || TEST_BIT(user_data->hold_watcher.m_current_interaction_flags, _player_pick_up_weapon_secondary_swap_bit))
					&& user_data->recently_switched_weapons_count >= k_hold_fails_before_training)
				{
					triggerable = true;
				}
				break;
			}
		}
	}
#endif

	return triggerable;
}

static long training_get_completion_count(long user_index, long training_index)
{
	long completion_count = 0;

	match_assert(THIS_FILE, 1139, user_index!=NONE);

	if (user_index != NONE)
	{
		s_player_training_user *user_data = &player_training_globals->users[user_index];

		completion_count = player_training_profile_data_get_completion_count(&user_data->user_profile_data, training_index);
	}

	return completion_count;
}

static bool training_is_satisfied(long user_index, long training_index)
{
	bool satisfied = false;
	s_player_training_user *user_data = &player_training_globals->users[user_index];
	long player_index = player_index_from_user_index(user_index);

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			switch (training_index)
			{
			case _player_training_vehicle_look_stick:
				if (user_data->current_active_training_index == _player_training_vehicle_look_stick)
				{
					if (!user_data->runtime_data.look_stick.initialized)
					{
						user_data->runtime_data.look_stick.initial_yaw = user_data->current_action.desired_facing_angles.yaw;
						user_data->runtime_data.look_stick.initial_pitch = user_data->current_action.desired_facing_angles.pitch;
						user_data->runtime_data.look_stick.initialized = true;
					}
					else
					{
						real current_yaw = user_data->current_action.desired_facing_angles.yaw;
						real current_pitch = user_data->current_action.desired_facing_angles.pitch;
						real delta_yaw = current_yaw - user_data->runtime_data.look_stick.initial_yaw;
						real delta_pitch = current_pitch - user_data->runtime_data.look_stick.initial_pitch;
						real k_enough = k_degrees_to_radians * 10.0f;

						if (delta_yaw > _pi)
						{
							delta_yaw -= 2.0f * _pi;
						}

						if (delta_yaw < -_pi)
						{
							delta_yaw += 2.0f * _pi;
						}

						if (fabs(delta_yaw) > k_enough || fabs(delta_pitch) > k_enough)
						{
							satisfied = true;
						}
					}
				}
				break;

			case _player_training_vehicle_move_stick:
				if (user_data->current_active_training_index == _player_training_vehicle_move_stick)
				{
					if (!user_data->runtime_data.move_stick.initialized)
					{
						object_get_origin(player->unit_index, &user_data->runtime_data.move_stick.initial_origin);
						user_data->runtime_data.move_stick.initialized = true;
					}
					else
					{
						real k_enough = 0.25f;
						real_point3d current_location;

						object_get_origin(player->unit_index, &current_location);

						if (distance_squared3d(&current_location, &user_data->runtime_data.move_stick.initial_origin) > k_enough)
						{
							satisfied = true;
						}
					}
				}
				break;

			case _player_training_look_stick:
				if (user_data->current_active_training_index == _player_training_look_stick)
				{
					if (!user_data->runtime_data.look_stick.initialized)
					{
						user_data->runtime_data.look_stick.initial_yaw = user_data->current_action.desired_facing_angles.yaw;
						user_data->runtime_data.look_stick.initial_pitch = user_data->current_action.desired_facing_angles.pitch;
						user_data->runtime_data.look_stick.initialized = true;
					}
					else
					{
						real current_yaw = user_data->current_action.desired_facing_angles.yaw;
						real current_pitch = user_data->current_action.desired_facing_angles.pitch;
						real delta_yaw = current_yaw - user_data->runtime_data.look_stick.initial_yaw;
						real delta_pitch = current_pitch - user_data->runtime_data.look_stick.initial_pitch;
						real k_enough = k_degrees_to_radians * 10.0f;

						if (delta_yaw > _pi)
						{
							delta_yaw -= 2.0f * _pi;
						}

						if (delta_yaw < -_pi)
						{
							delta_yaw += 2.0f * _pi;
						}

						if (fabs(delta_yaw) > k_enough || fabs(delta_pitch) > k_enough)
						{
							satisfied = true;
						}
					}
				}
				break;

			case _player_training_move_stick:
				if (user_data->current_active_training_index == _player_training_move_stick)
				{
					if (!user_data->runtime_data.move_stick.initialized)
					{
						user_data->runtime_data.move_stick.initial_origin = unit_get(player->unit_index)->object.relative_position;
						user_data->runtime_data.move_stick.initialized = true;
					}
					else
					{
						real k_enough = 0.25f;
						real_point3d current_location = unit_get(player->unit_index)->object.relative_position;

						if (distance_squared3d(&current_location, &user_data->runtime_data.move_stick.initial_origin) > k_enough)
						{
							satisfied = true;
						}
					}
				}
				break;

			case _player_training_unzoom:
				if (unit_get_zoom_level(player->unit_index) == NONE)
				{
					satisfied = true;
				}
				break;

			case _player_training_look_stick_long:
				if (user_data->current_active_training_index == _player_training_look_stick_long)
				{
					if (!user_data->runtime_data.look_stick.initialized)
					{
						user_data->runtime_data.look_stick.enough_right = false;
						user_data->runtime_data.look_stick.enough_left = false;
						user_data->runtime_data.look_stick.initial_yaw = user_data->current_action.desired_facing_angles.yaw;
						user_data->runtime_data.look_stick.initialized = true;
					}
					else
					{
						real current_yaw = user_data->current_action.desired_facing_angles.yaw;
						real delta_yaw = current_yaw - user_data->runtime_data.look_stick.initial_yaw;
						real k_enough = k_degrees_to_radians * 20.0f;

						if (delta_yaw > _pi)
						{
							delta_yaw -= 2.0f * _pi;
						}

						if (delta_yaw < -_pi)
						{
							delta_yaw += 2.0f * _pi;
						}

						if (delta_yaw < -k_enough)
						{
							user_data->runtime_data.look_stick.enough_right = true;
						}

						if (delta_yaw > k_enough)
						{
							user_data->runtime_data.look_stick.enough_left = true;
						}

						if (user_data->runtime_data.look_stick.enough_left && user_data->runtime_data.look_stick.enough_right)
						{
							satisfied = true;
						}
					}
				}
				break;

			case _player_training_exit_stationary_vehicle_passenger:
				if (user_data->recent_actions.did_player_recently_perform_action(_unit_action_vehicle_exit, game_tick_rate()))
				{
					satisfied = true;
				}
				break;

			case _player_training_primary_trigger:
				if (user_data->recent_weapon_kill_timer > 0)
				{
					satisfied = true;
					user_data->recent_weapon_kill_timer = 0;
				}
				break;

			case _player_training_melee_attack:
				if (user_data->recent_melee_kill_timer > 0)
				{
					satisfied = true;
					user_data->recent_melee_kill_timer = 0;
				}
				break;

			case _player_training_flashlight:
				if (TEST_BIT_64(user_data->current_action.control_flags, _unit_control_vision_mode_bit))
				{
					satisfied = true;
					SET_BIT(user_data->scripted_training, _scripted_training_flashlight_bit, false);
				}
				break;

			case _player_training_crouch:
				if (TEST_BIT_64(user_data->current_action.control_flags, _unit_control_crouch_modifier_bit))
				{
					satisfied = true;
					SET_BIT(user_data->scripted_training, _scripted_training_crouch_bit, false);
				}
				break;

			case _player_training_stealth:
				if (TEST_BIT_64(user_data->current_action.control_flags, _unit_control_vision_mode_bit))
				{
					satisfied = true;
					SET_BIT(user_data->scripted_training, _scripted_training_stealth_bit, false);
				}
				break;

			case _player_training_grenades:
				if (user_data->recent_grenade_kill_timer > 0)
				{
					satisfied = true;
					user_data->recent_grenade_kill_timer = 0;
				}
				break;

			case _player_training_rear_melee:
				break;

			case _player_training_team_chat:
				if (game_is_multiplayer()
					&& player->unit_index != NONE
					&& game_engine_has_teams()
					&& player->controller_index != k_no_controller)
				{
					gamepad_state const *state = input_get_gamepad_state(player->controller_index);

					if (state)
					{
						bool talking = state->button_frames[_gamepad_analog_button_black] > 0 || state->button_frames[_gamepad_binary_button_dpad_up] > 0;

						if (talking)
						{
							satisfied = true;
						}
					}
				}
				break;

			case _player_training_zoom:
				if (user_data->current_active_training_index == _player_training_zoom)
				{
					if (!user_data->runtime_data.zoom.initialized)
					{
						user_data->runtime_data.zoom.initialized = true;
						user_data->runtime_data.zoom.zoom_ticks = 0;
					}
					else
					{
						if (unit_get_zoom_level(player->unit_index) != NONE)
						{
							user_data->runtime_data.zoom.zoom_ticks++;
						}
						else
						{
							user_data->runtime_data.zoom.zoom_ticks = 0;
						}

						if (user_data->runtime_data.zoom.zoom_ticks > game_tick_rate() / 2)
						{
							satisfied = true;
						}
					}
				}
				break;

			case _player_training_board_vehicle:
				if (user_data->recent_actions.did_player_recently_perform_action(_unit_action_vehicle_board, game_tick_rate()))
				{
					satisfied = true;
				}
				break;

			case _player_training_reload_when_safe:
				if (unit_get_current_primary_weapon(player->unit_index) != NONE)
				{
					weapon_interface_state weapon_state;

					weapon_build_weapon_interface_state(unit_get_current_primary_weapon(player->unit_index), &weapon_state);

					if (weapon_state.magazine_count > 0
						&& weapon_state.magazines[0].rounds_loaded_maximum != 0
						&& weapon_state.magazines[0].rounds_loaded < weapon_state.magazines[0].rounds_loaded_maximum
						&& TEST_BIT_64(unit->unit.control_flags, _unit_control_reload_bit))
					{
						satisfied = true;
					}
				}
				break;

			case _player_training_fire_both_weapons:
				if (TEST_BIT_64(user_data->current_action.control_flags, _unit_control_secondary_weapon_primary_trigger_bit))
				{
					satisfied = true;
				}
				break;

			case _player_training_ghost_guns:
				if (TEST_BIT_64(user_data->current_action.control_flags, _unit_control_primary_weapon_primary_trigger_bit))
				{
					satisfied = true;
				}
				break;

			case _player_training_banshee_trick:
				if (unit_in_driving_seat(player->unit_index, _player_training_vehicle_type_banshee, false)
					&& vehicle_is_running_trick(unit->object.parent_object_index))
				{
					satisfied = true;
				}
				break;

			case _player_training_banshee_bomb:
				if (TEST_BIT_64(user_data->current_action.control_flags, _unit_control_tertiary_weapon_bit))
				{
					satisfied = true;
				}
				break;

			case _player_training_warthog_slide:
				if (TEST_BIT_64(user_data->current_action.control_flags, _unit_control_e_brake_bit))
				{
					satisfied = true;
				}
				break;

			case _player_training_ghost_boost:
				if (TEST_BIT_64(user_data->current_action.control_flags, _unit_control_boost_bit))
				{
					satisfied = true;
				}
				break;

			case _player_training_banshee_boost:
				if (TEST_BIT_64(user_data->current_action.control_flags, _unit_control_boost_bit))
				{
					satisfied = true;
				}
				break;

			case _player_training_low_shields_take_cover:
			{
				unit_datum *player_unit = unit_get(player->unit_index);

				if (player_unit->object.shield_vitality >= 0.9999f)
				{
					satisfied = true;
				}
				break;
			}

			case _player_training_shields_recharging_take_cover:
			{
				unit_datum *player_unit = unit_get(player->unit_index);

				if (player_unit->object.shield_vitality >= 0.9999f)
				{
					satisfied = true;
				}
				break;
			}

			case _player_training_activate_device_hold:
				if (user_data->recently_touched_device_timer > 0)
				{
					satisfied = true;
				}
				break;

			case _player_training_enter_vehicle_hold:
				if (user_data->recent_actions.did_player_recently_perform_action(_unit_action_vehicle_enter, game_tick_rate()))
				{
					satisfied = true;
				}
				break;

			case _player_training_weapon_swap_hold:
				if (user_data->hold_watcher.m_current_interaction_type == _player_interaction_pick_up_weapon
					&& (TEST_BIT(user_data->hold_watcher.m_current_interaction_flags, _player_pick_up_weapon_primary_add_bit) || TEST_BIT(user_data->hold_watcher.m_current_interaction_flags, _player_pick_up_weapon_primary_swap_bit))
					&& user_data->hold_watcher.m_primary_hold_fails >= k_hold_fails_before_training
					&& TEST_BIT(user_data->current_action.action_flags, _player_action_primary_held_bit))
				{
					satisfied = true;
				}
				break;

			case _player_training_dual_wield_hold:
				if (user_data->hold_watcher.m_current_interaction_type == _player_interaction_pick_up_weapon
					&& (TEST_BIT(user_data->hold_watcher.m_current_interaction_flags, _player_pick_up_weapon_secondary_add_bit) || TEST_BIT(user_data->hold_watcher.m_current_interaction_flags, _player_pick_up_weapon_secondary_swap_bit))
					&& TEST_BIT(user_data->current_action.action_flags, _player_action_secondary_held_bit))
				{
					satisfied = true;
				}
				break;
			}
		}
	}

	return satisfied;
}

inline bool c_recent_actions::did_player_recently_perform_action(long action_index, long max_time_ago)
{
	long stored_index;
	long current_time = game_time_get();
	bool result = false;

	for (stored_index = 0; stored_index < k_recent_action_count; stored_index++)
	{
		if (m_recent_actions[stored_index].action == action_index && current_time - m_recent_actions[stored_index].time < max_time_ago)
		{
			result = true;
			break;
		}
	}

	return result;
}

static bool training_can_be_satisfied_when_not_triggered(long user_index, long training_index)
{
	bool can_be_satisfied_when_not_triggered = false;

	switch (training_index)
	{
	case _player_training_primary_trigger:
	case _player_training_grenades:
	case _player_training_melee_attack:
	case _player_training_reload_when_safe:
	case _player_training_team_chat:
		can_be_satisfied_when_not_triggered = true;
		break;
	}

	return can_be_satisfied_when_not_triggered;
}

static string_id get_training_text(long training_index)
{
	string_id result = _string_id_empty_string;
	s_player_training_entry_data *entry_data = get_player_training_entry_data(training_index);

	if (entry_data)
	{
		result = entry_data->display_string;
	}

	return result;
}

void c_hold_watcher::check_action(long user_index, player_action const *action)
{
	if (action->action_context.interaction.type != m_current_interaction_type
		|| action->action_context.interaction.object_index != m_current_interaction_object_index)
	{
		m_current_interaction_type = action->action_context.interaction.type;
		m_current_interaction_object_index = action->action_context.interaction.object_index;
		m_current_interaction_flags = action->action_context.interaction.pick_up_flags;
		m_primary_hold_fails = 0;
		m_secondary_hold_fails = 0;
	}

	if (m_current_interaction_type == _player_interaction_pick_up_weapon
		|| m_current_interaction_type == _player_interaction_touch_device
		|| m_current_interaction_type == _player_interaction_evict_from_vehicle
		|| m_current_interaction_type == _player_interaction_enter_vehicle
		|| m_current_interaction_type == _player_interaction_board_vehicle)
	{
		if (TEST_BIT(action->action_flags, _player_action_primary_release_bit))
		{
			m_primary_hold_fails++;
		}
	}
}

static s_player_training_entry_data *get_player_training_entry_data(long training_index)
{
	s_player_training_entry_data *result = NULL;

#ifndef TAG_BUILD
	if (hud_globals && training_index >= 0 && training_index < hud_globals->player_training_data.count)
	{
		result = TAG_BLOCK_GET_ELEMENT(&hud_globals->player_training_data, training_index, s_player_training_entry_data);
	}
#endif

	return result;
}

/* the name is a guess; in the game user_interface_text.cpp calls it for the icons of the buttons */
s_player_training_entry_data *player_training_get_current_entry_data(void)
{
	long training_index = player_training_globals->users[0].current_active_training_index;

	return get_player_training_entry_data(training_index);
}

static bool increment_training_completion(long training_index, s_player_training_user *user_data, s_player_training_entry_data const *training_data, s_player_training_state *training_state)
{
	long current_completion_count = player_training_profile_data_get_completion_count(&user_data->user_profile_data, training_index);
	bool completion_reached = false;

	if (training_index == _player_training_shields_recharging_take_cover)
	{
		s_player_training_entry_data *low_shields_training_data = get_player_training_entry_data(_player_training_low_shields_take_cover);
		s_player_training_state *low_shields_training_state = &user_data->training_state[_player_training_low_shields_take_cover];

		increment_training_completion(_player_training_low_shields_take_cover, user_data, low_shields_training_data, low_shields_training_state);
	}

	if (!training_data)
	{
		console_printf("increment training completion: training %d has no data", training_index);
		training_state->state = _player_training_state_postdisplay;
		training_state->timer = game_seconds_integer_to_ticks(5);
	}
	else if (training_data->display_count == 0 || training_data->display_count > k_maximum_training_completion_count)
	{
		console_printf("increment training completion: training %d is infinite", training_index);
		training_state->state = _player_training_state_postdisplay;
		training_state->timer = game_seconds_integer_to_ticks(training_data->redisplay_delay);
	}
	else if (current_completion_count + 1 >= training_data->display_count)
	{
		completion_reached = true;
		training_state->state = _player_training_state_complete;
		training_state->timer = 0;
		player_training_profile_data_set_completion_count(&user_data->user_profile_data, training_index, k_maximum_training_completion_count);
		console_printf("increment training completion: training %d is now finished (%d times)", training_index, current_completion_count + 1);
	}
	else
	{
		training_state->state = _player_training_state_postdisplay;
		training_state->timer = game_seconds_integer_to_ticks(training_data->redisplay_delay);
		player_training_profile_data_set_completion_count(&user_data->user_profile_data, training_index, current_completion_count + 1);
		console_printf("increment training completion: training %d completed %d times", training_index, current_completion_count + 1);
	}

	return completion_reached;
}

#ifdef TAG_BUILD
wchar_t *player_training_entry_data_format_proc(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	csnzprintf(string, string_size, L"%s", c_string_resource(player_training_get_debug_string(element_index)));

	return string;
}
#endif

static char *player_training_get_debug_string(long training_index)
{
	char *event_names[k_player_training_count] =
	{
		"flashlight",
		"crouch",
		"look_stick_long",
		"vehicle driving long",
		"exit stationary vehicle passenger",
		"activate_device_hold",
		"enter_vehicle_hold",
		"weapon_swap_hold",
		"dual_wield_hold",
		"fire_both_weapons",
		"vehicle_look_stick",
		"vehicle_move_stick",
		"look_stick",
		"move_stick",
		"unzoom",
		"primary_trigger",
		"zoom",
		"grenades",
		"melee attack",
		"rear_melee",
		"board_vehicle",
		"recharging_take_cover",
		"low_shields_take_cover",
		"reload_when_safe",
		"warthog_slide",
		"ghost_guns",
		"banshee_boost",
		"banshee_bomb",
		"ghost_boost",
		"banshee_trick",
		"team chat",
		"stealth"
	};

	match_assert(THIS_FILE, 2306, training_index>=0 && training_index<k_player_training_count);

	return event_names[training_index];
}

static bool unit_in_driving_seat(long unit_index, long desired_vehicle_type, bool any_valid_vehicle_type)
{
	unit_datum *unit = unit_get(unit_index);
	bool in_driving_seat = false;

	if (unit->object.parent_object_index != NONE
		&& unit->unit.parent_seat_index != NONE
		&& TEST_BIT(_object_mask_vehicle, object_get_type(unit->object.parent_object_index)))
	{
		vehicle_datum *vehicle = vehicle_get(unit->object.parent_object_index);
		::vehicle_definition *vehicle_def = vehicle_definition_get(vehicle->definition_index);
		match_assert(THIS_FILE, 2328, vehicle_def);

		unit_seat *vehicle_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2329, vehicle_def)->unit.seats, unit->unit.parent_seat_index, unit_seat);

		if (vehicle_seat->flags.test(_unit_seat_driver_bit)
			&& (vehicle_def->vehicle.training_type == desired_vehicle_type
				|| any_valid_vehicle_type && vehicle_def->vehicle.training_type != _player_training_vehicle_type_none))
		{
			in_driving_seat = true;
		}
	}

	return in_driving_seat;
}

void player_training_device_touched(long device_index, long player_index)
{
	long user_index = player_get(player_index)->user_index;

	if (user_index != NONE)
	{
		s_player_training_user *user_data = &player_training_globals->users[user_index];

		user_data->recently_touched_device_timer = game_tick_rate();
	}
}

void player_training_notify_kill(long killing_player_index, long dead_object_index, byte damage_reporting_info)
{
	player_datum *player = player_get(killing_player_index);
	long user_index = player->user_index;
	object_datum *dead_object = object_get(dead_object_index);

	if (user_index != NONE && TEST_BIT(_object_mask_unit, dead_object->object.object_identifier.get_type()))
	{
		unit_datum *dead_unit = (unit_datum *)dead_object;

		if (game_team_is_enemy(player->configuration.team_index, dead_unit->unit.team_index))
		{
			s_player_training_user *user_data = &player_training_globals->users[user_index];
			byte damage_reporting_type = damage_reporting_info_get_type(damage_reporting_info);

			if (damage_reporting_type == _damage_reporting_type_frag_grenade || damage_reporting_type == _damage_reporting_type_plasma_grenade)
			{
				user_data->recent_grenade_kill_timer = game_tick_rate();
			}
			else if (damage_reporting_type == _damage_reporting_type_melee)
			{
				user_data->recent_melee_kill_timer = game_tick_rate();
			}
			else if (damage_reporting_type >= _damage_reporting_type_magnum_pistol && damage_reporting_type <= _damage_reporting_type_brute_plasma_rifle
				|| damage_reporting_type >= _damage_reporting_type_sentinel_beam && damage_reporting_type <= _damage_reporting_type_sentinel_rpg)
			{
				user_data->recent_weapon_kill_timer = game_tick_rate();
			}
		}
	}
}

void player_training_notify_grenade_pickup(long player_index)
{
	long user_index = player_get(player_index)->user_index;

	if (user_index != NONE)
	{
		s_player_training_user *user_data = &player_training_globals->users[user_index];

		user_data->recent_grenade_pickup_timer = game_tick_rate();
	}
}

static bool player_training_draw_box(rectangle2d const *bounds)
{
#ifdef TAG_BUILD
	return false;
#else
	long top_left_index = NONE;
	long top_right_index = NONE;
	long top_center_index = NONE;
	long center_index = NONE;
	long shader_index = hud_globals->training_shader.index;
	long const vertical_inset = -8.0 * new_hud_screen_scale;
	long const horizontal_inset = -8.0 * new_hud_screen_scale;
	long const corner_size = 10.0 * new_hud_screen_scale;
	bool success = true;

	if (new_hud_use_elite_hud(render.user_index))
	{
		top_left_index = hud_globals->elite_training_top_left.index;
		top_right_index = hud_globals->elite_training_top_right.index;
		top_center_index = hud_globals->elite_training_top_center.index;
		center_index = hud_globals->elite_training_middle.index;
	}
	else
	{
		top_left_index = hud_globals->human_training_top_left.index;
		top_right_index = hud_globals->human_training_top_right.index;
		top_center_index = hud_globals->human_training_top_center.index;
		center_index = hud_globals->human_training_middle.index;
	}

	if (shader_index != NONE
		&& top_left_index != NONE
		&& top_right_index != NONE
		&& top_center_index != NONE
		&& center_index != NONE)
	{
		bitmap_data *top_left_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2468, ((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((top_left_index)))))->bitmaps, 0, bitmap_data);
		bitmap_data *top_right_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2469, ((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((top_right_index)))))->bitmaps, 0, bitmap_data);
		bitmap_data *top_center_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2470, ((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((top_center_index)))))->bitmaps, 0, bitmap_data);
		bitmap_data *body_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2471, ((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((center_index)))))->bitmaps, 0, bitmap_data);
		rectangle2d box_bounds;
		rectangle2d quad;
		real_rectangle2d texture_coordinates;
		real_point2d corners[4];

		if (!texture_cache_bitmap_high_resolution_important_precache(top_left_bitmap))
		{
			success = false;
		}

		if (!texture_cache_bitmap_high_resolution_important_precache(top_right_bitmap))
		{
			success = false;
		}

		if (!texture_cache_bitmap_high_resolution_important_precache(top_center_bitmap))
		{
			success = false;
		}

		if (!texture_cache_bitmap_high_resolution_important_precache(body_bitmap))
		{
			success = false;
		}

		if (success)
		{
			set_rectangle2d(&box_bounds, bounds->x0 - horizontal_inset, bounds->y0 - vertical_inset, bounds->x1 + horizontal_inset, bounds->y1 + vertical_inset);
			set_real_rectangle2d(&texture_coordinates, 0.0f, 1.0f, 0.0f, 1.0f);

			box_bounds.x0 += render.camera.viewport_bounds.x0;
			box_bounds.x1 += render.camera.viewport_bounds.x0;
			box_bounds.y0 += render.camera.viewport_bounds.y0;
			box_bounds.y1 += render.camera.viewport_bounds.y0;

			quad = box_bounds;
			corners_from_rect(&quad, corners, 0);
			new_hud_draw_bitmap_quad(corners, center_index, 0, &texture_coordinates, shader_index);

			set_rectangle2d(&quad, box_bounds.x0, box_bounds.y0 - corner_size, box_bounds.x1, box_bounds.y0);
			corners_from_rect(&quad, corners, 0);
			new_hud_draw_bitmap_quad(corners, top_center_index, 0, &texture_coordinates, shader_index);

			set_rectangle2d(&quad, box_bounds.x0, box_bounds.y1, box_bounds.x1, box_bounds.y1 + corner_size);
			corners_from_rect(&quad, corners, 2);
			new_hud_draw_bitmap_quad(corners, top_center_index, 0, &texture_coordinates, shader_index);

			set_rectangle2d(&quad, box_bounds.x0 - corner_size, box_bounds.y0, box_bounds.x0, box_bounds.y1);
			corners_from_rect(&quad, corners, 1);
			new_hud_draw_bitmap_quad(corners, top_center_index, 0, &texture_coordinates, shader_index);

			set_rectangle2d(&quad, box_bounds.x1, box_bounds.y0, box_bounds.x1 + corner_size, box_bounds.y1);
			corners_from_rect(&quad, corners, 3);
			new_hud_draw_bitmap_quad(corners, top_center_index, 0, &texture_coordinates, shader_index);

			set_rectangle2d(&quad, box_bounds.x0 - corner_size, box_bounds.y0 - corner_size, box_bounds.x0, box_bounds.y0);
			corners_from_rect(&quad, corners, 0);
			new_hud_draw_bitmap_quad(corners, top_left_index, 0, &texture_coordinates, shader_index);

			set_rectangle2d(&quad, box_bounds.x1, box_bounds.y1, box_bounds.x1 + corner_size, box_bounds.y1 + corner_size);
			corners_from_rect(&quad, corners, 2);
			new_hud_draw_bitmap_quad(corners, top_left_index, 0, &texture_coordinates, shader_index);

			set_rectangle2d(&quad, box_bounds.x1, box_bounds.y0 - corner_size, box_bounds.x1 + corner_size, box_bounds.y0);
			corners_from_rect(&quad, corners, 0);
			new_hud_draw_bitmap_quad(corners, top_right_index, 0, &texture_coordinates, shader_index);

			set_rectangle2d(&quad, box_bounds.x0 - corner_size, box_bounds.y1, box_bounds.x0, box_bounds.y1 + corner_size);
			corners_from_rect(&quad, corners, 2);
			new_hud_draw_bitmap_quad(corners, top_right_index, 0, &texture_coordinates, shader_index);
		}
	}

	return success;
#endif
}

#ifndef TAG_BUILD
static void corners_from_rect(rectangle2d const *rect, real_point2d *corners, long first_corner)
{
	real x0 = rect->x0;
	real x1 = rect->x1;
	real y0 = rect->y0;
	real y1 = rect->y1;

	set_real_point2d(&corners[first_corner % 4], x0, y0);
	set_real_point2d(&corners[(first_corner + 1) % 4], x1, y0);
	set_real_point2d(&corners[(first_corner + 2) % 4], x1, y1);
	set_real_point2d(&corners[(first_corner + 3) % 4], x0, y1);
}
#endif
