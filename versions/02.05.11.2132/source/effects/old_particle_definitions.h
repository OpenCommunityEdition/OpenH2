#ifndef __OLD_PARTICLE_DEFINITIONS_H__
#define __OLD_PARTICLE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "shaders/old_shader_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* old_particle_definition.flags */
enum
{
	_particle_can_animate_backwards_bit = 0,
	_particle_animation_stops_at_rest_bit,
	_particle_animation_starts_on_random_frame_bit,
	_particle_animates_at_frame_time_bit,
	_particle_dies_at_rest_bit,
	_particle_dies_on_contact_with_structure_bit,
	_particle_tint_with_diffuse_texture_bit,
	_particle_dies_on_contact_with_water_bit,
	_particle_dies_on_contact_with_air_bit,
	_particle_self_illuminated_bit,
	_particle_random_u_mirror_bit,
	_particle_random_v_mirror_bit,
	NUMBER_OF_PARTICLE_DEFINITION_FLAGS
};

/* ---------- macros */

#define old_particle_definition_get(index) ((old_particle_definition *)tag_get(OLD_PARTICLE_DEFINITION_TAG, index))

/* ---------- types */

/* The particles of Halo 1, before c_particle_definition. */
struct old_particle_definition
{
	unsigned long flags;
	tag_reference bitmap;                         /* bitmap_group */
	tag_reference physics;                        /* point_physics_definition */
	tag_reference collision_material_effects;
	long unused0[1];
	real life_span_lower_bound;
	real life_span_upper_bound;
	real fade_in_time;
	real fade_out_time;
	tag_reference collision_effect;
	tag_reference death_effect;
	real minimum_pixels;
	long unused2[2];
	real initial_radius_modifier;
	real final_radius_modifier;
	long unused3[1];
	real frames_per_second_lower_bound;
	real frames_per_second_upper_bound;
	real frames_per_second_contact_deterioration;
	real lod_falloff;
	real lod_cutoff;
	long unused4[1];
	short first_sequence_index;
	short initial_sequence_count;
	short looping_sequence_count;
	short final_sequence_count;
	long unused5[2];
	real runtime_oo_width;
	short sprite_orientation;
	word pad;
	shader_effect shader;
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_group particle_old_group;
#endif

#endif // __OLD_PARTICLE_DEFINITIONS_H__
