/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "effects/beam_definitions.h"
#include "effects/colony_definitions.h"
#include "effects/decal_definitions.h"
#include "effects/effect_definitions.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_system_definitions.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/damage_effect_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "..\\effects\\effect_definitions.cpp"

/* its name is ours; the program reads it as a constant of this file */
static real const k_minimum_event_duration = 1.0f / 30.0f;

/* ---------- classes */

/* Takes out of an effect what cannot work, and sets the members that are found out from the others. */
class c_effect_postprocessor
{
public:
	bool postprocess(long tag_index, bool for_editing);

private:
	void postprocess_parts(effect_event_definition *event);
	void postprocess_accelerations(effect_event_definition *event);
	void postprocess_particle_systems(effect_event_definition *event);
	void postprocess_beams(effect_event_definition *event);
	void postprocess_events(void);
	void verify_locations(void);
	void postprocess_flags(void);

public:
	long m_tag_index;
	bool m_for_editing;
	char const *m_name;
	effect_definition *m_effect;
	long m_empty_event_count;
	long m_invalid_part_count;
	long m_invalid_particles_count;
	long m_invalid_particle_system_count;
	long m_invalid_beam_count;
	long m_invalid_acceleration_count;
	long m_invalid_location_count;
};

/* ---------- prototypes */

static bool effect_particles_postprocess(long tag_index, effect_particles_definition *particles, bool for_editing);
bool effect_part_type_must_be_deterministic(unsigned long group_tag);
static bool effect_part_postprocess(long tag_index, effect_part_definition *part, bool for_editing);
static bool effect_postprocess(long tag_index, bool for_editing);
static void effect_rename_locations(long tag_index);
static void effect_verify_events(long tag_index);
static long effect_get_first_location_with_same_name(effect_definition const *definition, long location_index);
static void effect_delete_unused_locations(long tag_index);

/* ---------- globals */

static unsigned long effect_part_type_group_tags[] =
{
	DAMAGE_EFFECT_DEFINITION_TAG,
	OBJECT_DEFINITION_TAG,
	SOUND_DEFINITION_TAG,
	DECAL_DEFINITION_TAG,
	COLONY_DEFINITION_TAG,
	LIGHT_DEFINITION_TAG,
	LIGHT_VOLUME_DEFINITION_TAG,
	LIQUID_DEFINITION_TAG,
	LENS_FLARE_DEFINITION_TAG,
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
	"both first and third"
};

GLOBAL_TAG_BLOCK(effect_locations_block, k_maximum_effect_locations_count, sizeof(struct effect_location_definition), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("MARKER NAMES", 
		"In addition to the marker in the render model there are several special marker names:\n"
		"\n"
		"replace\n"
		"Replace allows you to use the same effect with different markers. Damage transition effects support this for example.\n"
		"\n"
		"gravity, up\n"
		"The direction of gravity (down) and the opposite direction (up).  Always supplied\n"
		"\n"
		"normal\n"
		"Vector pointing directly away from the surface you collided with. Supplied for effects from collision.\n"
		"\n"
		"forward\n"
		"The 'negative incident' vector i.e. the direction the object is moving in. Most commonly used to generated decals. Supplied for effects from collision.\n"
		"\n"
		"backward\n"
		"The 'incident' vector i.e. the opposite of the direction the object is moving in. Supplied for effects from collision.\n"
		"\n"
		"reflection\n"
		"The way the effect would reflect off the surface it hit. Supplied for effects from collision.\n"
		"\n"
		"root\n"
		"The object root (pivot). These can used for all effects which are associated with an object.\n"
		"\n"
		"impact\n"
		"The location of a havok impact.\n"
		"\n"),
	{ _field_old_string_id, "marker name^" },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(effect_particle_reference, 'part');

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

TAG_BLOCK(effect_particles_block, 0, sizeof(struct effect_particles_definition), effect_particles_postprocess, NULL, NULL)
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
	{ _field_tag_reference, "particle type^", &effect_particle_reference },
	{ _field_long_flags, "flags", &effect_particles_flags },
	{ _field_enum, "distribution function#describes how the part creations are distributed over the event duration", &effect_particles_distribution_function_enum },
	FIELD_PAD(2),
	{ _field_short_integer_bounds, "count#number of particles created" },
	{ _field_real_bounds, "distribution radius:world units#initial distance from the location's origin" },
	{ _field_real_bounds, "velocity:world units per second#initial velocity along the specified direction" },
	{ _field_angle, "velocity cone angle:degrees#particle initial velocities will be inside the cone defined by this angle and the specified direction" },
	{ _field_angle_bounds, "angular velocity:degrees per second" },
	{ _field_real_bounds, "radius:world units#particle radius" },
	{ _field_real_argb_color, "tint lower bound" },
	{ _field_real_argb_color, "tint upper bound" },
	FIELD_EXPLANATION("SCALE MODIFIERS", ""),
	{ _field_long_flags, "A scales values:", &effect_particles_scaleable_values_flags },
	{ _field_long_flags, "B scales values:", &effect_particles_scaleable_values_flags },
	FIELD_TERMINATOR
};

TAG_BLOCK(effect_accelerations_block, k_maximum_effect_accelerations_per_event_count, sizeof(struct effect_acceleration_definition), NULL, NULL, NULL)
{
	{ _field_enum, "create in", &effect_environments },
	{ _field_enum, "create in", &effect_dispositions },
	{ _field_short_block_index, "location", &effect_locations_block },
	FIELD_PAD(2),
	{ _field_real, "acceleration" },
	{ _field_real, "inner cone angle:degrees" },
	{ _field_real, "outer cone angle:degrees" },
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

TAG_FLAGS(effect_part_flags, k_effect_part_definition_flags_count)
{
	"face down regardless of location (decals)",
	"offset origin away from geometry (lights)",
	"never attached to object",
	"disabled for debugging",
	"draw regardless of distance"
};

TAG_BLOCK(effect_part_block, k_maximum_effect_parts_per_event_count, sizeof(struct effect_part_definition), effect_part_postprocess, NULL, NULL)
{
	{ _field_enum, "create in", &effect_environments },
	{ _field_enum, "create in", &effect_dispositions },
	{ _field_short_block_index, "location", &effect_locations_block },
	{ _field_word_flags, "flags", &effect_part_flags },
	FIELD_PAD(4),
	{ _field_tag_reference, "type^", &effect_part_type_reference },
	{ _field_real_bounds, "velocity bounds:world units per second#initial velocity along the location's forward, for decals the distance at which decal is created (defaults to 0.5)" },
	{ _field_angle, "velocity cone angle:degrees#initial velocity will be inside the cone defined by this angle." },
	{ _field_angle_bounds, "angular velocity bounds:degrees per second" },
	{ _field_real_bounds, "radius modifier bounds" },
	FIELD_EXPLANATION("SCALE MODIFIERS", ""),
	{ _field_long_flags, "A scales values:", &effect_part_scaleable_values_flags },
	{ _field_long_flags, "B scales values:", &effect_part_scaleable_values_flags },
	FIELD_TERMINATOR
};

TAG_FLAGS(effect_event_flags, k_effect_event_flags_count)
{
	"disabled for debugging"
};

TAG_BLOCK(effect_event_block, k_maximum_effect_events_count, sizeof(struct effect_event_definition), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &effect_event_flags },
	{ _field_real_fraction, "skip fraction#chance that this event will be skipped entirely" },
	{ _field_real_bounds, "delay bounds:seconds#delay before this event takes place" },
	{ _field_real_bounds, "duration bounds:seconds#duration of this event" },
	{ _field_block, "parts", &effect_part_block },
	FIELD_USELESS_PAD(12),
	{ _field_block, "beams", &beam_block },
	{ _field_block, "accelerations", &effect_accelerations_block },
	{ _field_block, "particle systems", &particle_system_definition_block_new },
	FIELD_TERMINATOR
};

/* The other flags are set by the postprocessing. */
TAG_FLAGS(effect_flags, _effect_instant_bit)
{
	"deleted when attachment deactivates"
};

TAG_GROUP(effect, EFFECT_DEFINITION_TAG, 4, sizeof(struct effect_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, effect_postprocess)
{
	{ _field_long_flags, "flags", &effect_flags },
	{ _field_short_block_index, "loop start event", &effect_event_block },
	FIELD_SKIP(2),
	FIELD_PAD(4),
	{ _field_block, "locations", &effect_locations_block },
	{ _field_block, "events", &effect_event_block },
	FIELD_USELESS_PAD(12),
	FIELD_EXPLANATION("Looping Sound", ""),
	{ _field_tag_reference, "looping sound", &global_looping_sound_reference },
	{ _field_short_block_index, "location", &effect_locations_block },
	FIELD_SKIP(2),
	{ _field_real, "always play distance" },
	{ _field_real, "never play distance" },
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_effect_reference, EFFECT_DEFINITION_TAG);

/* ---------- private code */

bool effect_part_type_must_be_deterministic(unsigned long group_tag)
{
	return group_tag == DAMAGE_EFFECT_DEFINITION_TAG
		|| group_tag == OBJECT_DEFINITION_TAG
		|| group_tag == LIGHT_DEFINITION_TAG
		|| false;
}

static bool effect_particles_postprocess(long tag_index, effect_particles_definition *particles, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		particles->distribution_function = PIN(particles->distribution_function, 0, NUMBER_OF_EFFECT_PARTICLE_DISTRIBUTION_FUNCTIONS - 1);
		vector3d_from_euler_angles2d(&particles->runtime_direction, &particles->direction);
	}

	return success;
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
			tag_group const *group = tag_group_get(part->runtime_tag_reference_base_class_tag);
			char stringbuf[256];

			error(_error_category_effects, _error_silent, "### WARNING effect '%s' part '%s' has invalid type '%s'.",
				tag_get_name(tag_index),
				part->reference.name,
				!group ? tag_to_string(part->runtime_tag_reference_base_class_tag, stringbuf) : group->name);
			success = false;
		}

		if (part->runtime_tag_reference_base_class_tag == DECAL_DEFINITION_TAG && part->velocity_lower_bound == 0.0f && part->velocity_upper_bound == 0.0f)
		{
			part->velocity_lower_bound = 0.5f;
			part->velocity_upper_bound = 0.5f;
		}
	}

	return success;
}

static void effect_rename_locations(long tag_index)
{
	effect_definition *effect = effect_definition_get(tag_index);

	match_assert(THIS_FILE, 510, effect);

	char const *name = tag_get_name(tag_index);

	for (long location_index = 0; location_index < effect->locations.count; location_index++)
	{
		effect_location_definition *location = TAG_BLOCK_GET_ELEMENT(&effect->locations, location_index, effect_location_definition);

		switch (location->marker_name)
		{
		case _string_id_incident:
			((c_old_string_id *)&location->marker_name)->set_string("backward");
			break;
		case _string_id_negative_incident:
			((c_old_string_id *)&location->marker_name)->set_string("forward");
			break;
		case _string_id_empty_string:
			if (!strncmp("effects\\impact", name, strlen("effects\\impact")) || !strncmp("effects\\contact", name, strlen("effects\\contact")))
			{
				((c_old_string_id *)&location->marker_name)->set_string("forward");
			}
			else if (!strncmp("effects\\objects\\vehicles", name, strlen("effects\\objects\\vehicles")) && strstr(name, "damage"))
			{
				((c_old_string_id *)&location->marker_name)->set_string("replace");
			}
			break;
		}
	}
}

static void effect_verify_events(long tag_index)
{
	effect_definition *effect = effect_definition_get(tag_index);

	match_assert(THIS_FILE, 547, effect);

	for (long event_index = 0; event_index < effect->events.count; event_index++)
	{
		effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&effect->events, event_index, effect_event_definition);
	}
}

static long effect_get_first_location_with_same_name(effect_definition const *definition, long location_index)
{
	long result = NONE;

	if (location_index != NONE)
	{
		if (location_index >= 0 && location_index < definition->locations.count)
		{
			effect_location_definition const *location = TAG_BLOCK_GET_ELEMENT(&definition->locations, location_index, effect_location_definition);

			for (long index = 0; index < definition->locations.count; index++)
			{
				effect_location_definition const *other_location = TAG_BLOCK_GET_ELEMENT(&definition->locations, index, effect_location_definition);

				if (other_location->marker_name == location->marker_name)
				{
					result = index;
					break;
				}
			}
			match_assert(THIS_FILE, 581, result != NONE);
		}
		else
		{
			error(_error_category_effects, _error_silent, "removing bad location %d", location_index);
		}
	}

	return result;
}

void c_effect_postprocessor::postprocess_accelerations(effect_event_definition *event)
{
}

void c_effect_postprocessor::postprocess_particle_systems(effect_event_definition *event)
{
	for (long particle_system_index = 0; particle_system_index < event->particle_systems.count; particle_system_index++)
	{
		c_particle_system_definition *particle_system = TAG_BLOCK_GET_ELEMENT(&event->particle_systems, particle_system_index, c_particle_system_definition);
		bool invalid = false;

		if (!particle_system->get_valid() || particle_system->get_location_index() == NONE)
		{
			error(_error_category_effects, _error_silent, "### WARNING effect '%s' particle system is invalid", m_name);
			m_invalid_particle_system_count++;
			invalid = true;
		}

		if (particle_system->get_disabled_for_debugging())
		{
			invalid = true;
		}

		if (invalid)
		{
			tag_block_delete_element(&event->particle_systems, particle_system_index--);
		}
		else if (particle_system->get_coordinate_system() != c_particle_system_definition::_coordinate_system_world)
		{
			long location_index = particle_system->get_location_index();

			if (location_index < SHORT_BITS)
			{
				SET_FLAG(m_effect->local_locations0, location_index, true);
			}
			else
			{
				SET_FLAG(m_effect->local_locations1, location_index - SHORT_BITS, true);
			}
		}
	}
}

void c_effect_postprocessor::postprocess_beams(effect_event_definition *event)
{
	for (long beam_index = 0; beam_index < event->beams.count; beam_index++)
	{
		c_beam_definition const *beam = TAG_BLOCK_GET_ELEMENT(&event->beams, beam_index, c_beam_definition);
		bool remove = false;

		if (!beam->is_valid())
		{
			error(_error_category_effects, _error_silent, "### WARNING effect '%s' beam is invalid", m_name);
			m_invalid_beam_count++;
			remove = true;
		}

		if (remove)
		{
			tag_block_delete_element(&event->beams, beam_index--);
		}
	}
}

void c_effect_postprocessor::verify_locations(void)
{
	bool blank_location = false;

	for (long location_index = 0; location_index < m_effect->locations.count; location_index++)
	{
		effect_location_definition const *location = TAG_BLOCK_GET_ELEMENT(&m_effect->locations, location_index, effect_location_definition);

		if (location->marker_name == _string_id_empty_string)
		{
			blank_location = true;
		}
	}

	if (blank_location)
	{
		error(_error_category_effects, _error_silent, "effect %s has a blank location should be root, forward or replace", m_name);
	}
}

static void effect_delete_unused_locations(long tag_index)
{
	effect_definition *effect = effect_definition_get(tag_index);

	match_assert(THIS_FILE, 596, effect);

	c_static_array<bool, k_maximum_effect_locations_count> remove_location;

	for (long location_index = 0; location_index < effect->locations.count; location_index++)
	{
		remove_location[location_index] = true;
	}

	for (long event_index = 0; event_index < effect->events.count; event_index++)
	{
		effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&effect->events, event_index, effect_event_definition);

		for (long part_index = 0; part_index < event->parts.count; part_index++)
		{
			effect_part_definition *part = TAG_BLOCK_GET_ELEMENT(&event->parts, part_index, effect_part_definition);

			part->location_index = (short)effect_get_first_location_with_same_name(effect, part->location_index);
			if (part->location_index != NONE)
			{
				remove_location[part->location_index] = false;
			}
		}

		for (long particle_system_index = 0; particle_system_index < event->particle_systems.count; particle_system_index++)
		{
			c_particle_system_definition *particle_system = TAG_BLOCK_GET_ELEMENT(&event->particle_systems, particle_system_index, c_particle_system_definition);

			particle_system->set_location_index(effect_get_first_location_with_same_name(effect, particle_system->get_location_index()));
			if (particle_system->get_location_index() != NONE)
			{
				remove_location[particle_system->get_location_index()] = false;
			}
		}

		for (long beam_index = 0; beam_index < event->beams.count; beam_index++)
		{
			c_beam_definition *beam = TAG_BLOCK_GET_ELEMENT(&event->beams, beam_index, c_beam_definition);

			beam->set_location_index((short)effect_get_first_location_with_same_name(effect, beam->get_location_index()));
			if (beam->get_location_index() != NONE)
			{
				remove_location[beam->get_location_index()] = false;
			}
		}

		for (long acceleration_index = 0; acceleration_index < event->accelerations.count; acceleration_index++)
		{
			effect_acceleration_definition *acceleration = TAG_BLOCK_GET_ELEMENT(&event->accelerations, acceleration_index, effect_acceleration_definition);

			acceleration->location_index = (short)effect_get_first_location_with_same_name(effect, acceleration->location_index);
			if (acceleration->location_index != NONE)
			{
				remove_location[acceleration->location_index] = false;
			}
		}
	}

	if (effect->looping_sound_location_index != NONE)
	{
		remove_location[effect->looping_sound_location_index] = false;
	}

	for (long location_index = effect->locations.count - 1; location_index >= 0; location_index--)
	{
		if (remove_location[location_index])
		{
			tag_block_delete_element_and_adjust_indexes(tag_index, &effect->locations, location_index);
		}
	}
}

void c_effect_postprocessor::postprocess_parts(effect_event_definition *event)
{
	for (long part_index = 0; part_index < event->parts.count; part_index++)
	{
		effect_part_definition const *part = TAG_BLOCK_GET_ELEMENT(&event->parts, part_index, effect_part_definition);
		bool invalid = false;
		bool disabled = false;

		if (part->reference.index == NONE)
		{
			error(_error_category_effects, _error_silent, "### WARNING effect '%s' part '%s' was not found", m_name, part->reference.name);
			invalid = true;
		}

		if (part->location_index < 0 || part->location_index >= m_effect->locations.count)
		{
			error(_error_category_effects, _error_silent, "### WARNING effect '%s' part '%s' has a bad location", m_name, part->reference.name);
			invalid = true;
		}

		if (part->flags.test(_effect_part_definition_disabled_for_debugging_bit))
		{
			disabled = true;
		}

		if (effect_part_type_must_be_deterministic(part->runtime_tag_reference_base_class_tag))
		{
			m_effect->flags.set(_effect_must_be_deterministic_bit, true);
		}

		if (part->reference.group_tag == DAMAGE_EFFECT_DEFINITION_TAG)
		{
			s_damage_effect_definition const *damage_effect = (s_damage_effect_definition const *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, part->reference.index);

			match_assert(THIS_FILE, 862, damage_effect);

			m_effect->runtime_danger_radius = MAX(m_effect->runtime_danger_radius, damage_effect->cutoff_radius);
		}

		if (invalid)
		{
			m_invalid_part_count++;
			disabled = true;
		}

		if (disabled)
		{
			tag_block_delete_element(&event->parts, part_index--);
		}
	}
}

void c_effect_postprocessor::postprocess_flags(void)
{
	bool instant = true;

	for (long event_index = 0; event_index < m_effect->events.count; event_index++)
	{
		effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&m_effect->events, event_index, effect_event_definition);

		if (event->duration_lower_bound > 0.0f || event->duration_upper_bound > 0.0f)
		{
			instant = false;
		}

		if (event->duration_lower_bound <= 0.0f && event->duration_upper_bound >= 0.0f)
		{
			event->duration_lower_bound = k_minimum_event_duration;
			event->duration_upper_bound = k_minimum_event_duration;
		}

		for (long particle_system_index = 0; particle_system_index < event->particle_systems.count; particle_system_index++)
		{
			c_particle_system_definition const *particle_system = TAG_BLOCK_GET_ELEMENT(&event->particle_systems, particle_system_index, c_particle_system_definition);
			c_particle_definition_interface const *definition_interface = particle_system->get_particle_definition_interface();

			match_assert(THIS_FILE, 1032, definition_interface);

			if (definition_interface->get_particle_lightmap_lit())
			{
				m_effect->flags.set(_effect_samples_lightmap_bit, true);
			}

			if (definition_interface->get_particle_tint_from_diffuse_texture())
			{
				m_effect->flags.set(_effect_samples_diffuse_texture_bit, true);
			}
		}
	}

	m_effect->flags.set(_effect_instant_bit, instant);
}

void c_effect_postprocessor::postprocess_events(void)
{
	for (long event_index = m_effect->events.count - 1; event_index >= 0; event_index--)
	{
		effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&m_effect->events, event_index, effect_event_definition);
		bool remove = false;

		postprocess_parts(event);
		postprocess_accelerations(event);
		postprocess_particle_systems(event);
		postprocess_beams(event);

		if (event->parts.count == 0 && event->particle_systems.count == 0 && event->accelerations.count == 0)
		{
			m_empty_event_count++;
		}

		if (TEST_FLAG(event->flags, _effect_event_disabled_for_debugging_bit))
		{
			remove = true;
		}

		if (remove)
		{
			tag_block_delete_element(&m_effect->events, event_index);
		}
	}
}

bool c_effect_postprocessor::postprocess(long tag_index, bool for_editing)
{
	m_tag_index = tag_index;
	m_for_editing = for_editing;
	m_name = tag_get_name(tag_index);
	m_effect = effect_definition_get(tag_index);
	match_assert(THIS_FILE, 757, m_effect);
	m_empty_event_count = 0;
	m_invalid_part_count = 0;
	m_invalid_particles_count = 0;
	m_invalid_particle_system_count = 0;
	m_invalid_beam_count = 0;
	m_invalid_acceleration_count = 0;
	m_invalid_location_count = 0;

	m_effect->flags.set(_effect_must_be_deterministic_bit, false);
	m_effect->runtime_danger_radius = 0.0f;
	m_effect->flags.set(_effect_samples_lightmap_bit, false);
	m_effect->flags.set(_effect_samples_diffuse_texture_bit, false);
	m_effect->local_locations0 = 0;
	m_effect->local_locations1 = 0;

	postprocess_events();
	verify_locations();
	postprocess_flags();

	return m_empty_event_count
		|| m_invalid_part_count
		|| m_invalid_particles_count
		|| m_invalid_particle_system_count
		|| m_invalid_beam_count
		|| m_invalid_acceleration_count
		|| m_invalid_location_count;
}

static bool effect_postprocess(long tag_index, bool for_editing)
{
	effect_rename_locations(tag_index);
	effect_delete_unused_locations(tag_index);

	if (!for_editing)
	{
		effect_verify_events(tag_index);

		c_effect_postprocessor effect_scrubber;
		bool report = false;
		bool scrubbed = effect_scrubber.postprocess(tag_index, report);

		if (scrubbed && report)
		{
			error(_error_category_effects, _error_silent, "### WARNING scrubbed effect '%s' (removed or combined %d events, %d parts, %d particles, %d particle systems, %d beams and %d locations)",
				effect_scrubber.m_name,
				effect_scrubber.m_empty_event_count,
				effect_scrubber.m_invalid_part_count,
				effect_scrubber.m_invalid_particles_count,
				effect_scrubber.m_invalid_particle_system_count,
				effect_scrubber.m_invalid_beam_count,
				effect_scrubber.m_invalid_acceleration_count + effect_scrubber.m_invalid_location_count);
		}

		effect_definition *definition = effect_definition_get(tag_index);

		for (long event_index = 0; event_index < definition->events.count; event_index++)
		{
			effect_event_definition const *event = TAG_BLOCK_GET_ELEMENT(&definition->events, event_index, effect_event_definition);

			for (long part_index = 0; part_index < event->parts.count; part_index++)
			{
				effect_part_definition const *part = TAG_BLOCK_GET_ELEMENT(&event->parts, part_index, effect_part_definition);

				if (part->reference.group_tag == LIQUID_DEFINITION_TAG)
				{
					definition->flags.set(_effect_has_attached_liquids_bit, true);
					break;
				}
			}
		}
	}

	return true;
}

#endif // TAG_BUILD
