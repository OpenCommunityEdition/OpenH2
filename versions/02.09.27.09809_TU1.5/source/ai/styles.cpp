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

/* ---------- types */

struct style_palette_entry
{
	tag_reference reference;
};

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
