#ifndef __PARTICLE_DEFINITIONS_H__
#define __PARTICLE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/particle_property_definitions.h"
#include "effects/particle_system_definitions.h"
#include "math/real_math_types.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_particle_random_rotation_bit = 0,
	_particle_randomly_flip_u_bit,
	_particle_randomly_flip_v_bit,
	_particle_frame_animation_one_shot_bit,
	_particle_select_random_sequence_bit,
	k_particle_flag_count
};

/* ---------- forward declarations */

class c_particle;
class c_particle_event_information;
class c_particle_system;

/* ---------- classes */

class c_particle_definition
{
public:
	enum
	{
		k_max_variables = 16
	};

	static c_particle_definition const *get(long definition_index)
	{
		return (c_particle_definition const *)tag_get(PARTICLE_DEFINITION_TAG, definition_index);
	}

	static c_particle_definition *get_modifiable(long definition_index)
	{
		return (c_particle_definition *)tag_get(PARTICLE_DEFINITION_TAG, definition_index);
	}

	real calc_radius(real const *variables) const
	{
		match_vassert("c:\\prophets\\source\\effects\\particle_definitions.h", 238, variables != NULL, "c_particle_definition::calc_radius() - invalid array passed in");

		return m_radius.evaluate(variables);
	}

	unsigned long get_particle_system_count(void) const
	{
		return m_particle_systems.count;
	}

	c_particle_system_definition const *get_particle_system_definition(unsigned long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&m_particle_systems, index, c_particle_system_definition const);
	}

	void update_variables(c_particle_system const *system, c_particle const *particle, real *variables) const;
	void render_particles(c_particle_system const *system, c_particle *particles, long shader_index, long layer_index, long pass_index, unsigned short first_particle_index, unsigned short particle_count, unsigned short max_particle_count) const;
	real calc_lifespan(real const *variables) const;
	void fire_event(c_particle_system *system, c_particle *particle, unsigned short event_index, c_particle_event_information const *information) const;
	tag_block *get_shader_parameters(void);
	tag_block const *get_shader_parameters(void) const;
	tag_block *get_runtime_postprocess_layers(long index);
	tag_block const *get_runtime_postprocess_layers(long index) const;
	long get_shader_template_index(void) const;
	long get_global_lighting_model_index(long index) const;

#ifdef TAG_BUILD
	static bool postprocess(long tag_index, bool for_editing);
#endif

private:
	unsigned long m_flags;
	byte unknown4[0x20];
	unsigned short m_billboard_type;
	byte unknown26[0x22];
	tag_reference m_shader_template;
	tag_block m_shader_parameters;                /* s_shader_parameter */
	byte unknown64[0x20];
	short m_first_sequence_index;
	short m_loop_sequence_index;
	short m_loop_count;
	short m_final_sequence_index;
	short m_secondary_first_sequence_index;
	short m_secondary_loop_sequence_index;
	short m_secondary_loop_count;
	short m_secondary_final_sequence_index;
	byte unknown94[0x14];
	tag_block m_variables;                        /* c_particle_variable_definition */
	c_particle_property m_lifespan;
	c_particle_property m_frame_index;
	c_particle_property m_rotation;
	c_particle_property m_radius;
	c_particle_property m_color;
	c_particle_property m_alpha;
	byte unknown1A4[0x80];
	tag_block m_events;                           /* c_particle_event_definition */
	tag_block m_particle_systems;                 /* c_particle_system_definition */
	tag_block m_runtime_postprocess;              /* s_shader_postprocess_global_lighting_model */
	tag_block m_runtime_global_lighting_models;   /* long */
};

#endif // __PARTICLE_DEFINITIONS_H__
