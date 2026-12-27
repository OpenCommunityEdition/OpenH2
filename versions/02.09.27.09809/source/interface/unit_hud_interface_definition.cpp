/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "interface/hud_definitions.h"
#include "interface/new_hud_definitions.h"
#include "interface/unit_hud_interface_definition.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\unit_hud_interface_definition.cpp"

/* ---------- definitions of other files */

extern tag_reference_definition global_bitmap_reference;

/* ---------- prototypes */

static bool postprocess_unit_hud_interface(long tag_index, bool for_editing);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_unit_hud_interface_reference, UNIT_HUD_INTERFACE_TAG);

TAG_FLAGS(unit_hud_sound_latched_to_flags, NUMBER_OF_UNIT_HUD_STATES)
{
	"shield recharging",
	"shield damaged",
	"shield low",
	"shield empty",
	"health low",
	"health empty",
	"health minor damage",
	"health major damage"
};

TAG_ENUM(unit_hud_auxilary_meter_type_enum, NUMBER_OF_UNIT_AUXILARY_METERS)
{
	"integrated light"
};

TAG_FLAGS(unit_hud_auxilary_meter_flags, NUMBER_OF_UNIT_AUXILARY_METER_FLAGS)
{
	"show only when active",
	"flash once if activated while disabled"
};

TAG_BLOCK(unit_hud_sound_block, MAXIMUM_NUMBER_OF_HUD_SOUNDS, sizeof(struct sound_hud_element_definition), postprocess_hud_sound, NULL, NULL)
{
	{ _field_tag_reference, "sound^", &global_hud_sound_reference },
	{ _field_long_flags, "latched to", &unit_hud_sound_latched_to_flags },
	{ _field_real, "scale" },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_ENUM(unit_hud_auxilary_overlay_type_enum, NUMBER_OF_UNIT_AUXILARY_OVERLAY_TYPES)
{
	"team icon"
};

TAG_FLAGS(unit_hud_auxilary_overlay_flags, NUMBER_OF_UNIT_AUXILARY_OVERLAY_FLAGS)
{
	"use team color"
};

TAG_BLOCK(unit_hud_auxilary_overlay_block, 16, sizeof(struct auxilary_overlay_definition), NULL, NULL, NULL)
{
	STATIC_HUD_ELEMENT_FIELDS,
	{ _field_enum, "type", &unit_hud_auxilary_overlay_type_enum },
	{ _field_word_flags, "flags", &unit_hud_auxilary_overlay_flags },
	FIELD_PAD(24),
	FIELD_TERMINATOR
};

TAG_BLOCK(unit_hud_auxilary_panel_block, 16, sizeof(struct auxilary_meter_definition), NULL, NULL, NULL)
{
	{ _field_enum, "type", &unit_hud_auxilary_meter_type_enum },
	FIELD_PAD(2),
	FIELD_PAD(16),
	FIELD_EXPLANATION("BACKGROUND", ""),
	STATIC_HUD_ELEMENT_FIELDS,
	FIELD_EXPLANATION("METER", ""),
	METER_HUD_ELEMENT_FIELDS,
	{ _field_real, "minimum fraction cutoff" },
	{ _field_long_flags, "flags", &unit_hud_auxilary_meter_flags },
	FIELD_PAD(24),
	FIELD_PAD(64),
	FIELD_TERMINATOR
};

TAG_GROUP(unit_hud_interface, UNIT_HUD_INTERFACE_TAG, 1, sizeof(struct unit_hud_interface_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, postprocess_unit_hud_interface)
{
	FIELD_CUSTOM('uhis'),
	FIELD_EXPLANATION("Weapon hud screen alignment", ""),
	HUD_ABSOLUTE_PLACEMENT_FIELDS,
	FIELD_EXPLANATION("Unit hud background", ""),
	STATIC_HUD_ELEMENT_FIELDS,
	FIELD_EXPLANATION("Shield panel background", ""),
	STATIC_HUD_ELEMENT_FIELDS,
	FIELD_EXPLANATION("Shield panel meter", ""),
	METER_HUD_ELEMENT_FIELDS,
	{ _field_rgb_color, "overcharge minimum color" },
	{ _field_rgb_color, "overcharge maximum color" },
	{ _field_rgb_color, "overcharge flash color" },
	{ _field_rgb_color, "overcharge empty color" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("Health panel background", ""),
	STATIC_HUD_ELEMENT_FIELDS,
	FIELD_EXPLANATION("Health panel meter", ""),
	METER_HUD_ELEMENT_FIELDS,
	{ _field_rgb_color, "medium health left color" },
	{ _field_real, "max color health fraction cutoff" },
	{ _field_real, "min color health fraction cutoff" },
	FIELD_PAD(20),
	FIELD_EXPLANATION("Motion sensor background", ""),
	STATIC_HUD_ELEMENT_FIELDS,
	FIELD_EXPLANATION("Motion sensor foreground", ""),
	STATIC_HUD_ELEMENT_FIELDS,
	FIELD_PAD(32),
	FIELD_EXPLANATION("Motion sensor center", "The blips use this as a reference point"),
	HUD_PLACEMENT_FIELDS,
	FIELD_EXPLANATION("Auxilary overlays", ""),
	HUD_ABSOLUTE_PLACEMENT_FIELDS,
	{ _field_block, "overlays", &unit_hud_auxilary_overlay_block },
	FIELD_PAD(16),
	FIELD_EXPLANATION("Hud warning sounds", ""),
	{ _field_block, "sounds", &unit_hud_sound_block },
	FIELD_EXPLANATION("Auxilary hud meters", ""),
	{ _field_block, "meters", &unit_hud_auxilary_panel_block },
	FIELD_EXPLANATION("NEW hud", ""),
	{ _field_tag_reference, "new hud", &global_new_hud_definition_reference },
	FIELD_PAD(356),
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

/* ---------- private code */

static bool postprocess_unit_hud_interface(long tag_index, bool for_editing)
{
	if (!for_editing)
	{
		unit_hud_interface_definition *definition = unit_hud_interface_definition_get(tag_index);
		short index;

		postprocess_hud_placement(&definition->background.placement);
		postprocess_hud_placement(&definition->blip_placement);
		postprocess_hud_placement(&definition->motion_sensor.background.placement);
		postprocess_hud_placement(&definition->motion_sensor.foreground.placement);
		postprocess_hud_placement(&definition->shield_meter.background.placement);
		postprocess_hud_placement(&definition->shield_meter.meter.placement);
		postprocess_hud_placement(&definition->health_meter.background.placement);
		postprocess_hud_placement(&definition->health_meter.meter.placement);

		for (index = 0; index < definition->auxilary_meters.count; index++)
		{
			auxilary_meter_definition *meter = TAG_BLOCK_GET_ELEMENT(&definition->auxilary_meters, index, auxilary_meter_definition);

			postprocess_hud_placement(&meter->panel.background.placement);
			postprocess_hud_placement(&meter->panel.meter.placement);
		}

		for (index = 0; index < definition->auxilary_panel.auxilary_overlays.count; index++)
		{
			auxilary_overlay_definition *overlay = TAG_BLOCK_GET_ELEMENT(&definition->auxilary_panel.auxilary_overlays, index, auxilary_overlay_definition);

			postprocess_hud_placement(&overlay->static_element.placement);
		}
	}

	return true;
}
