#ifndef __HUD_H__
#define __HUD_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct hud_globals_definition;
union real_argb_color;

/* ---------- types */

struct hud_scripted_globals_definition
{
	bool show_hud : 1;
	bool show_hud_help_text : 1;
	bool show_hud_messages : 1;
	byte pad[3];
};

/* ---------- prototypes */

void hud_initialize(void);
void hud_dispose(void);
void hud_initialize_for_new_map(void);
void hud_dispose_from_old_map(void);
bool scripted_show_hud(bool show);
bool scripted_show_hud_help_text(bool show);
bool scripted_show_hud_messages(bool show);
void hud_update(void);
void hud_draw_screen(void);
void hud_load(bool begin);
void hud_autosave(bool begin);
wchar_t *hud_get_item_string(long index);
void hud_picked_up_weapon(long user_index, long item_definition_index);
void hud_picked_up_powerup(long user_index, long item_definition_index);
void hud_picked_up_grenade(long user_index, long item_definition_index);
void hud_picked_up_ammunition(long user_index, long item_definition_index, short count);

/* ---------- globals */

extern bool disable_hud;
extern bool temporary_hud;
extern hud_globals_definition *hud_globals;
extern hud_scripted_globals_definition *hud_scripted_globals;

#endif // __HUD_H__
