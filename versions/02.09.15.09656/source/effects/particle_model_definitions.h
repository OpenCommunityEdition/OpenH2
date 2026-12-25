#ifndef __PARTICLE_MODEL_DEFINITIONS_H__
#define __PARTICLE_MODEL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "effects/particle_property_definitions.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

class c_particle;
class c_particle_location;
class c_particle_state_list;
class c_particle_system;

/* ---------- classes */

/* One of the models of a definition: a range of its indices. */
class c_particle_model
{
public:
	unsigned short get_index_start(void) const
	{
		return m_index_start;
	}

	unsigned short get_index_count(void) const
	{
		return m_index_count;
	}

private:
	byte unknown0[0x4];
	unsigned short m_index_start;
	unsigned short m_index_count;
};

class c_particle_model_definition
{
	friend class c_particle_model_definition_interface;

public:
	enum
	{
		_orientation_screen_facing = 0,
		_orientation_parallel_to_direction,
		_orientation_perpendicular_to_direction,
		_orientation_vertical,
		_orientation_horizontal,
		k_orientation_count
	};

	static c_particle_model_definition const *get(long definition_index)
	{
		return (c_particle_model_definition const *)tag_get(PARTICLE_MODEL_DEFINITION_TAG, definition_index);
	}

	void render_particles(c_particle_system const *system, c_particle_location const *location, long shader_index, long layer_index, long pass_index) const;
	bool loaded_in_cache(void) const;

	rasterizer_vertex_buffer const *get_vertex_buffer(void) const
	{
		return &get_cached_data()->vertex_buffer;
	}

	c_particle_model const &get_model(long model_index) const
	{
		return *TAG_BLOCK_GET_ELEMENT(&m_models, model_index, c_particle_model const);
	}

	unsigned short const *get_indices(void) const
	{
		return (unsigned short const *)m_indices.address;
	}

private:
	struct s_cached_data
	{
		rasterizer_vertex_buffer vertex_buffer;
	};

	static void render_callback(c_particle const *particle, c_particle_state_list *particle_states, real_point3d const &position, real_vector3d const &direction, real scale, real_argb_color const &tint_color, void *user_data);
	s_cached_data *get_cached_data(void) const;

	unsigned long m_flags;
	long m_orientation;
	byte unknown8[0x10];
	tag_reference m_shader;
	c_particle_property m_scale_x;
	c_particle_property m_scale_y;
	c_particle_property m_scale_z;
	c_particle_property m_rotation;
	tag_reference m_collision_effect;
	tag_reference m_death_effect;
	tag_block m_locations;
	tag_block m_attached_particle_systems;
	tag_block m_models;
	tag_block m_vertices;
	tag_block m_indices;
	tag_block m_cached_data;
	geometry_block_info m_geometry_block_info;
	byte unknownC4[0x14];
	unsigned long m_used_particle_states;
	byte unknownDC[0x4];
};

#endif // __PARTICLE_MODEL_DEFINITIONS_H__
