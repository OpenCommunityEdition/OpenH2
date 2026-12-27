/*
HUD_MESSAGING.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_draw.h"
#include "interface/hud_messaging.h"
#include "interface/hud_messaging_definitions.h"
#include "interface/interface.h"
#include "items/item_definitions.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_text.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\hud_messaging.cpp"

enum
{
	SPLIT_SCREEN_OFFSET = 17
};

/* ---------- types */

struct hud_message
{
	long time;
	wchar_t msg[MAX_MESSAGE_LENGTH];
	bool valid;
	byte magic_number;
	long item_definition_index;
	short quantity;
	char message_offset;
};

union state_info
{
	icon_hud_element_definition const *icon;
	struct
	{
		short string_index;
		bool uses_scenario_names;
	} text;
};

struct hud_state_message
{
	wchar_t message_buffer[HUD_CUSTOM_MESSAGE_LENGTH + 1];
	state_info info[MAX_STATE_TEXT_PANELS];
	hud_state_message_definition *state_message;
	bool valid;
	byte is_text_flags;
	byte pad[2];
};

struct hud_messaging_datum
{
	hud_message messages[MAX_TEXT_MESSAGES];
	hud_state_message state_message;
	short first_message;
	bool leave_first_line_blank;
	bool custom_message;
};

struct hud_objective_message
{
	hud_state_message_definition *message;
	short uptime;
	short pad;
};

struct hud_timer_data_definition
{
	long reference_time;
	short ticks;
	short flash_cutoff;
	point2d position;
	short corner;
	bool paused;
	bool enabled;
};

struct hud_messaging_globals_definition
{
	hud_messaging_datum message_data[k_number_of_users];
	long flash_start_time;
	bool use_flash;
	byte magic_number;
	byte pad[3];
	hud_state_message_definition *help_message;
	hud_objective_message objective;
	hud_timer_data_definition timer;
};

/* ---------- prototypes */

static hud_message *find_free_hud_message(hud_messaging_datum *datum, long item_definition_index, char message_offset);
static short remap_sticks_for_user(short icon_index, long user_index);
static void render_state_text(rectangle2d *bounds, rectangle2d *cursor_bounds, wchar_t const *text, bool custom);
static void render_state_bitmap(rectangle2d *bounds, rectangle2d *cursor_bounds, unsigned long color, icon_hud_element_definition const *icon);
static int __cdecl compare_messages(hud_message const *lhs, hud_message const *rhs);

/* ---------- globals */

extern long const k_number_of_import_icon_names = NUMBER_OF_HUD_ICON_TYPES;

wchar_t *g_import_icon_names[NUMBER_OF_HUD_ICON_TYPES] =
{
	L"a-button",
	L"b-button",
	L"x-button",
	L"y-button",
	L"black-button",
	L"white-button",
	L"left-trigger",
	L"right-trigger",
	L"dpad-up",
	L"dpad-down",
	L"dpad-left",
	L"dpad-right",
	L"start-button",
	L"back-button",
	L"left-thumb",
	L"right-thumb",
	L"left-stick",
	L"right-stick",
	L"action",
	L"throw-grenade",
	L"primary-trigger",
	L"integrated-light",
	L"jump",
	L"use-equipment",
	L"rotate-weapons",
	L"rotate-grenades",
	L"zoom",
	L"crouch",
	L"accept",
	L"back",
	L"move",
	L"look",
	L"custom-1",
	L"custom-2",
	L"custom-3",
	L"custom-4",
	L"custom-5",
	L"custom-6",
	L"custom-7",
	L"custom-8",
};

static char button_mappings[] =
{
	_button_action_reload,
	_button_throw_grenade,
	_button_fire,
	_button_flashlight,
	_button_jump,
	_button_melee_attack,
	_button_switch_weapon,
	_button_switch_grenade,
	_button_scope_zoom,
	_button_crouch,
	_button_jump,
	_gamepad_analog_button_b,
	_hud_icon_left_stick,
	_hud_icon_right_stick
};

long time_code_time = NONE;
long time_code_stop_time = NONE;

hud_messaging_parameters_definition *hud_msg_def;

static hud_messaging_globals_definition *hud_messaging_globals;

/* ---------- code */

hud_messaging_datum *hud_messages_get(long user_index)
{
	match_assert(THIS_FILE, 248, hud_messaging_globals);
	match_assert(THIS_FILE, 249, user_index>=0 && user_index<k_number_of_users);

	return &hud_messaging_globals->message_data[user_index];
}

void hud_messaging_initialize(void)
{
	hud_messaging_globals = (hud_messaging_globals_definition *)game_state_malloc("hud messaging", NULL, sizeof(*hud_messaging_globals));
}

void hud_messaging_initialize_for_new_map(void)
{
	hud_msg_def = &hud_globals->messaging;
	csmemset(hud_messaging_globals, 0, sizeof(*hud_messaging_globals));
}

void hud_messaging_dispose_from_old_map(void)
{
}

void hud_messaging_dispose(void)
{
}

void scripted_hud_set_state_message(short message_index)
{
	scenario *scenario = global_scenario_get();

	if (hud_scripted_globals->show_hud_help_text && scenario->hud_messages.index != NONE)
	{
		hud_state_messages *messages = hud_state_messages_get(scenario->hud_messages.index);
		hud_state_message_definition *message = TAG_BLOCK_GET_ELEMENT(&messages->messages, message_index, hud_state_message_definition);

		hud_messaging_globals->help_message = message;
	}
}

void scripted_hud_set_flashing_state(bool flash)
{
	if (flash && !hud_messaging_globals->use_flash)
	{
		hud_messaging_globals->flash_start_time = game_time_get();
	}

	hud_messaging_globals->use_flash = flash;
}

void scripted_hud_restart_flashing(void)
{
	if (hud_messaging_globals->use_flash)
	{
		hud_messaging_globals->flash_start_time = game_time_get();
	}
	else
	{
		error(_error_silent, "trying to restart help text flashing when flashing is disabled");
	}
}

void scripted_hud_set_objective(short message_index)
{
	scenario *scenario = global_scenario_get();

	if (scenario->hud_messages.index != NONE)
	{
		hud_state_messages *messages = hud_state_messages_get(scenario->hud_messages.index);
		hud_state_message_definition *message = TAG_BLOCK_GET_ELEMENT(&messages->messages, message_index, hud_state_message_definition);
		hud_state_message_element *element = TAG_BLOCK_GET_ELEMENT(&messages->elements, message->element_start_index, hud_state_message_element);

		if (message->element_count == 1 && element->type == _hud_message_type_text)
		{
			hud_color_definition *objective_color = &hud_globals->messaging.objective_color;

			hud_messaging_globals->objective.message = message;
			hud_messaging_globals->objective.uptime = objective_color->custom.objective.up_ticks + objective_color->custom.objective.fade_ticks;
		}
		else
		{
			error(_error_silent, "objective text MUST only be text, no icons");
		}
	}
}

void scripted_hud_set_timer_time(short minutes, short seconds)
{
	hud_messaging_globals->timer.ticks = (short)((SECONDS_PER_MINUTE * minutes + seconds) * TICKS_PER_SECOND);
	hud_messaging_globals->timer.paused = false;
	hud_messaging_globals->timer.enabled = true;
	hud_messaging_globals->timer.reference_time = game_time_get();
	hud_messaging_globals->timer.corner = (short)PIN(hud_messaging_globals->timer.corner, _hud_top_left, _hud_center);
}

void scripted_hud_set_timer_warning_cutoff(short minutes, short seconds)
{
	hud_messaging_globals->timer.flash_cutoff = (short)((SECONDS_PER_MINUTE * minutes + seconds) * TICKS_PER_SECOND);
}

void scripted_hud_set_timer_position(short x, short y, short corner)
{
	hud_messaging_globals->timer.position.x = x;
	hud_messaging_globals->timer.position.y = y;
	hud_messaging_globals->timer.corner = (short)PIN(corner, _hud_top_left, _hud_center);
}

void scripted_hud_show_timer(bool enabled)
{
	hud_messaging_globals->timer.enabled = enabled;
}

void scripted_hud_pause_timer(bool paused)
{
	hud_timer_data_definition *timer = &hud_messaging_globals->timer;

	timer->paused = paused;

	if (timer->ticks > 0)
	{
		if (paused)
		{
			timer->ticks = timer->ticks - (game_time_get() - timer->reference_time);
		}
		else
		{
			timer->ticks += game_time_get() - timer->reference_time;
		}
	}
}

short scripted_hud_get_timer_ticks(void)
{
	hud_timer_data_definition *timer = &hud_messaging_globals->timer;
	short ticks = 0;

	if (timer->enabled)
	{
		ticks = (short)(timer->ticks == NONE ? NONE : (timer->paused ? timer->ticks : timer->ticks - (game_time_get() - timer->reference_time)));
	}

	return ticks;
}

void scripted_hud_time_code_show(bool show)
{
	if (show)
	{
		time_code_time = game_time_get();
		time_code_stop_time = time_code_time;
	}
	else
	{
		time_code_time = NONE;
	}
}

void scripted_hud_time_code_start(bool start)
{
	if (start)
	{
		time_code_time += game_time_get() - time_code_stop_time;
		time_code_stop_time = NONE;
	}
	else
	{
		time_code_stop_time = game_time_get();
	}
}

void scripted_hud_time_code_reset(void)
{
	time_code_time = game_time_get();

	if (time_code_stop_time != NONE)
	{
		time_code_stop_time = time_code_time;
	}
}

void hud_render_timer(long user_index)
{
	hud_timer_data_definition *timer = &hud_messaging_globals->timer;

	if (timer->enabled)
	{
		hud_absolute_placement_definition absolute_placement = { timer->corner };
		number_hud_element_definition numbers;
		long current_time = game_time_get();
		word flags = 0;
		short x_offset = 0;
		short ticks_left = scripted_hud_get_timer_ticks();
		real scale = 2.0f;

		numbers.digits = 2;
		numbers.fractional_digits = 4;
		numbers.number_flags = FLAG(_hud_number_show_all_leading_zeros_bit);
		numbers.placement.offset = timer->position;
		numbers.placement.scale.i = 1.0f;
		numbers.placement.scale.j = 1.0f;

		{
			long hud_number_index = interface_get_tag_index(_interface_hud_digits);

			if (hud_number_index != NONE)
			{
				hud_number_definition *hud_number = hud_number_definition_get(hud_number_index);

				x_offset = (short)(hud_number->screen_width * scale);
			}
		}

		switch (timer->corner)
		{
		case _hud_top_left:
		case _hud_bottom_left:
			break;
		case _hud_top_right:
		case _hud_bottom_right:
			numbers.placement.offset.x += 5 * x_offset;
			x_offset = -x_offset;
			break;
		case _hud_center:
			numbers.placement.offset.x -= 3 * x_offset;
			break;
		default:
			match_unreachable(THIS_FILE, 604);
			break;
		}

		if (ticks_left > 0)
		{
			numbers.colors = hud_globals->timer_definition.color;

			if (ticks_left <= timer->flash_cutoff)
			{
				SET_FLAG(flags, _hud_draw_flashing_bit, true);

				if (timer->ticks > timer->flash_cutoff)
				{
					timer->ticks = timer->flash_cutoff;
					timer->reference_time = current_time - (ticks_left - timer->ticks);
				}
			}
		}
		else
		{
			timer->ticks = NONE;
			numbers.colors = hud_globals->timer_definition.time_up_color;
			SET_FLAG(flags, _hud_draw_flashing_bit, true);

			if (timer->reference_time == NONE)
			{
				timer->reference_time = game_time_get();
			}
		}

		{
			short ticks_remaining = MAX(ticks_left, 0);
			short total_seconds = ticks_remaining / TICKS_PER_SECOND;
			short minutes = total_seconds / SECONDS_PER_MINUTE;
			short seconds = total_seconds % SECONDS_PER_MINUTE;
			short hundredths = 100 * (ticks_remaining % TICKS_PER_SECOND) / TICKS_PER_SECOND;

			hud_draw_numbers(user_index, &absolute_placement, &numbers, minutes, NONE, flags, timer->reference_time, scale);
			numbers.placement.offset.x += x_offset * 2.5;
			hud_draw_numbers(user_index, &absolute_placement, &numbers, seconds, NONE, flags, timer->reference_time, scale);
			numbers.placement.offset.x += x_offset * 2.5;
			hud_draw_numbers(user_index, &absolute_placement, &numbers, hundredths, NONE, flags, timer->reference_time, scale);
		}
	}

#ifdef DEBUG
	if (time_code_time != NONE)
	{
		short tab_stop = 640;
		long elapsed_time;

		draw_string_set_tab_stops(&tab_stop, 1);
		elapsed_time = (time_code_stop_time != NONE ? time_code_stop_time : game_time_get()) - time_code_time;
		sprintf(temporary, "%d", elapsed_time);
		OLD_render_debug_string(temporary);
	}
#endif // DEBUG
}

void hud_set_state_message(long user_index, short message_index)
{
	if (!hud_scripted_globals->show_hud_help_text && hud_globals->messaging.hud_messages.index != NONE)
	{
		hud_messaging_datum *datum = hud_messages_get(user_index);

		if (message_index != NONE)
		{
			hud_state_messages *messages = hud_state_messages_get(hud_globals->messaging.hud_messages.index);

			if (message_index < messages->messages.count)
			{
				hud_state_message_definition *message = TAG_BLOCK_GET_ELEMENT(&messages->messages, message_index, hud_state_message_definition);

				datum->state_message.state_message = message;
				datum->state_message.is_text_flags = 0;
			}
			else
			{
				message_index = NONE;
			}
		}

		datum->state_message.valid = message_index != NONE;
	}
}

void hud_set_state_message_icon(long user_index, short custom_icon_index, icon_hud_element_definition const *icon)
{
	hud_messaging_datum *datum = hud_messages_get(user_index);

	if (datum->state_message.valid && !hud_scripted_globals->show_hud_help_text && datum->state_message.state_message)
	{
		hud_state_message *state_message = &datum->state_message;

		state_message->info[custom_icon_index].icon = icon;
		SET_FLAG(state_message->is_text_flags, custom_icon_index, false);
	}
}

void hud_set_state_message_text(long user_index, short custom_icon_index, short icon_string_index, bool uses_scenario_names)
{
	hud_messaging_datum *datum = hud_messages_get(user_index);

	if (datum->state_message.valid && !hud_scripted_globals->show_hud_help_text && datum->state_message.state_message)
	{
		hud_state_message *state_message = &datum->state_message;

		state_message->info[custom_icon_index].text.string_index = icon_string_index;
		state_message->info[custom_icon_index].text.uses_scenario_names = uses_scenario_names;
		SET_FLAG(state_message->is_text_flags, custom_icon_index, true);
	}
}

void hud_enable_custom_state_message(long user_index, bool enabled)
{
	hud_messaging_datum *datum = hud_messages_get(user_index);

	datum->leave_first_line_blank |= datum->state_message.valid != enabled;
	datum->state_message.valid = enabled;
	datum->state_message.state_message = NULL;

	if (enabled)
	{
		datum->state_message.state_message = NULL;
		ustrnzcpy(datum->state_message.message_buffer, L"", HUD_CUSTOM_MESSAGE_LENGTH);
	}

	datum->custom_message = enabled;
}

void hud_set_state_text(long user_index, wchar_t const *message)
{
	hud_messaging_datum *datum = hud_messages_get(user_index);

	ustrnzcpy(datum->state_message.message_buffer, message, HUD_CUSTOM_MESSAGE_LENGTH);
	datum->state_message.message_buffer[HUD_CUSTOM_MESSAGE_LENGTH] = 0;
}

wchar_t *hud_messaging_get_objective(void)
{
	wchar_t *result = NULL;

	if (hud_messaging_globals->objective.message)
	{
		hud_state_messages *messages = hud_state_messages_get(global_scenario_get()->hud_messages.index);
		hud_state_message_definition *message = hud_messaging_globals->objective.message;
		hud_state_message_element *element = TAG_BLOCK_GET_ELEMENT(&messages->elements, message->element_start_index, hud_state_message_element);

		match_assert(THIS_FILE, 778, element->type==_hud_message_type_text);
		match_assert(THIS_FILE, 781, message->element_count==1);
		result = TAG_DATA_GET_POINTER(&messages->text_data, message->text_start_index * sizeof(wchar_t), element->data * sizeof(wchar_t), wchar_t);
	}

	return result;
}

void hud_print_message(long user_index, wchar_t const *text)
{
	if (user_index != NONE)
	{
		hud_messaging_datum *datum = hud_messages_get(user_index);
		hud_message *message = find_free_hud_message(datum, NONE, 0);

		ustrnzcpy(message->msg, text, MAX_MESSAGE_LENGTH);
		message->item_definition_index = NONE;
		message->time = game_time_get();
		message->valid = true;
		message->magic_number = hud_messaging_globals->magic_number++;
		datum->leave_first_line_blank = false;
	}
}

void hud_add_item_message(long user_index, long item_definition_index, short quantity, char message_offset)
{
	if (user_index != NONE)
	{
		hud_messaging_datum *datum = hud_messages_get(user_index);
		hud_message *message = find_free_hud_message(datum, item_definition_index, message_offset);

		if (!message->valid)
		{
			message->quantity = 0;
		}

		message->item_definition_index = item_definition_index;
		message->quantity += quantity;
		message->message_offset = message_offset;
		message->time = game_time_get();
		message->valid = true;
		message->magic_number = hud_messaging_globals->magic_number++;
		datum->leave_first_line_blank = false;
	}
}

static hud_message *find_free_hud_message(hud_messaging_datum *datum, long item_definition_index, char message_offset)
{
	short message_index;
	hud_message *result = NULL;
	long oldest_time = LONG_MAX;
	short oldest_message_index = 0;

	for (message_index = 0; message_index < NUMBEROF(datum->messages); message_index++)
	{
		hud_message *message = &datum->messages[message_index];

		if ((item_definition_index != NONE && item_definition_index == message->item_definition_index && message_offset == message->message_offset) || !message->valid)
		{
			result = message;

			if (item_definition_index == NONE || item_definition_index == message->item_definition_index)
			{
				break;
			}
		}
		else if (oldest_time > message->time)
		{
			oldest_time = message->time;
			oldest_message_index = message_index;
		}
	}

	if (!result)
	{
		result = &datum->messages[oldest_message_index];
	}

	return result;
}

void hud_broadcast_team_message(long victim_player_index, wchar_t const *message)
{
	if (game_is_multiplayer())
	{
		player_datum *victim_player = player_get(victim_player_index);
		long user_index;

		for (user_index = 0; user_index < k_number_of_users; user_index++)
		{
			long player_index = player_index_from_user_index(user_index);

			if (player_index != NONE)
			{
				player_datum *other_player = player_get(player_index);

				if (other_player->team_index == victim_player->team_index)
				{
					hud_print_message(user_index, message);
				}
			}
		}
	}
}

void scripted_hud_messages_clear(void)
{
	long user_index;

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		hud_messaging_datum *datum = hud_messages_get(user_index);
		short message_index;

		for (message_index = 0; message_index < MAX_TEXT_MESSAGES; message_index++)
		{
			datum->messages[message_index].valid = false;
		}
	}
}

font_id hud_get_font_index(bool split_screen)
{
	font_id result = split_screen ? _split_screen_hud_message_font : _large_body_text_font;

	return result;
}

real_argb_color hud_get_text_color(void)
{
	real_argb_color result = hud_msg_def->state_color;

	return result;
}

void hud_messaging_globals_update(void)
{
	hud_messaging_globals->magic_number = 0;
}

long hud_remap_icon_for_user_preferences(long icon_index, long user_index)
{
	long result = NONE;

	if (user_index == NONE)
	{
		user_index = players_first_active_user();
	}

	if (user_index != NONE)
	{
		long player_index = player_index_from_user_index(user_index);
		player_datum *player = player_get(player_index);

		if (icon_index > _hud_icon_specific_button_end)
		{
			if (icon_index <= _hud_icon_remapped_button_end)
			{
				if (icon_index <= _hud_icon_accept)
				{
					gamepad_input_preferences input_preferences;

					input_abstraction_get_controller_preferences(player->controller_index, &input_preferences);
					result = input_preferences.control_to_gamepad_button_mapping[button_mappings[icon_index - _hud_icon_remapped_button_start]];
				}
				else
				{
					result = button_mappings[icon_index - _hud_icon_remapped_button_start];

					switch (icon_index - _hud_icon_remapped_button_start)
					{
					case _hud_icon_accept - _hud_icon_remapped_button_start:
						result = _gamepad_binary_button_start;
						break;
					case _hud_icon_back - _hud_icon_remapped_button_start:
						result = _gamepad_binary_button_back;
						break;
					case _hud_icon_move - _hud_icon_remapped_button_start:
						result = _hud_icon_left_stick;
						break;
					case _hud_icon_look - _hud_icon_remapped_button_start:
						result = _hud_icon_right_stick;
						break;
					}
				}
			}
			else
			{
				match_vassert(THIS_FILE, 1171, false, "FALSE");
			}
		}
		else
		{
			result = icon_index;
		}

		result = remap_sticks_for_user((short)result, user_index);
	}

	return result;
}

static short remap_sticks_for_user(short icon_index, long user_index)
{
	short result = icon_index;

	return result;
}

void hud_messaging_update(long user_index)
{
	if (user_index != NONE && !cinematic_in_progress() && game_engine_hud_draw_messages(player_index_from_user_index(user_index)))
	{
		bool split_screen = players_user_active_count() > 1;
		font_id font_index = hud_get_font_index(split_screen);
		short line_height = (short)font_get_line_height(font_index, split_screen);
		long const split_screen_offset = SPLIT_SCREEN_OFFSET;
		point2d upper_left;
		short y;
		short line_index;

		hud_calculate_point(user_index, &hud_msg_def->absolute_placement, &hud_msg_def->placement, NULL, split_screen, 0.0f, &upper_left);
		y = upper_left.y;

		if (split_screen)
		{
			y -= split_screen_offset;
		}

		{
			hud_messaging_datum *datum = hud_messages_get(user_index);
			short line_max = (short)(MAX_TEXT_MESSAGES - (split_screen ? 1 : 0));
			bool show_objective = hud_messaging_globals->objective.message && hud_messaging_globals->objective.uptime;
			bool show_help = hud_scripted_globals->show_hud_help_text && hud_messaging_globals->help_message;
			bool show_state_message = datum->state_message.valid && (datum->state_message.state_message || datum->state_message.message_buffer[0]);

			if (show_objective || show_help || show_state_message)
			{
				gamepad_input_preferences input_preferences;
				real_argb_color text_color;
				real_argb_color shadow_color;
				pixel32 color;
				rectangle2d bounds;
				rectangle2d cursor_bounds;
				hud_state_message *state = &datum->state_message;

				input_abstraction_get_controller_preferences((char)user_index, &input_preferences);

				if (show_objective)
				{
					hud_color_definition *objective_color = &hud_globals->messaging.objective_color;
					long reference_time = game_time_get() - (objective_color->custom.objective.up_ticks + objective_color->custom.objective.fade_ticks - hud_messaging_globals->objective.uptime);

					pixel32_to_real_argb_color(get_flash_color(objective_color, reference_time), &text_color);
					text_color.alpha *= MIN((real)hud_messaging_globals->objective.uptime / objective_color->custom.objective.fade_ticks, 1.0f);
					color = real_argb_color_to_pixel32(&text_color);
				}
				else if (show_help)
				{
					if (hud_messaging_globals->use_flash)
					{
						color = get_flash_color(&hud_globals->messaging.color, hud_messaging_globals->flash_start_time);
					}
					else if (!TEST_FLAG(hud_globals->messaging.color.flash_flags, _hud_flash_reverse_colors_bit))
					{
						color = hud_globals->messaging.color.color;
					}
					else
					{
						color = hud_globals->messaging.color.flash_color;
					}

					pixel32_to_real_argb_color(color, &text_color);
				}
				else
				{
					text_color = hud_msg_def->state_color;
					color = real_argb_color_to_pixel32(&text_color);
				}

				shadow_color.rgb = *global_real_rgb_black;
				shadow_color.alpha = text_color.alpha;

				bounds.x0 = upper_left.x;
				bounds.x1 = render.camera.window_bounds.x1 - render.camera.viewport_bounds.x0;
				bounds.y0 = y;
				bounds.y1 = y + 5 * line_height;
				cursor_bounds = bounds;
				draw_string_set_draw_mode(font_index, _text_style_plain, _text_justification_left, 0, &text_color, &shadow_color);

				if (show_objective || show_help || datum->state_message.state_message)
				{
					hud_state_messages *message_group;
					hud_state_message_definition *message;
					word text_offset;
					short index;

					if (show_objective)
					{
						match_assert(THIS_FILE, 1291, hud_messaging_globals->objective.message && hud_messaging_globals->objective.uptime);
						hud_messaging_globals->objective.uptime = (short)MAX(hud_messaging_globals->objective.uptime - game_time_get_elapsed(), 0);
						message_group = hud_state_messages_get(global_scenario_get()->hud_messages.index);
						message = hud_messaging_globals->objective.message;
					}
					else if (show_help)
					{
						message_group = hud_state_messages_get(global_scenario_get()->hud_messages.index);
						message = hud_messaging_globals->help_message;
					}
					else
					{
						match_assert(THIS_FILE, 1303, show_state_message);
						message_group = hud_state_messages_get(hud_globals->messaging.hud_messages.index);
						message = datum->state_message.state_message;
					}

					text_offset = message->text_start_index;

					for (index = 0; index < message->element_count; index++)
					{
						hud_state_message_element *element = TAG_BLOCK_GET_ELEMENT(&message_group->elements, message->element_start_index + index, hud_state_message_element);

						switch (element->type)
						{
						case _hud_message_type_text:
							{
								wchar_t *text_data = TAG_DATA_GET_POINTER(&message_group->text_data, text_offset * sizeof(wchar_t), element->data * sizeof(wchar_t), wchar_t);

								render_state_text(&bounds, &cursor_bounds, text_data, false);
								text_offset += element->data;
							}
							break;
						case _hud_message_type_icon:
							{
								short icon_index = NONE;

								if (element->data > _hud_icon_specific_button_end)
								{
									if (element->data <= _hud_icon_remapped_button_end)
									{
										if (element->data <= _hud_icon_accept)
										{
											icon_index = input_preferences.control_to_gamepad_button_mapping[button_mappings[element->data - _hud_icon_remapped_button_start]];
										}
										else
										{
											icon_index = button_mappings[element->data - _hud_icon_remapped_button_start];
										}
									}
									else if (!hud_scripted_globals->show_hud_help_text)
									{
										short custom_index = element->data - _hud_icon_misc_start;

										match_assert(THIS_FILE, 1346, custom_index<NUMBER_OF_HUD_CUSTOM_ICONS);

										if (TEST_FLAG(state->is_text_flags, custom_index))
										{
											bool uses_scenario_names = state->info[custom_index].text.uses_scenario_names;

											icon_index = state->info[custom_index].text.string_index;

											if (icon_index != NONE)
											{
												if (uses_scenario_names)
												{
													match_assert(THIS_FILE, 1355, global_scenario_get()->custom_object_names.index!=NONE);
													render_state_text(&bounds, &cursor_bounds, unicode_string_list_get_string(global_scenario_get()->custom_object_names.index, icon_index), false);
												}
												else
												{
													render_state_text(&bounds, &cursor_bounds, unicode_string_list_get_string(hud_globals->messaging.alternate_icon_text.index, icon_index), false);
												}
											}
											else
											{
												render_state_text(&bounds, &cursor_bounds, L"<unknown>", false);
											}
										}
										else
										{
											if (state->info[custom_index].icon)
											{
												render_state_bitmap(&bounds, &cursor_bounds, color, state->info[custom_index].icon);
											}
											else
											{
												error(_error_silent, "help message using old code. get latest code and tags.");
											}
										}
										break;
									}
									else
									{
										error(_error_silent, "help text cannot use custom icons");
									}
								}
								else
								{
									icon_index = element->data;
								}

								if (icon_index < hud_globals->messaging.button_icons.count)
								{
									icon_hud_element_definition *icon;

									icon_index = remap_sticks_for_user(icon_index, user_index);
									icon = TAG_BLOCK_GET_ELEMENT(&hud_globals->messaging.button_icons, icon_index, icon_hud_element_definition);

									if (TEST_FLAG(icon->flags, _hud_icon_use_text_bit))
									{
										if (TEST_FLAG(icon->flags, _hud_icon_use_color_bit))
										{
											real_argb_color custom_color;

											pixel32_to_real_argb_color(color, &custom_color);
											draw_string_set_draw_mode(font_index, _text_style_plain, _text_justification_left, 0, &custom_color, &shadow_color);
										}

										render_state_text(&bounds, &cursor_bounds, unicode_string_list_get_string(hud_globals->messaging.alternate_icon_text.index, icon->text_index), false);
										draw_string_set_draw_mode(font_index, _text_style_plain, _text_justification_left, 0, &text_color, &shadow_color);
									}
									else
									{
										render_state_bitmap(&bounds, &cursor_bounds, color, icon);
									}
								}
								else
								{
									render_state_text(&bounds, &cursor_bounds, L"<no button icon>", false);
								}
							}
							break;
						default:
							match_unreachable(THIS_FILE, 1426);
							break;
						}
					}
				}
				else if (datum->state_message.message_buffer[0])
				{
					render_state_text(&bounds, &cursor_bounds, datum->state_message.message_buffer, true);
				}

				draw_string_set_indents(0, 0);
				y = cursor_bounds.y1;
			}

			if (!show_objective && !show_help && (datum->state_message.valid || datum->leave_first_line_blank))
			{
				y = (short)(upper_left.y + line_height * hud_msg_def->spacing);

				if (split_screen)
				{
					y -= split_screen_offset;
				}

				line_max--;
			}

			qsort(datum->messages, NUMBEROF(datum->messages), sizeof(datum->messages[0]), (int (__cdecl *)(void const *, void const *))compare_messages);

			for (line_index = 0; line_index < line_max; line_index++)
			{
				hud_message *message = &datum->messages[line_index];

				if (message->valid)
				{
					long current_time = game_time_get();
					real_argb_color color = hud_msg_def->text_color;
					real_argb_color shadow_color = *global_real_argb_black;

					if ((real)(current_time - message->time) > hud_msg_def->up_time * TICKS_PER_SECOND)
					{
						real linear_alpha = PIN(1.0f - ((current_time - message->time) - hud_msg_def->up_time * TICKS_PER_SECOND) / (hud_msg_def->fade_time * TICKS_PER_SECOND), 0.0f, 1.0f);
						real fade = pow(linear_alpha, 1.9f);

						color.alpha *= fade;
						shadow_color.alpha *= fade;
					}

					{
						rectangle2d bounds = render.camera.window_bounds;

						bounds.x0 = upper_left.x;
						bounds.x1 = render.camera.window_bounds.x1 - render.camera.viewport_bounds.x0;
						bounds.y0 = y;
						bounds.y1 = y + line_height;
						y = (short)(line_height * hud_msg_def->spacing + y);
						draw_string_set_draw_mode(font_index, _text_style_plain, _text_justification_left, 0, &color, &shadow_color);

						if (message->item_definition_index != NONE)
						{
							item_definition *item_definition = item_definition_get(message->item_definition_index);
							char offset = (char)(message->message_offset == NONE ? message->quantity > 1 : (long)message->message_offset);
							short string_index = item_definition->item.hud_message_index + offset;
							wchar_t *string = hud_get_item_string(string_index);

							if ((message->message_offset == NONE && offset) || message->quantity)
							{
								short message_value_scale = (short)MAX(item_definition->item.hud_message_value_scale, 1);
								wchar_t buffer[256];

								usnzprintf(buffer, NUMBEROF(buffer), string, message->quantity / message_value_scale);
								rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, buffer);
							}
							else
							{
								rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, string);
							}
						}
						else
						{
							rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, message->msg);
						}
					}

					message->valid = (real)(current_time - message->time) < (hud_msg_def->up_time + hud_msg_def->fade_time) * TICKS_PER_SECOND;

					if (!message->valid)
					{
						message->time = NONE;
					}
				}
				else
				{
					break;
				}
			}
		}
	}
}

static void render_state_text(rectangle2d *bounds, rectangle2d *cursor_bounds, wchar_t const *text, bool custom)
{
	rectangle2d message_bounds;

	draw_string_set_indents(cursor_bounds->x0 - bounds->x0, 0);
	draw_unicode_string_compute_bounds(bounds, text, &message_bounds, cursor_bounds, 1.0f);
	cursor_bounds->x0 -= 3;
	message_bounds.x0 = bounds->x0;

	if (custom && game_is_multiplayer())
	{
		rasterizer_draw_unicode_string(&message_bounds, NULL, NULL, 0, text);
	}
	else
	{
		rasterizer_draw_unicode_string(&message_bounds, NULL, NULL, 0, text);
	}

	bounds->y0 = cursor_bounds->y0;
}

static void render_state_bitmap(rectangle2d *bounds, rectangle2d *cursor_bounds, unsigned long color, icon_hud_element_definition const *icon)
{
	long icon_group_index = hud_globals->messaging.messaging_icons.index;
	bitmap_data *bitmap = NULL;
	real_rectangle2d const *clip = NULL;
	short frame_index = (short)(icon->frame_rate == 0 ? 0 : game_time_get() / icon->frame_rate);

	hud_retrieve_bitmap_and_bounding_rect(icon_group_index, icon->sequence_index, frame_index, &bitmap, &clip);

	if (bitmap && texture_cache_bitmap_precache(bitmap, 0.0f))
	{
		point2d corner;
		real scale = render_globals.player_window_count > 1 ? 0.75f : 1.0f;

		corner.x = (short)(cursor_bounds->x0 + icon->offset.x * scale);
		corner.y = (short)(cursor_bounds->y1 - icon->offset.y * scale);
		hud_draw_bitmap_direct(
			bitmap,
			_hud_bottom_left,
			&corner,
			clip,
			scale,
			0.0f,
			TEST_FLAG(icon->flags, _hud_icon_use_color_bit) ? icon->color : color,
			false);

		if (TEST_FLAG(icon->flags, _hud_icon_absolute_width_bit))
		{
			cursor_bounds->x0 = (short)(corner.x + icon->width_offset * scale);
		}
		else if (clip)
		{
			cursor_bounds->x0 = (short)(corner.x + ((clip->x1 - clip->x0) * bitmap->width + icon->width_offset) * scale);
		}
		else
		{
			cursor_bounds->x0 = (short)(corner.x + (bitmap->width + icon->width_offset) * scale);
		}
	}
}

static int __cdecl compare_messages(hud_message const *lhs, hud_message const *rhs)
{
	int result = rhs->time - lhs->time;

	if (!result)
	{
		result = rhs->item_definition_index - lhs->item_definition_index;

		if (!result)
		{
			result = rhs->magic_number - lhs->magic_number;
		}
	}

	return result;
}
