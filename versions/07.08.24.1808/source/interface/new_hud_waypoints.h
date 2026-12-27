#ifndef __NEW_HUD_WAYPOINTS_H__
#define __NEW_HUD_WAYPOINTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	k_maximum_waypoint_icons = 2
};

/* s_waypoint_icon_draw_data.waypoint_index */
enum e_waypoint_icon
{
	_waypoint_icon_ctf_goal = 0,
	_waypoint_icon_ctf_flag,
	_waypoint_icon_assault_bomb,
	_waypoint_icon_player,
	_waypoint_icon_dead_player,
	_waypoint_icon_oddball_ball,
	_waypoint_icon_hill,
	_waypoint_icon_territory,
#ifdef TAG_BUILD
	k_hud_waypoint_type_count
#endif
};

#ifdef TAG_BUILD
/* s_waypoint_arrow_draw_data.arrow_index */
enum e_waypoint_arrow
{
	_waypoint_arrow_default = 0,
	_waypoint_arrow_friendly,
	_waypoint_arrow_damage,
	_waypoint_arrow_dead_friendly,
	k_hud_waypoint_arrow_type_count
};
#endif

/* ---------- types */

struct s_waypoint_icon_draw_data
{
	long waypoint_index;
	real_rgb_color primary_color;
	real_rgb_color secondary_color;
	real theta;
	long player_index;
};

struct s_waypoint_arrow_draw_data
{
	bool force_full_alpha;
	bool draw_border;
	long arrow_index;
	real_point3d position;
	real height_offset;
	real distance_height_offset_cap;
	real screen_y_offset;
	long object_index;
	real_rgb_color primary_color;
	real_rgb_color secondary_color;
	real alpha;
	real theta;
	long icon_count;
	s_waypoint_icon_draw_data icons[k_maximum_waypoint_icons];
};

/* ---------- prototypes */

void draw_waypoint_group(s_waypoint_arrow_draw_data *draw_data);

#endif // __NEW_HUD_WAYPOINTS_H__
