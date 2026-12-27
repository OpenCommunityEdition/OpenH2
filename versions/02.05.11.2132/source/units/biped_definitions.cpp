/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "effects/material_effect_definitions.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_models.h"
#include "objects/damage_effect_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include <stdio.h>

/* ---------- prototypes */

static char *format_biped_contact_point(long tag_index, tag_block *block, long contact_point_index, char *string);
static bool biped_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

TAG_BLOCK(contact_point_block, NUMBER_OF_CONTACT_POINTS, sizeof(biped_contact_point), NULL, format_biped_contact_point, NULL)
{
	FIELD_PAD(32),
	{ _field_old_string_id, "marker name^" },
	FIELD_TERMINATOR
};

TAG_FLAGS(biped_flags, NUMBER_OF_BIPED_DEFINITION_FLAGS)
{
	"turns without animating",
	"uses player physics",
	"flying",
	"physics pill centered at origin",
	"spherical",
	"passes through other bipeds",
	"can climb any surface",
	"immune to falling damage",
	"rotate while airborne",
	"uses limp body physics",
	"has no dying airborne",
	"random speed increase",
	"unit uses old (NTSC) player physics"
};

TAG_ENUM(biped_function_mode_enum, NUMBER_OF_BIPED_FUNCTION_MODES)
{
	"none",
	"flying velocity"
};

TAG_GROUP(biped, BIPED_DEFINITION_TAG, BIPED_DEFINITION_VERSION, sizeof(_biped_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), UNIT_DEFINITION_TAG, biped_postprocess)
{
	FIELD_EXPLANATION("$$$ BIPED $$$", ""),
	{ _field_angle, "moving turning speed:degrees per second" },
	{ _field_long_flags, "flags", &biped_flags },
	{ _field_angle, "stationary turning threshold" },
	FIELD_PAD(16),
	{ _field_enum, "A in", &biped_function_mode_enum },
	{ _field_enum, "B in", &biped_function_mode_enum },
	{ _field_enum, "C in", &biped_function_mode_enum },
	{ _field_enum, "D in", &biped_function_mode_enum },
	{ _field_tag_reference, "DON'T USE", &global_damage_reference },
	FIELD_EXPLANATION("flying", ""),
	{ _field_angle, "bank angle:degrees#angle at which we bank left/right when sidestepping or turning while moving forwards" },
	{ _field_real, "bank apply time:seconds#time it takes us to apply a bank" },
	{ _field_real, "bank decay time:seconds#time it takes us to recover from a bank" },
	{ _field_real, "pitch ratio#amount that we pitch up/down when moving up or down" },
	{ _field_real, "max velocity:world units per second#max velocity when not crouching" },
	{ _field_real, "max sidestep velocity:world units per second#max sideways or up/down velocity when not crouching" },
	{ _field_real, "acceleration:world units per second squared" },
	{ _field_real, "deceleration:world units per second squared" },
	{ _field_angle, "angular velocity maximum:degrees per second#turn rate" },
	{ _field_angle, "angular acceleration maximum:degrees per second squared#turn acceleration rate" },
	{ _field_real, "crouch velocity modifier:[0,1]#how much slower we fly if crouching (zero = same speed)" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("movement", ""),
	{ _field_angle, "maximum slope angle:degrees" },
	{ _field_angle, "downhill falloff angle:degrees" },
	{ _field_angle, "downhill cutoff angle:degrees" },
	{ _field_real, "downhill velocity scale" },
	{ _field_angle, "uphill falloff angle:degrees" },
	{ _field_angle, "uphill cutoff angle:degrees" },
	{ _field_real, "uphill velocity scale" },
	FIELD_PAD(24),
	{ _field_tag_reference, "footsteps", &global_material_effects_reference },
	FIELD_PAD(24),
	FIELD_EXPLANATION("jumping and landing", ""),
	{ _field_real, "jump velocity:world units per second" },
	FIELD_PAD(28),
	{ _field_real, "maximum soft landing time:seconds#the longest amount of time the biped can take to recover from a soft landing" },
	{ _field_real, "maximum hard landing time:seconds#the longest amount of time the biped can take to recover from a hard landing" },
	{ _field_real, "minimum soft landing velocity:world units per second#below this velocity the biped does not react when landing" },
	{ _field_real, "minimum hard landing velocity:world units per second#below this velocity the biped will not do a soft landing when returning to the ground" },
	{ _field_real, "maximum hard landing velocity:world units per second#the velocity corresponding to the maximum landing time" },
	{ _field_real, "death hard landing velocity:world units per second#the maximum velocity with which a character can strike the ground and live" },
	FIELD_PAD(20),
	FIELD_EXPLANATION("camera, collision, and autoaim", ""),
	{ _field_real, "standing camera height:world units" },
	{ _field_real, "crouching camera height:world units" },
	{ _field_real, "crouch transition time:seconds" },
	FIELD_PAD(24),
	{ _field_real, "standing collision height:world units" },
	{ _field_real, "crouching collision height:world units" },
	{ _field_real, "collision radius:world units" },
	FIELD_PAD(40),
	{ _field_real, "autoaim width:world units" },
	FIELD_PAD(140),
	{ _field_block, "contact points#these are the points where the biped touches the ground", &contact_point_block },
	FIELD_TERMINATOR
};

/* ---------- private code */

static char *format_biped_contact_point(long tag_index, tag_block *block, long contact_point_index, char *string)
{
	biped_contact_point *contact_point = TAG_BLOCK_GET_ELEMENT(block, contact_point_index, biped_contact_point);
	char const *name = "<invalid>";

	switch (contact_point_index)
	{
	case _contact_point_left_foot:
		name = "left foot";
		break;

	case _contact_point_right_foot:
		name = "right foot";
		break;

	case _contact_point_both_feet:
		name = "both feet";
		break;
	}

	sprintf(string, "%s (%s)", name, contact_point->marker_name.get_string());

	return string;
}

static bool biped_postprocess(long tag_index, bool for_editing)
{
	biped_definition *biped_definition = biped_definition_get(tag_index);
	real crouch_transition_ticks = biped_definition->biped.crouch_transition_time * TICKS_PER_SECOND;

	biped_definition->biped.runtime_crouch_transition_velocity = crouch_transition_ticks != 0.0f ? 1.0f / crouch_transition_ticks : 1.0f;
	biped_definition->biped.runtime_cosine_stationary_turning_threshold = cosine(biped_definition->biped.stationary_turning_threshold);
	biped_definition->biped.runtime_minimum_normal_k = cosine(biped_definition->biped.maximum_slope_angle);
	biped_definition->biped.runtime_downhill_k0 = sine(-biped_definition->biped.downhill_falloff_angle);
	biped_definition->biped.runtime_downhill_k1 = sine(-biped_definition->biped.downhill_cutoff_angle);
	biped_definition->biped.runtime_uphill_k0 = sine(biped_definition->biped.uphill_falloff_angle);
	biped_definition->biped.runtime_uphill_k1 = sine(biped_definition->biped.uphill_cutoff_angle);

	{
		char const *k_pelvis_names[] = { "bip01 pelvis", "b_pelvis", "pelvis", NULL };
		char const *k_head_names[] = { "bip01 head", "b_head", "head", NULL };

		biped_definition->biped.runtime_pelvis_node_index = (short)model_find_node_from_list(biped_definition->object.model.index, k_pelvis_names);
		biped_definition->biped.runtime_head_node_index = (short)model_find_node_from_list(biped_definition->object.model.index, k_head_names);
	}

	if (!for_editing)
	{
		if (biped_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = model_definition_get(biped_definition->object.model.index);

			if (model_definition->render_model.index != NONE)
			{
				if (render_model_find_marker_group_by_string_id(model_definition->render_model.index, _string_id_head) == NONE)
				{
					error(_error_silent, "### the biped '%s' has no 'head' marker", tag_get_name(tag_index));
				}

				if (render_model_find_marker_group_by_string_id(model_definition->render_model.index, _string_id_body) == NONE)
				{
					error(_error_silent, "### the biped '%s' has no 'body' marker", tag_get_name(tag_index));
				}
			}
		}
		else
		{
			error(_error_silent, "### ERROR biped '%s' has no model", tag_get_name(tag_index));
		}
	}

	return true;
}
