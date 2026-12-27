/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "cseries/cseries_errors.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/damage_effect_definitions.h"
#include "physics/character_physics_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\creatures\\creature_definitions.cpp"

#ifdef TAG_BUILD

/* ---------- prototypes */

extern enum_definition global_hud_blip_type_definition;

static bool creature_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

TAG_FLAGS(creature_flags, k_creature_definition_flags_count)
{
	"unused",
	"infection form",
	"immune to falling damage",
	"rotate while airborne",
	"zapped by shields",
	"attach upon impact",
	"not on motion sensor"
};

TAG_ENUM(creature_default_team_enum, 16)
{
	"default",
	"player",
	"human",
	"covenant",
	"flood",
	"sentinel",
	"heretic",
	"prophet",
	"unused8",
	"unused9",
	"unused10",
	"unused11",
	"unused12",
	"unused13",
	"unused14",
	"unused15"
};

TAG_GROUP(creature, CREATURE_DEFINITION_TAG, 1, sizeof(struct _creature_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), OBJECT_DEFINITION_TAG, creature_postprocess)
{
	FIELD_EXPLANATION("$$$ CREATURE $$$", ""),
	{ _field_long_flags, "flags", &creature_flags },
	{ _field_enum, "default team", &creature_default_team_enum },
	{ _field_enum, "motion sensor blip size", &global_hud_blip_type_definition },
	{ _field_angle, "turning velocity maximum:degrees per second" },
	{ _field_angle, "turning acceleration maximum:degrees per second squared" },
	{ _field_real_fraction, "casual turning modifier:[0,1]" },
	FIELD_USELESS_PAD(4),
	{ _field_real, "autoaim width:world units" },
	{ _field_struct, "physics", &character_physics_struct },
	FIELD_USELESS_PAD(64),
	{ _field_tag_reference, "impact damage", &global_damage_reference },
	{ _field_tag_reference, "impact shield damage#if not specified, uses 'impact damage'", &global_damage_reference },
	FIELD_USELESS_PAD(32),
	FIELD_EXPLANATION("death and destruction", ""),
	{ _field_real_bounds, "destroy after death time:seconds#if non-zero, the creature will destroy itself upon death after this much time" },
	FIELD_TERMINATOR
};

/* ---------- private code */

static bool creature_postprocess(long tag_index, bool for_editing)
{
	creature_definition *creature_definition = creature_definition_get(tag_index);

	if (!for_editing)
	{
		match_assert(THIS_FILE, 102, creature_definition);

		if (creature_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = model_definition_get(creature_definition->object.model.index);

			if (model_definition->render_model.index != NONE)
			{
				if (render_model_find_marker_group_by_name(model_definition->render_model.index, _string_id_head) == NONE)
				{
					error(_error_category_objects, _error_silent, "### the creature '%s' has no 'head' marker", tag_get_name(tag_index));
				}

				if (render_model_find_marker_group_by_name(model_definition->render_model.index, _string_id_body) == NONE)
				{
					error(_error_category_objects, _error_silent, "### the creature '%s' has no 'body' marker", tag_get_name(tag_index));
				}
			}
		}
		else
		{
			error(_error_category_objects, _error_silent, "### ERROR creature '%s' has no model", tag_get_name(tag_index));
		}
	}

	character_physics_definition_postprocess(tag_index, &creature_definition->creature.physics, for_editing);

	return true;
}

#endif // TAG_BUILD

/* ---------- public code */

void creature_definitions_fixup(long creature_definition_index)
{
	creature_definition *creature_definition = creature_definition_get(creature_definition_index);

	match_assert(THIS_FILE, 139, creature_definition);

	character_physics_definition_fixup(&creature_definition->creature.physics);
}
