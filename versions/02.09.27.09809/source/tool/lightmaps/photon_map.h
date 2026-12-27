#ifndef __PHOTON_MAP_H__
#define __PHOTON_MAP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tool/lightmaps/lightmap_memory.h"

#include <limits.h>
#include <math.h>

/* ---------- constants */

enum
{
	_photon_axis_x,
	_photon_axis_y,
	_photon_axis_z,
	_photon_axis_invalid,
};

enum
{
	k_photon_block_bits = 10,

	/* a photon has 14 bits for the light it came from; this one means that it was reflected on its way */
	k_photon_no_light_index = 0x3FFF
};

/* ---------- classes */

class c_compressed_euler_angles2d
{
public:
	static void build_table();

	void set(real_euler_angles2d const *angles)
	{
		real pitch = PIN(angles->pitch, -(0.5f * _pi), (0.5f * _pi));
		real yaw = PIN(angles->yaw, -_pi, _pi);

		pitch *= 127.0f;
		m_pitch = (char)(pitch / (0.5f * _pi));
		yaw *= 127.0f;
		m_yaw = (char)(yaw / _pi);
	}

	void get(real_euler_angles2d *angles) const
	{
		real pitch = m_pitch * ((0.5f * _pi) / 127.0f);
		real yaw = m_yaw * (_pi / 127.0f);

		angles->pitch = PIN(pitch, -(0.5f * _pi), (0.5f * _pi));
		angles->yaw = PIN(yaw, -_pi, _pi);
	}

	void get_vector(real_vector3d *vector) const
	{
		byte pitch_index = m_pitch + 127;
		byte yaw_index = m_yaw + 127;

		match_assert("c:\\halo2\\source\\tool\\lightmaps\\photon_map.h", 55, m_pitch!=CHAR_MIN);
		match_assert("c:\\halo2\\source\\tool\\lightmaps\\photon_map.h", 56, m_yaw!=CHAR_MIN);

		match_assert("c:\\halo2\\source\\tool\\lightmaps\\photon_map.h", 58, vector_table);
		*vector = vector_table[(yaw_index << 8) + pitch_index];
	}

private:
	char m_yaw;
	char m_pitch;

	static real_vector3d *vector_table;
};

/* A color with a common exponent. */
class c_real_pixel32
{
public:
	void set(real_rgb_radiance const *color)
	{
		real maximum = MAX(color->red, MAX(color->green, color->blue));

		if (maximum < 1e-32)
		{
			m_value = 0;
		}
		else
		{
			int exponent;
			real scale = frexp(maximum, &exponent) / maximum * 256.0f;

			m_value = (((((exponent - 128) << 8 | (long)(scale * color->red)) << 8) | (long)(scale * color->green)) << 8) | (long)(scale * color->blue);
		}
	}

	void get(real_rgb_radiance *color)
	{
		long exponent = m_value >> 24;

		if (exponent == 0)
		{
			color->red = 0.0f;
			color->green = 0.0f;
			color->blue = 0.0f;
		}
		else
		{
			double scale = ldexp(1.0f / 256.0f, exponent - 128);

			color->red = (((m_value >> 16) & 0xff) + 0.5f) * scale;
			color->green = (((m_value >> 8) & 0xff) + 0.5f) * scale;
			color->blue = ((m_value & 0xff) + 0.5f) * scale;
		}
	}

private:
	unsigned long m_value;
};

struct s_photon
{
	real_point3d point;
	c_real_pixel32 power;
	c_compressed_euler_angles2d direction;
	c_compressed_euler_angles2d normal;
	word axis : 2;
	word light_index : 14;
};

struct s_found_photon
{
	s_found_photon()
	{
	}

	s_photon *photon;
	real distance_squared;
};

typedef c_lightmap_block_array<s_photon, k_photon_block_bits> c_photon_array;

/* The photons of a proxy in a balanced kd-tree: the children of photon n are photons 2n and 2n+1, photon 0 is not used. */
class c_photon_map
{
public:
	c_photon_map(long expected_photon_count)
	{
		s_photon dummy;

		dummy.axis = _photon_axis_invalid;
		m_photon_map.push_back(dummy);
		m_photon_count = 0;
		m_bounds = *global_null_rectangle3d;
	}

	void add_photon(real_point3d const *position, real_euler_angles2d const *direction, real_euler_angles2d const *normal, real_rgb_radiance const *power, short light_index);
	void balance();
	void radiance_estimate(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal, real_rgb_radiance *radiance, real power_per_photon);

	/* sets the bits of the lights that have photons near the point */
	void find_lights_near_point(real radius, real_point3d const *point, unsigned long *light_bitvector);

	real_rectangle3d const *get_bounds() const
	{
		return &m_bounds;
	}

private:
	long collect_photons(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal);
	void find_photons_non_recursive(long photon_index, long *found_count);
	void find_lights_non_recursive(long photon_index, long *found_count);

	c_photon_array m_photon_map;
	long m_photon_count;
	real_rectangle3d m_bounds;
};

#endif // __PHOTON_MAP_H__
