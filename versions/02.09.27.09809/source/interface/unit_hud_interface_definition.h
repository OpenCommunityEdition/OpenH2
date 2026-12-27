#ifndef __UNIT_HUD_INTERFACE_DEFINITION_H__
#define __UNIT_HUD_INTERFACE_DEFINITION_H__
#pragma once

/* ---------- headers */

#include "interface/hud_definitions.h"

/* ---------- constants */

#define UNIT_HUD_INTERFACE_TAG 'unhi'

enum
{
	_unit_hud_shield_recharging = 0,
	_unit_hud_shield_damage,
	_unit_hud_shield_low,
	_unit_hud_shield_empty,
	_unit_hud_health_low,
	_unit_hud_health_empty,
	_unit_hud_minor_damage,
	_unit_hud_major_damage,
	NUMBER_OF_UNIT_HUD_STATES,
};

enum
{
	_auxilary_meter_integrated_light = 0,
	NUMBER_OF_UNIT_AUXILARY_METERS,
};

enum
{
	_auxilary_meter_show_only_when_active_bit = 0,
	_auxilary_meter_flash_once_if_activated_while_disabled_bit,
	NUMBER_OF_UNIT_AUXILARY_METER_FLAGS,
};

enum
{
	_auxilary_overlay_team = 0,
	NUMBER_OF_UNIT_AUXILARY_OVERLAY_TYPES,
};

enum
{
	_auxilary_overlay_use_team_color_bit = 0,
	NUMBER_OF_UNIT_AUXILARY_OVERLAY_FLAGS,
};

/* ---------- macros */

#define unit_hud_interface_definition_get(index) ((unit_hud_interface_definition *)tag_get(UNIT_HUD_INTERFACE_TAG, index))

/* ---------- types */

struct metered_panel_definition
{
	static_hud_element_definition background;
	meter_hud_element_definition meter;
	union
	{
		struct
		{
			pixel32 overcharge_min_color;
			pixel32 overcharge_max_color;
			pixel32 overcharge_flash_color;
			pixel32 overcharge_empty_color;
		} shield_extras;
		struct
		{
			pixel32 mid_color;
			real max_cutoff;
			real min_cutoff;
			long pad;
		} health_extras;
		struct
		{
			real min_cutoff;
			unsigned long flags;
			long pad[2];
		} aux_extras;
	};
	long unused[4];
};

struct auxilary_panel_definition
{
	hud_absolute_placement_definition absolute_placement;
	tag_block auxilary_overlays; /* auxilary_overlay_definition */
	long unused[4];
};

struct motion_sensor_panel_definition
{
	static_hud_element_definition background;
	static_hud_element_definition foreground;
	long unused[8];
};

struct auxilary_overlay_definition
{
	static_hud_element_definition static_element;
	short type;
	word flags;
	long unused0[6];
};

struct unit_hud_interface_definition
{
	hud_absolute_placement_definition absolute_placement;
	static_hud_element_definition background;
	metered_panel_definition shield_meter;
	metered_panel_definition health_meter;
	motion_sensor_panel_definition motion_sensor;
	hud_placement_definition blip_placement;
	auxilary_panel_definition auxilary_panel;
	tag_block warning_sounds; /* sound_hud_element_definition */
	tag_block auxilary_meters; /* auxilary_meter_definition */
	tag_reference new_hud; /* s_new_hud_definition */
	long unused1[89];
	long unused2[12];
};

struct auxilary_meter_definition
{
	short type;
	short pad;
	long unused0[4];
	metered_panel_definition panel;
	long unused1[16];
};

#ifdef TAG_BUILD
/* ---------- globals */

extern tag_reference_definition global_unit_hud_interface_reference;
#endif

#endif // __UNIT_HUD_INTERFACE_DEFINITION_H__
