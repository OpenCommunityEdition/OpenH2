#ifndef __PARTICLE_EVENT_DEFINITIONS_H__
#define __PARTICLE_EVENT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* The events of a particle definition. */
enum
{
	_particle_event_death = 0,
	_particle_event_birth,
	_particle_event_collision,
	_particle_event_user,
	_particle_event_broken_link,
	k_particle_event_count
};

/* ---------- forward declarations */

class c_particle;
class c_particle_system;

/* ---------- classes */

class c_particle_event_information
{
public:
	enum
	{
		_marker_normal = 0,
		_marker_incident,
		_marker_negative_incident,
		_marker_reflection,
		_marker_gravity,
		k_marker_count
	};

	void initialize_collision_event(real_point3d const *position, real_vector3d const *direction, real_vector3d const *normal, long material_index);
	static string_id const *get_marker_names(void);

	real_vector3d const *get_marker_vectors(void) const
	{
		return m_marker_vectors;
	}

	real_point3d const *get_marker_point(void) const
	{
		return &m_marker_point;
	}

	long get_material_index(void) const
	{
		return m_material_index;
	}

private:
	real_vector3d m_marker_vectors[k_marker_count];
	real_point3d m_marker_point;
	long m_material_index;
};

class c_particle_action_definition
{
public:
	enum
	{
		_action_fire_particle_event = 0,
		_action_kill,
		_action_spawn_system,
		_action_play_effect,
		_action_fire_attached_system_event,
		_action_fire_system_event,
		k_action_count
	};

	enum
	{
		_action_kill_orphan_children_bit = 0,
		k_action_kill_flag_count
	};

	enum
	{
		k_maximum_actions_per_event = 16
	};

	void run(c_particle_system *system, c_particle *particle, c_particle_event_information const *information) const;
	void run(c_particle_system *system) const;

private:
	void spawn_effect(c_particle const *particle, c_particle_event_information const *information) const;
	void spawn_sound(c_particle const *particle, c_particle_event_information const *information) const;
	void spawn_material_effect(c_particle const *particle, c_particle_event_information const *information) const;

	unsigned short m_type;
	unsigned short m_kill_flags;
	short m_particle_system_index;
	unsigned short m_pad2;
	tag_reference m_effect;
};

class c_particle_event_definition
{
public:
	enum
	{
		k_event_type_count = k_particle_event_count
	};

	void run(c_particle_system *system, c_particle *particle, c_particle_event_information const *information) const;
	void run(c_particle_system *system) const;

#ifdef TAG_BUILD
	static char *format_proc(long tag_index, tag_block *block, long event_index, char *string);
#endif

private:
	byte unknown0[0x14];
	tag_block m_actions;                          /* c_particle_action_definition */
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition particle_event_block;
#endif

#endif // __PARTICLE_EVENT_DEFINITIONS_H__
