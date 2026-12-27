/*
HUD_MESSAGING.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging.h"
#include "interface/hud_messaging_definitions.h"
#include "interface/new_hud.h"
#include "interface/new_hud_definitions.h"
#include "interface/user_interface_text.h"
#include "items/item_definitions.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\hud_messaging.cpp"

enum
{
	k_max_text_messages = 4,
	k_max_message_length = 63,
	k_max_state_text_panels = 7,
	k_hud_custom_message_length = 255,
	k_seconds_per_minute = 60
};

/* hud_state_message_element.type */
enum
{
	_hud_message_type_text = 0,
	_hud_message_type_icon
};

/* The icons of g_import_icon_names. The first are the buttons of e_gamepad_button, those from "action" to "look" depend on the controls of the player. */
enum
{
	_hud_icon_left_stick = NUMBER_OF_GAMEPAD_BUTTONS,
	_hud_icon_right_stick,
	_hud_icon_action,

	_hud_icon_accept = _hud_icon_action + 10,
	_hud_icon_back,
	_hud_icon_move,
	_hud_icon_look,

	_hud_icon_custom1,

	k_number_of_hud_icons = _hud_icon_custom1 + 8
};

/* ---------- types */

struct hud_message
{
	long time;
	wchar_t msg[k_max_message_length];
	bool valid;
	byte magic_number;
	bool is_item_message;
	bool frozen;
	short quantity;
};

union hud_state_message_info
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
	wchar_t message_buffer[k_hud_custom_message_length + 1];
	hud_state_message_info text;
	hud_state_message_info info[k_max_state_text_panels];
	hud_state_message_definition *state_message;
	bool valid;
	byte is_text_flags;
	short age;
	long state_id;
};

struct hud_messaging_datum
{
	hud_message messages[k_max_text_messages];
	hud_state_message state_message;
	short first_message;
	bool leave_first_line_blank;
	bool custom_message;
	hud_message primary_message;
	long primary_message_time;
	long primary_message_duration;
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

static hud_message *find_free_hud_message(hud_messaging_datum *datum, wchar_t const *singular, wchar_t const *plural);
bool hud_messaging_character_permutation_proc(dynamic_screen_vertex *vertices, void *user_data);
static void render_state_text(rectangle2d *bounds, rectangle2d *cursor_bounds, wchar_t const *text, bool custom);
static int __cdecl compare_messages(hud_message const *lhs, hud_message const *rhs);
static void hud_messaging_build_bounds(long x, long y, wchar_t const *text, rectangle2d *text_bounds, rectangle2d *cursor_bounds);

/* ---------- globals */

extern long const k_number_of_import_icon_names = k_number_of_hud_icons;

wchar_t *g_import_icon_names[k_number_of_hud_icons] =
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

static hud_messaging_globals_definition *hud_messaging_globals;

/* ---------- code */

hud_messaging_datum *hud_messages_get(long user_index)
{
	match_assert(THIS_FILE, 257, hud_messaging_globals);
	match_assert(THIS_FILE, 258, user_index>=0 && user_index<k_number_of_users);
	return &hud_messaging_globals->message_data[user_index];
}

hud_messaging_parameters_definition const *hud_msg_def_get(void)
{
	hud_messaging_parameters_definition const *result = NULL;

	if (hud_globals_get())
	{
		result = &hud_globals_get()->messaging;
	}

	return result;
}

static void render_state_text(rectangle2d *bounds, rectangle2d *cursor_bounds, wchar_t const *text, bool custom)
{
	rasterizer_draw_wchar_string_lite(bounds, text);
}

void hud_messaging_initialize(void)
{
	hud_messaging_globals = (hud_messaging_globals_definition *)game_state_malloc("hud messaging", NULL, sizeof(*hud_messaging_globals));
}

void hud_messaging_initialize_for_new_map(void)
{
	csmemset(hud_messaging_globals, 0, sizeof(*hud_messaging_globals));
}

void hud_messaging_dispose_from_old_map(void)
{
}

void hud_messaging_dispose(void)
{
}

void hud_messaging_initialize_for_saved_game(long game_state_version)
{
	scripted_hud_messages_clear();
}

void scripted_hud_set_state_message(short message_index)
{
	scenario *scenario = global_scenario_get();

	if (hud_scripted_globals->show_hud_help_text && scenario->hud_messages.index != NONE)
	{
		hud_state_messages *messages = (hud_state_messages *)tag_get(HUD_STATE_MESSAGES_TAG, scenario->hud_messages.index);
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
		hud_state_messages *messages = (hud_state_messages *)tag_get(HUD_STATE_MESSAGES_TAG, scenario->hud_messages.index);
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
	hud_messaging_globals->timer.ticks = (short)game_seconds_integer_to_ticks(k_seconds_per_minute * minutes + seconds);
	hud_messaging_globals->timer.paused = false;
	hud_messaging_globals->timer.enabled = true;
	hud_messaging_globals->timer.reference_time = game_time_get();
	hud_messaging_globals->timer.corner = (short)PIN(hud_messaging_globals->timer.corner, _hud_top_left, _hud_center);
}

void scripted_hud_set_timer_warning_cutoff(short minutes, short seconds)
{
	hud_messaging_globals->timer.flash_cutoff = (short)game_seconds_integer_to_ticks(k_seconds_per_minute * minutes + seconds);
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

short scripted_hud_get_timer_game_ticks(void)
{
	hud_timer_data_definition *timer = &hud_messaging_globals->timer;
	short ticks = 0;

	if (timer->enabled)
	{
		ticks = (short)(timer->ticks == NONE ? NONE : (timer->paused ? timer->ticks : timer->ticks - (game_time_get() - timer->reference_time)));
	}

	return ticks;
}

short scripted_hud_get_timer_hs_ticks(void)
{
	short result;
	short game_ticks = scripted_hud_get_timer_game_ticks();

	if (game_ticks == NONE)
	{
		result = NONE;
	}
	else
	{
		real seconds = game_ticks_to_seconds((real)game_ticks);

		result = (short)hs_seconds_to_ticks(seconds);
	}

	return result;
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
		ustrnzcpy(datum->state_message.message_buffer, L"", k_hud_custom_message_length);
	}
	datum->custom_message = enabled;
}

void hud_set_state_text(long user_index, string_id id, long state_id, long sound_index)
{
	c_static_wchar_string<256> string;

	hud_get_string(id, &string);
	hud_set_state_text_from_buffer(user_index, string, state_id, sound_index);
}

void hud_set_state_text_from_buffer(long user_index, wchar_t const *message, long state_id, long sound_index)
{
	hud_messaging_datum *datum = hud_messages_get(user_index);

	ustrnzcpy(datum->state_message.message_buffer, message, k_hud_custom_message_length);
	datum->state_message.message_buffer[k_hud_custom_message_length] = 0;
	datum->state_message.valid = true;
	datum->state_message.state_message = NULL;
	if (datum->state_message.state_id == state_id)
	{
		return;
	}
	if (datum->state_message.state_id == NONE && datum->state_message.age > game_tick_rate() / 4 && sound_index != NONE)
	{
		unspatialized_impulse_sound_new(sound_index, 1.0f);
	}
	datum->state_message.state_id = state_id;
	datum->state_message.age = 0;
}

wchar_t *hud_messaging_get_objective(void)
{
	wchar_t *result = NULL;

	if (hud_messaging_globals->objective.message)
	{
		hud_state_messages *messages = (hud_state_messages *)tag_get(HUD_STATE_MESSAGES_TAG, global_scenario_get()->hud_messages.index);
		hud_state_message_definition *message = hud_messaging_globals->objective.message;
		hud_state_message_element *element = TAG_BLOCK_GET_ELEMENT(&messages->elements, message->element_start_index, hud_state_message_element);

		match_assert(THIS_FILE, 720, element->type==_hud_message_type_text);
		match_assert(THIS_FILE, 723, message->element_count==1);
		result = TAG_DATA_GET_POINTER(&messages->text_data, message->text_start_index * sizeof(wchar_t), element->data * sizeof(wchar_t), wchar_t);
	}

	return result;
}

void hud_print_quantity_message(long user_index, wchar_t const *singular, wchar_t const *plural, long quantity)
{
	if (user_index != NONE)
	{
		hud_messaging_datum *datum = hud_messages_get(user_index);
		hud_message *message = find_free_hud_message(datum, singular, plural);

		if (!message->valid)
		{
			message->quantity = 0;
		}
		message->quantity += quantity;
		ustrnzcpy(message->msg, message->quantity > 1 ? plural : singular, k_max_message_length);
		message->is_item_message = true;
		message->frozen = false;
		message->time = game_time_get();
		message->valid = true;
		message->magic_number = hud_messaging_globals->magic_number++;
		datum->leave_first_line_blank = false;
	}
}

void hud_freeze_quantity_message(long user_index, wchar_t const *singular, wchar_t const *plural)
{
	if (user_index != NONE)
	{
		hud_messaging_datum *datum = hud_messages_get(user_index);
		short message_index;

		for (message_index = 0; message_index < NUMBEROF(datum->messages); message_index++)
		{
			hud_message *message = &datum->messages[message_index];

			if (message->valid && message->is_item_message && !message->frozen && singular && plural)
			{
				if (ustrncmp(message->msg, message->quantity > 1 ? plural : singular, k_max_message_length) == 0)
				{
					message->frozen = true;
				}
			}
		}
	}
}

void hud_print_message(long user_index, string_id id)
{
	c_static_wchar_string<256> string;

	hud_get_string(id, &string);
	hud_print_message_from_buffer(user_index, string);
}

void hud_print_message_from_buffer(long user_index, wchar_t const *text)
{
	if (user_index != NONE && text && text[0])
	{
		hud_messaging_datum *datum = hud_messages_get(user_index);
		hud_message *message = find_free_hud_message(datum, NULL, NULL);

		ustrnzcpy(message->msg, text, k_max_message_length);
		message->time = game_time_get();
		message->valid = true;
		message->is_item_message = false;
		message->frozen = false;
		message->magic_number = hud_messaging_globals->magic_number++;
		datum->leave_first_line_blank = false;
	}
}

void hud_set_primary_message(long user_index, wchar_t const *text, long duration)
{
	if (user_index != NONE)
	{
		hud_messaging_datum *datum = hud_messages_get(user_index);
		hud_message *message = &datum->primary_message;

		ustrnzcpy(message->msg, text, k_max_message_length);
		message->time = game_time_get();
		message->valid = true;
		message->magic_number = hud_messaging_globals->magic_number++;
		datum->primary_message_time = game_time_get();
		datum->primary_message_duration = duration;
	}
}

void hud_get_primary_message(long user_index, long buffer_size, wchar_t *buffer)
{
	if (user_index != NONE)
	{
		hud_messaging_datum *datum = hud_messages_get(user_index);
		hud_message *message = &datum->primary_message;

		ustrnzcpy(buffer, message->msg, buffer_size);
	}
}

void hud_add_item_message(long user_index, long item_definition_index, short quantity, char message_offset)
{
	if (user_index != NONE)
	{
		item_definition *item_definition = item_definition_get(item_definition_index);

		if (item_definition->item.hud_message_index != NONE)
		{
			char single_message_offset = message_offset == NONE ? 0 : message_offset;
			char plural_message_offset = message_offset == NONE ? 1 : message_offset;
			short singular_message_index = item_definition->item.hud_message_index + single_message_offset;
			short many_index = item_definition->item.hud_message_index + plural_message_offset;
			wchar_t const *singular_text = hud_get_item_string(singular_message_index);
			wchar_t const *plural = hud_get_item_string(many_index);

			hud_print_quantity_message(user_index, singular_text, plural, quantity);
		}
	}
}

static hud_message *find_free_hud_message(hud_messaging_datum *datum, wchar_t const *singular, wchar_t const *plural)
{
	short message_index;
	hud_message *result = NULL;
	long oldest_time = LONG_MAX;
	short oldest_message_index = 0;

	for (message_index = 0; message_index < NUMBEROF(datum->messages); message_index++)
	{
		hud_message *message = &datum->messages[message_index];

		if (message->valid && message->is_item_message && !message->frozen && singular && plural)
		{
			if (ustrncmp(message->msg, message->quantity > 1 ? plural : singular, k_max_message_length) == 0)
			{
				result = message;
				break;
			}
		}
		if (!message->valid)
		{
			result = message;
			break;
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
		result->valid = false;
	}

	return result;
}

static int __cdecl compare_messages(hud_message const *lhs, hud_message const *rhs)
{
	int result = 0;

	if (rhs->valid && !lhs->valid)
	{
		result = 1;
	}
	else
	{
		result = rhs->time - lhs->time;
		if (!result)
		{
			result = rhs->magic_number - lhs->magic_number;
		}
	}

	return result;
}

void hud_broadcast_team_message(long victim_player_index, wchar_t const *message)
{
	if (game_is_multiplayer())
	{
		player_datum *player = player_get(victim_player_index);
		long user_index;

		for (user_index = 0; user_index < k_number_of_users; user_index++)
		{
			long player_index = player_index_from_user_index(user_index);

			if (player_index != NONE)
			{
				player_datum *other_player = player_get(player_index);

				if (other_player->configuration.team_index == player->configuration.team_index)
				{
					hud_print_message_from_buffer(user_index, message);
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

		for (message_index = 0; message_index < k_max_text_messages; message_index++)
		{
			datum->messages[message_index].valid = false;
		}
	}
}

e_font_id hud_get_font_index(bool split_screen)
{
	e_font_id result = split_screen ? _split_screen_hud_message_font : _full_screen_hud_message_font;

	return result;
}

real_argb_color hud_get_text_color(void)
{
	hud_messaging_parameters_definition const *def = hud_msg_def_get();
	real_argb_color result = *global_real_argb_green;

	if (def)
	{
		result = def->state_color;
	}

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

		if (icon_index > _hud_icon_right_stick)
		{
			if (icon_index <= _hud_icon_look)
			{
				if (icon_index <= _hud_icon_accept)
				{
					gamepad_input_preferences input_preferences;

					input_abstraction_get_controller_preferences(player->controller_index, &input_preferences);
					result = input_preferences.control_to_gamepad_button_mapping[button_mappings[icon_index - _hud_icon_action]];
				}
				else
				{
					result = button_mappings[icon_index - _hud_icon_action];
					switch (icon_index - _hud_icon_action)
					{
					case _hud_icon_accept - _hud_icon_action:
						result = _gamepad_binary_button_start;
						break;
					case _hud_icon_back - _hud_icon_action:
						result = _gamepad_binary_button_back;
						break;
					case _hud_icon_move - _hud_icon_action:
						result = _hud_icon_left_stick;
						break;
					case _hud_icon_look - _hud_icon_action:
						result = _hud_icon_right_stick;
						break;
					}
				}
			}
			else
			{
				match_vassert(THIS_FILE, 1173, false, "FALSE");
			}
		}
		else
		{
			result = icon_index;
		}
	}

	return result;
}

void hud_messaging_update(long user_index)
{
	hud_messaging_parameters_definition const *definition = hud_msg_def_get();

	if (definition && user_index != NONE && !cinematic_in_progress() && game_engine_hud_should_render_messages(player_index_from_user_index(user_index)))
	{
		hud_messaging_datum *datum = hud_messages_get(user_index);
		long message_index;

		if (hud_messaging_globals->objective.message && hud_messaging_globals->objective.uptime > 0)
		{
			hud_messaging_globals->objective.uptime = (short)(hud_messaging_globals->objective.uptime - 1);
		}

		datum->state_message.age = (short)(datum->state_message.age + 1 > 0x7fff ? 0x7fff : datum->state_message.age + 1);

		for (message_index = 0; message_index < k_max_text_messages; message_index++)
		{
			hud_message *message = &datum->messages[message_index];

			if (message->valid)
			{
				if (game_ticks_to_seconds((real)(game_time_get() - message->time)) >= definition->up_time + definition->fade_time)
				{
					message->valid = false;
					message->time = NONE;
				}
			}
		}
	}
}

static void hud_messaging_build_bounds(long x, long y, wchar_t const *text, rectangle2d *text_bounds, rectangle2d *cursor_bounds)
{
	rectangle2d bounds;

	bounds.x0 = (short)x;
	bounds.y0 = (short)y;
	bounds.x1 = (short)(x + 1000);
	bounds.y1 = (short)(y + 1000);
	draw_wchar_string_compute_bounds(&bounds, text, text_bounds, cursor_bounds, 1.0f);
	*cursor_bounds = *text_bounds;
}

bool hud_messaging_character_permutation_proc(dynamic_screen_vertex *vertices, void *user_data)
{
	long value = (long)user_data;
	real scale = *(real *)&value;

	if (scale > 0.0f)
	{
		real_point2d centroid;
		long vertex;

		set_real_point2d(
			&centroid,
			(vertices[0].position.x + vertices[2].position.x) * 0.5f,
			(vertices[0].position.y + vertices[2].position.y) * 0.5f);

		for (vertex = 0; vertex < 4; vertex++)
		{
			real factor = 0.5f;
			real_point2d delta;

			set_real_point2d(
				&delta,
				factor * scale * (vertices[vertex].position.x - centroid.x),
				factor * scale * (vertices[vertex].position.y - centroid.y));

			vertices[vertex].position.x += delta.x;
			vertices[vertex].position.y += delta.y;
		}
	}

	return true;
}

void hud_messaging_render(long user_index)
{
	hud_messaging_parameters_definition const *def = hud_msg_def_get();

	if (def && user_index != NONE && !cinematic_in_progress() && game_engine_hud_should_render_messages(player_index_from_user_index(user_index)))
	{
		bool is_split_screen = players_user_active_count() > 1;
		e_font_id fid = hud_get_font_index(is_split_screen);
		short line_size = (short)font_get_line_height(fid);
		long const delta_y = 25;
		point2d anchor;
		short cur_y;
		short index;

		{
			real_point2d start;

			new_hud_get_anchor_position(_hud_widget_anchor_weapon_hud, &start);
			anchor.x = (short)((long)start.x - render.camera.viewport_bounds.x0);
			anchor.y = (short)((long)start.y + 60 - render.camera.viewport_bounds.y0);
		}

		cur_y = anchor.y;
		if (is_split_screen)
		{
			cur_y -= delta_y;
		}

		{
			long message_height;
			hud_messaging_datum *datum;
			short top;
			bool objective_visible;
			bool draw_help;
			bool draw_state;

			datum = hud_messages_get(user_index);
			top = (short)(k_max_text_messages - (is_split_screen ? 1 : 0));
			objective_visible = hud_messaging_globals->objective.message && hud_messaging_globals->objective.uptime;
			draw_help = hud_scripted_globals->show_hud_help_text && hud_messaging_globals->help_message;
			draw_state = datum->state_message.valid && (datum->state_message.state_message || datum->state_message.message_buffer[0]);
			message_height = 0;

			if (objective_visible || draw_help || draw_state)
			{
				long this_player_index = player_index_from_user_index(user_index);
				player_datum *current_player = player_get(this_player_index);
				gamepad_input_preferences input_preferences;
				real_argb_color text_color;
				real_argb_color shadow_color;
				pixel32 pixel;
				rectangle2d bounds;
				rectangle2d cursor_bounds;

				input_abstraction_get_controller_preferences(current_player->controller_index, &input_preferences);

				if (objective_visible)
				{
					hud_color_definition *objective_color = &hud_globals->messaging.objective_color;

					pixel32_to_real_argb_color(objective_color->color, &text_color);
					text_color.alpha *= MIN((real)hud_messaging_globals->objective.uptime / objective_color->custom.objective.fade_ticks, 1.0f);
					pixel = real_argb_color_to_pixel32(&text_color);
				}
				else if (draw_help)
				{
					if (hud_messaging_globals->use_flash)
					{
						pixel = hud_globals->messaging.color.color;
					}
					else if (!TEST_BIT(hud_globals->messaging.color.flash_flags, _hud_flash_reverse_colors_bit))
					{
						pixel = hud_globals->messaging.color.color;
					}
					else
					{
						pixel = hud_globals->messaging.color.flash_color;
					}

					pixel32_to_real_argb_color(pixel, &text_color);
				}
				else
				{
					pixel32_to_real_rgb_color(hud_globals->messaging.color.color, &text_color.rgb);
					text_color.alpha = 1.0f;
				}

				text_color.rgb = *default_hud_color(user_index);
				text_color.alpha = get_global_hud_fade(user_index);
				shadow_color.rgb = *global_real_rgb_black;
				shadow_color.alpha = text_color.alpha;

				if (datum->state_message.age < game_tick_rate() / 4)
				{
					real blend = (real)datum->state_message.age / (game_tick_rate() / 4);

					blend = 1.0f - PIN(blend, 0.0f, 1.0f);
					/* an original bug: green and blue are blended from the new red, so a colored message fades in from shades of gray */
					text_color.red = (1.0f - blend) * text_color.red + 1.0f * blend;
					text_color.green = (1.0f - blend) * text_color.red + 1.0f * blend;
					text_color.blue = (1.0f - blend) * text_color.red + 1.0f * blend;
					shadow_color.red = (1.0f - blend) * shadow_color.red + 0.5f * blend;
					shadow_color.green = (1.0f - blend) * shadow_color.red + 0.5f * blend;
					shadow_color.blue = (1.0f - blend) * shadow_color.red + 0.5f * blend;
					draw_string_set_permutation_proc(hud_messaging_character_permutation_proc, *(void **)&blend);
				}

				bounds.x0 = anchor.x;
				bounds.x1 = render.camera.window_bounds.x1 - render.camera.viewport_bounds.x0;
				bounds.y0 = cur_y;
				bounds.y1 = cur_y + 5 * line_size;
				cursor_bounds = bounds;
				draw_string_set_draw_mode(fid, _text_style_plain, _text_justification_left, 0, &text_color, &shadow_color);
				draw_string_set_color_allow_overbright(&text_color);

				if (draw_state && !datum->state_message.state_message)
				{
					wchar_t buffer[256];

					ustrnzcpy(buffer, datum->state_message.message_buffer, 256);
					user_interface_parse_string(buffer, 256);
					if (precache_wchar_string(buffer))
					{
						hud_messaging_build_bounds(anchor.x, cur_y, buffer, &bounds, &cursor_bounds);
						match_assert(THIS_FILE, 1418, datum->state_message.message_buffer[0]);
						render_state_text(&bounds, &cursor_bounds, buffer, true);
					}
				}

				draw_string_set_indents(0, 0);
				draw_string_set_permutation_proc(NULL, NULL);
				message_height = MAX(message_height, cursor_bounds.y1 - cur_y);
				if (is_split_screen)
				{
					top--;
				}
			}

			cur_y = cur_y + message_height;

			qsort(datum->messages, NUMBEROF(datum->messages), sizeof(datum->messages[0]), (int (__cdecl *)(void const *, void const *))compare_messages);

			for (index = 0; index < top; index++)
			{
				hud_message *message = &datum->messages[index];

				if (message->valid)
				{
					long game_time = game_time_get();
					real elapsed_seconds;
					real fade_alpha;
					real fraction;
					real_argb_color color;
					real_argb_color shadow_color;
					rectangle2d cursor_bounds;
					rectangle2d draw_bounds;
					long row_height;

					if (game_engine_hud_should_not_fade_messages(user_index))
					{
						message->time++;
					}

					elapsed_seconds = game_ticks_to_seconds((real)(game_time - message->time));
					color.rgb = *default_hud_color(user_index);
					color.alpha = get_global_hud_fade(user_index);
					shadow_color = *global_real_argb_black;
					shadow_color.alpha = get_global_hud_fade(user_index);

					if (elapsed_seconds > def->up_time)
					{
						fraction = PIN(1.0f - (elapsed_seconds - def->up_time) / def->fade_time, 0.0f, 1.0f);
						fade_alpha = pow(fraction, 1.9f);

						color.alpha *= fade_alpha;
						shadow_color.alpha *= fade_alpha;
					}

					row_height = 0;
					draw_string_set_draw_mode(fid, _text_style_plain, _text_justification_left, 0, &color, &shadow_color);

					if (message->is_item_message)
					{
						if (message->quantity != 0)
						{
							wchar_t buffer[256];

							ustrnzcpy(buffer, message->msg, 256);
							set_global_hud_quantity(message->quantity);
							user_interface_parse_string(buffer, 256);
							if (precache_wchar_string(buffer))
							{
								hud_messaging_build_bounds(anchor.x, cur_y, buffer, &draw_bounds, &cursor_bounds);
								row_height = rectangle2d_height(&draw_bounds);
								rasterizer_draw_wchar_string_lite(&draw_bounds, buffer);
							}
						}
						else
						{
							if (precache_wchar_string(message->msg))
							{
								hud_messaging_build_bounds(anchor.x, cur_y, message->msg, &draw_bounds, &cursor_bounds);
								row_height = rectangle2d_height(&draw_bounds);
								rasterizer_draw_wchar_string_lite(&draw_bounds, message->msg);
							}
						}
					}
					else
					{
						if (precache_wchar_string(message->msg))
						{
							hud_messaging_build_bounds(anchor.x, cur_y, message->msg, &draw_bounds, &cursor_bounds);
							row_height = rectangle2d_height(&draw_bounds);
							rasterizer_draw_wchar_string_lite(&draw_bounds, message->msg);
						}
					}

					cur_y += row_height * def->spacing;
				}
				else
				{
					break;
				}
			}
		}

		{
			hud_messaging_datum *player_messages = hud_messages_get(user_index);

			{
				long ticks = game_time_get();
				real_argb_color primary_shadow = *global_real_argb_black;
				long bottom_y = (render.camera.window_bounds.y1 - render.camera.viewport_bounds.y0) - 40;
				real_argb_color text_color;
				rectangle2d string_bounds;

				text_color.rgb = *default_hud_color(user_index);
				string_bounds.x0 = render.camera.window_bounds.x0 - render.camera.viewport_bounds.x0;
				string_bounds.x1 = render.camera.window_bounds.x1 - render.camera.viewport_bounds.x0;
				string_bounds.y0 = bottom_y;
				string_bounds.y1 = string_bounds.y0 + 5 * line_size;

				if (ticks >= player_messages->primary_message_time && ticks < player_messages->primary_message_time + player_messages->primary_message_duration)
				{
					real primary_fade = 1.0f - (real)(ticks - player_messages->primary_message_time) / (real)(player_messages->primary_message_duration == 0 ? 1 : player_messages->primary_message_duration);

					primary_fade = pow(primary_fade, 0.4f);
					text_color.alpha = get_global_hud_fade(user_index) * primary_fade;
					primary_shadow.alpha = get_global_hud_fade(user_index) * primary_fade;
					draw_string_set_draw_mode(fid, _text_style_plain, _text_justification_center, 0, &text_color, &primary_shadow);
					if (precache_wchar_string(player_messages->primary_message.msg))
					{
						rasterizer_draw_wchar_string_lite(&string_bounds, player_messages->primary_message.msg);
					}
				}

				{
					wchar_t text[256];
					long const buffer_size = 256;

					string_bounds.y0 += 18;
					string_bounds.y1 += 18;
					text_color.rgb = *default_hud_color(user_index);
					text_color.alpha = get_global_hud_fade(user_index);
					primary_shadow.alpha = get_global_hud_fade(user_index);
					if (game_engine_hud_get_state_message(player_index_from_user_index(user_index), text, buffer_size, true))
					{
						draw_string_set_draw_mode(fid, _text_style_plain, _text_justification_center, 0, &text_color, &primary_shadow);
						if (precache_wchar_string(text))
						{
							rasterizer_draw_wchar_string_lite(&string_bounds, text);
						}
					}
				}
			}
		}
	}
}
