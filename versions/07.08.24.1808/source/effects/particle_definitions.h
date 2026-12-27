#ifndef __PARTICLE_DEFINITIONS_H__
#define __PARTICLE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/particle_property_definitions.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* The first ones are the same for sprites and models. */
enum
{
	_particle_random_rotation_bit = 0,
	_particle_randomly_flip_u_bit,
	_particle_randomly_flip_v_bit,
	_particle_frame_animation_one_shot_bit,
	_particle_select_random_sequence_bit,
	_particle_disable_frame_blending_bit,
	_particle_can_animate_backwards_bit,
	_particle_lightmap_lit_bit,
	_particle_tint_from_diffuse_texture_bit,
	_particle_dies_at_rest_bit,
	_particle_dies_on_structure_collision_bit,
	_particle_dies_on_media_collision_bit,
	_particle_dies_on_air_collision_bit,
	_particle_source_bitmap_vertical_bit,
	_particle_has_sweetener_bit,

	/* The bitmap has one sprite, whose corners are in the definition. */
	_particle_runtime_single_sprite_bit = 16
};

/* ---------- forward declarations */

class c_particle;
class c_particle_location;
class c_particle_state_list;
class c_particle_system;
struct s_shader_postprocess_definition_new;

/* ---------- classes */

class c_particle_definition
{
	friend class c_particle_sprite_definition_interface;

public:
	static c_particle_definition const *get(long definition_index)
	{
		return (c_particle_definition const *)tag_get(PARTICLE_DEFINITION_TAG, definition_index);
	}

#ifdef TAG_BUILD
	static c_particle_definition *get_writable(long definition_index)
	{
		return (c_particle_definition *)tag_get(PARTICLE_DEFINITION_TAG, definition_index);
	}

	static void construct(c_particle_definition *definition);
	static bool postprocess(long tag_index, bool for_editing);
	void calculate_runtime_sprite(void);
	void set_shader_template(char const *name);
	long get_vertex_shader_index(void) const;

	unsigned short get_billboard_type(void) const
	{
		return m_billboard_type;
	}

	tag_reference *get_shader_template(void)
	{
		return &m_shader_template;
	}

	/* the name is a guess: blam.exe has a method for rasterizer_particle_group_begin that returns the long at 0x10 */
	char const *get_shader_template_name(void) const
	{
		return m_shader_template.name;
	}
#endif

	void render_particles(c_particle_system const *system, c_particle_location const *location, long shader_index, long layer_index, long pass_index) const;
	tag_block *get_shader_parameters(void);
	tag_block const *get_shader_parameters(void) const;
	s_shader_postprocess_definition_new const *get_postprocess_definition(void) const;

private:
	static void render_callback(c_particle const *particle, c_particle_state_list *particle_states, real_point3d const &position, real_vector3d const &direction, real scale, real_argb_color const &tint_color, void *user_data);

	unsigned long m_flags;
	unsigned short m_billboard_type;
	byte unknown6[0x2];
	short m_first_sequence_index;
	short m_sequence_count;
	tag_reference m_shader_template;
	tag_block m_shader_parameters;
	c_particle_property m_color;
	c_particle_property m_alpha;
	c_particle_property m_scale;
	c_particle_property m_rotation;
	c_particle_property m_frame_index;
	tag_reference m_collision_effect;
	tag_reference m_death_effect;
	tag_block m_locations;
	tag_block m_attached_particle_systems;
	tag_block m_postprocess_definition;
#ifdef TAG_BUILD
	long m_unknown_flags;
#else
	byte unknown94[0x4];
#endif
	unsigned long m_used_particle_states;
	real_vector4d m_sprite_corner;
	real_rectangle2d m_sprite_bounds;
};

#endif // __PARTICLE_DEFINITIONS_H__
