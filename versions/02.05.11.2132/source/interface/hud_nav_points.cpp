/*
HUD_NAV_POINTS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_draw.h"
#include "interface/hud_nav_points.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\hud_nav_points.cpp"

enum
{
	MAXIMUM_ACTIVE_NAV_POINTS = 4
};

enum
{
	_nav_point_flag = 0,
	_nav_point_object,
	_nav_point_game_engine_flag,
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
static void hud_activate_global_nav_point(short nav_index, short type, short reference_index, real vertical_offset);
static void hud_deactivate_nav_point(long player_index, short type, long reference_index);
static void hud_deactivate_team_nav_point(short team_index, short type, long reference_index);

/* ---------- globals */

static hud_nav_point_player_datum *nav_point_data;

/* ---------- code */

short find_nav_point(char const *name)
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

void hud_initialize_nav_points(void)
{
	nav_point_data = (hud_nav_point_player_datum *)game_state_malloc("hud nav points", NULL, k_number_of_users * sizeof(hud_nav_point_player_datum));

	match_assert(THIS_FILE, 108, nav_point_data);

	return;
}

void hud_initialize_nav_points_for_new_map(void)
{
	csmemset(nav_point_data, NONE, k_number_of_users * sizeof(hud_nav_point_player_datum));

	return;
}

void hud_dispose_nav_points_from_old_map(void)
{
	return;
}

void hud_dispose_nav_points(void)
{
	return;
}

void hud_activate_nav_point_with_game_engine_flag(short nav_index, long player_index, short flag_index, real vertical_offset)
{
	hud_activate_nav_point(nav_index, player_index, _nav_point_game_engine_flag, flag_index, vertical_offset);

	return;
}

static void hud_activate_nav_point(short nav_index, long player_index, short type, long reference_index, real vertical_offset)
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

static hud_nav_point_player_datum *get_nav_point_datum(long user_index)
{
	match_assert(THIS_FILE, 66, nav_point_data);
	match_assert(THIS_FILE, 67, user_index>=0 && user_index<k_number_of_users);

	return &nav_point_data[user_index];
}

void hud_activate_nav_point_with_flag(short nav_index, long player_index, short flag_index, real vertical_offset)
{
	hud_activate_nav_point(nav_index, player_index, _nav_point_flag, flag_index, vertical_offset);

	return;
}

void hud_activate_nav_point_with_object(short nav_index, long player_index, long object_index, real vertical_offset)
{
	hud_activate_nav_point(nav_index, player_index, _nav_point_object, object_index, vertical_offset);

	return;
}

void hud_activate_team_nav_point_with_game_engine_flag(short nav_index, short team_index, short flag_index, real vertical_offset)
{
	hud_activate_team_nav_point(nav_index, team_index, _nav_point_game_engine_flag, flag_index, vertical_offset);

	return;
}

static void hud_activate_team_nav_point(short nav_index, short team_index, short type, long reference_index, real vertical_offset)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->user_index != NONE && team_index == player->team_index)
		{
			hud_activate_nav_point(nav_index, player_iterator.get_index(), type, reference_index, vertical_offset);
		}
	}

	return;
}

void hud_activate_team_nav_point_with_flag(short nav_index, short team_index, short flag_index, real vertical_offset)
{
	hud_activate_team_nav_point(nav_index, team_index, _nav_point_flag, flag_index, vertical_offset);

	return;
}

void hud_activate_team_nav_point_with_object(short nav_index, short team_index, long object_index, real vertical_offset)
{
	hud_activate_team_nav_point(nav_index, team_index, _nav_point_object, object_index, vertical_offset);

	return;
}

void hud_activate_global_nav_point_with_game_engine_flag(short nav_index, short flag_index, real vertical_offset)
{
	hud_activate_global_nav_point(nav_index, _nav_point_game_engine_flag, flag_index, vertical_offset);

	return;
}

static void hud_activate_global_nav_point(short nav_index, short type, short reference_index, real vertical_offset)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->user_index != NONE)
		{
			hud_activate_nav_point(nav_index, player_iterator.get_index(), type, reference_index, vertical_offset);
		}
	}

	return;
}

void hud_deactivate_nav_point_with_game_engine_flag(long player_index, short flag_index)
{
	hud_deactivate_nav_point(player_index, _nav_point_game_engine_flag, flag_index);

	return;
}

static void hud_deactivate_nav_point(long player_index, short type, long reference_index)
{
	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		long user_index = player->user_index;

		if (user_index != NONE && reference_index != NONE)
		{
			hud_nav_point_player_datum *nav_data = get_nav_point_datum(user_index);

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

void hud_deactivate_nav_point_with_flag(long player_index, short flag_index)
{
	hud_deactivate_nav_point(player_index, _nav_point_flag, flag_index);

	return;
}

void hud_deactivate_nav_point_with_object(long player_index, long object_index)
{
	hud_deactivate_nav_point(player_index, _nav_point_object, object_index);

	return;
}

void hud_deactivate_team_nav_point_with_flag(short team_index, short flag_index)
{
	hud_deactivate_team_nav_point(team_index, _nav_point_flag, flag_index);

	return;
}

static void hud_deactivate_team_nav_point(short team_index, short type, long reference_index)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->user_index != NONE && team_index == player->team_index)
		{
			hud_deactivate_nav_point(player_iterator.get_index(), type, reference_index);
		}
	}

	return;
}

void hud_deactivate_team_nav_point_with_object(short team_index, long object_index)
{
	hud_deactivate_team_nav_point(team_index, _nav_point_object, object_index);

	return;
}

void hud_update_nav_points(long user_index)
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
				real_point3d head_position;
				real_point3d position;
				long reference_object_index = NONE;

				unit_get_head_position(unit_index, &head_position);
				switch (nav_point->type)
				{
				case _nav_point_flag:
					position = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, nav_point->reference_index, scenario_cutscene_flag)->position;
					break;
				case _nav_point_object:
					{
						object_datum *object = object_try_and_get(nav_point->reference_index);

						reference_object_index = nav_point->reference_index;
						if (object && !TEST_FLAG(object->object.damage_flags, _object_dead_bit))
						{
							real dummy;

							object_get_bounding_sphere(nav_point->reference_index, &position, &dummy);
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
				case _nav_point_game_engine_flag:
					position = game_engine_get_goal_position((short)nav_point->reference_index);
					break;
				}

				position.z += nav_point->z_offset;
				nav_point->screen_type = hud_get_nav_point_render_type(user_index, &head_position, &position, reference_object_index);
			}
		}
		else
		{
			nav_point->type = NONE;
		}
	}

	return;
}

short hud_get_nav_point_render_type(long user_index, real_point3d const *head, real_point3d const *position, long reference_object_index)
{
	collision_result result;
	short type = _waypoint_occluded;

	collision_log_begin_user(THIS_FILE, 492, _collision_user_ui);

	if (collision_test_line(
		_collision_test_for_line_of_sight_flags,
		head,
		position,
		USER_GET_UNIT_INDEX(user_index),
		&result) &&
		(result.type != _collision_result_object || result.object_index != reference_object_index))
	{
		type = _waypoint_occluded;
	}
	else
	{
		type = _waypoint_on_screen;
	}

	collision_log_end_user(THIS_FILE, 510);

	return type;
}

void custom_render_nav_point(long user_index, real_point3d const *position_pointer, short nav_index, short waypoint_type)
{
	if (nav_index != NONE)
	{
		hud_waypoint_arrow *arrow = TAG_BLOCK_GET_ELEMENT(&hud_globals->waypoint.arrows, nav_index, hud_waypoint_arrow);
		real_point3d position = *position_pointer;
		real_point2d screen_position;
		real dist;
		real scale;

		{
			real_point3d cam_pos;

			unit_get_camera_position(USER_GET_UNIT_INDEX(user_index), &cam_pos);
			dist = distance3d(&cam_pos, position_pointer);
		}

		if (dist > 15.0f)
		{
			scale = 0.5f;
		}
		else
		{
			real t = pow(1.0f - dist / 15.0f, 0.7f);

			scale = t * 1.0f + 0.5f;
		}

		matrix4x3_transform_point(&render.projection.world_to_view, &position, &position);
		if (waypoint_type != _waypoint_off_screen && render_camera_view_to_screen(&render.camera, &render.projection, NULL, &position, &screen_position))
		{
			screen_position.x -= (render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0) / 2 + render.camera.viewport_bounds.x0;
			screen_position.y -= (render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0) / 2 + render.camera.viewport_bounds.y0;
		}
		else
		{
			screen_position.x = position.x;
			screen_position.y = -position.y;
			waypoint_type = _waypoint_off_screen;
		}

		{
			real w = ((render.camera.window_bounds.x1 - render.camera.window_bounds.x0) - (hud_globals->waypoint.right_offset + hud_globals->waypoint.left_offset)) / 2.0f;
			real h = ((render.camera.window_bounds.y1 - render.camera.window_bounds.y0) - (hud_globals->waypoint.bottom_offset + hud_globals->waypoint.top_offset)) / 2.0f;
			real hw = h * w;
			real xh = screen_position.x * h;
			real yw = screen_position.y * w;
			real theta = 0.0f;

			if (waypoint_type == _waypoint_off_screen || hw * hw <= xh * xh + yw * yw)
			{
				real factor = sqrt(hw * hw / (xh * xh + yw * yw));

				screen_position.x *= factor;
				screen_position.y *= factor;
				waypoint_type = _waypoint_off_screen;

				if (!TEST_FLAG(arrow->flags, _hud_waypoint_dont_rotate_offscreen))
				{
					theta = -atan2(screen_position.x, screen_position.y);
				}
			}

			screen_position.x += (render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0) / 2;
			screen_position.y += (render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0) / 2;

			match_assert(THIS_FILE, 593, waypoint_type!=NONE);

			{
				long tag_index = hud_globals->waypoint.arrow_bitmap.index;
				bitmap_data *bitmap = NULL;
				real_rectangle2d const *clip = NULL;

				hud_retrieve_bitmap_and_bounding_rect(tag_index, arrow->sequence_indices[waypoint_type], 0, &bitmap, &clip);
				if (bitmap && texture_cache_bitmap_precache(bitmap, 0.0f))
				{
					point2d corner;
					byte alpha;
					real_rgb_color rgb_temp;

					corner.x = (short)screen_position.x;
					corner.y = (short)screen_position.y;
					alpha = PIN(real_to_long_chop(arrow->opacity) * 255, 0, 255);
					pixel32_to_real_rgb_color(arrow->color, &rgb_temp);
					rgb_temp.red *= PIN(1.0f - arrow->fade, 0.0f, 1.0f);
					rgb_temp.green *= PIN(1.0f - arrow->fade, 0.0f, 1.0f);
					rgb_temp.blue *= PIN(1.0f - arrow->fade, 0.0f, 1.0f);
					hud_draw_bitmap_direct(bitmap, _hud_center, &corner, clip, scale, theta, real_rgb_color_to_pixel32(&rgb_temp) | (alpha << 24), false);

					if (waypoint_type != _waypoint_off_screen)
					{
						hud_absolute_placement_definition placement;
						number_hud_element_definition numbers;

						dist *= 3.048f;
						csmemset(&placement, 0, sizeof(placement));
						csmemset(&numbers, 0, sizeof(numbers));
						placement.corner = _hud_top_left;
						numbers.colors.color = real_rgb_color_to_pixel32(&rgb_temp) | (alpha << 24);
						numbers.colors.flash_color = real_rgb_color_to_pixel32(&rgb_temp) | (alpha << 24);
						numbers.digits = 3;
						numbers.fractional_digits = 1;
						numbers.number_flags = FLAG(_hud_number_show_all_leading_zeros_bit) | FLAG(_hud_number_show_trailing_m);
						numbers.placement.offset.x = (short)(corner.x + 0.33f * scale * (bitmap->width * (clip->x1 - clip->x0) * 0.5f));
						numbers.placement.offset.y = (short)(corner.y + 0.66f * scale * (bitmap->height * (clip->y1 - clip->y0) * 0.5f));
						numbers.placement.offset.x -= render.camera.window_bounds.x0 - render.camera.viewport_bounds.x0;
						numbers.placement.offset.y -= render.camera.window_bounds.y0 - render.camera.viewport_bounds.y0;

						real mod_value = pow(10, 4);

						hud_draw_numbers(user_index, &placement, &numbers, real_to_long_chop(dist), real_to_long_round(fmod(fabs((mod_value * dist)), mod_value)), 0, 0, 0.0f);
					}
				}
			}
		}
	}

	return;
}

void hud_render_nav_points(long user_index)
{
	if (user_index != NONE &&
		USER_GET_UNIT_INDEX(user_index) != NONE &&
		hud_globals->waypoint.arrow_bitmap.index != NONE)
	{
		hud_nav_point_player_datum *player_datum = get_nav_point_datum(user_index);

		for (short waypoint_index = 0; waypoint_index < MAXIMUM_ACTIVE_NAV_POINTS; waypoint_index++)
		{
			hud_nav_point_datum *nav_point = &player_datum->nav_points[waypoint_index];

			if (nav_point->nav_index != NONE && nav_point->reference_index != NONE && nav_point->type != NONE)
			{
				real_point3d position;
				real dummy;
				long reference_object_index = NONE;

				switch (nav_point->type)
				{
				case _nav_point_flag:
					position = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, nav_point->reference_index, scenario_cutscene_flag)->position;
					break;
				case _nav_point_object:
					reference_object_index = nav_point->reference_index;
					if (object_try_and_get_and_verify_type(nav_point->reference_index, NONE))
					{
						object_get_bounding_sphere(nav_point->reference_index, &position, &dummy);
					}
					else
					{
						continue;
					}
					break;
				case _nav_point_game_engine_flag:
					position = game_engine_get_goal_position((short)nav_point->reference_index);
					break;
				default:
					match_unreachable(THIS_FILE, 703);
					break;
				}

				position.z += nav_point->z_offset;
				custom_render_nav_point(user_index, &position, nav_point->nav_index, nav_point->screen_type);
			}
			else
			{
				nav_point->type = NONE;
			}
		}
	}

	game_engine_render_nav_points(user_index);

	return;
}

void hud_unit_activate_nav_point_with_flag(short nav_index, long unit_index, short flag_index, real vertical_offset)
{
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE)
	{
		hud_activate_nav_point_with_flag(nav_index, player_index, flag_index, vertical_offset);
	}

	return;
}

void hud_unit_activate_nav_point_with_object(short nav_index, long unit_index, long object_index, real vertical_offset)
{
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE)
	{
		hud_activate_nav_point_with_object(nav_index, player_index, object_index, vertical_offset);
	}

	return;
}

void hud_unit_deactivate_nav_point_with_flag(long unit_index, short flag_index)
{
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE)
	{
		hud_deactivate_nav_point_with_flag(player_index, flag_index);
	}

	return;
}

void hud_unit_deactivate_nav_point_with_object(long unit_index, long object_index)
{
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE)
	{
		hud_deactivate_nav_point_with_object(player_index, object_index);
	}

	return;
}
