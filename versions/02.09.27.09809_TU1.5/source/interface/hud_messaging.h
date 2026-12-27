#ifndef __HUD_MESSAGING_H__
#define __HUD_MESSAGING_H__
#pragma once

/* ---------- headers */

#include "text/font_group.h"

/* ---------- forward declarations */

enum string_id;

/* ---------- prototypes */

void hud_messaging_initialize_for_saved_game(long game_state_version);
void scripted_hud_messages_clear(void);
void hud_print_message(long user_index, string_id id);
void hud_print_message_from_buffer(long user_index, wchar_t const *text);
void hud_print_quantity_message(long user_index, wchar_t const *singular, wchar_t const *plural, long quantity);
void hud_set_primary_message(long user_index, wchar_t const *text, long duration);
void scripted_hud_set_flashing_state(bool flash);
void scripted_hud_restart_flashing(void);
void scripted_hud_set_state_message(short message_index);
void scripted_hud_set_objective(short message_index);
void scripted_hud_set_timer_time(short minutes, short seconds);
void scripted_hud_set_timer_warning_cutoff(short minutes, short seconds);
void scripted_hud_set_timer_position(short x, short y, short corner);
void scripted_hud_show_timer(bool enabled);
void scripted_hud_pause_timer(bool paused);
short scripted_hud_get_timer_hs_ticks(void);
void hud_messaging_initialize(void);
void hud_messaging_dispose(void);
void hud_messaging_initialize_for_new_map(void);
void hud_messaging_dispose_from_old_map(void);
void hud_messaging_globals_update(void);
void hud_messaging_update(long user_index);
void hud_messaging_render(long user_index);
void hud_enable_custom_state_message(long user_index, bool enabled);
void hud_freeze_quantity_message(long user_index, wchar_t const *singular, wchar_t const *plural);
void hud_set_state_text(long user_index, string_id id, long state_id, long sound_index);
void hud_set_state_text_from_buffer(long user_index, wchar_t const *message, long state_id, long sound_index);
e_font_id hud_get_font_index(bool split_screen);

#endif // __HUD_MESSAGING_H__
