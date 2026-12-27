/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_scenario_definitions.h"
#include "effects/effect_definitions.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "items/projectile_definitions.h"
#include "objects/damage_effect_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"

#ifdef TAG_BUILD
#include "math/real_math.h"
#endif

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\items\\projectile_definitions.cpp"

#ifdef TAG_BUILD

/* ---------- prototypes */

static char *projectile_material_response_format(long tag_index, tag_block *block, long material_index, char *string);
static bool projectile_material_response_postprocess(long tag_index, projectile_material_response_definition *material_response, bool for_editing);
static bool projectile_postprocess(long tag_index, projectile_definition *projectile, bool for_editing);

#endif // TAG_BUILD

/* ---------- globals */

projectile_material_response_definition default_projectile_material_response =
{
	0,
	_projectile_response_disappear,
	{ EFFECT_DEFINITION_TAG, "", 0, NONE },
	{ 0, 0, 0, 0 },
	_projectile_response_disappear,
	0,
	0.0f,
	0.0f,
	0.0f,
	0.0f,
	0.0f,
	{ EFFECT_DEFINITION_TAG, "", 0, NONE },
	{ 0, 0, 0, 0 },
	_projectile_material_response_scale_effects_by_damage,
	0,
	0.0f,
	0.0f,
	{ EFFECT_DEFINITION_TAG, "", 0, NONE },
	{ 0, 0, 0, 0, 0, 0 },
	0.0f,
	0.0f,
	0.0f,
	0.0f
};

#ifdef TAG_BUILD

TAG_FLAGS(projectile_material_response_flags, 1)
{
	"cannot be overpenetrated"
};

TAG_ENUM(projectile_material_response_scale_effects_by_enum, NUMBER_OF_PROJECTILE_MATERIAL_RESPONSE_SCALE_MODES)
{
	"damage",
	"angle"
};

TAG_ENUM(projectile_material_response_enum, NUMBER_OF_PROJECTILE_MATERIAL_RESPONSES)
{
	"disappear",
	"detonate",
	"reflect",
	"overpenetrate",
	"attach"
};

TAG_FLAGS(projectile_possible_response_flags, NUMBER_OF_PROJECTILE_POSSIBLE_RESPONSE_FLAGS)
{
	"only against units"
};

TAG_BLOCK(projectile_material_response_block, NUMBER_OF_MATERIAL_TYPES, sizeof(projectile_material_response_definition), projectile_material_response_postprocess, projectile_material_response_format, NULL)
{
	{ _field_word_flags, "flags", &projectile_material_response_flags },
	FIELD_EXPLANATION("default result", "(if the potential result, below, fails to happen)"),
	{ _field_enum, "response", &projectile_material_response_enum },
	{ _field_tag_reference, "effect", &global_effect_reference },
	FIELD_PAD(16),
	FIELD_EXPLANATION("potential result", ""),
	{ _field_enum, "response", &projectile_material_response_enum },
	{ _field_word_flags, "flags", &projectile_possible_response_flags },
	{ _field_real_fraction, "skip fraction:[0,1]" },
	{ _field_angle_bounds, "between:degrees" },
	{ _field_real_bounds, "and:world units per second" },
	{ _field_tag_reference, "effect", &global_effect_reference },
	FIELD_PAD(16),
	FIELD_EXPLANATION("misc", ""),
	{ _field_enum, "scale effects by", &projectile_material_response_scale_effects_by_enum },
	FIELD_PAD(2),
	{ _field_angle, "angular noise:degrees#the angle of incidence is randomly perturbed by at most this amount to simulate irregularity." },
	{ _field_real, "velocity noise:world units per second#the velocity is randomly perturbed by at most this amount to simulate irregularity." },
	{ _field_tag_reference, "detonation effect", &global_effect_reference },
	FIELD_PAD(24),
	FIELD_EXPLANATION("penetration", ""),
	{ _field_real, "initial friction#the fraction of the projectile's velocity lost on penetration" },
	{ _field_real, "maximum distance#the maximum distance the projectile can travel through on object of this material" },
	FIELD_EXPLANATION("reflection", ""),
	{ _field_real, "parallel friction#the fraction of the projectile's velocity parallel to the surface lost on impact" },
	{ _field_real, "perpendicular friction#the fraction of the projectile's velocity perpendicular to the surface lost on impact" },
	FIELD_TERMINATOR
};

TAG_FLAGS(projectile_flags, 5)
{
	"oriented along velocity",
	"AI must use ballistic aiming",
	"detonation max time if attached",
	"has super combining explosion",
	"damage scales based on distance"
};

TAG_ENUM(projectile_detonation_timer_mode_enum, NUMBER_OF_DETONATION_TIMER_MODES)
{
	"immediately",
	"after first bounce",
	"when at rest"
};

TAG_ENUM(projectile_function_mode_enum, NUMBER_OF_PROJECTILE_FUNCTION_MODES)
{
	"none",
	"range remaining",
	"time remaining",
	"tracer"
};

TAG_GROUP_FULL(projectile, PROJECTILE_DEFINITION_TAG, 5, sizeof(_projectile_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, NULL, projectile_postprocess, NULL, NULL, NULL)
{
	FIELD_EXPLANATION("$$$ PROJECTILE $$$", ""),
	{ _field_long_flags, "flags", &projectile_flags },
	{ _field_enum, "detonation timer starts", &projectile_detonation_timer_mode_enum },
	{ _field_enum, "impact noise", &ai_sound_volume_enum },
	{ _field_enum, "A in", &projectile_function_mode_enum },
	{ _field_enum, "B in", &projectile_function_mode_enum },
	{ _field_enum, "C in", &projectile_function_mode_enum },
	{ _field_enum, "D in", &projectile_function_mode_enum },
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
	{ _field_block, "material responses", &projectile_material_response_block },
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_projectile_reference, PROJECTILE_DEFINITION_TAG);

/* ---------- private code */

static char *projectile_material_response_format(long tag_index, tag_block *block, long material_index, char *string)
{
	match_assert(THIS_FILE, 53, material_index>=0 && material_index<NUMBER_OF_MATERIAL_TYPES);

	return strcpy(string, global_material_type_strings[material_index]);
}

static bool projectile_material_response_postprocess(long tag_index, projectile_material_response_definition *material_response, bool for_editing)
{
	if (!for_editing)
	{
		material_response->possible_response_minimum_velocity *= SECONDS_PER_TICK;
		material_response->possible_response_maximum_velocity *= SECONDS_PER_TICK;
		material_response->velocity_noise *= SECONDS_PER_TICK;
	}

	return true;
}

static bool projectile_postprocess(long tag_index, projectile_definition *projectile, bool for_editing)
{
	if (!for_editing)
	{
		projectile->projectile.initial_velocity *= SECONDS_PER_TICK;
		projectile->projectile.final_velocity *= SECONDS_PER_TICK;
		projectile->projectile.detonation_minimum_velocity *= SECONDS_PER_TICK;
	}

	return true;
}

#endif // TAG_BUILD
