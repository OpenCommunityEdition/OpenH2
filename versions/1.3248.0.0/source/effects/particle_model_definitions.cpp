#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_definitions.h"
#include "effects/particle_model_definitions.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/shader_extern_info.h"
#include "shell/shell.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"

#ifdef _XBOX
#include "cseries/system_headers.h"
#endif

#ifndef _XBOX
#include <stdio.h>
#include "architect/h2alang/h2alang.h"
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\particle_model_definitions.cpp"

enum
{
	/* The rows of the matrix that places a model. */
	k_particle_model_transform_register = 204
};

/* ---------- types */

struct s_particle_model_render_context
{
	c_particle_model_definition const *definition;
	long color_register_index;
};

/* ---------- globals */

static shader_extern_info g_particle_model_extern_info;

/* ---------- public code */

long c_particle_model_definition_interface::get_collision_effect(void) const
{
	return m_definition->m_collision_effect.index;
}

long c_particle_model_definition_interface::get_death_effect_type(void) const
{
	return m_definition->m_death_effect.group_tag;
}

c_particle_system_definition const *c_particle_model_definition_interface::get_attached_system_definition(
	long index) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_definition->m_attached_particle_systems, index, c_particle_system_definition const);
}

void c_particle_model_definition_interface::set_tag_index(
	long tag_index)
{
	c_particle_definition_interface::set_tag_index(tag_index);
	m_definition = c_particle_model_definition::get(tag_index);
}

bool c_particle_model_definition::loaded_in_cache(void) const
{
	return geometry_cache_block_load((geometry_block_info *)&m_geometry_block_info);
}
