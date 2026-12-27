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

#define THIS_FILE "..\\interface\\hud_nav_points.cpp"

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

static hud_nav_point_player_datum *get_nav_point_datum(long user_index);
static void hud_activate_nav_point(short nav_index, long player_index, short type, long reference_index, real vertical_offset);
static void hud_activate_team_nav_point(short nav_index, short team_index, short type, long reference_index, real vertical_offset);
static void hud_deactivate_nav_point(long player_index, short type, long reference_index);
static void hud_deactivate_team_nav_point(short team_index, short type, long reference_index);
short hud_get_nav_point_render_type(long user_index, real_point3d const *head, real_point3d const *position, long reference_object_index);
void custom_render_nav_point(long user_index, real_point3d const *position, short nav_index, short waypoint_type, real_argb_color *color, long flags);

/* ---------- globals */

static hud_nav_point_player_datum *nav_point_data;

/* ---------- code */

static hud_nav_point_player_datum *get_nav_point_datum(
	long user_index)
{
	match_assert(THIS_FILE, 75, nav_point_data);
	match_assert(THIS_FILE, 76, user_index>=0 && user_index<k_number_of_users);

	return &nav_point_data[user_index];
}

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

void hud_initialize_nav_points(
	void)
{
	nav_point_data = (hud_nav_point_player_datum *)game_state_malloc("hud nav points", NULL, k_number_of_users * sizeof(hud_nav_point_player_datum));

	match_assert(THIS_FILE, 118, nav_point_data);

	return;
}

void hud_initialize_nav_points_for_new_map(
	void)
{
	csmemset(nav_point_data, NONE, k_number_of_users * sizeof(hud_nav_point_player_datum));

	return;
}

void hud_dispose_nav_points_from_old_map(
	void)
{
	return;
}

void hud_dispose_nav_points(
	void)
{
	return;
}

static void hud_activate_nav_point(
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

static void hud_deactivate_nav_point(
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
void custom_render_nav_point(
	long user_index,
	real_point3d const *position,
	short nav_index,
	short waypoint_type,
	real_argb_color *color,
	long flags)
{
	return;
}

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

static void hud_activate_team_nav_point(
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

void hud_activate_team_nav_point_with_flag(
	short nav_index,
	short team_index,
	short flag_index,
	real vertical_offset)
{
	hud_activate_team_nav_point(nav_index, team_index, _nav_point_flag, flag_index, vertical_offset);

	return;
}

void hud_activate_team_nav_point_with_object(
	short nav_index,
	short team_index,
	long object_index,
	real vertical_offset)
{
	hud_activate_team_nav_point(nav_index, team_index, _nav_point_object, object_index, vertical_offset);

	return;
}

static void hud_deactivate_team_nav_point(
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

void hud_deactivate_team_nav_point_with_flag(
	short team_index,
	short flag_index)
{
	hud_deactivate_team_nav_point(team_index, _nav_point_flag, flag_index);

	return;
}

void hud_deactivate_team_nav_point_with_object(
	short team_index,
	long object_index)
{
	hud_deactivate_team_nav_point(team_index, _nav_point_object, object_index);

	return;
}

short hud_get_nav_point_render_type(
	long user_index,
	real_point3d const *head,
	real_point3d const *position,
	long reference_object_index)
{
	collision_result result;
	short type = _waypoint_occluded;

	collision_log_begin_user(THIS_FILE, 463, _collision_user_ui);

	long unit_index = USER_GET_UNIT_INDEX(user_index);
	if (unit_index != NONE)
	{
		unit_index = object_get_ultimate_parent(unit_index);
	}

	if (collision_test_line(
		_collision_test_for_line_of_sight_obstruction_flags,
		head,
		position,
		unit_index,
		reference_object_index,
		&result))
	{
		type = _waypoint_occluded;
	}
	else
	{
		type = _waypoint_on_screen;
	}

	collision_log_end_user(THIS_FILE, 486);

	return type;
}

void hud_render_nav_points(
	long user_index)
{
	if (user_index != NONE &&
		USER_GET_UNIT_INDEX(user_index) != NONE &&
		hud_globals->waypoint.arrow_bitmap.index != NONE)
	{
		hud_nav_point_player_datum *nav_data = get_nav_point_datum(user_index);

		for (short index = 0; index < MAXIMUM_ACTIVE_NAV_POINTS; index++)
		{
			hud_nav_point_datum *nav_point = &nav_data->nav_points[index];

			if (nav_point->nav_index != NONE && nav_point->reference_index != NONE && nav_point->type != NONE)
			{
				real_point3d position;
				real radius;
				long reference_object_index = NONE;

				switch (nav_point->type)
				{
				case _nav_point_flag:
					position = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 686, global_scenario_get())->cutscene_flags, nav_point->reference_index, scenario_cutscene_flag)->position;
					break;
				case _nav_point_object:
					reference_object_index = nav_point->reference_index;
					if (object_try_and_get_and_verify_type(nav_point->reference_index, NONE))
					{
						object_get_bounding_sphere(nav_point->reference_index, &position, &radius);
					}
					else
					{
						continue;
					}
					break;
				default:
					match_unreachable(THIS_FILE, 703);
					break;
				}

				position.z += nav_point->z_offset;

				s_waypoint_arrow_draw_data arrow_draw_data;
				arrow_draw_data.force_full_alpha = true;
				arrow_draw_data.draw_border = true;
				arrow_draw_data.arrow_index = 1;
				arrow_draw_data.position = position;
				arrow_draw_data.height_offset = 0.0f;
				arrow_draw_data.distance_height_offset_cap = 0.0f;
				arrow_draw_data.screen_y_offset = 0.0f;
				arrow_draw_data.object_index = NONE;
				arrow_draw_data.primary_color = *default_hud_color(render.user_index);
				arrow_draw_data.secondary_color = *default_hud_color(render.user_index);
				arrow_draw_data.alpha = 1.0f;
				arrow_draw_data.theta = 1.0f;
				arrow_draw_data.icon_count = 1;
				arrow_draw_data.icons[0].waypoint_index = 0;
				arrow_draw_data.icons[0].primary_color = *default_hud_color(render.user_index);
				arrow_draw_data.icons[0].secondary_color = *default_hud_color(render.user_index);
				arrow_draw_data.icons[0].theta = 1.0f;
				arrow_draw_data.icons[0].player_index = NONE;
				draw_waypoint_group(&arrow_draw_data);
			}
			else
			{
				nav_point->type = NONE;
			}
		}
	}

	return;
}

void hud_update_nav_points(
	long user_index)
{
	hud_nav_point_player_datum *nav_data = get_nav_point_datum(user_index);
	long unit_index = USER_GET_UNIT_INDEX(user_index);

	for (short index = 0; index < MAXIMUM_ACTIVE_NAV_POINTS; index++)
	{
		hud_nav_point_datum *nav_point = &nav_data->nav_points[index];

		if (nav_point->nav_index != NONE && nav_point->reference_index != NONE && nav_point->type != NONE)
		{
			if (unit_index != NONE)
			{
				real_point3d head;
				real_point3d position;
				long reference_object_index = NONE;

				unit_get_head_position(unit_index, &head);
				switch (nav_point->type)
				{
				case _nav_point_flag:
					position = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 416, global_scenario_get())->cutscene_flags, nav_point->reference_index, scenario_cutscene_flag)->position;
					break;
				case _nav_point_object:
					{
						object_datum *object = object_try_and_get(nav_point->reference_index);

						reference_object_index = nav_point->reference_index;
						if (object && !object->object.damage_flags.test(_object_dead_bit))
						{
							real radius;

							object_get_bounding_sphere(nav_point->reference_index, &position, &radius);
						}
						else
						{
							nav_point->type = NONE;
							nav_point->reference_index = NONE;
							nav_point->nav_index = NONE;
							continue;
						}
					}
					break;
				}

				position.z += nav_point->z_offset;
				nav_point->screen_type = hud_get_nav_point_render_type(user_index, &head, &position, reference_object_index);
			}
		}
		else
		{
			nav_point->type = NONE;
		}
	}

	return;
}
