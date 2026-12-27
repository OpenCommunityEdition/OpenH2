/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/enum_items.h"
#include "tag_files/tag_groups.h"

/* The name of this file and those of its functions are not in the program. In sapien the same class is part of sapien_ui_extensions.cpp, with two tables only. */

/* ---------- types */

struct s_enum_item_list_reference
{
	enum_definition const* definition;
	s_enum_item_list const* list;
};

/* ---------- globals */

extern enum_definition scenario_game_type_enum;
extern enum_definition scenario_team_designator_enum;
extern enum_definition scenario_type_enum;

/* The names are numbers of string resources. */
static s_enum_item const game_type_items[] =
{
	{ (char const*)113, 0 },
	{ (char const*)115, 1 },
	{ (char const*)117, 2 },
	{ (char const*)119, 3 },
	{ (char const*)121, 4 },
	{ (char const*)127, 7 },
	{ (char const*)129, 8 },
	{ (char const*)137, 12 },
	{ (char const*)139, 13 }
};

static s_enum_item const team_designator_items[] =
{
	{ (char const*)166, 0 },
	{ (char const*)168, 1 },
	{ (char const*)170, 2 },
	{ (char const*)172, 3 },
	{ (char const*)174, 4 },
	{ (char const*)176, 5 },
	{ (char const*)178, 6 },
	{ (char const*)180, 7 },
	{ (char const*)182, 8 }
};

static s_enum_item const scenario_type_items[] =
{
	{ (char const*)312, 1 }
};

static s_enum_item_list game_type_item_list = { NUMBEROF(game_type_items), game_type_items };
static s_enum_item_list team_designator_item_list = { NUMBEROF(team_designator_items), team_designator_items };
static s_enum_item_list scenario_type_item_list = { NUMBEROF(scenario_type_items), scenario_type_items };

static s_enum_item_list_reference const enum_item_list_references[] =
{
	{ &scenario_game_type_enum, &game_type_item_list },
	{ &scenario_team_designator_enum, &team_designator_item_list },
	{ &scenario_type_enum, &scenario_type_item_list }
};

static struct
{
	long count;
	s_enum_item_list_reference const* references;
} enum_item_lists = { NUMBEROF(enum_item_list_references), enum_item_list_references };

/* ---------- code */

c_enum_items::c_enum_items(enum_definition const* definition)
{
	set_definition(definition);
}

void c_enum_items::set_definition(enum_definition const* definition)
{
	m_definition = definition;
	m_list = NULL;

	for (long list_index = 0; list_index < enum_item_lists.count; list_index++)
	{
		if (m_definition == enum_item_lists.references[list_index].definition)
		{
			m_list = enum_item_lists.references[list_index].list;
		}
	}
}

long c_enum_items::get_count() const
{
	if (m_list)
	{
		return m_list->count;
	}
	else
	{
		return m_definition ? m_definition->count : 0;
	}
}

char const* c_enum_items::get_name(long item_index) const
{
	if (item_index < 0)
	{
		return "";
	}

	if (!m_definition)
	{
		return "";
	}

	if (m_list)
	{
		if (item_index >= m_list->count)
		{
			return "";
		}

		return m_list->items[item_index].name;
	}
	else
	{
		if (item_index >= m_definition->count)
		{
			return "";
		}

		return m_definition->strings[item_index];
	}
}

long c_enum_items::get_item_index(long value) const
{
	if (!m_definition)
	{
		return NONE;
	}

	if (!m_list)
	{
		return value;
	}

	if (value < 0 || value >= m_definition->count)
	{
		return 0;
	}

	for (long item_index = 0; item_index < m_list->count; item_index++)
	{
		if (m_list->items[item_index].value == value)
		{
			return item_index;
		}
	}

	return 0;
}

long c_enum_items::get_value(long item_index) const
{
	if (!m_list)
	{
		return item_index;
	}

	if (item_index < 0 || item_index >= m_list->count)
	{
		return 0;
	}

	return m_list->items[item_index].value;
}
