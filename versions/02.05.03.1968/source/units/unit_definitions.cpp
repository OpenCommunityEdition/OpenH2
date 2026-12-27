/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_definitions.h"
#include "ai/ai_scenario_definitions.h"
#include "camera/camera_track_definitions.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "effects/effect_definitions.h"
#include "game/game.h"
#include "game/game_time.h"
#include "interface/hud_definitions.h"
#include "interface/unit_hud_interface_definition.h"
#include "items/equipment_definitions.h"
#include "items/weapon_definitions.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/damage_effect_definitions.h"
#include "tag_files/tag_groups.h"
#include "units/dialogue_definitions.h"
#include "units/unit_definitions.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\units\\unit_definitions.cpp"

#define MINIMUM_CAMERA_FIELD_OF_VIEW (0.01f * _pi / 2.0f)
#define MAXIMUM_CAMERA_FIELD_OF_VIEW (0.99f * _pi / 2.0f)

/* ---------- prototypes */

static char *format_unit_hud_reference(long tag_index, tag_block *block, long hud_index, char *string);
static char *format_unit_camera_track(long tag_index, tag_block *block, long camera_track_index, char *string);
static char *format_powered_seat(long tag_index, tag_block *block, long powered_seat_index, char *string);
static char *format_dialogue_variant(long tag_index, tag_block *block, long dialogue_variant_index, char *string);
static bool unit_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

static char const *unit_camera_track_names[MAXIMUM_NUMBER_OF_UNIT_CAMERA_TRACKS] =
{
	"loose",
	"tight"
};

static char const *powered_seat_names[NUMBER_OF_POWERED_SEATS] =
{
	"driver",
	"gunner"
};

TAG_BLOCK(unit_hud_reference_block, NUMBER_OF_UNIT_HUD_TYPES, sizeof(unit_hud_reference), NULL, format_unit_hud_reference, NULL)
{
	{ _field_tag_reference, "unit hud interface", &global_unit_hud_interface_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_BLOCK(unit_camera_track_block, MAXIMUM_NUMBER_OF_UNIT_CAMERA_TRACKS, sizeof(unit_camera_track), NULL, format_unit_camera_track, NULL)
{
	{ _field_tag_reference, "track", &global_camera_track_reference },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(global_ai_seat_type_enum, k_unit_ai_seat_type_count)
{
	"NONE",
	"passenger",
	"gunner",
	"small cargo",
	"large cargo",
	"driver"
};

static char const *unit_seat_flags_strings[] =
{
	"invisible",
	"locked",
	"driver",
	"gunner",
	"third person camera",
	"allows weapons",
	"third person on enter",
	"first person camera slaved to gun.",
	"allow vehicle communication animations",
	"not valid without driver",
	"allow AI noncombatants",
	"boarding seat"
};

static flags_definition const unit_seat_flags =
{
	NUMBER_OF_UNIT_SEAT_FLAGS,
	unit_seat_flags_strings
};

TAG_BLOCK(unit_seat_block, MAXIMUM_SEATS_PER_UNIT_DEFINITION, sizeof(unit_seat), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &unit_seat_flags },
	{ _field_old_string_id, "label" },
	{ _field_old_string_id, "marker name^" },
	FIELD_PAD(32),
	{ _field_real_vector3d, "acceleration scale" },
	{ _field_real, "AI scariness" },
	{ _field_enum, "ai seat type", &global_ai_seat_type_enum },
	{ _field_short_block_index, "boarding seat", &unit_seat_block },
	FIELD_PAD(4),
	{ _field_real, "yaw rate:degrees per second" },
	{ _field_real, "pitch rate:degrees per second" },
	{ _field_string, "camera marker name" },
	{ _field_string, "camera submerged marker name" },
	{ _field_angle, "pitch auto-level" },
	{ _field_angle_bounds, "pitch range" },
	{ _field_block, "camera tracks", &unit_camera_track_block },
	{ _field_block, "unit hud interface", &unit_hud_reference_block },
	FIELD_PAD(4),
	{ _field_short_integer, "hud text message index" },
	FIELD_PAD(2),
	{ _field_angle, "yaw minimum" },
	{ _field_angle, "yaw maximum" },
	{ _field_tag_reference, "built-in gunner", &global_actor_variant_reference },
	FIELD_PAD(20),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(unit_weapon_reference, WEAPON_DEFINITION_TAG);

TAG_BLOCK(unit_weapon_block, MAXIMUM_INITIAL_WEAPONS_PER_UNIT, sizeof(unit_initial_weapon), NULL, NULL, NULL)
{
	{ _field_tag_reference, "weapon^", &unit_weapon_reference },
	FIELD_PAD(20),
	FIELD_TERMINATOR
};

TAG_BLOCK(powered_seat_block, NUMBER_OF_POWERED_SEATS, sizeof(powered_seat_definition), NULL, format_powered_seat, NULL)
{
	FIELD_PAD(4),
	{ _field_real, "driver powerup time:seconds" },
	{ _field_real, "driver powerdown time:seconds" },
	FIELD_PAD(56),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(dialogue_reference, DIALOGUE_DEFINITION_TAG);

TAG_BLOCK(dialogue_variant_block, MAXIMUM_DIALOGUE_VARIANTS_PER_UNIT, sizeof(dialogue_variant_definition), NULL, format_dialogue_variant, NULL)
{
	{ _field_short_integer, "variant number#variant number to use this dialogue with (must match the suffix in the permutations on the unit's model)" },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_tag_reference, "dialogue", &dialogue_reference },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(spawned_actor_reference, ACTOR_VARIANT_DEFINITION_TAG);

static unsigned long unit_group_tags[] =
{
	BIPED_DEFINITION_TAG,
	VEHICLE_DEFINITION_TAG,
	NONE
};

static tag_reference_definition unit_reference =
{
	0,
	NONE,
	unit_group_tags
};

TAG_FLAGS(unit_flags, NUMBER_OF_UNIT_DEFINITION_FLAGS)
{
	"circular aiming",
	"destroyed after dying",
	"half-speed interpolation",
	"fires from camera",
	"entrance inside bounding sphere",
	"unused",
	"causes passenger dialogue",
	"resists pings",
	"melee attack is fatal",
	"don't reface during pings",
	"has no aiming",
	"simple creature",
	"impact melee attaches to unit",
	"impact melee dies on shields",
	"cannot open doors automatically",
	"melee attackers cannot attach",
	"not instantly killed by melee",
	"shield sapping",
	"runs around flaming",
	"inconsequential",
	"special cinematic unit",
	"ignored by autoaiming",
	"shields fry infection forms",
	"integrated light cntrls weapon",
	"integrated light lasts forever"
};

TAG_ENUM(unit_function_mode_enum, NUMBER_OF_UNIT_FUNCTION_MODES)
{
	"none",
	"driver seat power",
	"gunner seat power",
	"aiming change",
	"mouth aperture",
	"integrated light power",
	"can blink",
	"shield sapping",
	"driver seat occupied",
	"gunner seat occupied"
};

TAG_ENUM(unit_default_team_enum, NUMBER_OF_CAMPAIGN_TEAMS)
{
	"none",
	"player",
	"human",
	"covenant",
	"flood",
	"sentinel",
	"unused (6)",
	"unused (7)",
	"unused (8)",
	"unused (9)"
};

TAG_GROUP(unit, UNIT_DEFINITION_TAG, 2, sizeof(_unit_definition), FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, unit_postprocess)
{
	FIELD_EXPLANATION("$$$ UNIT $$$", ""),
	{ _field_long_flags, "flags", &unit_flags },
	{ _field_enum, "default team", &unit_default_team_enum },
	{ _field_enum, "constant sound volume", &ai_sound_volume_enum },
	{ _field_real, "rider damage fraction:[0,+inf]#what percent damage applied to us gets applied to our children (i.e., riders)" },
	{ _field_tag_reference, "integrated light toggle", &global_effect_reference },
	{ _field_enum, "A in", &unit_function_mode_enum },
	{ _field_enum, "B in", &unit_function_mode_enum },
	{ _field_enum, "C in", &unit_function_mode_enum },
	{ _field_enum, "D in", &unit_function_mode_enum },
	{ _field_angle, "camera field of view:degrees" },
	{ _field_real, "camera stiffness" },
	{ _field_string, "camera marker name" },
	{ _field_string, "camera submerged marker name" },
	{ _field_angle, "pitch auto-level" },
	{ _field_angle_bounds, "pitch range" },
	{ _field_block, "camera tracks", &unit_camera_track_block },
	{ _field_real_vector3d, "seat acceleration scale" },
	FIELD_PAD(12),
	{ _field_real, "soft ping threshold:[0,1]" },
	{ _field_real, "soft ping interrupt time:seconds" },
	{ _field_real, "hard ping threshold:[0,1]" },
	{ _field_real, "hard ping interrupt time:seconds" },
	{ _field_real, "hard death threshold:[0,1]" },
	{ _field_real, "feign death threshold:[0,1]" },
	{ _field_real, "feign death time:seconds" },
	{ _field_real, "distance of evade anim:world units#this must be set to tell the AI how far it should expect our evade animation to move us" },
	{ _field_real, "distance of dive anim:world units#this must be set to tell the AI how far it should expect our dive animation to move us" },
	FIELD_PAD(4),
	{ _field_real, "stunned movement threshold:[0,1]#if we take this much damage in a short space of time we will play our 'stunned movement' animations" },
	{ _field_real, "feign death chance:[0,1]" },
	{ _field_real, "feign repeat chance:[0,1]" },
	{ _field_tag_reference, "spawned actor#actor variant which we spawn when we are destroyed or self-destruct", &spawned_actor_reference },
	{ _field_short_integer_bounds, "spawned actor count#number of actors which we spawn" },
	{ _field_real, "spawned velocity#velocity at which we throw spawned actors" },
	{ _field_angle, "aiming velocity maximum:degrees per second" },
	{ _field_angle, "aiming acceleration maximum:degrees per second squared" },
	{ _field_real_fraction, "casual aiming modifier:[0,1]" },
	{ _field_angle, "looking velocity maximum:degrees per second" },
	{ _field_angle, "looking acceleration maximum:degrees per second squared" },
	FIELD_PAD(8),
	{ _field_real, "AI vehicle radius#radius around this unit that the AI tries to avoid when entering it as a vehicle (zero = use bounding sphere radius)" },
	{ _field_real, "AI danger radius#danger radius around this unit that the AI tries to avoid" },
	{ _field_tag_reference, "melee damage", &global_damage_reference },
	{ _field_enum, "motion sensor blip size", &global_hud_blip_type_definition },
	FIELD_PAD(2),
	FIELD_PAD(12),
	{ _field_block, "NEW HUD INTERFACES", &unit_hud_reference_block },
	{ _field_block, "dialogue variants", &dialogue_variant_block },
	{ _field_real, "grenade velocity:world units per second" },
	{ _field_enum, "grenade type", &global_grenade_type_enum },
	{ _field_short_integer, "grenade count" },
	FIELD_PAD(4),
	{ _field_block, "powered seats", &powered_seat_block },
	{ _field_block, "weapons", &unit_weapon_block },
	{ _field_block, "seats", &unit_seat_block },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- public code */

long unit_definition_get_active_hud_index(unit_definition const *unit_definition, bool in_multiplayer)
{
	long result = NONE;
	short hud_index = in_multiplayer ? _unit_hud_multiplayer : _unit_hud_default;

	hud_index = (short)MIN(hud_index, unit_definition->unit.huds.count - 1);
	result = hud_index < 0 ? NONE : TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.huds, hud_index, unit_hud_reference)->hud.index;

	return result;
}

long unit_definition_get_seat_active_hud_index(unit_definition const *unit_definition, short seat_index, bool in_multiplayer)
{
	unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, unit_seat);
	long result = NONE;
	short hud_index = in_multiplayer ? _unit_hud_multiplayer : _unit_hud_default;

	hud_index = (short)MIN(hud_index, seat->seat_huds.count - 1);
	result = hud_index < 0 ? NONE : TAG_BLOCK_GET_ELEMENT(&seat->seat_huds, hud_index, unit_hud_reference)->hud.index;

	return result;
}

#ifdef TAG_BUILD

/* ---------- private code */

static char *format_unit_hud_reference(long tag_index, tag_block *block, long hud_index, char *string)
{
	static char const *unit_hud_type_names[] =
	{
		"default/solo player hud",
		"multiplayer hud"
	};

	if (hud_index >= 0 && hud_index < NUMBEROF(unit_hud_type_names))
	{
		strcpy(string, unit_hud_type_names[hud_index]);
	}
	else
	{
		strcpy(string, "BAD");
	}

	return string;
}

static char *format_unit_camera_track(long tag_index, tag_block *block, long camera_track_index, char *string)
{
	match_assert(THIS_FILE, 119, camera_track_index>=0 && camera_track_index<MAXIMUM_NUMBER_OF_UNIT_CAMERA_TRACKS);

	return strcpy(string, unit_camera_track_names[camera_track_index]);
}

static char *format_powered_seat(long tag_index, tag_block *block, long powered_seat_index, char *string)
{
	match_assert(THIS_FILE, 263, powered_seat_index>=0 && powered_seat_index<NUMBER_OF_POWERED_SEATS);

	return strcpy(string, powered_seat_names[powered_seat_index]);
}

static char *format_dialogue_variant(long tag_index, tag_block *block, long dialogue_variant_index, char *string)
{
	match_assert(THIS_FILE, 295, dialogue_variant_index>=0 && dialogue_variant_index<MAXIMUM_DIALOGUE_VARIANTS_PER_UNIT);

	return strcpy(string, TAG_BLOCK_GET_ELEMENT(block, dialogue_variant_index, dialogue_variant_definition)->dialogue_variant.name);
}

static bool unit_postprocess(long tag_index, bool for_editing)
{
	unit_definition *unit_definition = unit_definition_get(tag_index);

	if (!for_editing)
	{
		if (unit_definition->unit.camera_field_of_view < MINIMUM_CAMERA_FIELD_OF_VIEW || unit_definition->unit.camera_field_of_view > MAXIMUM_CAMERA_FIELD_OF_VIEW)
		{
			unit_definition->unit.camera_field_of_view = observer_default_field_of_view();
		}

		if (unit_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = model_definition_get(unit_definition->object.model.index);

			if (model_definition->render_model.index == NONE || model_definition->animation_graph.index == NONE)
			{
				error(_error_silent, "### WARNING unit '%s' does not have both a render model and an animation graph", tag_get_name(tag_index));
			}
		}
		else
		{
			error(_error_silent, "### WARNING unit '%s' does not have a model tag", tag_get_name(tag_index));
		}

		unit_definition->unit.runtime_soft_ping_minimum_interrupt_ticks = (short)(unit_definition->unit.soft_ping_minimum_interrupt_time * TICKS_PER_SECOND);
		unit_definition->unit.runtime_hard_ping_minimum_interrupt_ticks = (short)(unit_definition->unit.hard_ping_minimum_interrupt_time * TICKS_PER_SECOND);
	}

	return true;
}

#endif // TAG_BUILD
