#ifndef __PARTICLE_SYSTEM_DEFINITIONS_H__
#define __PARTICLE_SYSTEM_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- classes */

class c_particle_system_definition
{
public:
	enum
	{
		k_maximum_particle_systems_per_block = 32
	};

	enum
	{
		_particle_system_looping_bit = 0,
		_particle_system_glow_bit,
		k_particle_system_flag_count
	};

	enum
	{
		_coordinate_system_world = 0,
		_coordinate_system_local,
		_coordinate_system_parent,
		k_coordinate_system_count
	};

	bool get_allowed_to_create(void) const
	{
		return true;
	}

	bool get_valid(void) const
	{
		return m_emitter.index != NONE && m_particle.index != NONE;
	}

	real get_start_offset(void) const
	{
		return m_start_offset;
	}

	unsigned short get_coordinate_system(void) const
	{
		return m_coordinate_system;
	}

	unsigned short get_environment(void) const
	{
		return m_environment;
	}

	unsigned short get_disposition(void) const
	{
		return m_disposition;
	}

	unsigned short get_camera_mode(void) const
	{
		return m_camera_mode;
	}

	real_vector3d const &get_emitter_offset(void) const
	{
		return m_emitter_offset;
	}

	long get_location_index(void) const
	{
		return m_location_index;
	}

	long get_emitter_def(void) const
	{
		return m_emitter.index;
	}

	long get_particle_def(void) const
	{
		return m_particle.index;
	}

	bool get_looping(void) const
	{
		return TEST_FLAG(m_flags, _particle_system_looping_bit);
	}

	bool get_glow(void) const
	{
		return TEST_FLAG(m_flags, _particle_system_glow_bit);
	}

	char const *get_name(void) const
	{
		return m_name;
	}

private:
	char m_name[0x20];
	real m_start_offset;
	unsigned short m_coordinate_system;
	unsigned short m_environment;
	unsigned short m_disposition;
	unsigned short m_camera_mode;
	real_vector3d m_emitter_offset;
	long m_location_index;
	tag_reference m_emitter;
	tag_reference m_particle;
	unsigned long m_flags;
	unsigned long m_unused_pad;
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition particle_system_definition_block;
#endif

#endif // __PARTICLE_SYSTEM_DEFINITIONS_H__
