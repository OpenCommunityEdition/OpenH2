#ifndef __HUD_UNIT_H__
#define __HUD_UNIT_H__
#pragma once

/* ---------- prototypes */

void hud_initialize_unit_interface(void);
void hud_initialize_unit_interface_for_new_map(void);
void hud_dispose_unit_interface_from_old_map(void);
void hud_dispose_unit_interface(void);
void scripted_hud_show_health(bool show);
void scripted_hud_blink_health(bool blink);
void scripted_hud_show_shield(bool show);
void scripted_hud_blink_shield(bool blink);
void scripted_hud_show_motion_sensor(bool show);
void scripted_hud_blink_motion_sensor(bool blink);
void hud_play_unit_sounds(long user_index);
void hud_fix_unit_data(long old_user_index, long new_user_index);
void hud_update_unit(long user_index);
void hud_render_unit_interface(long user_index);
void hud_render_damage_indicators(long user_index);
void hud_tick_shield(long player_index, real amount);

#endif // __HUD_UNIT_H__
