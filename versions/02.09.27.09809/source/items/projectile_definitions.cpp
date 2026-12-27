/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "items/projectile_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

#ifdef TAG_BUILD
#include "effects/effect_definitions.h"
#include "game/game_globals.h"
#include "math/real_math.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_reporting.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_files.h"
#endif

/* ---------- macros */

#ifdef TAG_BUILD
#define NO_EFFECT_REFERENCE { EFFECT_DEFINITION_TAG, "", 0, NONE }
#else
#define NO_EFFECT_REFERENCE { EFFECT_DEFINITION_TAG, NONE }
#endif

#ifdef TAG_BUILD

/* ---------- constants */

enum
{
	/* the material types of old times, see game_globals.cpp */
	NUMBER_OF_MATERIAL_TYPES = 33,

	k_maximum_material_responses = 200
};

/* s_projectile_material_response_definition.flags */
enum
{
	_projectile_material_response_cannot_be_overpenetrated_bit = 0,
	NUMBER_OF_PROJECTILE_MATERIAL_RESPONSE_FLAGS
};

/* ---------- structures */

/* before the guided angular velocity had a lower bound and before the effects of the detonation were sorted */
struct _projectile_definition_v1
{
	unsigned long flags;
	short detonation_timer_mode;
	short impact_noise;
	short old_functions[4];
	tag_reference super_detonation_effect;
	real danger_perception_radius;
	real collision_radius;
	real arming_time;
	real danger_radius;
	tag_reference detonation_effect;
	real detonation_minimum_time;
	real detonation_maximum_time;
	real detonation_minimum_velocity;
	real detonation_maximum_range;
	real air_gravity_scale;
	real air_minimum_damage_distance;
	real air_maximum_damage_distance;
	real water_gravity_scale;
	real water_minimum_damage_distance;
	real water_maximum_damage_distance;
	real initial_velocity;
	real final_velocity;
	real guided_angular_velocity;
	short detonation_noise;
	word pad;
	tag_reference detonation_timer_started;
	tag_reference flyby_sound;
	tag_reference attached_detonation_damage;
	tag_reference impact_damage;
	long unused[3];
	tag_block material_responses;                 /* s_projectile_material_response_definition */
	tag_reference impact_effect;
	tag_reference detonation_damage;
};

struct projectile_definition_v1
{
	_object_definition object;
	_projectile_definition_v1 projectile;
};

/* ---------- prototypes */

c_global_material_type global_material_name_resolve_internal(s_game_globals const *game_globals, string_id name);
s_global_material_definition *global_get_material_internal(s_game_globals const *game_globals, c_global_material_type type);

static char *projectile_material_response_format(long tag_index, tag_block *block, long material_response_index, char *buffer, unsigned int buffer_size);
static void projectile_delete_invalid_material_responses(tag_block *material_responses);
static bool projectile_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool projectile_postprocess(long tag_index, projectile_definition *projectile, bool for_editing);

#endif // TAG_BUILD

/* ---------- globals */

s_projectile_material_response_definition default_projectile_material_response =
{
	0,
	_projectile_response_detonate,
	NO_EFFECT_REFERENCE,
	_string_id_empty_string,
	k_global_material_type_default,
	0,
	_projectile_response_detonate,
	0,
	0.0f,
	0.0f,
	0.0f,
	0.0f,
	0.0f,
	NO_EFFECT_REFERENCE,
	_projectile_material_response_scale_effects_by_damage,
	0,
	0.0f,
	0.0f,
	NO_EFFECT_REFERENCE,
	0.0f,
	0.0f,
	0.0f,
	0.0f
};

#ifdef TAG_BUILD

/* the names of all materials, for the editor of the string ids */
class c_material_string_editor;
extern c_material_string_editor g_material_string_editor;

extern enum_definition ai_sound_volume_enum;
extern tag_reference_definition global_damage_reference;
extern tag_reference_definition global_effect_reference;
extern tag_reference_definition global_sound_reference;

TAG_FLAGS(projectile_material_response_flags, NUMBER_OF_PROJECTILE_MATERIAL_RESPONSE_FLAGS)
{
	"cannot be overpenetrated"
};

TAG_ENUM(projectile_material_response_scale_mode_enum, NUMBER_OF_PROJECTILE_MATERIAL_RESPONSE_SCALE_MODES)
{
	"damage",
	"angle"
};

TAG_ENUM(projectile_material_response_enum, NUMBER_OF_PROJECTILE_MATERIAL_RESPONSES)
{
	"impact (detonate)",
	"fizzle",
	"overpenetrate",
	"attach",
	"bounce",
	"bounce (dud)",
	"fizzle (ricochet)"
};

TAG_FLAGS(projectile_possible_response_flags, NUMBER_OF_PROJECTILE_POSSIBLE_RESPONSE_FLAGS)
{
	"only against units",
	"never against units"
};

TAG_BLOCK(projectile_material_response_block, k_maximum_material_responses, sizeof(s_projectile_material_response_definition), NULL, projectile_material_response_format, NULL)
{
	{ _field_word_flags, "flags", &projectile_material_response_flags },
	FIELD_EXPLANATION("default result", "(if the potential result, below, fails to happen)"),
	{ _field_enum, "response", &projectile_material_response_enum },
	{ _field_tag_reference, "DO NOT USE (OLD effect)", &global_effect_reference },
	{ _field_string_id, "material name", &g_material_string_editor, 'sted' },
	FIELD_SKIP(4),
	FIELD_USELESS_PAD(8),
	FIELD_EXPLANATION("potential result", ""),
	{ _field_enum, "response", &projectile_material_response_enum },
	{ _field_word_flags, "flags", &projectile_possible_response_flags },
	{ _field_real_fraction, "chance fraction:[0,1]" },
	{ _field_angle_bounds, "between:degrees" },
	{ _field_real_bounds, "and:world units per second" },
	{ _field_tag_reference, "DO NOT USE (OLD effect)", &global_effect_reference },
	FIELD_USELESS_PAD(16),
	FIELD_EXPLANATION("misc", ""),
	{ _field_enum, "scale effects by", &projectile_material_response_scale_mode_enum },
	FIELD_PAD(2),
	{ _field_angle, "angular noise:degrees#the angle of incidence is randomly perturbed by at most this amount to simulate irregularity." },
	{ _field_real, "velocity noise:world units per second#the velocity is randomly perturbed by at most this amount to simulate irregularity." },
	{ _field_tag_reference, "DO NOT USE (OLD detonation effect)", &global_effect_reference },
	FIELD_USELESS_PAD(24),
	FIELD_EXPLANATION("penetration", ""),
	{ _field_real, "initial friction#the fraction of the projectile's velocity lost on penetration" },
	{ _field_real, "maximum distance#the maximum distance the projectile can travel through on object of this material" },
	FIELD_EXPLANATION("reflection", ""),
	{ _field_real, "parallel friction#the fraction of the projectile's velocity parallel to the surface lost on impact" },
	{ _field_real, "perpendicular friction#the fraction of the projectile's velocity perpendicular to the surface lost on impact" },
	FIELD_TERMINATOR
};

TAG_FLAGS(projectile_flags, k_projectile_definition_flags_count)
{
	"oriented along velocity",
	"AI must use ballistic aiming",
	"detonation max time if attached",
	"has super combining explosion",
	"damage scales based on distance",
	"travels instantaneously",
	"steering adjusts orientation",
	"don't noise up steering",
	"can track behind itself",
	"ROBOTRON STEERING!",
	"faster when owned by player"
};

TAG_ENUM(projectile_detonation_timer_mode_enum, NUMBER_OF_DETONATION_TIMER_MODES)
{
	"immediately",
	"after first bounce",
	"when at rest",
	"after first bounce off any surface"
};

TAG_ENUM(projectile_old_function_enum, 6)
{
	"none",
	"range remaining",
	"time remaining",
	"tracer",
	"acceleration_range",
	"projectile_attach"
};

static tag_field angular_velocity_lower_bound_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field angular_velocity_lower_bound_fields[] =
{
	{ _field_angle, "guided angular velocity (lower):degrees per second" },
	FIELD_TERMINATOR
};

static tag_field_set angular_velocity_lower_bound_struct_block_field_sets[] =
{
	TAG_FIELD_SET(angular_velocity_lower_bound_fields_v1, 1, NULL, 0),
	TAG_FIELD_SET(angular_velocity_lower_bound_fields, 2, NULL, sizeof(real))
};

static TAG_BLOCK_WITH_FIELD_SETS(angular_velocity_lower_bound_struct_block, "angular_velocity_lower_bound_struct", 1, angular_velocity_lower_bound_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition angular_velocity_lower_bound_struct = { "angular_velocity_lower_bound_struct", 'avlb', "breakfast", &angular_velocity_lower_bound_struct_block };

static tag_field super_detonation_damage_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field super_detonation_damage_fields[] =
{
	{ _field_tag_reference, "super detonation damage", &global_damage_reference },
	FIELD_TERMINATOR
};

static tag_field_set super_detonation_damage_struct_block_field_sets[] =
{
	TAG_FIELD_SET(super_detonation_damage_fields_v1, 1, NULL, 0),
	TAG_FIELD_SET(super_detonation_damage_fields, 2, NULL, sizeof(struct tag_reference))
};

static TAG_BLOCK_WITH_FIELD_SETS(super_detonation_damage_struct_block, "super_detonation_damage_struct", 1, super_detonation_damage_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition super_detonation_damage_struct = { "super_detonation_damage_struct", 'sd2s', "breakfast", &super_detonation_damage_struct_block };

static tag_field projectile_fields_v1[] =
{
	FIELD_EXPLANATION("$$$ PROJECTILE $$$", ""),
	{ _field_long_flags, "flags", &projectile_flags },
	{ _field_enum, "detonation timer starts", &projectile_detonation_timer_mode_enum },
	{ _field_enum, "impact noise", &ai_sound_volume_enum },
	{ _field_enum, "old obsolete A in", &projectile_old_function_enum },
	{ _field_enum, "old obsolete B in", &projectile_old_function_enum },
	{ _field_enum, "old obsolete C in", &projectile_old_function_enum },
	{ _field_enum, "old obsolete D in", &projectile_old_function_enum },
	{ _field_tag_reference, "super detonation", &global_effect_reference },
	{ _field_real, "AI perception radius:world units" },
	{ _field_real, "collision radius:world units" },
	FIELD_EXPLANATION("detonation", ""),
	{ _field_real, "arming time:seconds#won't detonate before this time elapses" },
	{ _field_real, "danger radius:world units" },
	{ _field_tag_reference, "effect", &global_effect_reference },
	{ _field_real_bounds, "timer:seconds#detonation countdown (zero is untimed)" },
	{ _field_real, "minimum velocity:world units per second#detonates when slowed below this velocity" },
	{ _field_real, "maximum range:world units#detonates after travelling this distance" },
	FIELD_EXPLANATION("physics", ""),
	{ _field_real, "air gravity scale#the proportion of normal gravity applied to the projectile when in air." },
	{ _field_real_bounds, "air damage range:world units#the range over which damage is scaled when the projectile is in air." },
	{ _field_real, "water gravity scale#the proportion of normal gravity applied to the projectile when in water." },
	{ _field_real_bounds, "water damage range:world units#the range over which damage is scaled when the projectile is in water." },
	{ _field_real, "initial velocity:world units per second#bullet's velocity when inflicting maximum damage" },
	{ _field_real, "final velocity:world units per second#bullet's velocity when inflicting minimum damage" },
	{ _field_angle, "guided angular velocity:degrees per second" },
	{ _field_enum, "detonation noise", &ai_sound_volume_enum },
	FIELD_PAD(2),
	{ _field_tag_reference, "detonation started", &global_effect_reference },
	{ _field_tag_reference, "flyby sound", &global_sound_reference },
	{ _field_tag_reference, "attached detonation damage", &global_damage_reference },
	{ _field_tag_reference, "impact damage", &global_damage_reference },
	FIELD_PAD(12),
	{ _field_block, "material responses", &projectile_material_response_block, 'sort' },
	FIELD_EXPLANATION("New/unsorted fields", ""),
	{ _field_tag_reference, "impact effect", &global_effect_reference },
	{ _field_tag_reference, "detonation damage", &global_damage_reference },
	FIELD_TERMINATOR
};

static tag_field projectile_fields_v2[] =
{
	FIELD_EXPLANATION("$$$ PROJECTILE $$$", ""),
	{ _field_long_flags, "flags", &projectile_flags },
	{ _field_enum, "detonation timer starts", &projectile_detonation_timer_mode_enum },
	{ _field_enum, "impact noise", &ai_sound_volume_enum },
	FIELD_USELESS_PAD(8),
	{ _field_real, "AI perception radius:world units" },
	{ _field_real, "collision radius:world units" },
	FIELD_EXPLANATION("detonation", ""),
	{ _field_real, "arming time:seconds#won't detonate before this time elapses" },
	{ _field_real, "danger radius:world units" },
	{ _field_real_bounds, "timer:seconds#detonation countdown (zero is untimed)" },
	{ _field_real, "minimum velocity:world units per second#detonates when slowed below this velocity" },
	{ _field_real, "maximum range:world units#detonates after travelling this distance" },
	{ _field_enum, "detonation noise", &ai_sound_volume_enum },
	{ _field_short_integer, "super det. projectile count" },
	{ _field_tag_reference, "detonation started", &global_effect_reference },
	{ _field_tag_reference, "detonation effect (airborne)", &global_effect_reference },
	{ _field_tag_reference, "detonation effect (ground)", &global_effect_reference },
	{ _field_tag_reference, "detonation damage", &global_damage_reference },
	{ _field_tag_reference, "attached detonation damage", &global_damage_reference },
	{ _field_tag_reference, "super detonation", &global_effect_reference },
	{ _field_struct, "your momma!", &super_detonation_damage_struct },
	{ _field_tag_reference, "detonation sound", &global_sound_reference },
	{ _field_char_enum, "damage reporting type", &damage_reporting_type_enum },
	FIELD_PAD(3),
	{ _field_tag_reference, "super attached detonation damage", &global_damage_reference },
	FIELD_USELESS_PAD(40),
	{ _field_real, "material effect radius#radius within we will generate material effects" },
	FIELD_EXPLANATION("flyby/impact", ""),
	{ _field_tag_reference, "flyby sound", &global_sound_reference },
	{ _field_tag_reference, "impact effect", &global_effect_reference },
	{ _field_tag_reference, "impact damage", &global_damage_reference },
	FIELD_EXPLANATION("boarding fields", ""),
	{ _field_real, "boarding detonation time" },
	{ _field_tag_reference, "boarding detonation damage", &global_damage_reference },
	{ _field_tag_reference, "boarding attached detonation damage", &global_damage_reference },
	FIELD_USELESS_PAD(28),
	FIELD_EXPLANATION("physics", ""),
	{ _field_real, "air gravity scale#the proportion of normal gravity applied to the projectile when in air." },
	{ _field_real_bounds, "air damage range:world units#the range over which damage is scaled when the projectile is in air." },
	{ _field_real, "water gravity scale#the proportion of normal gravity applied to the projectile when in water." },
	{ _field_real_bounds, "water damage range:world units#the range over which damage is scaled when the projectile is in water." },
	{ _field_real, "initial velocity:world units per second#bullet's velocity when inflicting maximum damage" },
	{ _field_real, "final velocity:world units per second#bullet's velocity when inflicting minimum damage" },
	{ _field_struct, "blah", &angular_velocity_lower_bound_struct },
	{ _field_angle, "guided angular velocity (upper):degrees per second" },
	{ _field_real_bounds, "acceleration range:world units#what distance range the projectile goes from initial velocity to final velocity" },
	FIELD_PAD(4),
	{ _field_real_fraction, "targeted leading fraction" },
	FIELD_USELESS_PAD(48),
	{ _field_block, "material responses", &projectile_material_response_block, 'sort' },
	FIELD_TERMINATOR
};

static tag_field_set projectile_block_field_sets[] =
{
	TAG_FIELD_SET_FULL(projectile_fields_v1, 0, projectile_convert_v1, NONE, sizeof(_projectile_definition_v1), 0, 0),
	TAG_FIELD_SET_FULL(projectile_fields_v2, 0, NULL, NONE, sizeof(_projectile_definition), 0, 0)
};

static TAG_BLOCK_WITH_FIELD_SETS(projectile_block, "projectile", 1, projectile_block_field_sets, projectile_postprocess, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(projectile, PROJECTILE_DEFINITION_TAG, 5, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, NULL, projectile_block);

GLOBAL_TAG_ENUM(projectile_export_functions, 5)
{
	"time_remaining",
	"range_remaining",
	"tracer",
	"acceleration_range",
	"projectile_attach"
};

/* ---------- code */

static char *projectile_material_response_format(long tag_index, tag_block *block, long material_response_index, char *buffer, unsigned int buffer_size)
{
	s_projectile_material_response_definition *material_response = TAG_BLOCK_GET_ELEMENT(block, material_response_index, s_projectile_material_response_definition);
	char const *material_name = string_id_get_string_const(material_response->material_name);

	return csstrnzcpy(buffer, material_name ? material_name : "", buffer_size);
}

static void projectile_delete_invalid_material_responses(tag_block *material_responses)
{
	bool deleted;

	do
	{
		long material_response_count = material_responses->count;
		long material_response_index;

		deleted = false;

		for (material_response_index = 0; material_response_index < material_response_count; material_response_index++)
		{
			s_projectile_material_response_definition *material_response = TAG_BLOCK_GET_ELEMENT(material_responses, material_response_index, s_projectile_material_response_definition);

			if (!material_response->material_type.valid())
			{
				tag_block_delete_element(material_responses, material_response_index);
				deleted = true;
				break;
			}
		}
	}
	while (deleted);
}

static bool projectile_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	projectile_definition_v1 *old_projectile = (projectile_definition_v1 *)old_elements;
	projectile_definition *new_projectile = (projectile_definition *)new_elements;

	new_projectile->object = old_projectile->object;
	*(unsigned long *)&new_projectile->projectile.flags = old_projectile->projectile.flags;
	new_projectile->projectile.detonation_timer_mode = old_projectile->projectile.detonation_timer_mode;
	new_projectile->projectile.impact_noise = old_projectile->projectile.impact_noise;
	reassign_tag_reference_and_memory(&new_projectile->projectile.super_detonation_effect, &old_projectile->projectile.super_detonation_effect);
	new_projectile->projectile.danger_perception_radius = old_projectile->projectile.danger_perception_radius;
	new_projectile->projectile.collision_radius = old_projectile->projectile.collision_radius;
	new_projectile->projectile.arming_time = old_projectile->projectile.arming_time;
	new_projectile->projectile.danger_radius = old_projectile->projectile.danger_radius;
	reassign_tag_reference_and_memory(&new_projectile->projectile.ground_detonation_effect, &old_projectile->projectile.detonation_effect);
	tag_reference_copy(&new_projectile->projectile.ground_detonation_effect, &new_projectile->projectile.airborne_detonation_effect);
	new_projectile->projectile.detonation_minimum_time = old_projectile->projectile.detonation_minimum_time;
	new_projectile->projectile.detonation_maximum_time = old_projectile->projectile.detonation_maximum_time;
	new_projectile->projectile.detonation_minimum_velocity = old_projectile->projectile.detonation_minimum_velocity;
	new_projectile->projectile.detonation_maximum_range = old_projectile->projectile.detonation_maximum_range;
	new_projectile->projectile.air_gravity_scale = old_projectile->projectile.air_gravity_scale;
	new_projectile->projectile.air_minimum_damage_distance = old_projectile->projectile.air_minimum_damage_distance;
	new_projectile->projectile.air_maximum_damage_distance = old_projectile->projectile.air_maximum_damage_distance;
	new_projectile->projectile.water_gravity_scale = old_projectile->projectile.water_gravity_scale;
	new_projectile->projectile.water_minimum_damage_distance = old_projectile->projectile.water_minimum_damage_distance;
	new_projectile->projectile.water_maximum_damage_distance = old_projectile->projectile.water_maximum_damage_distance;
	new_projectile->projectile.initial_velocity = old_projectile->projectile.initial_velocity;
	new_projectile->projectile.final_velocity = old_projectile->projectile.final_velocity;
	new_projectile->projectile.guided_angular_velocity_upper_bound = old_projectile->projectile.guided_angular_velocity;
	new_projectile->projectile.detonation_noise = old_projectile->projectile.detonation_noise;
	reassign_tag_reference_and_memory(&new_projectile->projectile.detonation_timer_started, &old_projectile->projectile.detonation_timer_started);
	reassign_tag_reference_and_memory(&new_projectile->projectile.flyby_sound, &old_projectile->projectile.flyby_sound);
	reassign_tag_reference_and_memory(&new_projectile->projectile.attached_detonation_damage, &old_projectile->projectile.attached_detonation_damage);
	reassign_tag_reference_and_memory(&new_projectile->projectile.impact_damage, &old_projectile->projectile.impact_damage);
	tag_block_move(&new_projectile->projectile.material_responses, &old_projectile->projectile.material_responses);
	reassign_tag_reference_and_memory(&new_projectile->projectile.impact_effect, &old_projectile->projectile.impact_effect);
	reassign_tag_reference_and_memory(&new_projectile->projectile.detonation_damage, &old_projectile->projectile.detonation_damage);

	return true;
}

static bool projectile_postprocess(long tag_index, projectile_definition *projectile, bool for_editing)
{
	long loaded_globals_index = NONE;
	s_game_globals *game_globals;
	long material_response_count;
	long material_response_index;

	if (tag_loaded(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals") == NONE)
	{
		loaded_globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals", FLAG(_tag_load_without_children_bit));
	}

	game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, tag_loaded(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals"));
	material_response_count = projectile->projectile.material_responses.count;

	for (material_response_index = 0; material_response_index < material_response_count; material_response_index++)
	{
		s_projectile_material_response_definition *material_response = TAG_BLOCK_GET_ELEMENT(&projectile->projectile.material_responses, material_response_index, s_projectile_material_response_definition);

		/* the responses were once in the order of the old material types and had no names */
		if (material_response->material_name == _string_id_empty_string && material_response_index < NUMBER_OF_MATERIAL_TYPES)
		{
			material_definition *old_material = TAG_BLOCK_GET_ELEMENT(&game_globals->old_materials, material_response_index, material_definition);
			c_global_material_type old_material_type = global_material_name_resolve_internal(game_globals, old_material->general_material_name);
			s_global_material_definition *material = global_get_material_internal(game_globals, old_material_type);

			if (material)
			{
				material_response->material_name = material->material_name;
			}
		}

		material_response->material_type = global_material_name_resolve_internal(game_globals, material_response->material_name);
	}

	if (!for_editing)
	{
		real acceleration_distance = projectile->projectile.final_velocity_start_distance - projectile->projectile.initial_velocity_end_distance;

		projectile->projectile.runtime_oo_acceleration_distance = fabs(acceleration_distance) < _real_epsilon ? 1.0f : 1.0f / acceleration_distance;
		projectile_delete_invalid_material_responses(&projectile->projectile.material_responses);
	}

	if (loaded_globals_index != NONE)
	{
		tag_unload(loaded_globals_index);
	}

	return true;
}

#endif // TAG_BUILD
