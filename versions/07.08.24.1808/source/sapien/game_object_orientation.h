#ifndef __GAME_OBJECT_ORIENTATION_H__
#define __GAME_OBJECT_ORIENTATION_H__
#pragma once

/* ---------- headers */

#include "ai/ai_reference_frame.h"
#include "math/real_math.h"
#include "sapien/visible_object_collection.h"
#include "scenario/scenario.h"

/* ---------- constants */

/* The orientation of things that have a position only. */
enum null_orientation_type
{
	_null_orientation
};

/* ---------- structures */

struct s_decorator_projected_decal;

/* ---------- classes */

/* Between the orientation that a tag stores and the one that the tools of the game view work with. */
template<typename t_type, typename u_type> struct converter;

template<> struct converter<real_euler_angles3d, game_object_orientation>
{
	static void get_u_from_t(real_euler_angles3d const &angles, game_object_orientation *orientation);
	static void set_t_from_u(game_object_orientation const &orientation, real_euler_angles3d *angles);
};

template<> struct converter<real, game_object_orientation>
{
	static void get_u_from_t(real const &facing, game_object_orientation *orientation);
	static void set_t_from_u(game_object_orientation const &orientation, real *facing);
};

template<> struct converter<real_point3d, real_point3d>
{
	static void get_u_from_t(real_point3d const &position, real_point3d *point);
	static void set_t_from_u(real_point3d const &point, real_point3d *position);
};

/* only for ai_hint_point_task.h: the program does not have the functions */
template<> struct converter<ai_point3d, real_point3d>
{
	static void get_u_from_t(ai_point3d const &position, real_point3d *point);
	static void set_t_from_u(real_point3d const &point, ai_point3d *position);
};

template<> struct converter<scenario_trigger_volume, real_point3d>
{
	static void get_u_from_t(scenario_trigger_volume const &volume, real_point3d *point);
	static void set_t_from_u(real_point3d const &point, scenario_trigger_volume *volume);
};

template<> struct converter<scenario_trigger_volume, game_object_orientation>
{
	static void get_u_from_t(scenario_trigger_volume const &volume, game_object_orientation *orientation);
	static void set_t_from_u(game_object_orientation const &orientation, scenario_trigger_volume *volume);
};

template<> struct converter<s_decorator_projected_decal, game_object_orientation>
{
	static void get_u_from_t(s_decorator_projected_decal const &decal, game_object_orientation *orientation);
	static void set_t_from_u(game_object_orientation const &orientation, s_decorator_projected_decal *decal);
};

template<> struct converter<null_orientation_type, game_object_orientation>
{
	static void get_u_from_t(null_orientation_type const &null_orientation, game_object_orientation *orientation);
	static void set_t_from_u(game_object_orientation const &orientation, null_orientation_type *null_orientation);
};

template<> struct converter<real_euler_angles2d, game_object_orientation>
{
	static void get_u_from_t(real_euler_angles2d const &facing, game_object_orientation *orientation);
	static void set_t_from_u(game_object_orientation const &orientation, real_euler_angles2d *facing);
};

/* nothing calls it: that it belongs here is a guess from its place between the others */
template<> struct converter<real_quaternion, game_object_orientation>
{
	static void get_u_from_t(real_quaternion const &rotation, game_object_orientation *orientation);
};

/* ---------- templates */

/* The names of these three are guesses. */
template<typename t_type, typename u_type> inline void convert(u_type *result, t_type const &value)
{
	converter<t_type, u_type>::get_u_from_t(value, result);
}

template<typename t_type> inline bool convert_position(real_point3d *result, t_type const &value)
{
	converter<t_type, real_point3d>::get_u_from_t(value, result);

	return true;
}

template<typename t_type, typename u_type> inline void convert_back(u_type const &value, t_type *result)
{
	converter<t_type, u_type>::set_t_from_u(value, result);
}

#endif // __GAME_OBJECT_ORIENTATION_H__
