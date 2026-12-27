/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_orders.h"
#include "ai/cl_engine.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "cache/cache_files.h"
#include "memory/data.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

short global_style_status_mapping[k_style_combat_status_count] =
{
	_actor_combat_status_idle,
	_actor_combat_status_alert,
	_actor_combat_status_active
};

char const *global_attitude_names[k_style_attitude_count] =
{
	"Normal",
	"Timid",
	"Aggressive"
};

#ifdef TAG_BUILD

/* ---------- prototypes */

static bool style_postprocess(long tag_index, bool for_editing);

/* ---------- tag definitions */

TAG_BLOCK(behavior_names_block, LONG_BITS*5, sizeof(style_behavior_name), NULL, NULL, NULL)
{
	{ _field_string, "behavior name*^" },
	FIELD_TERMINATOR
};

static flags_definition style_behaviors1_flags = { LONG_BITS, behavior_names };
static flags_definition style_behaviors2_flags = { NUMBER_OF_BEHAVIORS - LONG_BITS, &behavior_names[LONG_BITS] };

TAG_FLAGS(style_unused_behaviors_flags, LONG_BITS)
{
	"", "", "", "", "", "", "", "",
	"", "", "", "", "", "", "", "",
	"", "", "", "", "", "", "", "",
	"", "", "", "", "", "", "", ""
};

TAG_FLAGS(style_control_flags, k_style_control_flags_count)
{
	"New behaviors default to ON"
};

TAG_ENUM(style_status_decay_option_enum, k_style_combat_status_count)
{
	"Latch at Idle",
	"Latch at Alert",
	"Latch at Combat"
};

TAG_ENUM(style_attitude_enum, k_style_attitude_count)
{
	"Normal",
	"Aggressive",
	"Timid"
};

TAG_GROUP(style, STYLE_DEFINITION_TAG, 1, sizeof(style_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, style_postprocess)
{
	{ _field_string, "name^" },
	FIELD_EXPLANATION("Combat status decay options", "Controls how combat status is allowed to be automatically reduced in the absence of combat stimuli. 'Latch at X' means that once the level of x is attained (and/or surpassed) the combat status never falls below it"),
	{ _field_enum, "Combat status decay options", &style_status_decay_option_enum },
	FIELD_PAD(2),
	FIELD_EXPLANATION("Atittude", "Indicates general stance for style. This matches the property blocks in the character definition (e.g. defense properties)"),
	{ _field_enum, "Attitude", &style_attitude_enum },
	FIELD_PAD(2),
	FIELD_PAD(36),
	FIELD_EXPLANATION("Style Behavior Control", "Check the appropriate box to turn on/off the given behavior"),
	{ _field_long_flags, "Style control", &style_control_flags },
	{ _field_long_flags, "Behaviors1", &style_behaviors1_flags },
	{ _field_long_flags, "Behaviors2", &style_behaviors2_flags },
	{ _field_long_flags, "Behaviors3", &style_unused_behaviors_flags },
	{ _field_long_flags, "Behaviors4", &style_unused_behaviors_flags },
	{ _field_long_flags, "Behaviors5", &style_unused_behaviors_flags },
	FIELD_PAD(84),
	{ _field_block, "Behavior list", &behavior_names_block },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(style_palette_reference, STYLE_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(style_palette_block, MAXIMUM_STYLES_PER_PALETTE, sizeof(tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference^", &style_palette_reference },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- code */

#ifdef TAG_BUILD

/* Matches the flags to the present list of behaviors by name. */
static bool style_postprocess(long tag_index, bool for_editing)
{
	style_definition *style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, tag_index);
	unsigned long known_behaviors[BIT_VECTOR_SIZE_IN_LONGS(k_behavior_names_count)];

	csmemset(known_behaviors, 0, sizeof(known_behaviors));

	if (style->behavior_list.count > 0)
	{
		unsigned long behavior_flags[BIT_VECTOR_SIZE_IN_LONGS(k_behavior_names_count)];

		csmemset(behavior_flags, 0, sizeof(behavior_flags));

		for (short list_index = 0; list_index < style->behavior_list.count; list_index++)
		{
			style_behavior_name *behavior_name = TAG_BLOCK_GET_ELEMENT(&style->behavior_list, list_index, style_behavior_name);

			for (short name_index = 0; name_index < NUMBER_OF_BEHAVIORS; name_index++)
			{
				if (csstricmp(behavior_name->name, behavior_names[name_index]) == 0)
				{
					if (BIT_VECTOR_TEST_FLAG(style->behavior_flags, list_index))
					{
						BIT_VECTOR_SET_FLAG(behavior_flags, name_index, true);
					}

					BIT_VECTOR_SET_FLAG(known_behaviors, name_index, true);
					break;
				}
			}
		}

		if (TEST_FLAG(style->flags, _style_new_behaviors_default_on_bit))
		{
			for (short behavior_index = 0; behavior_index < NUMBER_OF_BEHAVIORS; behavior_index++)
			{
				if (!BIT_VECTOR_TEST_FLAG(known_behaviors, behavior_index))
				{
					BIT_VECTOR_SET_FLAG(behavior_flags, behavior_index, true);
				}
			}
		}

		csmemcpy(style->behavior_flags, behavior_flags, sizeof(behavior_flags));
	}
	else
	{
		csmemset(known_behaviors, NONE, sizeof(known_behaviors));
	}

	tag_block_resize(&style->behavior_list, NUMBER_OF_BEHAVIORS);

	for (short behavior_index = 0; behavior_index < NUMBER_OF_BEHAVIORS; behavior_index++)
	{
		style_behavior_name *behavior_name = TAG_BLOCK_GET_ELEMENT(&style->behavior_list, behavior_index, style_behavior_name);

		strncpy(behavior_name->name, behavior_names[behavior_index], sizeof(behavior_name->name));
	}

	return true;
}

#endif // TAG_BUILD

style_definition *orders_get_style(orders_definition const *orders)
{
	style_definition *result = NULL;

	if (orders->style >= 0 && orders->style < global_scenario_get()->ai_style_palette.count)
	{
		tag_reference *style_ref = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_style_palette, orders->style, tag_reference);

		if (style_ref->index != NONE)
		{
			result = (style_definition *)tag_get(STYLE_DEFINITION_TAG, style_ref->index);
		}
	}

	return result;
}

style_definition *actor_get_style(long actor_index)
{
	style_definition *result = NULL;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	if (actor->commands.first_command_script_index != NONE)
	{
		command_script_datum *command_script = DATUM_GET(command_script_data, actor->commands.first_command_script_index, command_script_datum);

		if (command_script->style_index_valid)
		{
			result = (style_definition *)tag_get(STYLE_DEFINITION_TAG, command_script->style_index);
		}
	}

	if (result == NULL && actor->meta.squad_index != NONE)
	{
		squad_datum *squad = DATUM_GET(squad_data, actor->meta.squad_index, squad_datum);
		orders_definition *orders = squad_get_orders(squad);

		if (orders != NULL)
		{
			result = orders_get_style(orders);
		}
	}

	return result;
}

long style_get_by_name(char *style_name)
{
	scenario *scenario = global_scenario_get();
	long result = NONE;

	for (short palette_index = 0; palette_index < scenario->ai_style_palette.count; palette_index++)
	{
		tag_reference *entry = TAG_BLOCK_GET_ELEMENT(&scenario->ai_style_palette, palette_index, tag_reference);
		style_definition *style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, entry->index);

		if (csstricmp(style->name, style_name) == 0)
		{
			result = entry->index;
			break;
		}
	}

	return result;
}
