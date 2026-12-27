/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "effects/effect_definitions.h"
#include "effects/particle_system_definitions.h"
#include "game/materials.h"
#include "physics/breakable_surfaces.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\game\\materials_definitions.cpp"

#define MATERIAL_PHYSICS_DEFINITION_TAG 'mpdt'

enum
{
	k_maximum_material_types = 256
};

/* ---------- types */

/* What a material changes in the physics of a vehicle that is on it: a scale of 0 changes nothing. */
struct s_material_physics_definition
{
	real ground_friction_scale;
	real ground_friction_normal_k1_scale;
	real ground_friction_normal_k0_scale;
	real ground_depth_scale;
	real ground_damp_fraction_scale;
};

/* ---------- prototypes */

static bool material_postprocess(long tag_index, void *element, bool for_editing);

/* ---------- globals */

extern enum_definition global_material_type_enum;

extern tag_reference_definition any_tag_reference;
extern tag_reference_definition global_material_effects_reference;

static TAG_REFERENCE_DEFINITION(material_old_material_physics_reference, MATERIAL_PHYSICS_DEFINITION_TAG);
static TAG_REFERENCE_DEFINITION(material_breakable_surface_reference, BREAKABLE_SURFACE_DEFINITION_TAG);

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

static tag_field_set material_physics_properties_struct_block_field_sets[] =
{
	TAG_FIELD_SET(material_physics_properties_fields_v1, 1, NULL, 0),
	TAG_FIELD_SET(material_physics_properties_fields, 2, NULL, sizeof(s_material_physics_properties))
};

static TAG_BLOCK_WITH_FIELD_SETS(material_physics_properties_struct_block, "material_physics_properties_struct", 1, material_physics_properties_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition material_physics_properties_struct = { "material_physics_properties_struct", 'mphp', "physics properties", &material_physics_properties_struct_block };

TAG_FLAGS(sweetener_inheritance_flags, k_number_of_sweetener_inheritance_bits)
{
	"sound_small",
	"sound_medium",
	"sound_large",
	"sound_rolling",
	"sound_grinding",
	"sound_melee",
	"",
	"effect_small",
	"effect_medium",
	"effect_large",
	"effect_rolling",
	"effect_grinding",
	"effect_melee",
	""
};

TAG_STRUCT_HEADERLESS(static, materials_sweeteners_struct, 'msst', "sweet, sweetening, sweeteners!", 0x30, sizeof(s_global_material_sweeteners_definition))
{
	{ _field_tag_reference, "sound sweetener (small)", &global_sound_reference },
	{ _field_tag_reference, "sound sweetener (medium)", &global_sound_reference },
	{ _field_tag_reference, "sound sweetener (large)", &global_sound_reference },
	{ _field_tag_reference, "sound sweetener rolling", &global_looping_sound_reference },
	{ _field_tag_reference, "sound sweetener grinding", &global_looping_sound_reference },
	{ _field_tag_reference, "sound sweetener (melee)", &global_sound_reference },
	{ _field_tag_reference, "", &any_tag_reference },
	{ _field_tag_reference, "effect sweetener (small)", &global_effect_reference },
	{ _field_tag_reference, "effect sweetener (medium)", &global_effect_reference },
	{ _field_tag_reference, "effect sweetener (large)", &global_effect_reference },
	{ _field_tag_reference, "effect sweetener rolling", &global_effect_reference },
	{ _field_tag_reference, "effect sweetener grinding", &global_effect_reference },
	{ _field_tag_reference, "effect sweetener (melee)", &global_effect_reference },
	{ _field_tag_reference, "", &any_tag_reference },
	FIELD_EXPLANATION("sweetener inheritance flags", "when a sweetener inheritance flag is set the sound\\effect is not inherited from the parent material.  If you leave the sweetener blank and set the flag than no effect\\sound will play"),
	{ _field_long_flags, "sweetener inheritance flags", &sweetener_inheritance_flags },
	FIELD_TERMINATOR
};

TAG_FLAGS(global_material_flags, k_number_of_global_material_bits)
{
	"flammable",
	"biomass"
};

GLOBAL_TAG_BLOCK(materials_block, k_maximum_material_types, sizeof(s_global_material_definition), material_postprocess, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_string_id, "parent name" },
	FIELD_PAD(2),
	{ _field_word_flags, "flags", &global_material_flags },
	{ _field_enum, "old material type", &global_material_type_enum },
	FIELD_PAD(2),
	{ _field_string_id, "general armor" },
	{ _field_string_id, "specific armor" },
	{ _field_struct, "physics properties", &material_physics_properties_struct },
	{ _field_tag_reference, "old material physics", &material_old_material_physics_reference },
	{ _field_tag_reference, "breakable surface", &material_breakable_surface_reference },
	{ _field_struct, "sweeteners", &materials_sweeteners_struct },
	{ _field_tag_reference, "material effects", &global_material_effects_reference },
	FIELD_TERMINATOR
};

TAG_GROUP(breakable_surface, BREAKABLE_SURFACE_DEFINITION_TAG, 0, sizeof(s_breakable_surface_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_real, "maximum vitality" },
	{ _field_tag_reference, "effect", &global_effect_reference },
	{ _field_tag_reference, "sound", &global_sound_reference },
	{ _field_block, "particle effects", &particle_system_definition_block_new },
	{ _field_real, "particle density" },
	FIELD_TERMINATOR
};

/* ---------- private code */

static bool material_postprocess(long tag_index, void *element, bool for_editing)
{
	s_global_material_definition *material = (s_global_material_definition *)element;

	if (!for_editing)
	{
		long tags[] = { material->sweeteners.grinding_effect.index, material->sweeteners.rolling_effect.index };

		for (long index = 0; index < NUMBEROF(tags); index++)
		{
			if (tags[index] != NONE)
			{
				effect_definition *effect_definition = effect_definition_get(tags[index]);
				match_assert(THIS_FILE, 189, effect_definition);

				if (effect_definition->loop_start_index == NONE)
				{
					error(_error_category_effects, _error_silent, "WARNING: looping effect '%s' in tag '%s' material '%s' doesn't have its loop start event set",
						tag_get_name(tags[index]), tag_get_name(tag_index), string_id_get_string_const(material->material_name));
				}
			}
		}
	}

	return true;
}
