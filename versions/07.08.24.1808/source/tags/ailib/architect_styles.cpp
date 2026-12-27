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

#define THIS_FILE "..\\architect\\tags\\ailib\\architect_styles.cpp"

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

/* ---------- private code */

#ifdef TAG_BUILD

/* 2004 matched the flags to the present list of behaviors by name here */
static bool style_postprocess(
	long tag_index,
	bool for_editing)
{
	return true;
}

#endif

/* ---------- public code */

style_definition *orders_get_style(
	orders_definition const *orders)
{
	style_definition *result = NULL;

	if (orders->style >= 0 && orders->style < global_scenario_get()->ai_style_palette.count)
	{
		style_palette_entry *style_ref = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 322, global_scenario_get())->ai_style_palette, orders->style, style_palette_entry);

		if (style_ref->reference.index != NONE)
		{
			result = (style_definition *)tag_get(STYLE_DEFINITION_TAG, style_ref->reference.index);
		}
	}

	return result;
}

/* the tools of 2007 have no actors that act */
style_definition *actor_get_style(
	long actor_index)
{
	style_definition *result = NULL;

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
	else
	{
		return style->engage_attitude - 1;
	}
}

short style_get_evasion_attitude(
	style_definition *style)
{
	if (style->evasion_attitude <= 0)
	{
		return style->attitude;
	}
	else
	{
		return style->evasion_attitude - 1;
	}
}

short style_get_cover_attitude(
	style_definition *style)
{
	if (style->cover_attitude <= 0)
	{
		return style->attitude;
	}
	else
	{
		return style->cover_attitude - 1;
	}
}

short style_get_search_attitude(
	style_definition *style)
{
	if (style->search_attitude <= 0)
	{
		return style->attitude;
	}
	else
	{
		return style->search_attitude - 1;
	}
}

short style_get_presearch_attitude(
	style_definition *style)
{
	if (style->presearch_attitude <= 0)
	{
		return style->attitude;
	}
	else
	{
		return style->presearch_attitude - 1;
	}
}

short style_get_retreat_attitude(
	style_definition *style)
{
	if (style->retreat_attitude <= 0)
	{
		return style->attitude;
	}
	else
	{
		return style->retreat_attitude - 1;
	}
}

short style_get_charge_attitude(
	style_definition *style)
{
	if (style->charge_attitude <= 0)
	{
		return style->attitude;
	}
	else
	{
		return style->charge_attitude - 1;
	}
}

short style_get_ready_attitude(
	style_definition *style)
{
	if (style->ready_attitude <= 0)
	{
		return style->attitude;
	}
	else
	{
		return style->ready_attitude - 1;
	}
}

short style_get_idle_attitude(
	style_definition *style)
{
	if (style->idle_attitude <= 0)
	{
		return style->attitude;
	}
	else
	{
		return style->idle_attitude - 1;
	}
}

short style_get_weapon_attitude(
	style_definition *style)
{
	if (style->weapon_attitude <= 0)
	{
		return style->attitude;
	}
	else
	{
		return style->weapon_attitude - 1;
	}
}
