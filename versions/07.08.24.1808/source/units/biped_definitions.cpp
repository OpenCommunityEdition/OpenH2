/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_models.h"
#include "objects/damage_effect_definitions.h"
#include "physics/character_physics_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/biped_definitions_v1.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "..\\units\\biped_definitions.cpp"

#ifdef TAG_BUILD

/* ---------- constants */

static real const k_default_biped_stun_duration = 1.7f;

enum
{
	k_biped_lock_on_flags_count = _biped_lock_on_plasma_always_bit + 1
};

/* ---------- types */

/* lock_on_flags and lock_on_distance of _biped_definition */
struct s_biped_lock_on_data
{
	unsigned long flags;
	real lock_on_distance;
};

/* ---------- prototypes */

static wchar_t *format_biped_contact_point(long tag_index, tag_block *block, long contact_point_index, wchar_t *string, long string_size);
static bool biped_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

TAG_BLOCK(contact_point_block, k_contact_point_count, sizeof(struct biped_contact_point), NULL, format_biped_contact_point, NULL)
{
	FIELD_USELESS_PAD(32),
	{ _field_old_string_id, "marker name^" },
	FIELD_TERMINATOR
};

TAG_FLAGS(biped_flags, k_biped_definition_flags_count)
{
	"turns without animating",
	"passes through other bipeds",
	"immune to falling damage",
	"rotate while airborne",
	"uses limp body physics",
	"unused",
	"random speed increase",
	"unused",
	"spawn death children on destroy",
	"stunned by emp damage",
	"dead physics when stunned",
	"always ragdoll when dead"
};

TAG_FLAGS(biped_lock_on_data_flags, k_biped_lock_on_flags_count)
{
	"locked by human targeting",
	"locked by plasma targeting",
	"always locked by plasma targeting"
};

static tag_field biped_lock_on_data_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field biped_lock_on_data_fields_v2[] =
{
	FIELD_EXPLANATION("lock-on fields", ""),
	{ _field_long_flags, "flags", &biped_lock_on_data_flags },
	{ _field_real, "lock on distance" },
	FIELD_TERMINATOR
};

static tag_field_set biped_lock_on_data_struct_block_field_sets[] =
{
	TAG_FIELD_SET(biped_lock_on_data_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(biped_lock_on_data_fields_v2, 0, NULL, sizeof(s_biped_lock_on_data))
};

static TAG_BLOCK_WITH_FIELD_SETS(biped_lock_on_data_struct_block, "biped_lock_on_data_struct", 1, biped_lock_on_data_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition biped_lock_on_data_struct = { "biped_lock_on_data_struct", 'blod', "", &biped_lock_on_data_struct_block };

static TAG_REFERENCE_DEFINITION(biped_character_reference, CHARACTER_DEFINITION_TAG);

static tag_field biped_definition_tags_v2[] =
{
	FIELD_EXPLANATION("$$$ BIPED $$$", ""),
	{ _field_angle, "moving turning speed:degrees per second" },
	{ _field_long_flags, "flags", &biped_flags },
	{ _field_angle, "stationary turning threshold" },
	FIELD_USELESS_PAD(16),
	FIELD_USELESS_PAD(32),
	FIELD_EXPLANATION("jumping and landing", ""),
	{ _field_real, "jump velocity:world units per second" },
	FIELD_USELESS_PAD(28),
	{ _field_real, "maximum soft landing time:seconds#the longest amount of time the biped can take to recover from a soft landing" },
	{ _field_real, "maximum hard landing time:seconds#the longest amount of time the biped can take to recover from a hard landing" },
	{ _field_real, "minimum soft landing velocity:world units per second#below this velocity the biped does not react when landing" },
	{ _field_real, "minimum hard landing velocity:world units per second#below this velocity the biped will not do a soft landing when returning to the ground" },
	{ _field_real, "maximum hard landing velocity:world units per second#the velocity corresponding to the maximum landing time" },
	{ _field_real, "death hard landing velocity:world units per second#the maximum velocity with which a character can strike the ground and live" },
	FIELD_USELESS_PAD(16),
	{ _field_real, "stun duration#0 is the default.  Bipeds are stuned when damaged by vehicle collisions, also some are when they take emp damage" },
	FIELD_EXPLANATION("camera, collision, and autoaim", ""),
	{ _field_real, "standing camera height:world units" },
	{ _field_real, "crouching camera height:world units" },
	{ _field_real, "crouch transition time:seconds" },
	{ _field_angle, "camera interpolation start:degrees#looking-downward angle that starts camera interpolation to fp position" },
	{ _field_angle, "camera interpolation end:degrees#looking-downward angle at which camera interpolation to fp position is complete" },
	{ _field_real, "camera forward movement scale#amount of fp camera movement forward and back (1.0 is full)" },
	{ _field_real, "camera side movement scale#amount of fp camera movement side-to-side (1.0 is full)" },
	{ _field_real, "camera vertical movement scale#amount of fp camera movement vertically (1.0 is full)" },
	{ _field_real, "camera exclusion distance:world units#fp camera must always be at least this far out from root node" },
	{ _field_real, "autoaim width:world units" },
	{ _field_struct, "lock-on data", &biped_lock_on_data_struct },
	FIELD_PAD(16),
	FIELD_USELESS_PAD(12),
	{ _field_real, "head shot acc scale#when the biped ragdolls from a head shot it acceleartes based on this value.  0 defaults to the standard acceleration scale" },
	{ _field_tag_reference, "area damage effect", &global_effect_reference },
	{ _field_struct, "physics", &character_physics_struct },
	{ _field_block, "contact points#these are the points where the biped touches the ground", &contact_point_block },
	{ _field_tag_reference, "reanimation character#when the flood reanimate this guy, he turns into a ...", &biped_character_reference },
	{ _field_tag_reference, "death spawn character#when I die, out of the ashes of my death crawls a ...", &biped_character_reference },
	{ _field_short_integer, "death spawn count" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set biped_block_field_sets[] =
{
	TAG_FIELD_SET_FULL(biped_definition_tags_v1, 0, convert_biped_definition_v1, NONE, sizeof(struct _biped_definition_v1), 0, 0),
	TAG_FIELD_SET_FULL(biped_definition_tags_v2, 1, NULL, NONE, sizeof(struct _biped_definition), 0, 0)
};

static TAG_BLOCK_WITH_FIELD_SETS(biped_block, "biped", 1, biped_block_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(biped, BIPED_DEFINITION_TAG, 3, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), UNIT_DEFINITION_TAG, biped_postprocess, biped_block);

GLOBAL_TAG_ENUM(biped_export_functions, 2)
{
	"flying_speed",
	"flight"
};

/* ---------- private code */

static wchar_t *format_biped_contact_point(long tag_index, tag_block *block, long contact_point_index, wchar_t *string, long string_size)
{
	biped_contact_point *contact_point = TAG_BLOCK_GET_ELEMENT(block, contact_point_index, biped_contact_point);
	long name = 1478;                                /* the identifiers of the texts "<invalid>", "left foot", "right foot", "both feet" */

	switch (contact_point_index)
	{
	case _contact_point_left_foot:
		name = 4711;
		break;

	case _contact_point_right_foot:
		name = 4712;
		break;

	case _contact_point_both_feet:
		name = 4713;
		break;
	}

	csnzprintf(string, string_size, L"%s (%s)", c_string_resource(name), c_string_converter(((c_old_string_id const *)&contact_point->marker_name)->get_string()).get_wide());

	return string;
}

static bool biped_postprocess(long tag_index, bool for_editing)
{
	biped_definition *biped_definition = biped_definition_get(tag_index);
	match_assert(THIS_FILE, 284, biped_definition);

	character_physics_definition_postprocess(tag_index, &biped_definition->biped.physics, for_editing);

	if (!for_editing)
	{
		if (biped_definition->biped.crouch_transition_time > 0.0f)
		{
			biped_definition->biped.runtime_crouch_transition_velocity = 1.0f / biped_definition->biped.crouch_transition_time;
		}
		else
		{
			biped_definition->biped.runtime_crouch_transition_velocity = 1000.0f;
		}

		biped_definition->biped.runtime_cosine_stationary_turning_threshold = cosine(biped_definition->biped.stationary_turning_threshold);
		biped_definition->biped.stun_duration = biped_definition->biped.stun_duration > 0.001f ? biped_definition->biped.stun_duration : k_default_biped_stun_duration;

		if (biped_definition->biped.head_shot_death_acceleration_scale <= 0.0f)
		{
			biped_definition->biped.head_shot_death_acceleration_scale = biped_definition->object.acceleration_scale;
		}

		{
			char const *k_pelvis_names[] = { "bip01 pelvis", "b_pelvis", "pelvis", NULL };
			char const *k_head_names[] = { "bip01 head", "b_head", "head", "headextend", NULL };
			char const *k_physics_control_node_names[] = { "physics_control", NULL };

			biped_definition->biped.runtime_pelvis_node_index = (short)model_find_node_from_list(biped_definition->object.model.index, k_pelvis_names);
			biped_definition->biped.runtime_head_node_index = (short)model_find_node_from_list(biped_definition->object.model.index, k_head_names);
			biped_definition->biped.runtime_physics_control_node_index = (short)model_find_node_from_list(biped_definition->object.model.index, k_physics_control_node_names);
		}

		if (biped_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = model_definition_get(biped_definition->object.model.index);

			if (model_definition->render_model.index != NONE)
			{
				if (render_model_find_marker_group_by_name(model_definition->render_model.index, _string_id_head) == NONE)
				{
					error(_error_category_objects, _error_silent, "### the biped '%s' has no 'head' marker", tag_get_name(tag_index));
				}

				if (render_model_find_marker_group_by_name(model_definition->render_model.index, _string_id_body) == NONE)
				{
					error(_error_category_objects, _error_silent, "### the biped '%s' has no 'body' marker", tag_get_name(tag_index));
				}
			}
		}
		else
		{
			error(_error_category_objects, _error_silent, "### ERROR biped '%s' has no model", tag_get_name(tag_index));
		}
	}

	return true;
}

#endif // TAG_BUILD

/* ---------- public code */

void biped_definitions_fixup(long biped_definition_index)
{
	biped_definition *biped_definition = biped_definition_get(biped_definition_index);
	match_assert(THIS_FILE, 459, biped_definition);

	character_physics_definition_fixup(&biped_definition->biped.physics);
}
