#ifndef __GAME_OBJECT_ORIENTATION_H__
#define __GAME_OBJECT_ORIENTATION_H__
#pragma once

/* ---------- headers */

#include "math/real_math_types.h"
#include "scenario/scenario.h"

/* ---------- constants */

/* The orientation of things that have a position only. */
enum null_orientation_type
{
	_null_orientation
};

/* ---------- structures */

struct game_object_orientation
{
	real_vector3d forward;
	real_vector3d up;
};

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

template<> struct converter<scenario_trigger_volume::arbitrary_box, game_object_orientation>
{
	static void get_u_from_t(scenario_trigger_volume::arbitrary_box const &box, game_object_orientation *orientation);
	static void set_t_from_u(game_object_orientation const &orientation, scenario_trigger_volume::arbitrary_box *box);
};

template<> struct converter<null_orientation_type, game_object_orientation>
{
	static void get_u_from_t(null_orientation_type const &null_orientation, game_object_orientation *orientation);

	static void set_t_from_u(game_object_orientation const &orientation, null_orientation_type *null_orientation)
	{
	}
};

template<> struct converter<real_euler_angles2d, game_object_orientation>
{
	static void get_u_from_t(real_euler_angles2d const &facing, game_object_orientation *orientation);
	static void set_t_from_u(game_object_orientation const &orientation, real_euler_angles2d *facing);
};

template<> struct converter<real_quaternion, game_object_orientation>
{
	static void get_u_from_t(real_quaternion const &rotation, game_object_orientation *orientation);
};

/* ---------- templates */

template<typename t_type, typename u_type> inline void convert(t_type const &value, u_type *result)
{
	converter<t_type, u_type>::get_u_from_t(value, result);
}

template<typename t_type, typename u_type> inline void convert_back(u_type const &value, t_type *result)
{
	converter<t_type, u_type>::set_t_from_u(value, result);
}

#endif // __GAME_OBJECT_ORIENTATION_H__
