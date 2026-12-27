#ifndef __HUD_WEAPON_H__
#define __HUD_WEAPON_H__
#pragma once

/* ---------- types */

struct rasterizer_screen_effect_parameters;
struct weapon_definition;
struct weapon_interface_state;

/* ---------- prototypes */

void hud_initialize_weapon_interface(void);
void hud_initialize_weapon_interface_for_new_map(void);
void hud_dispose_weapon_interface_from_old_map(void);
void hud_dispose_weapon_interface(void);
void hud_fix_weapon_data(long old_user_index, long new_user_index);
void hud_build_weapon_state(long user_index, long *out_weapon_index, weapon_definition **out_weapon_definition, weapon_interface_state *out_weapon_state, long *out_hud_index, bool *out_is_driver);
void hud_update_weapon(long user_index);
void hud_render_weapon_interface(long user_index);
void scripted_hud_show_crosshair(bool show);
void scripted_hud_show_ammo(bool show);
bool hud_build_weapon_screen_effect(long user_index, rasterizer_screen_effect_parameters *screen_effect);

#endif // __HUD_WEAPON_H__
