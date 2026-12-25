#ifndef __DEBUG_MENU_MAIN_H__
#define __DEBUG_MENU_MAIN_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#define DEBUG_MENU_NUM_GLOBAL_CAPTIONS 8

/* ---------- forward declarations */

class c_debug_menu;
struct gamepad_state;
union real_argb_color;

/* ---------- globals */

extern real_argb_color const *debug_real_argb_grey;
extern real_argb_color const *debug_real_argb_white;
extern real_argb_color const *debug_real_argb_tv_white;
extern real_argb_color const *debug_real_argb_tv_blue;
extern real_argb_color const *debug_real_argb_tv_magenta;
extern real_argb_color const *debug_real_argb_tv_orange;
extern real_argb_color const *debug_real_argb_tv_green;

extern bool debug_menu_enabled;

/* ---------- prototypes */

void debug_menu_draw_rect(short x0, short y0, short x1, short y1, real alpha, real_argb_color const *color);
bool debug_menu_get_active(void);
void debug_menu_initialize(void);
void debug_menu_dispose(void);
void debug_menu_initialize_for_new_map(void);
void debug_menu_dispose_from_old_map(void);
void debug_menu_update(void);
void debug_menu_open(void);
void render_debug_debug_menu_game(void);
void render_debug_debug_menu(void);
gamepad_state const &debug_menu_get_gamepad_state(void);
gamepad_state const &debug_menu_get_last_gamepad_state(void);
c_debug_menu *debug_menu_get_active_menu(void);
void debug_menu_set_active_menu(c_debug_menu *active_menu, bool dont_open);
void debug_menu_set_caption(short caption_index, char const *caption);
char const *debug_menu_get_caption(short caption_index);
long debug_menu_get_time(void);
void debug_menu_close(void);

#endif // __DEBUG_MENU_MAIN_H__
