#ifndef __HUD_DRAW_H__
#define __HUD_DRAW_H__
#pragma once

/* ---------- types */

struct bitmap_data;
struct hud_absolute_placement_definition;
struct hud_color_definition;
struct hud_placement_definition;
struct meter_hud_element_definition;
struct number_hud_element_definition;
union point2d;
union real_rectangle2d;
struct static_hud_element_definition;
struct weapon_hud_overlay_definition;

/* ---------- prototypes */

real hud_globals_get_scale(bool in_multiplayer);
void hud_calculate_point(long local_player_index, hud_absolute_placement_definition const *absolute_placement, hud_placement_definition const *placement, bitmap_data const *bitmap_data, bool in_multiplayer, real override_scale, point2d *result);
void hud_retrieve_bitmap_and_bounding_rect(long bitmap_group_index, short sequence_index, short frame_index, bitmap_data **bitmap, real_rectangle2d const **clip);
long get_flash_duration(hud_color_definition const *hud_color);
unsigned long get_flash_color(hud_color_definition const *hud_color_def, long reference_value);
void hud_draw_meter(long local_player_index, hud_absolute_placement_definition const *placement, meter_hud_element_definition const *meter, unsigned char min_value, unsigned char max_value, short draw_flags, real reference_time, real reference_value);
void hud_draw_numbers(long local_player_index, hud_absolute_placement_definition const *placement, number_hud_element_definition const *numbers, short value, short decimal_value, short draw_flags, long flash_reference_time, real override_scale);
void hud_draw_static_element(long local_player_index, hud_absolute_placement_definition const *placement, static_hud_element_definition const *static_element, short draw_flags, long flash_reference_time);
void hud_draw_weapon_overlays(long local_player_index, hud_absolute_placement_definition const *placement, weapon_hud_overlay_definition const *overlays, long type_flags, long reference_time, short draw_flags, bool in_multiplayer);
void hud_draw_bitmap(long local_player_index, bitmap_data const *bitmap, hud_absolute_placement_definition const *absolute_placement, hud_placement_definition const *placement, real_rectangle2d const *clip, real scale, real theta, unsigned long color, bool in_multiplayer, bool is_interface_bitmap, bool is_crosshair_bitmap);
void hud_draw_bitmap_direct(bitmap_data const *bitmap, short placement, point2d const *point, real_rectangle2d const *clip, real scale, real theta, unsigned long color, bool is_interface_bitmap);

#endif // __HUD_DRAW_H__
