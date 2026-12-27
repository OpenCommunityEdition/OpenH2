/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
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

/* ---------- constants */

#define THIS_FILE "..\\ai\\styles.cpp"

enum
{
	_style_new_behaviors_default_on_bit = 0,
	k_style_control_flags_count
};

enum
{
	MAXIMUM_STYLES_PER_PALETTE = 50
};

/* ---------- types */

struct style_palette_entry
{
	tag_reference reference;
};

struct style_behavior_name
{
	char name[32];
};

/* ---------- prototypes */

#ifdef TAG_BUILD
static bool style_postprocess(long tag_index, bool for_editing);
#endif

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

char const *global_subattitude_names[k_style_subattitude_count] =
{
	"Default",
	"Normal",
	"Timid",
	"Aggressive"
};

/* ---------- tag definitions */

#ifdef TAG_BUILD

extern tag_block_definition special_movement_block;

TAG_BLOCK(behavior_names_block, LONG_BITS*5, sizeof(struct style_behavior_name), NULL, NULL, NULL)
{
	{ _field_string, "behavior name*^" },
	FIELD_TERMINATOR
};

static flags_definition style_behaviors1_flags = { LONG_BITS, behavior_names };
static flags_definition style_behaviors2_flags = { LONG_BITS, &behavior_names[1 * LONG_BITS] };
static flags_definition style_behaviors3_flags = { LONG_BITS, &behavior_names[2 * LONG_BITS] };
static flags_definition style_behaviors4_flags = { LONG_BITS, &behavior_names[3 * LONG_BITS] };
static flags_definition style_behaviors5_flags = { LONG_BITS, &behavior_names[4 * LONG_BITS] };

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

GLOBAL_TAG_ENUM(style_attitude_enum, k_style_attitude_count)
{
	"Normal",
	"Timid",
	"Aggressive"
};

TAG_ENUM(style_subattitude_enum, k_style_subattitude_count)
{
	"Default",
	"Normal",
	"Timid",
	"Aggressive"
};

TAG_GROUP(style, STYLE_DEFINITION_TAG, 1, sizeof(struct style_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, style_postprocess)
{
	{ _field_string, "name^" },
	FIELD_EXPLANATION("Combat status decay options", "Controls how combat status is allowed to be automatically reduced in the absence of combat stimuli. 'Latch at X' means that once the level of x is attained (and/or surpassed) the combat status never falls below it"),
	{ _field_enum, "Combat status decay options", &style_status_decay_option_enum },
	FIELD_PAD(2),
	FIELD_EXPLANATION("Atittude", "Indicates general stance for style. This matches the property blocks in the character definition (e.g. defense properties)"),
	{ _field_enum, "Attitude", &style_attitude_enum },
	FIELD_PAD(2),
	{ _field_char_enum, "engage attitude", &style_subattitude_enum },
	{ _field_char_enum, "evasion attitude", &style_subattitude_enum },
	{ _field_char_enum, "cover attitude", &style_subattitude_enum },
	{ _field_char_enum, "search attitude", &style_subattitude_enum },
	{ _field_char_enum, "presearch attitude", &style_subattitude_enum },
	{ _field_char_enum, "retreat attitude", &style_subattitude_enum },
	{ _field_char_enum, "charge attitude", &style_subattitude_enum },
	{ _field_char_enum, "ready attitude", &style_subattitude_enum },
	{ _field_char_enum, "idle attitude", &style_subattitude_enum },
	{ _field_char_enum, "weapon attitude", &style_subattitude_enum },
	{ _field_char_enum, "swarm attitude", &style_subattitude_enum },
	FIELD_PAD(1),
	FIELD_USELESS_PAD(24),
	FIELD_EXPLANATION("Style Behavior Control", "Check the appropriate box to turn on/off the given behavior"),
	{ _field_long_flags, "Style control", &style_control_flags },
	{ _field_long_flags, "Behaviors1", &style_behaviors1_flags },
	{ _field_long_flags, "Behaviors2", &style_behaviors2_flags },
	{ _field_long_flags, "Behaviors3", &style_behaviors3_flags },
	{ _field_long_flags, "Behaviors4", &style_behaviors4_flags },
	{ _field_long_flags, "Behaviors5", &style_behaviors5_flags },
	FIELD_USELESS_PAD(12),
	{ _field_block, "Special movement", &special_movement_block },
	FIELD_USELESS_PAD(60),
	{ _field_block, "Behavior list", &behavior_names_block },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(style_palette_reference, STYLE_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(style_palette_block, 50, sizeof(struct style_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference^", &style_palette_reference },
	FIELD_TERMINATOR
};

#endif

/* ---------- public code */

style_definition *orders_get_style(
	orders_definition const *orders)
{
	style_definition *result = NULL;

	if (orders->style >= 0 && orders->style < global_scenario_get()->ai_style_palette.count)
	{
		style_palette_entry *style_ref = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_style_palette, orders->style, style_palette_entry);

		if (style_ref->reference.index != NONE)
		{
			result = (style_definition *)tag_get(STYLE_DEFINITION_TAG, style_ref->reference.index);
		}
	}

	return result;
}

style_definition *actor_get_style(
	long actor_index)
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
		squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_datum);
		orders_definition *orders = squad_get_orders(squad);

		if (orders != NULL)
		{
			result = orders_get_style(orders);
		}
	}

	return result;
}

long style_get_by_name(
	char *style_name)
{
	struct scenario *scenario = global_scenario_get();
	long result = NONE;

	for (short palette_index = 0; palette_index < scenario->ai_style_palette.count; palette_index++)
	{
		style_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&scenario->ai_style_palette, palette_index, style_palette_entry);
		style_definition *style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, entry->reference.index);

		match_assert(THIS_FILE, 363, style->name && style_name);
		if (csstricmp(style->name, style_name) == 0)
		{
			result = entry->reference.index;
			break;
		}
	}

	return result;
}

short actor_get_attitude(
	long actor_index)
{
	short result = _style_attitude_normal;
	style_definition *style = actor_get_style(actor_index);

	if (style != NULL)
	{
		result = style->attitude;
	}

	return result;
}

short style_get_engage_attitude(
	style_definition *style)
{
	if (style->engage_attitude <= 0)
	{
		return style->attitude;
	}
	return style->engage_attitude - 1;
}

short style_get_evasion_attitude(
	style_definition *style)
{
	if (style->evasion_attitude <= 0)
	{
		return style->attitude;
	}
	return style->evasion_attitude - 1;
}

short style_get_cover_attitude(
	style_definition *style)
{
	if (style->cover_attitude <= 0)
	{
		return style->attitude;
	}
	return style->cover_attitude - 1;
}

short style_get_search_attitude(
	style_definition *style)
{
	if (style->search_attitude <= 0)
	{
		return style->attitude;
	}
	return style->search_attitude - 1;
}

short style_get_presearch_attitude(
	style_definition *style)
{
	if (style->presearch_attitude <= 0)
	{
		return style->attitude;
	}
	return style->presearch_attitude - 1;
}

short style_get_retreat_attitude(
	style_definition *style)
{
	if (style->retreat_attitude <= 0)
	{
		return style->attitude;
	}
	return style->retreat_attitude - 1;
}

short style_get_charge_attitude(
	style_definition *style)
{
	if (style->charge_attitude <= 0)
	{
		return style->attitude;
	}
	return style->charge_attitude - 1;
}

short style_get_ready_attitude(
	style_definition *style)
{
	if (style->ready_attitude <= 0)
	{
		return style->attitude;
	}
	return style->ready_attitude - 1;
}

short style_get_idle_attitude(
	style_definition *style)
{
	if (style->idle_attitude <= 0)
	{
		return style->attitude;
	}
	return style->idle_attitude - 1;
}

short style_get_weapon_attitude(
	style_definition *style)
{
	if (style->weapon_attitude <= 0)
	{
		return style->attitude;
	}
	return style->weapon_attitude - 1;
}

/* ---------- private code */

#ifdef TAG_BUILD

/* Matches the flags to the present list of behaviors by name. */
static bool style_postprocess(
	long tag_index,
	bool for_editing)
{
	style_definition *style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, tag_index);
	c_static_flags<k_behavior_names_count> known_behaviors;

	known_behaviors.clear();

	if (style->behavior_names.count > 0)
	{
		c_static_flags<k_behavior_names_count> behavior_flags;

		behavior_flags.clear();

		for (short list_index = 0; list_index < style->behavior_names.count; list_index++)
		{
			style_behavior_name *behavior_name = TAG_BLOCK_GET_ELEMENT(&style->behavior_names, list_index, style_behavior_name);

			for (short name_index = 0; name_index < NUMBER_OF_BEHAVIORS; name_index++)
			{
				if (csstricmp(behavior_name->name, behavior_names[name_index]) == 0)
				{
					if (style->behavior_flags.test(list_index))
					{
						behavior_flags.set(name_index, true);
					}

					known_behaviors.set(name_index, true);
					break;
				}
			}
		}

		if (TEST_FLAG(style->control_flags, _style_new_behaviors_default_on_bit))
		{
			for (short behavior_index = 0; behavior_index < NUMBER_OF_BEHAVIORS; behavior_index++)
			{
				if (!known_behaviors.test(behavior_index))
				{
					behavior_flags.set(behavior_index, true);
				}
			}
		}

		style->behavior_flags = behavior_flags;
	}
	else
	{
		known_behaviors.set_all();
	}

	tag_block_resize(&style->behavior_names, NUMBER_OF_BEHAVIORS);

	for (short behavior_index = 0; behavior_index < NUMBER_OF_BEHAVIORS; behavior_index++)
	{
		style_behavior_name *behavior_name = TAG_BLOCK_GET_ELEMENT(&style->behavior_names, behavior_index, style_behavior_name);

		csstrnzcpy(behavior_name->name, behavior_names[behavior_index], sizeof(behavior_name->name));
	}

	style->behavior_flags.set(_cure_isolation_behavior, true);
	style->behavior_flags.set(_null_behavior, true);
	style->behavior_flags.set(_null_discrete_behavior, true);
	style->behavior_flags.set(_vehicle_exit_impulse, true);
	style->behavior_flags.set(_pickup_player_behavior, true);
	style->behavior_flags.set(_wander_behavior, true);
	style->behavior_flags.set(_berserk_wander_impulse, true);

	return true;
}

#endif
