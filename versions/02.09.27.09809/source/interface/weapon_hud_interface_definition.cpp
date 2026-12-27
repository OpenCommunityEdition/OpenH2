/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "interface/hud_definitions.h"
#include "interface/weapon_hud_interface_definition.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\weapon_hud_interface_definition.cpp"

/* ---------- definitions of other files */

extern tag_reference_definition global_bitmap_reference;

/* ---------- prototypes */

static bool postprocess_weapon_hud_interface(long tag_index, bool for_editing);
static bool postprocess_grenade_hud_interface(long tag_index, bool for_editing);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_weapon_hud_interface_reference, WEAPON_HUD_INTERFACE_TAG);

TAG_FLAGS(grenade_hud_overlay_type_flags, NUMBER_OF_GRENADE_OVERLAY_FLAGS)
{
	"show on flashing",
	"show on empty",
	"show on default",
	"show always"
};

TAG_FLAGS(weapon_hud_overlay_type_flags, NUMBER_OF_WEAPON_OVERLAY_TYPE_FLAGS)
{
	"show on flashing",
	"show on empty",
	"show on reload/overheating",
	"show on default",
	"show always"
};

TAG_ENUM(weapon_hud_state_enum, NUMBER_OF_WEAPON_HUD_STATES)
{
	"inventory ammo",
	"loaded ammo",
	"heat",
	"age",
	"secondary weapon inventory ammo",
	"secondary weapon loaded ammo",
	"distance to target",
	"elevation to target"
};

TAG_FLAGS(weapon_hud_overlay_flags, NUMBER_OF_HUD_WEAPON_OVERLAY_FLAGS)
{
	"flashes when active"
};

TAG_FLAGS(weapon_hud_flashing_flags, NUMBER_OF_WEAPON_HUD_FLASHING_FLAGS)
{
	"use parent hud flashing parameters"
};

TAG_FLAGS(weapon_hud_sound_latched_to_flags, NUMBER_OF_WEAPON_HUD_SOUND_FLAGS)
{
	"auto-aim lock-on",
	"zoom change",
	"should reload",
	"high heat",
	"overheating",
	"low inventory ammo",
	"low battery",
	"no ammo left",
	"battery depleted",
	"fired depleted weapon"
};

TAG_ENUM(weapon_hud_crosshair_type_enum, NUMBER_OF_CROSSHAIR_STATES)
{
	"aim",
	"zoom",
	"charge",
	"should reload",
	"flash heat",
	"flash inventory ammo",
	"flash battery",
	"reload/overheat",
	"flash when firing and no ammo",
	"flash when throwing and no grenade",
	"low ammo and none left to reload",
	"should reload secondary trigger",
	"flash secondary inventory ammo",
	"flash secondary reload",
	"flash when firing secondary trigger with no ammo",
	"low secondary ammo and none left to reload",
	"primary trigger ready",
	"secondary trigger ready",
	"flash when firing with depleted battery"
};

TAG_FLAGS(weapon_hud_crosshair_item_flags, NUMBER_OF_HUD_WEAPON_CROSSHAIR_FLAGS)
{
	"flashes when active",
	"not a sprite",
	"show only when zoomed",
	"show sniper data",
	"hide area outside reticle",
	"one zoom level",
	"don't show when zoomed"
};

TAG_FLAGS(weapon_hud_number_flags, NUMBER_OF_WEAPON_NUMBER_FLAGS)
{
	"divide number by clip size"
};

TAG_BLOCK(weapon_hud_overlay_block, MAXIMUM_NUMBER_OF_WEAPON_PANEL_OVERLAYS, sizeof(struct weapon_hud_overlay_item), NULL, NULL, NULL)
{
	HUD_PLACEMENT_FIELDS,
	HUD_COLOR_FIELDS,
	FIELD_PAD(4),
	{ _field_short_integer, "frame rate" },
	FIELD_PAD(2),
	{ _field_short_integer, "sequence index" },
	{ _field_word_flags, "type", &weapon_hud_overlay_type_flags },
	{ _field_long_flags, "flags", &weapon_hud_overlay_flags },
	FIELD_PAD(16),
	FIELD_PAD(40),
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_hud_static_block, MAXIMUM_NUMBER_OF_WEAPON_HUD_ELEMENTS, sizeof(struct weapon_hud_static_element), NULL, NULL, NULL)
{
	{ _field_enum, "state attached to", &weapon_hud_state_enum },
	WEAPON_HUD_ELEMENT_HEADER_FIELDS,
	STATIC_HUD_ELEMENT_FIELDS,
	FIELD_PAD(40),
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_hud_meter_block, MAXIMUM_NUMBER_OF_WEAPON_HUD_ELEMENTS, sizeof(struct weapon_hud_meter_element), NULL, NULL, NULL)
{
	{ _field_enum, "state attached to", &weapon_hud_state_enum },
	WEAPON_HUD_ELEMENT_HEADER_FIELDS,
	METER_HUD_ELEMENT_FIELDS,
	FIELD_PAD(40),
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_hud_number_block, MAXIMUM_NUMBER_OF_WEAPON_HUD_ELEMENTS, sizeof(struct weapon_hud_number_element), NULL, NULL, NULL)
{
	{ _field_enum, "state attached to", &weapon_hud_state_enum },
	WEAPON_HUD_ELEMENT_HEADER_FIELDS,
	NUMBER_HUD_ELEMENT_FIELDS,
	{ _field_word_flags, "weapon specific flags", &weapon_hud_number_flags },
	FIELD_PAD(2),
	FIELD_PAD(36),
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_hud_overlays_block, MAXIMUM_NUMBER_OF_WEAPON_HUD_ELEMENTS, sizeof(struct weapon_hud_overlays_element), NULL, NULL, NULL)
{
	{ _field_enum, "state attached to", &weapon_hud_state_enum },
	WEAPON_HUD_ELEMENT_HEADER_FIELDS,
	{ _field_tag_reference, "Overlay bitmap", &global_bitmap_reference },
	{ _field_block, "Overlays", &weapon_hud_overlay_block },
	FIELD_PAD(40),
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_hud_crosshair_item_block, MAXIMUM_NUMBER_OF_CROSSHAIR_OVERLAYS, sizeof(struct weapon_hud_crosshair_item), NULL, NULL, NULL)
{
	HUD_PLACEMENT_FIELDS,
	HUD_COLOR_FIELDS,
	FIELD_PAD(4),
	{ _field_short_integer, "frame rate" },
	{ _field_short_integer, "sequence index" },
	{ _field_long_flags, "flags", &weapon_hud_crosshair_item_flags },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_hud_crosshair_block, NUMBER_OF_CROSSHAIR_STATES, sizeof(struct weapon_hud_crosshairs_element), NULL, NULL, NULL)
{
	{ _field_enum, "crosshair type", &weapon_hud_crosshair_type_enum },
	WEAPON_HUD_ELEMENT_HEADER_FIELDS,
	{ _field_tag_reference, "Crosshair bitmap", &global_bitmap_reference },
	{ _field_block, "Crosshair overlays", &weapon_hud_crosshair_item_block },
	FIELD_PAD(40),
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_hud_sound_block, MAXIMUM_NUMBER_OF_HUD_SOUNDS, sizeof(struct sound_hud_element_definition), postprocess_hud_sound, NULL, NULL)
{
	{ _field_tag_reference, "sound^", &global_hud_sound_reference },
	{ _field_long_flags, "latched to", &weapon_hud_sound_latched_to_flags },
	{ _field_real, "scale" },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_GROUP(weapon_hud_interface, WEAPON_HUD_INTERFACE_TAG, WEAPON_HUD_INTERFACE_VERSION, sizeof(struct weapon_hud_interface_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, postprocess_weapon_hud_interface)
{
	{ _field_tag_reference, "child hud", &global_weapon_hud_interface_reference },
	FIELD_EXPLANATION("Flash cutoffs", ""),
	{ _field_word_flags, "flags", &weapon_hud_flashing_flags },
	FIELD_PAD(2),
	{ _field_short_integer, "inventory ammo cutoff" },
	{ _field_short_integer, "loaded ammo cutoff" },
	{ _field_short_integer, "heat cutoff" },
	{ _field_short_integer, "age cutoff" },
	FIELD_PAD(32),
	FIELD_EXPLANATION("Weapon hud screen alignment", ""),
	HUD_ABSOLUTE_PLACEMENT_FIELDS,
	{ _field_block, "static elements", &weapon_hud_static_block },
	{ _field_block, "meter elements", &weapon_hud_meter_block },
	{ _field_block, "number elements", &weapon_hud_number_block },
	FIELD_EXPLANATION("Crosshairs",
		"Crosshairs always go in the center of the screen.\n"
		"Crosshairs can be attached to one of four different states:\n"
		"\n"
		"* Aim: Default crosshair. Frame 0 is the default state, frame 1 is the auto-aim state (frame rate ignored)\n"
		"* Zoom: Zoom overlay. Each zoom level has a corresponding frame (frame rate ignored)\n"
		"* Charge: Charging overlay. If you wish to display an animation for charging, put it here.\n"
		"* Flash: Similar to charging, but for low ammo/batter/heat states\n"
		"* Reload/Overheat: Similar to charging, but for reloading/overheating\n"),
	{ _field_block, "crosshairs", &weapon_hud_crosshair_block },
	{ _field_block, "overlay elements", &weapon_hud_overlays_block },
	FIELD_PAD(4),
	{ _field_block, "", &g_null_block },
	{ _field_block, "screen effect", &global_hud_screen_effect_definition },
	FIELD_PAD(132),
	FIELD_EXPLANATION("Messaging information", ""),
	ICON_HUD_ELEMENT_FIELDS,
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

TAG_BLOCK(grenade_hud_overlay_block, MAXIMUM_NUMBER_OF_WEAPON_PANEL_OVERLAYS, sizeof(struct weapon_hud_overlay_item), NULL, NULL, NULL)
{
	HUD_PLACEMENT_FIELDS,
	HUD_COLOR_FIELDS,
	FIELD_PAD(4),
	{ _field_real, "frame rate" },
	{ _field_short_integer, "sequence index" },
	{ _field_word_flags, "type", &grenade_hud_overlay_type_flags },
	{ _field_long_flags, "flags", &weapon_hud_overlay_flags },
	FIELD_PAD(16),
	FIELD_PAD(40),
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_grenade_hud_interface_reference, GRENADE_HUD_INTERFACE_TAG);

TAG_FLAGS(grenade_hud_sound_latched_to_flags, NUMBER_OF_GRENADE_HUD_SOUND_FLAGS)
{
	"low grenade count",
	"no grenades left",
	"throw on no grenades"
};

TAG_BLOCK(grenade_hud_sound_block, MAXIMUM_NUMBER_OF_HUD_SOUNDS, sizeof(struct sound_hud_element_definition), postprocess_hud_sound, NULL, NULL)
{
	{ _field_tag_reference, "sound^", &global_hud_sound_reference },
	{ _field_long_flags, "latched to", &grenade_hud_sound_latched_to_flags },
	{ _field_real, "scale" },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_GROUP(grenade_hud_interface, GRENADE_HUD_INTERFACE_TAG, GRENADE_HUD_INTERFACE_VERSION, sizeof(struct grenade_hud_interface_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, postprocess_grenade_hud_interface)
{
	FIELD_CUSTOM('ghis'),
	FIELD_EXPLANATION("Grenade hud screen alignment", ""),
	HUD_ABSOLUTE_PLACEMENT_FIELDS,
	FIELD_EXPLANATION("Grenade hud background", ""),
	STATIC_HUD_ELEMENT_FIELDS,
	FIELD_EXPLANATION("Total grenades background", ""),
	STATIC_HUD_ELEMENT_FIELDS,
	FIELD_EXPLANATION("Total grenades numbers", ""),
	NUMBER_HUD_ELEMENT_FIELDS,
	{ _field_short_integer, "flash cutoff" },
	FIELD_PAD(2),
	FIELD_EXPLANATION("Total grenades overlays", ""),
	{ _field_tag_reference, "Overlay bitmap", &global_bitmap_reference },
	{ _field_block, "Overlays", &grenade_hud_overlay_block },
	{ _field_block, "Warning sounds", &grenade_hud_sound_block },
	FIELD_PAD(68),
	FIELD_EXPLANATION("Messaging information", ""),
	ICON_HUD_ELEMENT_FIELDS,
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

/* ---------- private code */

static void postprocess_overlay(char const *name, weapon_hud_overlay_item *item, short item_index, bitmap_group *group)
{
	if (item->sequence_index < 0 ||
		item->sequence_index > group->sequences.count ||
		TAG_BLOCK_GET_ELEMENT(&group->sequences, item->sequence_index, bitmap_group_sequence)->first_bitmap_index == NONE)
	{
		SET_FLAG(item->flags, _hud_overlay_runtime_invalid_bit, true);
		error(_error_silent, "overlay item %d for %s references an invalid sequence", item_index, name);
	}

	postprocess_hud_placement(&item->placement);
}

static void postprocess_crosshair(char const *name, weapon_hud_crosshair_item *item, short item_index, bitmap_group *group)
{
	if (item->sequence_index < 0 ||
		item->sequence_index > group->sequences.count ||
		(!TEST_FLAG(item->flags, _hud_crosshair_not_a_sprite_bit) && TAG_BLOCK_GET_ELEMENT(&group->sequences, item->sequence_index, bitmap_group_sequence)->sprites.count == 0) ||
		TAG_BLOCK_GET_ELEMENT(&group->sequences, item->sequence_index, bitmap_group_sequence)->first_bitmap_index == NONE)
	{
		SET_FLAG(item->flags, _hud_crosshair_runtime_invalid_bit, true);
		error(_error_silent, "crosshair item %d for %s references an invalid sequence", item_index, name);
	}

	postprocess_hud_placement(&item->placement);
}

static bool postprocess_weapon_hud_interface(long tag_index, bool for_editing)
{
	if (!for_editing)
	{
		weapon_hud_interface_definition *definition = weapon_hud_interface_definition_get(tag_index);
		char const *name = tag_get_name(tag_index);
		short index;

		for (index = 0; index < definition->statics.count; index++)
		{
			weapon_hud_static_element *element = TAG_BLOCK_GET_ELEMENT(&definition->statics, index, weapon_hud_static_element);

			if (element->static_element.interface_bitmap.index == NONE)
			{
				SET_FLAG(element->header.runtime_flags, _hud_element_runtime_invalid_bit, true);
				error(_error_silent, "static element %d for %s is not valid", index, name);
			}

			postprocess_hud_placement(&element->static_element.placement);
		}

		for (index = 0; index < definition->meters.count; index++)
		{
			weapon_hud_meter_element *element = TAG_BLOCK_GET_ELEMENT(&definition->meters, index, weapon_hud_meter_element);

			if (element->meter_element.meter_bitmap.index == NONE)
			{
				SET_FLAG(element->header.runtime_flags, _hud_element_runtime_invalid_bit, true);
				error(_error_silent, "meter element %d for %s is not valid", index, name);
			}

			postprocess_hud_placement(&element->meter_element.placement);
		}

		for (index = 0; index < definition->overlays.count; index++)
		{
			weapon_hud_overlays_element *element = TAG_BLOCK_GET_ELEMENT(&definition->overlays, index, weapon_hud_overlays_element);

			if (element->overlays.bitmap.index == NONE)
			{
				SET_FLAG(element->runtime_flags, _hud_element_runtime_invalid_bit, true);
				error(_error_silent, "overlay element %d for %s is not valid", index, name);
			}
			else
			{
				for (short item_index = 0; item_index < element->overlays.items.count; item_index++)
				{
					postprocess_overlay(name, TAG_BLOCK_GET_ELEMENT(&element->overlays.items, item_index, weapon_hud_overlay_item), item_index, bitmap_group_get(element->overlays.bitmap.index));
				}
			}
		}

		for (index = 0; index < definition->crosshairs.count; index++)
		{
			weapon_hud_crosshairs_element *element = TAG_BLOCK_GET_ELEMENT(&definition->crosshairs, index, weapon_hud_crosshairs_element);

			if (element->crosshairs.bitmap.index == NONE)
			{
				SET_FLAG(element->runtime_flags, _hud_element_runtime_invalid_bit, true);
				error(_error_silent, "crosshair element %d for %s is not valid", index, name);
			}
			else
			{
				SET_FLAG(definition->valid_crosshair_types_flags, element->crosshair_type, true);

				for (short item_index = 0; item_index < element->crosshairs.items.count; item_index++)
				{
					postprocess_crosshair(name, TAG_BLOCK_GET_ELEMENT(&element->crosshairs.items, item_index, weapon_hud_crosshair_item), item_index, bitmap_group_get(element->crosshairs.bitmap.index));
				}
			}
		}
	}

	return true;
}

static bool postprocess_grenade_hud_interface(long tag_index, bool for_editing)
{
	if (!for_editing)
	{
		grenade_hud_interface_definition *definition = grenade_hud_interface_definition_get(tag_index);

		postprocess_hud_placement(&definition->background.placement);
		postprocess_hud_placement(&definition->grenade_count_panel.background.placement);
		postprocess_hud_placement(&definition->grenade_count_panel.numbers.placement);

		if (definition->overlays.bitmap.index != NONE)
		{
			for (short item_index = 0; item_index < definition->overlays.items.count; item_index++)
			{
				postprocess_overlay(tag_get_name(tag_index), TAG_BLOCK_GET_ELEMENT(&definition->overlays.items, item_index, weapon_hud_overlay_item), item_index, bitmap_group_get(definition->overlays.bitmap.index));
			}
		}
	}

	return true;
}
