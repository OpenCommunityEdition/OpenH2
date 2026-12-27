/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "effects/effect_definitions.h"
#include "effects/old_particle_system_definitions.h"
#include "effects/particle_system_definitions.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/object_definitions.h"
#include "physics/point_physics.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static bool particle_system_type_postprocess(long tag_index, old_particle_system_type *type, bool for_editing);
static bool particle_system_type_state_postprocess(long tag_index, old_particle_system_type_state *state, bool for_editing);
static bool particle_system_type_particle_state_postprocess(long tag_index, old_particle_system_type_particle_state *state, bool for_editing);
static char *format_particle_system(long tag_index, tag_block *block, long element_index, char *string);

/* ---------- globals */

TAG_FLAGS(particle_system_physics_flags, NUMBER_OF_OLD_PARTICLE_SYSTEM_PHYSICS_FLAGS)
{
	"none"
};

TAG_BLOCK(particle_system_physics_constants_block, MAXIMUM_NUMBER_OF_OLD_PARTICLE_SYSTEM_PHYSICS_CONSTANTS, sizeof(real), NULL, NULL, NULL)
{
	{ _field_real, "k#The meaning of this constant depends on the selected physics creation/update function." },
	FIELD_TERMINATOR
};

TAG_ENUM(particle_system_creation_physics_enum, NUMBER_OF_OLD_PARTICLE_SYSTEM_TYPE_CREATION_PHYSICS)
{
	"default",
	"explosion",
	"jet"
};

TAG_ENUM(particle_system_type_update_physics_enum, NUMBER_OF_OLD_PARTICLE_SYSTEM_TYPE_UPDATE_PHYSICS)
{
	"default"
};

TAG_ENUM(particle_system_update_physics_enum, NUMBER_OF_PARTICLE_SYSTEM_UPDATE_PHYSICS)
{
	"default",
	"explosion"
};

TAG_BLOCK(particle_system_type_states_block, MAXIMUM_NUMBER_OF_OLD_PARTICLE_SYSTEM_TYPE_STATES, sizeof(old_particle_system_type_state), particle_system_type_state_postprocess, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_real_bounds, "duration bounds:seconds#Time in this state." },
	{ _field_real_bounds, "transition time bounds:seconds#Time spent in transition to next state." },
	FIELD_PAD(4),
	{ _field_real, "scale multiplier#This value will be multiplied into the scale computed by the particles' state." },
	{ _field_real, "animation_rate_multiplier#This value will be multiplied into the animation rate computed by the particles' state." },
	{ _field_real, "rotation rate multiplier#This value will be multiplied into the rotation rate computed by the particles' state." },
	{ _field_real_argb_color, "color multiplier#This value will be multiplied into the color computed by the particles' state." },
	{ _field_real, "radius multiplier#This value will be multiplied into the radius computed by the type." },
	{ _field_real, "minimum particle count" },
	{ _field_real, "particle creation rate:particles per second" },
	FIELD_PAD(84),
	{ _field_enum, "particle creation physics#This controls the placement of particles created during this state.", &particle_system_creation_physics_enum },
	{ _field_enum, "particle update physics#This controls the motion of particles during this state.", &particle_system_type_update_physics_enum },
	{ _field_block, "physics constants", &particle_system_physics_constants_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(particle_system_type_particle_states_block, MAXIMUM_NUMBER_OF_OLD_PARTICLE_SYSTEM_TYPE_PARTICLE_STATES, sizeof(old_particle_system_type_particle_state), particle_system_type_particle_state_postprocess, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_real_bounds, "duration bounds:seconds#Time in this state." },
	{ _field_real_bounds, "transition time bounds:seconds#Time spent in transition to next state." },
	{ _field_tag_reference, "bitmaps", &global_bitmap_reference },
	{ _field_short_integer, "sequence index" },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_real_bounds, "scale:world units per pixel#Apparent size of the particles." },
	{ _field_real_bounds, "animation rate:frames per second#Rate of sprite animation." },
	{ _field_angle_bounds, "rotation rate:degrees per second#Rate of texture rotation." },
	{ _field_real_argb_color, "color 1#Particle will have a random color in the range determined by these two colors." },
	{ _field_real_argb_color, "color 2#Particle will have a random color in the range determined by these two colors." },
	{ _field_real, "radius multiplier#This value will be multiplied into the radius computed by the type." },
	{ _field_tag_reference, "point physics", &global_point_physics_reference },
	FIELD_PAD(36),
	SHADER_EFFECT_FIELDS,
	{ _field_block, "physics constants", &particle_system_physics_constants_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(particle_system_type_flags, NUMBER_OF_PARTICLE_SYSTEM_TYPE_USER_FLAGS)
{
	"type states loop",
	"... forward/backward",
	"particle states loop",
	"... forward/backward",
	"particles die in water",
	"particles die in air",
	"particles die on ground",
	"rotational sprites animate sideways#if the complex sprite mode is rotational and this flag is set, the sideways sequence is contains an animation rather than a set of permutations.",
	"disabled",
	"tint by effect color",
	"initial count scales with effect",
	"minimum count scales with effect",
	"creation rate scales with effect",
	"scale scales with effect",
	"animation rate scales with effect",
	"rotation rate scales with effect"
};

TAG_ENUM(particle_system_complex_sprite_render_modes_enum, NUMBER_OF_PARTICLE_SYSTEM_COMPLEX_SPRITE_RENDER_MODES)
{
	"simple",
	"rotational"
};

TAG_BLOCK(particle_system_types_block, MAXIMUM_NUMBER_OF_OLD_PARTICLE_SYSTEM_TYPES, sizeof(old_particle_system_type), particle_system_type_postprocess, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &particle_system_type_flags },
	{ _field_short_integer, "initial particle count" },
	FIELD_PAD(2),
	{ _field_enum, "complex sprite render modes", &particle_system_complex_sprite_render_modes_enum },
	FIELD_PAD(2),
	{ _field_real, "radius:world units" },
	FIELD_PAD(36),
	{ _field_enum, "particle creation physics#This controls the initial placement of particles.", &particle_system_creation_physics_enum },
	FIELD_PAD(2),
	{ _field_long_flags, "physics flags", &particle_system_physics_flags },
	{ _field_block, "physics constants", &particle_system_physics_constants_block },
	{ _field_block, "states", &particle_system_type_states_block },
	{ _field_block, "particle states", &particle_system_type_particle_states_block },
	FIELD_TERMINATOR
};

TAG_GROUP(particle_system_old, PARTICLE_SYSTEM_DEFINITION_TAG, 4, sizeof(particle_system_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	FIELD_PAD(4),
	FIELD_PAD(52),
	FIELD_EXPLANATION("system behavior", "These settings affect the behavior of the system's origin."),
	{ _field_tag_reference, "point physics", &global_point_physics_reference },
	{ _field_enum, "system update physics", &particle_system_update_physics_enum },
	FIELD_PAD(2),
	{ _field_long_flags, "physics flags", &particle_system_physics_flags },
	{ _field_block, "physics constants", &particle_system_physics_constants_block },
	{ _field_block, "particle types", &particle_system_types_block },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(particle_system_emitter_reference, EMITTER_DEFINITION_TAG);

static TAG_REFERENCE_DEFINITION(particle_system_particle_reference, PARTICLE_DEFINITION_TAG);

TAG_ENUM(particle_system_coordinate_system_enum, c_particle_system_definition::k_coordinate_system_count)
{
	"world",
	"local",
	"parent"
};

TAG_FLAGS(particle_system_flags, c_particle_system_definition::k_particle_system_flag_count)
{
	"looping",
	"glow"
};

GLOBAL_TAG_BLOCK(particle_system_definition_block, c_particle_system_definition::k_maximum_particle_systems_per_block, sizeof(c_particle_system_definition), NULL, format_particle_system, NULL)
{
	{ _field_string, "name" },
	{ _field_real, "start offset#in seconds" },
	{ _field_enum, "coordinate system", &particle_system_coordinate_system_enum },
	{ _field_enum, "environment", &effect_environments },
	{ _field_enum, "disposition", &effect_dispositions },
	{ _field_enum, "camera mode", &effect_camera_modes },
	{ _field_real_point3d, "translational offset" },
	{ _field_long_block_index, "location", &effect_locations_block },
	{ _field_tag_reference, "emitter", &particle_system_emitter_reference },
	{ _field_tag_reference, "particle", &particle_system_particle_reference },
	{ _field_long_flags, "flags", &particle_system_flags },
	FIELD_TERMINATOR
};

/* ---------- private code */

static bool particle_system_type_postprocess(long tag_index, old_particle_system_type *type, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		if (type->variables.radius <= 0.0f)
		{
			error(_error_silent, "particle system particle type radius must be greater than zero.");
			success = false;
		}
	}

	return success;
}

static bool particle_system_type_state_postprocess(long tag_index, old_particle_system_type_state *state, bool for_editing)
{
	if (!for_editing)
	{
		if (state->variables.particle_state_multipliers.radius <= 0.0f)
		{
			state->variables.particle_state_multipliers.radius = 1.0f;
		}
	}

	return true;
}

static bool particle_system_type_particle_state_postprocess(long tag_index, old_particle_system_type_particle_state *state, bool for_editing)
{
	if (!for_editing)
	{
		if (state->variables.radius <= 0.0f)
		{
			state->variables.radius = 1.0f;
		}
		state->shader.shader.type = _shader_type_effect;
	}

	return true;
}

static char *format_particle_system(long tag_index, tag_block *block, long element_index, char *string)
{
	c_particle_system_definition const *definition = TAG_BLOCK_GET_ELEMENT(block, element_index, c_particle_system_definition);

	strcpy(string, definition->get_name());

	return string;
}
