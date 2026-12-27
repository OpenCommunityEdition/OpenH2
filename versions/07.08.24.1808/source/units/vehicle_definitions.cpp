/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "math/real_math.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/vehicle_definitions.h"
#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\units\\vehicle_definitions.cpp"

#ifdef TAG_BUILD
enum
{
	k_vehicle_gear_count_max = 16
};

/* ---------- prototypes */

static wchar_t *vehicle_gear_format(long tag_index, tag_block *block, long gear_index, wchar_t *string, long string_size);
static bool vehicle_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

/* defined by others */
extern tag_reference_definition global_effect_reference;
extern tag_reference_definition global_material_effects_reference;
extern tag_reference_definition global_sound_reference;
extern enum_definition player_training_vehicle_type_enum;

TAG_FLAGS(vehicle_flags, k_vehicle_definition_flags_count)
{
	"speed wakes physics",
	"turn wakes physics",
	"driver power wakes physics",
	"gunner power wakes physics",
	"control opposite speed sets brake",
	"slide wakes physics",
	"kills riders at terminal velocity",
	"causes collision damage",
	"ai weapon cannot rotate",
	"ai does not require driver",
	"ai unused",
	"ai driver enable",
	"ai driver flying",
	"ai driver can-sidestep",
	"ai driver hovering",
	"vehicle steers directly",
	"unused",
	"has e-brake",
	"noncombat vehicle",
	"no friction w/driver",
	"can trigger automatic opening doors",
	"autoaim when teamless"
};

TAG_ENUM(vehicle_control_enum, k_vehicle_control_count)
{
	"vehicle control normal",
	"vehicle control unused",
	"vehicle control tank"
};

TAG_ENUM(vehicle_type_enum, k_vehicle_type_count)
{
	"human tank",
	"human jeep",
	"human boat",
	"human plane",
	"alien scout",
	"alien fighter",
	"turret"
};

TAG_ENUM(vehicle_specific_type_enum, k_vehicle_specific_type_count)
{
	"none",
	"ghost",
	"wraith",
	"spectre",
	"sentinel enforcer"
};

TAG_ENUM(vehicle_size_enum, k_vehicle_size_count)
{
	"small",
	"large"
};

TAG_STRUCT(torque_curve_struct, 'trcv', "power characteristics of engine", sizeof(s_toruqe_curve))
{
	{ _field_real, "min torque" },
	{ _field_real, "max torque" },
	{ _field_real, "peak torque scale" },
	{ _field_real, "past peak torque exponent" },
	{ _field_real, "torque at max angular velocity#generally 0 for loading torque and something less than max torque for cruising torque" },
	{ _field_real, "torque at 2x max angular velocity" },
	FIELD_USELESS_PAD(8),
	FIELD_TERMINATOR
};

TAG_BLOCK(gear_block, k_vehicle_gear_count_max, sizeof(struct s_vehicle_gear), NULL, vehicle_gear_format, NULL)
{
	FIELD_EXPLANATION("loaded torque", ""),
	{ _field_struct, "loaded torque curve", &torque_curve_struct },
	FIELD_EXPLANATION("cruising torque", ""),
	{ _field_struct, "cruising torque curve", &torque_curve_struct },
	FIELD_EXPLANATION("gearing", ""),
	{ _field_real, "min time to upshift#seconds" },
	{ _field_real, "engine up-shift scale#0-1" },
	{ _field_real, "gear ratio" },
	{ _field_real, "min time to downshift#seconds" },
	{ _field_real, "engine down-shift scale#0-1" },
	FIELD_USELESS_PAD(12),
	FIELD_TERMINATOR
};

TAG_GROUP(vehicle, VEHICLE_DEFINITION_TAG, 1, sizeof(struct _vehicle_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), UNIT_DEFINITION_TAG, vehicle_postprocess)
{
	FIELD_EXPLANATION("$$$ VEHICLE $$$", ""),
	{ _field_long_flags, "flags", &vehicle_flags },
	{ _field_enum, "type", &vehicle_type_enum },
	{ _field_enum, "control", &vehicle_control_enum },
	{ _field_real, "maximum forward speed" },
	{ _field_real, "maximum reverse speed" },
	{ _field_real, "speed acceleration" },
	{ _field_real, "speed deceleration" },
	{ _field_real, "maximum left turn" },
	{ _field_real, "maximum right turn (negative)" },
	{ _field_real, "wheel circumference" },
	{ _field_real, "turn rate" },
	{ _field_real, "blur speed" },
	{ _field_enum, "specific type#if your type corresponds to something in this list choose it", &vehicle_specific_type_enum },
	{ _field_enum, "player training vehicle type", &player_training_vehicle_type_enum },
	{ _field_string_id, "flip message" },
	{ _field_real, "turn scale" },
	{ _field_real, "speed turn penalty power (0.5 .. 2)" },
	{ _field_real, "speed turn penalty (0 = none, 1 = can't turn at top speed)" },
	{ _field_real, "maximum left slide" },
	{ _field_real, "maximum right slide" },
	{ _field_real, "slide acceleration" },
	{ _field_real, "slide deceleration" },
	{ _field_real, "minimum flipping angular velocity" },
	{ _field_real, "maximum flipping angular velocity" },
	{ _field_enum, "vehicle size#The size determine what kind of seats in larger vehicles it may occupy (i.e. small or large cargo seats)", &vehicle_size_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(20),
	{ _field_real, "fixed gun yaw" },
	{ _field_real, "fixed gun pitch" },
	FIELD_EXPLANATION("steering overdampening", "when the steering is off by more than the cusp angle\nthe steering will overcompensate more and more.  when it\nis less, it overcompensates less and less.  the exponent\nshould be something in the neighborhood of 2.0\n"),
	{ _field_real, "overdampen cusp angle:degrees" },
	{ _field_real, "overdampen exponent" },
	{ _field_real, "crouch transition time:seconds" },
	FIELD_PAD(4),
	FIELD_EXPLANATION("engine", ""),
	{ _field_real, "engine moment#higher moments make engine spin up slower" },
	{ _field_real, "engine max angular velocity#higher moments make engine spin up slower" },
	{ _field_block, "gears", &gear_block },
	{ _field_real, "flying torque scale#big vehicles need to scale this down.  0 defaults to 1, which is generally a good value.  This is used with alien fighter physics" },
	{ _field_real, "seat enterance acceleration scale#how much do we scale the force the biped the applies down on the seat when he enters. 0 == no acceleration" },
	{ _field_real, "seat exit accelersation scale#how much do we scale the force the biped the applies down on the seat when he exits. 0 == no acceleration" },
	FIELD_USELESS_PAD(16),
	{ _field_real, "air friction deceleration#human plane physics only. 0 is nothing.  1 is like thowing the engine to full reverse" },
	{ _field_real, "thrust scale#human plane physics only. 0 is default (1)" },
	FIELD_EXPLANATION("sounds and effects", ""),
	{ _field_tag_reference, "suspension sound", &global_sound_reference },
	{ _field_tag_reference, "crash sound", &global_sound_reference },
	{ _field_tag_reference, "UNUSED*", &global_material_effects_reference },
	{ _field_tag_reference, "special effect", &global_effect_reference },
	{ _field_tag_reference, "unused effect", &global_effect_reference },
	FIELD_EXPLANATION("physics", ""),
	{ _field_struct, "havok vehicle physics", &havok_vehicle_physics_struct },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(vehicle_reference, VEHICLE_DEFINITION_TAG);

TAG_BLOCK(vehicle_permutation, 32, sizeof(struct vehicle_permutation_definition), NULL, NULL, NULL)
{
	{ _field_real, "weight#relatively how likely this vehicle will be chosen" },
	{ _field_tag_reference, "vehicle^#which vehicle to ", &vehicle_reference },
	{ _field_string_id, "variant name" },
	FIELD_TERMINATOR
};

TAG_GROUP(vehicle_collection, VEHICLE_COLLECTION_DEFINITION_TAG, 0, sizeof(struct vehicle_collection_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_block, "vehicle permutations", &vehicle_permutation },
	{ _field_short_integer, "spawn time (in seconds, 0 = default)" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

#endif

/* ---------- public code */

void vehicle_definition_fixup(long vehicle_definition_index)
{
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle_definition_index);
	match_assert(THIS_FILE, 445, vehicle_definition);

	havok_vehicle_physics_definition_fixup(&vehicle_definition->vehicle.physics);
}

#ifdef TAG_BUILD
GLOBAL_TAG_ENUM(vehicle_export_functions, 43)
{
	"speed_absolute",
	"speed_forward",
	"speed_backward",
	"slide_absolute",
	"slide_left",
	"slide_right",
	"speed_slide_maximum",
	"turn_absolute",
	"turn_left",
	"turn_right",
	"jump",
	"boost",
	"velocity_air",
	"velocity_water",
	"velocity_ground",
	"velocity_forward",
	"velocity_left",
	"velocity_up",
	"left_tread_position",
	"right_tread_position",
	"left_tread_velocity",
	"right_tread_velocity",
	"front_left_tire_position",
	"front_right_tire_position",
	"back_left_tire_position",
	"back_right_tire_position",
	"front_left_tire_velocity",
	"front_right_tire_velocity",
	"back_left_tire_velocity",
	"back_right_tire_velocity",
	"wingtip_contrail",
	"thrust",
	"hover",
	"engine_power",
	"engine_hack",
	"engine_rpm",
	"wingtip_contrail_new",
	"mean_antigrav",
	"phantom_power",
	"phantom_speed",
	"phantom_on",
	"emitting",
	"tread_grind"
};

/* ---------- private code */

static wchar_t *vehicle_gear_format(long tag_index, tag_block *block, long gear_index, wchar_t *string, long string_size)
{
	if (gear_index == 0)
	{
		csstrnzcpy(string, c_string_resource(4709).c_str(), string_size); /* "reverse" in 2004 */
	}
	else
	{
		csnzprintf(string, string_size, c_string_resource(4710).c_str(), gear_index); /* "drive: %d" in 2004 */
	}

	return string;
}

static bool vehicle_postprocess(long tag_index, bool for_editing)
{
	vehicle_definition *vehicle_definition = vehicle_definition_get(tag_index);
	match_assert(THIS_FILE, 374, vehicle_definition);

	if (vehicle_definition->vehicle.crouch_transition_time > 0.0f)
	{
		vehicle_definition->vehicle.runtime_crouch_transition_velocity = 1.0f / vehicle_definition->vehicle.crouch_transition_time;
	}
	else
	{
		vehicle_definition->vehicle.runtime_crouch_transition_velocity = 1000.0f;
	}

	/* the material effects of the vehicle became those of the object */
	if (vehicle_definition->vehicle.material_effects.name_length && vehicle_definition->object.material_effects.name_length)
	{
		error(_error_category_objects, _error_delayed, "material effect tag references were set in both spots for vehicle tag %s", tag_get_name(tag_index));
	}

	if (vehicle_definition->vehicle.material_effects.name_length && !vehicle_definition->object.material_effects.name_length)
	{
		tag_reference_set(&vehicle_definition->object.material_effects, MATERIAL_EFFECTS_DEFINITION_TAG, vehicle_definition->vehicle.material_effects.name);
		vehicle_definition->object.material_effects.index = vehicle_definition->vehicle.material_effects.index;
	}
	tag_reference_set(&vehicle_definition->vehicle.material_effects, MATERIAL_EFFECTS_DEFINITION_TAG, "");

	if (!for_editing)
	{
		if (vehicle_definition->vehicle.flipping_angular_velocity_min < _real_epsilon)
		{
			vehicle_definition->vehicle.flipping_angular_velocity_min = 6.0f;
		}

		if (vehicle_definition->vehicle.flipping_angular_velocity_max < _real_epsilon)
		{
			vehicle_definition->vehicle.flipping_angular_velocity_max = 22.5f;
		}

		if (vehicle_definition->vehicle.flying_torque_scale <= 0.0f)
		{
			vehicle_definition->vehicle.flying_torque_scale = 1.0f;
		}

		if (vehicle_definition->vehicle.thrust_scale <= 0.0f)
		{
			vehicle_definition->vehicle.thrust_scale = 1.0f;
		}

		if (vehicle_definition->vehicle.turn_rate < _valid_real_epsilon)
		{
			vehicle_definition->vehicle.turn_rate = 1.0f;
		}

		havok_vehicle_physics_definition_postprocess(tag_index);
	}

	return true;
}
#endif
