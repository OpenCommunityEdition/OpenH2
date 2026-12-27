#ifndef __PHOTON_MAP_H__
#define __PHOTON_MAP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"

#include <limits.h>
#include <math.h>
#include <vector>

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
	k_photon_map_initial_photon_count = 500000,
	k_maximum_photon_memory = 900 * 1024 * 1024,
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

		match_assert("c:\\prophets\\source\\tool\\lightmaps\\photon_map.h", 52, m_pitch!=CHAR_MIN);
		match_assert("c:\\prophets\\source\\tool\\lightmaps\\photon_map.h", 53, m_yaw!=CHAR_MIN);

		match_assert("c:\\prophets\\source\\tool\\lightmaps\\photon_map.h", 55, vector_table);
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
	void set(real_rgb_color const *color)
	{
		real maximum = MAX(color->red, MAX(color->green, color->blue));

		if (maximum < 1e-32)
		{
			m_value = 0;
		}
		else
		{
			int exponent;
			real scale = frexp(maximum, &exponent) * 256.0 / maximum;

			m_value = (((((exponent - 128) << 8 | (long)(scale * color->red)) << 8) | (long)(scale * color->green)) << 8) | (long)(scale * color->blue);
		}
	}

	void get(real_rgb_color *color)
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
			double scale = ldexp(1.0 / 256.0, exponent - 128);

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
	byte axis;
	byte bounce_count;
};

struct s_found_photon
{
	s_photon *photon;
	real distance_squared;
};

/* The photons of a cluster in a balanced kd-tree: the children of photon n are photons 2n and 2n+1, photon 0 is not used. */
class c_photon_map
{
public:
	c_photon_map(long photon_count)
	{
		s_photon dummy;

		dummy.axis = _photon_axis_invalid;
		m_photon_map.reserve(photon_count);
		m_photon_map.push_back(dummy);
		m_photon_count = 0;
	}

	void add_photon(real_point3d const *position, real_euler_angles2d const *direction, real_euler_angles2d const *normal, real_rgb_color const *power, byte bounce_count);
	void balance();

	long get_photon_count() const
	{
		return m_photon_map.size();
	}

private:
	friend class c_photon_map_group;

	void find_photons_non_recursive(long photon_index, long *found_count);

	std::vector<s_photon> m_photon_map;
	std::vector<s_photon> m_balanced_photons;
	long m_photon_count;
	real_rectangle3d m_bounds;
};

/* A photon map for each cluster and one for the photons outside of all clusters. */
class c_photon_map_group
{
public:
	c_photon_map_group() :
		m_extra_photon_map(k_photon_map_initial_photon_count)
	{
		m_photon_count = 0;
		m_maximum_photon_count = k_maximum_photon_memory / sizeof(s_photon);
	}

	void add_photon(real_point3d const *position, real_euler_angles2d const *direction, real_euler_angles2d const *normal, real_rgb_color const *power, byte bounce_count, long cluster_index);
	void balance();
	void radiance_estimate(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal, real_rgb_color *radiance);
	void incident_radiosity_vector(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal, real_vector3d *incident_vector, real *intensity);

private:
	long collect_photons(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal);

	std::vector<c_photon_map *> m_photon_maps;
	std::vector<s_found_photon> m_found_photons;
	c_photon_map m_extra_photon_map;
	long m_maximum_photon_count;
	long m_photon_count;
};

#endif // __PHOTON_MAP_H__
