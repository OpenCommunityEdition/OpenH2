#ifndef __WEAPON_HUD_INTERFACE_DEFINITION_H__
#define __WEAPON_HUD_INTERFACE_DEFINITION_H__
#pragma once

/* ---------- headers */

#include "interface/hud_definitions.h"

/* ---------- constants */

#define WEAPON_HUD_INTERFACE_TAG 'wphi'
#define GRENADE_HUD_INTERFACE_TAG 'grhi'

enum
{
	WEAPON_HUD_INTERFACE_VERSION = 2,
	GRENADE_HUD_INTERFACE_VERSION = 1,
	MAXIMUM_WEAPON_HUD_DEPTH = 16,
};

enum
{
	_grenade_overlay_on_flashing_bit = 0,
	_grenade_overlay_on_empty_bit,
	_grenade_overlay_on_default_bit,
	_grenade_overlay_on_always_bit,
	NUMBER_OF_GRENADE_OVERLAY_FLAGS,
};

enum
{
	_weapon_overlay_on_flashing_bit = 0,
	_weapon_overlay_on_empty_bit,
	_weapon_overlay_on_reload_bit,
	_weapon_overlay_on_default_bit,
	_weapon_overlay_on_always_bit,
	NUMBER_OF_WEAPON_OVERLAY_TYPE_FLAGS,
};

enum
{
	_weapon_state_total_ammo = 0,
	_weapon_state_loaded_ammo,
	_weapon_state_heat,
	_weapon_state_age,
	_weapon_state_secondary_total_ammo,
	_weapon_state_secondary_loaded_ammo,
	_weapon_state_distance_to_target,
	_weapon_state_elevation_to_target,
	NUMBER_OF_WEAPON_HUD_STATES,
};

enum
{
	_crosshair_state_aim = 0,
	_crosshair_state_zoom,
	_crosshair_state_charge,
	_crosshair_state_flash_ammo,
	_crosshair_state_flash_heat,
	_crosshair_state_flash_total_ammo,
	_crosshair_state_flash_total_battery,
	_crosshair_state_reload,
	_crosshair_state_fired_with_no_ammo,
	_crosshair_state_threw_with_no_grenade,
	_crosshair_state_flash_ammo_none_for_reload,
	_crosshair_state_flash_secondary_ammo,
	_crosshair_state_flash_secondary_total_ammo,
	_crosshair_state_secondary_reload,
	_crosshair_state_fired_secondary_with_no_ammo,
	_crosshair_state_flash_secondary_ammo_none_for_reload,
	_crosshair_state_primary_trigger_ready,
	_crosshair_state_secondary_trigger_ready,
	_crosshair_state_flash_fired_battery_depleted,
	NUMBER_OF_CROSSHAIR_STATES,
};

enum
{
	_hud_element_runtime_invalid_bit = 0,
	NUMBER_OF_HUD_RUNTIME_FLAGS,
};

enum
{
	_hud_use_parent_flash_parameters_bit = 0,
	NUMBER_OF_WEAPON_HUD_FLASHING_FLAGS,
};

enum
{
	_weapon_number_divide_by_clip_size_bit = 0,
	NUMBER_OF_WEAPON_NUMBER_FLAGS,
};

enum
{
	_hud_use_on_any_map_type = 0,
	_hud_use_on_solo_map,
	_hud_use_on_multiplayer_map,
	NUMBER_OF_HUD_USE_ON_MAP_TYPES,
};

enum
{
	_hud_overlay_flashes_bit = 0,
	NUMBER_OF_HUD_WEAPON_OVERLAY_FLAGS,
};

enum
{
	_hud_overlay_runtime_invalid_bit = NUMBER_OF_HUD_WEAPON_OVERLAY_FLAGS,
	NUMBER_OF_HUD_WEAPON_OVERLAY_RUNTIME_FLAGS,
};

enum
{
	_hud_crosshair_flashes_bit = 0,
	_hud_crosshair_not_a_sprite_bit,
	_hud_crosshair_not_on_default_zoom_bit,
	_hud_crosshair_show_sniper_data_bit,
	_hud_crosshair_hide_outside_area_bit,
	_hud_crosshair_one_zoom_level_bit,
	_hud_crosshair_only_on_default_zoom_bit,
	NUMBER_OF_HUD_WEAPON_CROSSHAIR_FLAGS,
};

enum
{
	_hud_crosshair_runtime_invalid_bit = NUMBER_OF_HUD_WEAPON_CROSSHAIR_FLAGS,
	NUMBER_OF_HUD_WEAPON_CROSSHAIR_RUNTIME_FLAGS,
};

enum
{
	_hud_screen_effect_mask_only_when_zoomed_bit = 0,
	_hud_screen_effect_mask_mirror_horizontally_bit,
	_hud_screen_effect_mask_mirror_vertically_bit,
	_hud_screen_effect_mask_use_new_hotness_bit,
	NUMBER_OF_HUD_SCREEN_EFFECT_MASK_FLAGS,
};

enum
{
	_hud_screen_effect_convolution_only_when_zoomed_bit = 0,
	NUMBER_OF_HUD_SCREEN_EFFECT_CONVOLUTION_FLAGS,
};

enum
{
	_hud_screen_effect_light_enhancement_only_when_zoomed_bit = 0,
	_hud_screen_effect_light_enhancement_connect_to_flashlight_bit,
	_hud_screen_effect_light_enhancement_uses_convolution_mask_bit,
	NUMBER_OF_HUD_SCREEN_EFFECT_LIGHT_ENHANCEMENT_FLAGS,
};

enum
{
	_hud_screen_effect_desaturation_only_when_zoomed_bit = 0,
	_hud_screen_effect_desaturation_connect_to_flashlight_bit,
	_hud_screen_effect_desaturation_is_additive_bit,
	_hud_screen_effect_desaturation_uses_convolution_mask_bit,
	NUMBER_OF_HUD_SCREEN_EFFECT_DESATURATION_FLAGS,
};

enum
{
	_hud_screen_effect_only_when_zoomed_bit = 0,
	NUMBER_OF_HUD_SCREEN_EFFECT_FLAGS,
};

enum
{
	_grenade_hud_low_grenade_count_bit = 0,
	_grenade_hud_no_grenades_left_bit,
	_grenade_hud_throw_on_no_grenades_bit,
	NUMBER_OF_GRENADE_HUD_SOUND_FLAGS,
};

enum
{
	_weapon_hud_auto_aim_lock_on_bit = 0,
	_weapon_hud_zoom_change_bit,
	_weapon_hud_should_reload_bit,
	_weapon_hud_high_heat_bit,
	_weapon_hud_overheating_bit,
	_weapon_hud_low_total_ammo_bit,
	_weapon_hud_low_battery_bit,
	_weapon_hud_no_total_ammo_left_bit,
	_weapon_hud_battery_depleted_bit,
	_weapon_hud_fired_depleted_weapon_bit,
	NUMBER_OF_WEAPON_HUD_SOUND_FLAGS,
};

enum
{
	MAXIMUM_NUMBER_OF_WEAPON_HUD_ELEMENTS = 16,
	MAXIMUM_NUMBER_OF_WEAPON_PANEL_OVERLAYS = 16,
	MAXIMUM_NUMBER_OF_CROSSHAIR_OVERLAYS = 16,
};

/* ---------- macros */

#ifdef TAG_BUILD
#define WEAPON_HUD_ELEMENT_HEADER_FIELDS \
	FIELD_PAD(2), \
	{ _field_enum, "can use on map type", &global_hud_use_on_map_type_enum_definition }, \
	FIELD_PAD(2), \
	FIELD_PAD(28)
#endif

#define weapon_hud_interface_definition_get(index) ((weapon_hud_interface_definition *)tag_get(WEAPON_HUD_INTERFACE_TAG, index))
#define grenade_hud_interface_definition_get(index) ((grenade_hud_interface_definition *)tag_get(GRENADE_HUD_INTERFACE_TAG, index))

/* ---------- types */

struct weapon_flash_state_definition
{
	short flags;
	short pad;
	short total_ammo;
	short loaded_ammo;
	short heat;
	short age;
	long unused[8];
};

struct weapon_hud_element_header
{
	short state_type;
	short runtime_flags;
	short use_on_map_type;
	short pad;
	long unused[7];
};

struct weapon_hud_static_element
{
	weapon_hud_element_header header;
	static_hud_element_definition static_element;
	long unused[10];
};

struct weapon_hud_meter_element
{
	weapon_hud_element_header header;
	meter_hud_element_definition meter_element;
	long unused[10];
};

struct weapon_hud_number_element
{
	weapon_hud_element_header header;
	number_hud_element_definition number_element;
	word weapon_flags;
	short pad;
	long unused[9];
};

struct weapon_hud_crosshair_item
{
	hud_placement_definition placement;
	hud_color_definition colors;
	short frame_rate;
	short sequence_index;
	long flags;
	long unused[8];
};

struct weapon_hud_crosshair_definition
{
	tag_reference bitmap;
	tag_block items; /* weapon_hud_crosshair_item */
};

struct weapon_hud_crosshairs_element
{
	short crosshair_type;
	short runtime_flags;
	short use_on_map_type;
	short pad;
	long unused[7];
	weapon_hud_crosshair_definition crosshairs;
	long unused2[10];
};

struct weapon_hud_overlay_item
{
	hud_placement_definition placement;
	hud_color_definition colors;
	short frame_rate;
	short pad;
	short sequence_index;
	short type;
	long flags;
	long unused[14];
};

struct weapon_hud_overlay_definition
{
	tag_reference bitmap;
	tag_block items; /* weapon_hud_overlay_item */
};

struct weapon_hud_overlays_element
{
	short state_type;
	short runtime_flags;
	short use_on_map_type;
	short pad;
	long unused[7];
	weapon_hud_overlay_definition overlays;
	long unused2[10];
};

struct hud_screen_effect_reference_definition
{
	unsigned long flags;
	long unused0[8];
	tag_reference screen_effect;
	long unused1[8];
};

struct hud_screen_effect_definition
{
	long unused1[1];
	word mask_flags;
	word mask_pad;
	long mask_unused[4];
	tag_reference mask_fullscreen;
	tag_reference mask_splitscreen;
	long unused2[32];
	hud_screen_effect_reference_definition fullscreen;
	hud_screen_effect_reference_definition splitscreen;
};

struct weapon_hud_interface_definition
{
	tag_reference parent_hud;
	weapon_flash_state_definition flash_cutoffs;
	hud_absolute_placement_definition absolute_placement;
	tag_block statics; /* weapon_hud_static_element */
	tag_block meters; /* weapon_hud_meter_element */
	tag_block numbers; /* weapon_hud_number_element */
	tag_block crosshairs; /* weapon_hud_crosshairs_element */
	tag_block overlays; /* weapon_hud_overlays_element */
	unsigned long valid_crosshair_types_flags;
	tag_block warning_sounds; /* sound_hud_element_definition */
	tag_block screen_effects; /* hud_screen_effect_definition */
	long unused1[33];
	icon_hud_element_definition messaging_icon;
	long unused2[12];
};

struct grenade_count_panel_definition
{
	static_hud_element_definition background;
	number_hud_element_definition numbers;
	short flash_cutoff;
	short pad;
};

struct grenade_hud_interface_definition
{
	hud_absolute_placement_definition absolute_placement;
	static_hud_element_definition background;
	grenade_count_panel_definition grenade_count_panel;
	weapon_hud_overlay_definition overlays;
	tag_block warning_sounds; /* sound_hud_element_definition */
	long unused0[17];
	tag_reference messaging_icon_bitmap;
	long unused2[12];
};

#ifdef TAG_BUILD
/* ---------- globals */

extern tag_reference_definition global_weapon_hud_interface_reference;
extern tag_reference_definition global_grenade_hud_interface_reference;
#endif

#endif // __WEAPON_HUD_INTERFACE_DEFINITION_H__
