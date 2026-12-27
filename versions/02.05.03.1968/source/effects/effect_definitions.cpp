/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "effects/effect_definitions.h"
#include "effects/old_particle_definitions.h"
#include "effects/particle_system_definitions.h"
#include "effects/particle_variable_definitions.h"
#include "math/real_math.h"
#include "objects/damage_effect_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static bool effect_particles_postprocess(long tag_index, effect_particles_definition *particles, bool for_editing);
static bool effect_part_postprocess(long tag_index, effect_part_definition *part, bool for_editing);
static bool effect_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

static unsigned long effect_part_type_group_tags[] =
{
	DAMAGE_EFFECT_DEFINITION_TAG,
	OBJECT_DEFINITION_TAG,
	PARTICLE_SYSTEM_DEFINITION_TAG,
	SOUND_DEFINITION_TAG,
	DECAL_DEFINITION_TAG,
	LIGHT_DEFINITION_TAG,
	NONE
};

static tag_reference_definition effect_part_type_reference = { 0, NONE, effect_part_type_group_tags };

GLOBAL_TAG_ENUM(effect_dispositions, NUMBER_OF_EFFECT_DISPOSITIONS)
{
	"either mode",
	"violent mode only",
	"nonviolent mode only"
};

GLOBAL_TAG_ENUM(effect_environments, NUMBER_OF_EFFECT_ENVIRONMENTS)
{
	"any environment",
	"air only",
	"water only",
	"space only"
};

GLOBAL_TAG_ENUM(effect_camera_modes, NUMBER_OF_EFFECT_CAMERA_MODES)
{
	"independent of camera mode",
	"only in first person",
	"only in third person",
	"in first person if possible"
};

GLOBAL_TAG_BLOCK(effect_locations_block, MAXIMUM_EFFECT_LOCATIONS, sizeof(effect_location_definition), NULL, NULL, NULL)
{
	{ _field_old_string_id, "marker name^" },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(effect_particle_reference, OLD_PARTICLE_DEFINITION_TAG);

TAG_FLAGS(effect_particles_flags, NUMBER_OF_EFFECT_PARTICLE_DEFINITION_FLAGS)
{
	"stay attached to marker",
	"random initial angle",
	"tint from object color",
	"interpolate tint as HSV",
	"... across the long hue path"
};

TAG_FLAGS(effect_particles_scaleable_values_flags, NUMBER_OF_EFFECT_PARTICLES_SCALEABLE_VALUES)
{
	"velocity",
	"velocity delta",
	"velocity cone angle",
	"angular velocity",
	"angular velocity delta",
	"count",
	"count delta",
	"distribution radius",
	"distribution radius delta",
	"particle radius",
	"particle radius delta",
	"tint"
};

TAG_ENUM(effect_particles_distribution_function_enum, NUMBER_OF_EFFECT_PARTICLE_DISTRIBUTION_FUNCTIONS)
{
	"start",
	"end",
	"constant",
	"buildup",
	"falloff",
	"buildup and falloff"
};

TAG_BLOCK(effect_particles_block, MAXIMUM_EFFECT_PARTICLES_PER_EVENT, sizeof(effect_particles_definition), effect_particles_postprocess, NULL, NULL)
{
	{ _field_enum, "create in", &effect_environments },
	{ _field_enum, "create in", &effect_dispositions },
	{ _field_enum, "create", &effect_camera_modes },
	FIELD_PAD(2),
	{ _field_short_block_index, "location", &effect_locations_block },
	FIELD_PAD(2),
	{ _field_real_euler_angles2d, "relative direction#particle initial velocity direction relative to the location's forward" },
	{ _field_real_vector3d, "relative offset#particle initial position offset relative to the locatin's forward" },
	FIELD_PAD(12),
	FIELD_USELESS_PAD(40),
	{ _field_tag_reference, "particle type^", &effect_particle_reference },
	{ _field_long_flags, "flags", &effect_particles_flags },
	{ _field_enum, "distribution function#describes how the part creations are distributed over the event duration", &effect_particles_distribution_function_enum },
	FIELD_PAD(2),
	{ _field_short_integer_bounds, "count#number of particles created" },
	{ _field_real_bounds, "distribution radius:world units#initial distance from the location's origin" },
	FIELD_USELESS_PAD(12),
	{ _field_real_bounds, "velocity:world units per second#initial velocity along the specified direction" },
	{ _field_angle, "velocity cone angle:degrees#particle initial velocities will be inside the cone defined by this angle and the specified direction" },
	{ _field_angle_bounds, "angular velocity:degrees per second" },
	FIELD_USELESS_PAD(8),
	{ _field_real_bounds, "radius:world units#particle radius" },
	FIELD_USELESS_PAD(8),
	{ _field_real_argb_color, "tint lower bound" },
	{ _field_real_argb_color, "tint upper bound" },
	FIELD_USELESS_PAD(16),
	FIELD_EXPLANATION("SCALE MODIFIERS", ""),
	{ _field_long_flags, "A scales values:", &effect_particles_scaleable_values_flags },
	{ _field_long_flags, "B scales values:", &effect_particles_scaleable_values_flags },
	FIELD_TERMINATOR
};

TAG_FLAGS(effect_part_scaleable_values_flags, NUMBER_OF_EFFECT_PART_SCALEABLE_VALUES)
{
	"velocity",
	"velocity delta",
	"velocity cone angle",
	"angular velocity",
	"angular velocity delta",
	"type-specific scale"
};

TAG_FLAGS(effect_part_flags, NUMBER_OF_EFFECT_PART_DEFINITION_FLAGS)
{
	"face down regardless of location (decals)",
	"offset origin away from geometry (lights)",
	"never attached to object"
};

TAG_BLOCK(effect_part_block, MAXIMUM_EFFECT_PARTS_PER_EVENT, sizeof(effect_part_definition), effect_part_postprocess, NULL, NULL)
{
	{ _field_enum, "create in", &effect_environments },
	{ _field_enum, "create in", &effect_dispositions },
	{ _field_short_block_index, "location", &effect_locations_block },
	{ _field_word_flags, "flags", &effect_part_flags },
	FIELD_USELESS_PAD(12),
	FIELD_PAD(4),
	{ _field_tag_reference, "type^", &effect_part_type_reference },
	FIELD_USELESS_PAD(24),
	{ _field_real_bounds, "velocity bounds:world units per second#initial velocity along the location's forward" },
	{ _field_angle, "velocity cone angle:degrees#initial velocity will be inside the cone defined by this angle." },
	{ _field_angle_bounds, "angular velocity bounds:degrees per second" },
	{ _field_real_bounds, "radius modifier bounds" },
	FIELD_USELESS_PAD(4),
	FIELD_EXPLANATION("SCALE MODIFIERS", ""),
	{ _field_long_flags, "A scales values:", &effect_part_scaleable_values_flags },
	{ _field_long_flags, "B scales values:", &effect_part_scaleable_values_flags },
	FIELD_TERMINATOR
};

TAG_BLOCK(effect_event_block, MAXIMUM_EFFECT_EVENTS, sizeof(effect_event_definition), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_real_fraction, "skip fraction#chance that this event will be skipped entirely" },
	{ _field_real_bounds, "delay bounds:seconds#delay before this event takes place" },
	{ _field_real_bounds, "duration bounds:seconds#duration of this event" },
	FIELD_USELESS_PAD(20),
	{ _field_block, "parts", &effect_part_block },
	{ _field_block, "particles", &effect_particles_block },
	{ _field_block, "particle systems", &particle_system_definition_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(effect_flags, NUMBER_OF_EFFECT_DEFINITION_USER_FLAGS)
{
	"deleted when attachment deactivates"
};

TAG_GROUP(effect, EFFECT_DEFINITION_TAG, 4, sizeof(effect_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, effect_postprocess)
{
	{ _field_long_flags, "flags", &effect_flags },
	{ _field_short_block_index, "loop start event", &effect_event_block },
	{ _field_short_block_index, "loop stop event", &effect_event_block },
	FIELD_PAD(4),
	FIELD_USELESS_PAD(28),
	{ _field_block, "locations", &effect_locations_block },
	{ _field_block, "events", &effect_event_block },
	{ _field_block, "inputs", &particle_variable_block },
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_effect_reference, EFFECT_DEFINITION_TAG);

/* ---------- code */

bool effect_part_deterministic(long group_tag)
{
	return group_tag == DAMAGE_EFFECT_DEFINITION_TAG || group_tag == OBJECT_DEFINITION_TAG || group_tag == LIGHT_DEFINITION_TAG;
}

/* ---------- private code */

static bool effect_particles_postprocess(long tag_index, effect_particles_definition *particles, bool for_editing)
{
	if (!for_editing)
	{
		particles->distribution_function = PIN(particles->distribution_function, 0, NUMBER_OF_EFFECT_PARTICLE_DISTRIBUTION_FUNCTIONS - 1);
		vector3d_from_euler_angles2d(&particles->runtime_direction, &particles->direction);
	}

	return true;
}

static bool effect_part_postprocess(long tag_index, effect_part_definition *part, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		short index;

		part->runtime_tag_reference_base_class_tag = tag_group_get_base_class(part->reference.group_tag);
		for (index = 0; index < NUMBEROF(effect_part_type_group_tags) - 1; index++)
		{
			if (part->runtime_tag_reference_base_class_tag == effect_part_type_group_tags[index])
			{
				break;
			}
		}

		if (index == NUMBEROF(effect_part_type_group_tags) - 1)
		{
			char stringbuf[256];
			tag_group const *group = tag_group_get(part->runtime_tag_reference_base_class_tag);

			error(_error_silent, "### WARNING effect %s part %s has invalid type '%s'.",
				tag_get_name(index),
				part->reference.name,
				!group ? tag_to_string(part->runtime_tag_reference_base_class_tag, stringbuf) : group->name);
			success = false;
		}
	}

	return success;
}

static bool effect_postprocess(long tag_index, bool for_editing)
{
	effect_definition *definition = effect_definition_get(tag_index);

	if (!for_editing)
	{
		short event_index;

		SET_FLAG(definition->flags, _effect_must_be_deterministic_bit, false);
		definition->runtime_danger_radius = 0.0f;

		for (event_index = 0; event_index < definition->events.count; event_index++)
		{
			effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&definition->events, event_index, effect_event_definition);
			short part_index;
			short particles_index;

			for (part_index = 0; part_index < event->parts.count; part_index++)
			{
				effect_part_definition *part = TAG_BLOCK_GET_ELEMENT(&event->parts, part_index, effect_part_definition);

				if (part->runtime_tag_reference_base_class_tag == DAMAGE_EFFECT_DEFINITION_TAG
					|| part->runtime_tag_reference_base_class_tag == OBJECT_DEFINITION_TAG
					|| part->runtime_tag_reference_base_class_tag == LIGHT_DEFINITION_TAG)
				{
					SET_FLAG(definition->flags, _effect_must_be_deterministic_bit, true);
				}

				if (part->reference.group_tag == DAMAGE_EFFECT_DEFINITION_TAG)
				{
					damage_effect_definition *damage_effect = damage_effect_definition_get(part->reference.index);

					definition->runtime_danger_radius = MAX(definition->runtime_danger_radius, damage_effect->cutoff_radius);
				}
			}

			for (particles_index = 0; particles_index < event->particles.count; particles_index++)
			{
				effect_particles_definition *particles = TAG_BLOCK_GET_ELEMENT(&event->particles, particles_index, effect_particles_definition);

				if (particles->tint_lower_bound.alpha == 0.0f && particles->tint_upper_bound.alpha == 0.0f && particles->particle.index != NONE)
				{
					old_particle_definition *particle = old_particle_definition_get(particles->particle.index);

					if (TEST_FLAG(particle->shader.effect.flags, _shader_effect_uses_nonlinear_tint_bit))
					{
						error(_error_silent, "WARNING: effect %s references particle %s with an alpha tint of zero, but that particle has nonlinear tinting and will never draw. (You should fix this, shikai.)",
							tag_get_name(tag_index),
							tag_get_name(particles->particle.index));
					}
				}
			}
		}
	}

	return true;
}
