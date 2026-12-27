#include "mcc/vista.h"

/*
HUD_NAV_POINTS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/new_hud.h"
#include "interface/new_hud_waypoints.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok_component.h" /* something in front has an inline function with an aligned local, without which hud_deactivate_nav_point takes a parameter in ebx; that it is this header is a guess */
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\hud_nav_points.cpp"

enum
{
	MAXIMUM_ACTIVE_NAV_POINTS = 4
};

enum
{
	_nav_point_flag = 0,
	_nav_point_object,
	NUMBER_OF_NAV_POINT_TYPES
};

/* ---------- types */

struct hud_nav_point_datum
{
	short nav_index;
	short type : 4;
	short screen_type : 4;
	real z_offset;
	long reference_index;
};

struct hud_nav_point_player_datum
{
	hud_nav_point_datum nav_points[MAXIMUM_ACTIVE_NAV_POINTS];
};

/* ---------- prototypes */

hud_nav_point_player_datum *get_nav_point_datum(long user_index);
void hud_activate_nav_point(short nav_index, long player_index, short type, long reference_index, real vertical_offset);
void hud_activate_team_nav_point(short nav_index, short team_index, short type, long reference_index, real vertical_offset);
void hud_deactivate_nav_point(long player_index, short type, long reference_index);
void hud_deactivate_team_nav_point(short team_index, short type, long reference_index);

/* ---------- globals */

static hud_nav_point_player_datum *nav_point_data;

/* ---------- code */

hud_nav_point_player_datum *get_nav_point_datum(
	long user_index);

short find_nav_point(
	char const *name,
	real_argb_color *color)
{
	short nav_index = NONE;

	if (hud_globals)
	{
		for (short index = 0; index < hud_globals->waypoint.arrows.count; index++)
		{
			hud_waypoint_arrow *arrow = TAG_BLOCK_GET_ELEMENT(&hud_globals->waypoint.arrows, index, hud_waypoint_arrow);

			if (!csstricmp(name, arrow->name))
			{
				nav_index = index;
				if (color)
				{
					pixel32_to_real_argb_color(arrow->color, color);
				}
				break;
			}
		}
	}

	if (nav_index == NONE)
	{
		error(_error_silent, "could not find nav point");
	}

	return nav_index;
}

void hud_activate_nav_point(
	short nav_index,
	long player_index,
	short type,
	long reference_index,
	real vertical_offset)
{
	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		long user_index = player->user_index;

		if (user_index != NONE && reference_index != NONE && nav_index != NONE)
		{
			hud_nav_point_player_datum *nav_data = get_nav_point_datum(user_index);
			short free_index = NONE;

			for (short index = 0; index < MAXIMUM_ACTIVE_NAV_POINTS; index++)
			{
				hud_nav_point_datum *nav_point = &nav_data->nav_points[index];

				if (nav_point->type == type && nav_point->reference_index == reference_index)
				{
					nav_point->nav_index = nav_index;
					nav_point->z_offset = vertical_offset;
					return;
				}
				if (nav_point->type == NONE)
				{
					free_index = index;
				}
			}

			if (free_index != NONE)
			{
				hud_nav_point_datum *nav_point = &nav_data->nav_points[free_index];

				nav_point->type = type;
				nav_point->reference_index = reference_index;
				nav_point->nav_index = nav_index;
				nav_point->z_offset = vertical_offset;
			}
			else
			{
				error(_error_silent, "Could not add another nav point");
			}
		}
	}

	return;
}

void hud_activate_nav_point_with_flag(
	short nav_index,
	long player_index,
	short flag_index,
	real vertical_offset)
{
	hud_activate_nav_point(nav_index, player_index, _nav_point_flag, flag_index, vertical_offset);

	return;
}

void hud_activate_nav_point_with_object(
	short nav_index,
	long player_index,
	long object_index,
	real vertical_offset)
{
	hud_activate_nav_point(nav_index, player_index, _nav_point_object, object_index, vertical_offset);

	return;
}

void hud_deactivate_nav_point(
	long player_index,
	short type,
	long reference_index)
{
	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		long user_index = player->user_index;

		if (user_index != NONE && reference_index != NONE)
		{
			hud_nav_point_player_datum *nav_data = get_nav_point_datum(user_index);
			short free_index = NONE;

			for (short index = 0; index < MAXIMUM_ACTIVE_NAV_POINTS; index++)
			{
				hud_nav_point_datum *nav_point = &nav_data->nav_points[index];

				if (nav_point->type == type && nav_point->reference_index == reference_index)
				{
					nav_point->type = NONE;
					nav_point->reference_index = NONE;
					nav_point->nav_index = NONE;
					break;
				}
			}
		}
	}

	return;
}

void hud_deactivate_nav_point_with_flag(
	long player_index,
	short flag_index)
{
	hud_deactivate_nav_point(player_index, _nav_point_flag, flag_index);

	return;
}

void hud_deactivate_nav_point_with_object(
	long player_index,
	long object_index)
{
	hud_deactivate_nav_point(player_index, _nav_point_object, object_index);

	return;
}

/* halo2.exe has an empty function here; that it is this one follows only from there being no other */

void hud_unit_activate_nav_point_with_flag(
	short nav_index,
	long unit_index,
	short flag_index,
	real vertical_offset)
{
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE)
	{
		hud_activate_nav_point_with_flag(nav_index, player_index, flag_index, vertical_offset);
	}

	return;
}

void hud_unit_activate_nav_point_with_object(
	short nav_index,
	long unit_index,
	long object_index,
	real vertical_offset)
{
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE)
	{
		hud_activate_nav_point_with_object(nav_index, player_index, object_index, vertical_offset);
	}

	return;
}

void hud_unit_deactivate_nav_point_with_flag(
	long unit_index,
	short flag_index)
{
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE)
	{
		hud_deactivate_nav_point_with_flag(player_index, flag_index);
	}

	return;
}

void hud_unit_deactivate_nav_point_with_object(
	long unit_index,
	long object_index)
{
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE)
	{
		hud_deactivate_nav_point_with_object(player_index, object_index);
	}

	return;
}

void hud_activate_team_nav_point(
	short nav_index,
	short team_index,
	short type,
	long reference_index,
	real vertical_offset)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->user_index != NONE && team_index == player->configuration.team_index)
		{
			hud_activate_nav_point(nav_index, player_iterator.get_index(), type, reference_index, vertical_offset);
		}
	}

	return;
}

void hud_deactivate_team_nav_point(
	short team_index,
	short type,
	long reference_index)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->user_index != NONE && team_index == player->configuration.team_index)
		{
			hud_deactivate_nav_point(player_iterator.get_index(), type, reference_index);
		}
	}

	return;
}
