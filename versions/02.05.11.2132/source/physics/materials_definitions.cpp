/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effect_definitions.h"
#include "game/game_globals.h"
#include "game/materials.h"
#include "physics/breakable_surfaces.h"
#include "physics/physics_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	/* an original bug: breakable_surface_particle_effect still has the members that the definition lost, and is larger */
	BREAKABLE_SURFACE_PARTICLE_EFFECT_BLOCK_SIZE = 80
};

/* ---------- globals */

/* ---------- breakable surfaces */

static TAG_REFERENCE_DEFINITION(breakable_surface_particle_reference, OLD_PARTICLE_DEFINITION_TAG);

TAG_FLAGS(breakable_surface_particle_effect_flags, NUMBER_OF_BREAKABLE_SURFACE_PARTICLE_EFFECT_FLAGS)
{
	"interpolate color in hsv",
	"...more colors"
};

TAG_BLOCK(breakable_surface_particle_effect_block, MAXIMUM_PARTICLE_EFFECTS_PER_BREAKABLE_SURFACE_DEFINITION, BREAKABLE_SURFACE_PARTICLE_EFFECT_BLOCK_SIZE, NULL, NULL, NULL)
{
	{ _field_tag_reference, "particle type^", &breakable_surface_particle_reference },
	{ _field_long_flags, "flags", &breakable_surface_particle_effect_flags },
	{ _field_real, "density:world units" },
	{ _field_real_bounds, "velocity scale#scales initial velocity" },
	{ _field_angle_bounds, "angular velocity:degrees per second" },
	{ _field_real_bounds, "radius:world units#particle radius" },
	{ _field_real_argb_color, "tint lower bound" },
	{ _field_real_argb_color, "tint upper bound" },
	FIELD_TERMINATOR
};

TAG_GROUP(breakable_surface, BREAKABLE_SURFACE_DEFINITION_TAG, 0, sizeof(s_breakable_surface_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_real, "maximum vitality" },
	{ _field_tag_reference, "effect", &global_effect_reference },
	{ _field_tag_reference, "sound", &global_sound_reference },
	{ _field_block, "particle effects", &breakable_surface_particle_effect_block },
	FIELD_TERMINATOR
};

/* ---------- material physics */

TAG_GROUP(material_physics, MATERIAL_PHYSICS_DEFINITION_TAG, 0, sizeof(s_material_physics_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	FIELD_EXPLANATION("vehicle terrain parameters", "the following fields modify the way a vehicle drives over terrain of this material type."),
	{ _field_real, "ground friction scale#fraction of original velocity parallel to the ground after one tick" },
	{ _field_real, "ground friction normal k1 scale#cosine of angle at which friction falls off" },
	{ _field_real, "ground friction normal k0 scale#cosine of angle at which friction is zero" },
	{ _field_real, "ground depth scale#depth a point mass rests in the ground" },
	{ _field_real, "ground damp fraction scale#fraction of original velocity perpendicular to the ground after one tick" },
	FIELD_TERMINATOR
};

/* ---------- materials */

static TAG_REFERENCE_DEFINITION(material_old_material_physics_reference, MATERIAL_PHYSICS_DEFINITION_TAG);
static TAG_REFERENCE_DEFINITION(material_breakable_surface_reference, BREAKABLE_SURFACE_DEFINITION_TAG);

/* the first version had no physics properties */
static tag_field material_physics_properties_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field material_physics_properties_fields[] =
{
	FIELD_PAD(sizeof(unsigned long)),
	{ _field_real, "friction" },
	{ _field_real_fraction, "restitution" },
	{ _field_real, "density:kg/m^3" },
	FIELD_TERMINATOR
};

static tag_field_set material_physics_properties_field_sets[] =
{
	TAG_FIELD_SET(material_physics_properties_fields_v1, 1, NULL, 0),
	TAG_FIELD_SET(material_physics_properties_fields, 2, NULL, sizeof(s_material_physics_properties))
};

static TAG_BLOCK_WITH_FIELD_SETS(material_physics_properties_block, "material_physics_properties_struct", 1, material_physics_properties_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition material_physics_properties_struct = { "material_physics_properties_struct", 'mphp', "physics properties", &material_physics_properties_block };

GLOBAL_TAG_BLOCK(materials_block, k_maximum_material_types, sizeof(s_global_material_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_string_id, "parent name" },
	FIELD_PAD(sizeof(s_global_material_index)),
	{ _field_enum, "old material type", &global_material_type_enum },
	FIELD_PAD(sizeof(word)),
	{ _field_string_id, "general armor" },
	{ _field_string_id, "specific armor" },
	{ _field_struct, "physics properties", &material_physics_properties_struct },
	{ _field_tag_reference, "old material physics", &material_old_material_physics_reference },
	{ _field_tag_reference, "breakable surface", &material_breakable_surface_reference },
	{ _field_tag_reference, "sound sweetener (small)", &global_sound_reference },
	{ _field_tag_reference, "sound sweetener (medium)", &global_sound_reference },
	{ _field_tag_reference, "sound sweetener (large)", &global_sound_reference },
	FIELD_TERMINATOR
};
