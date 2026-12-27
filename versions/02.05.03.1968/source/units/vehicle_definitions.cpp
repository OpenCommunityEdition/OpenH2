/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "math/real_math.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_groups.h"
#include "units/vehicle_definitions.h"

/* ---------- prototypes */

static byte vehicle_postprocess(long tag_index, vehicle_definition *vehicle_definition, byte for_editing);

/* ---------- globals */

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
	"vehicle steers directly"
};

TAG_ENUM(vehicle_control_enum, k_vehicle_control_count)
{
	"vehicle control classic",
	"vehicle control direct steering",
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

TAG_ENUM(vehicle_function_mode_enum, NUMBER_OF_VEHICLE_FUNCTION_MODES)
{
	"none",
	"speed absolute",
	"speed forward",
	"speed backward",
	"slide absolute",
	"slide left",
	"slide right",
	"speed slide maximum",
	"turn absolute",
	"turn left",
	"turn right",
	"crouch",
	"jump",
	"walk",
	"velocity air",
	"velocity water",
	"velocity ground",
	"velocity forward",
	"velocity left",
	"velocity up",
	"left tread position",
	"right tread position",
	"left tread velocity",
	"right tread velocity",
	"front left tire position",
	"front right tire position",
	"back left tire position",
	"back right tire position",
	"front left tire velocity",
	"front right tire velocity",
	"back left tire velocity",
	"back right tire velocity",
	"wingtip contrail",
	"hover",
	"thrust",
	"engine hack",
	"wingtip contrail new"
};

TAG_ENUM(vehicle_size_enum, k_vehicle_size_count)
{
	"small",
	"large"
};

TAG_GROUP_FULL(vehicle, VEHICLE_DEFINITION_TAG, 1, sizeof(_vehicle_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), UNIT_DEFINITION_TAG, NULL, vehicle_postprocess, NULL, NULL, NULL)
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
	{ _field_enum, "A in", &vehicle_function_mode_enum },
	{ _field_enum, "B in", &vehicle_function_mode_enum },
	{ _field_enum, "C in", &vehicle_function_mode_enum },
	{ _field_enum, "D in", &vehicle_function_mode_enum },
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
	FIELD_PAD(4),
	{ _field_real, "ai acceleration scale:(0-1)#(warthogs, ghosts) The maximum allowable change in throttle between ticks" },
	{ _field_real, "ai turning radius#(Warthog, Pelican) Idealized average turning radius (should reflect actual vehicle physics)" },
	{ _field_real, "ai inner turning radius (< tr)#(Warthog-type) Idealized minimum turning radius (should reflect actual vehicle physics)" },
	{ _field_real, "ai ideal turning radius (> tr)#(Warthogs, ghosts) Ideal turning radius for rounding turns (barring obstacles, etc.)" },
	{ _field_real, "fixed gun yaw" },
	{ _field_real, "fixed gun pitch" },
	{ _field_real, "ai deceleration distanceworld units#(All vehicles)Distance from goal at which AI starts to decelerate" },
	{ _field_real, "ai max steering angle:degrees#(Warthog, ghosts, wraiths)Angle from goal at which AI cranks hard turn" },
	{ _field_real, "ai oversteering scale#(Warthog, ghosts, wraiths)" },
	{ _field_real, "ai goal min throttle scale#(Warthogs, Dropships, ghosts)scale on throttle when within 'ai deceleration distance' of goal (0...1)" },
	{ _field_real, "ai turn min throttle scale#(Warthogs, ghosts) Scale on throttle due to nearness to a turn (0...1)" },
	{ _field_real, "ai direction min throttle scale#(Warthogs, ghosts) Scale on throttle due to facing away from intended direction (0...1)" },
	{ _field_real, "ai sideslip distance#(Ghosts) Distance within which Ai will strafe to target (as opposed to turning)" },
	{ _field_real, "ai destination radius:world units#(All vehicles) Distance within which goal is considered reached" },
	{ _field_real, "ai avoidance distance:world units#(Banshee-style) Look-ahead distance for obstacle avoidance" },
	{ _field_real, "ai pathfinding radius:world units#(Ground vehicles)" },
	{ _field_real, "ai charge repeat timeout#(All vehicles) Time delay between vehicle charges" },
	{ _field_real, "ai strafing abort range#(All vehicles) Distance at which charge will be aborted" },
	{ _field_angle_bounds, "ai oversteering bounds#(Banshee) Angle to goal at which AI will oversteer" },
	{ _field_angle, "ai banshee steering maximum#(Banshee)" },
	{ _field_real, "ai throttle maximum:(0 - 1)#(All vehicles)" },
	{ _field_real, "DEPRECATED" },
	{ _field_angle, "ai allowable aim deviation angle" },
	{ _field_tag_reference, "suspension sound", &global_sound_reference },
	{ _field_tag_reference, "crash sound", &global_sound_reference },
	{ _field_tag_reference, "material effects", &global_material_effects_reference },
	{ _field_tag_reference, "effect", &global_effect_reference },
	FIELD_TERMINATOR
};

/* ---------- private code */

static byte vehicle_postprocess(long tag_index, vehicle_definition *vehicle_definition, byte for_editing)
{
	if (!for_editing)
	{
		if (vehicle_definition->vehicle.flipping_angular_velocity_min < _real_epsilon)
		{
			vehicle_definition->vehicle.flipping_angular_velocity_min = 0.2f;
		}

		if (vehicle_definition->vehicle.flipping_angular_velocity_max < _real_epsilon)
		{
			vehicle_definition->vehicle.flipping_angular_velocity_max = 0.75f;
		}
	}

	return true;
}
