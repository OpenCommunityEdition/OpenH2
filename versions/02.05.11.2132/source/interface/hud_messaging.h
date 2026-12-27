#ifndef __HUD_MESSAGING_H__
#define __HUD_MESSAGING_H__
#pragma once

/* ---------- headers */

#include "text/font_group.h"

/* ---------- constants */

enum
{
	_hud_message_pickup = 0,
	_hud_message_swap_powerup,
	_hud_message_touch_device,
	_hud_message_custom_device,
	_hud_message_swap_weapon,
	_hud_message_remind_to_switch_weapons,
	_hud_message_enter_vehicle,
	_hud_message_exit_vehicle,
	_hud_message_flip_vehicle,
	_hud_message_respawn_failed_moving,
	_hud_message_respawn_failed_unsafe,
	_hud_message_respawn_failed_combat,
	_hud_message_respawn_failed_vehicle,
	NUMBER_OF_HUD_STATE_MESSAGE_TYPES
};

/* ---------- forward declarations */

struct hud_messaging_datum;
struct hud_messaging_parameters_definition;
struct icon_hud_element_definition;
union real_argb_color;

/* ---------- prototypes */

hud_messaging_datum *hud_messages_get(long user_index);
void hud_messaging_initialize(void);
void hud_messaging_initialize_for_new_map(void);
void hud_messaging_dispose_from_old_map(void);
void hud_messaging_dispose(void);
void scripted_hud_set_state_message(short message_index);
void scripted_hud_set_flashing_state(bool flash);
void scripted_hud_restart_flashing(void);
void scripted_hud_set_objective(short message_index);
void scripted_hud_set_timer_time(short minutes, short seconds);
void scripted_hud_set_timer_warning_cutoff(short minutes, short seconds);
void scripted_hud_set_timer_position(short x, short y, short corner);
void scripted_hud_show_timer(bool enabled);
void scripted_hud_pause_timer(bool paused);
short scripted_hud_get_timer_ticks(void);
void scripted_hud_time_code_show(bool show);
void scripted_hud_time_code_start(bool start);
void scripted_hud_time_code_reset(void);
void hud_render_timer(long user_index);
void hud_set_state_message(long user_index, short message_index);
void hud_set_state_message_icon(long user_index, short custom_icon_index, icon_hud_element_definition const *icon);
void hud_set_state_message_text(long user_index, short custom_icon_index, short icon_string_index, bool uses_scenario_names);
void hud_enable_custom_state_message(long user_index, bool enabled);
void hud_set_state_text(long user_index, wchar_t const *message);
wchar_t *hud_messaging_get_objective(void);
void hud_print_message(long user_index, wchar_t const *text);
void hud_add_item_message(long user_index, long item_definition_index, short quantity, char message_offset);
void hud_broadcast_team_message(long victim_player_index, wchar_t const *message);
void scripted_hud_messages_clear(void);
font_id hud_get_font_index(bool split_screen);
real_argb_color hud_get_text_color(void);
void hud_messaging_globals_update(void);
long hud_remap_icon_for_user_preferences(long icon_index, long user_index);
void hud_messaging_update(long user_index);

/* ---------- globals */

extern hud_messaging_parameters_definition *hud_msg_def;
extern long const k_number_of_import_icon_names;
extern wchar_t *g_import_icon_names[];
extern long time_code_time;
extern long time_code_stop_time;

#endif // __HUD_MESSAGING_H__
