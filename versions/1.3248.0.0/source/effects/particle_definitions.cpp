#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "effects/effect_definitions.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_definitions.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#ifdef _XBOX
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#endif
#include "render/render.h"
#include "render/render_submit.h"
#include "render/shader_extern_info.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"

/* ---------- constants */

/* How one particle shows its sprite. */
enum
{
	_particle_flip_u_bit = 0,
	_particle_flip_v_bit
};

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\particle_definitions.cpp"

/* ---------- types */

struct s_particle_render_context
{
	c_particle_definition const *definition;
	bitmap_group const *bitmap_group;
	bitmap_group_sequence const *bitmap_sequence;
	real aspect_ratio;
};

/* ---------- globals */

#ifdef _XBOX
static shader_extern_info g_particle_extern_info;
#endif

/* ---------- public code */

long c_particle_sprite_definition_interface::get_death_effect_type(void) const
{
	return m_definition->m_death_effect.group_tag;
}

long c_particle_sprite_definition_interface::get_attached_system_count(void) const
{
	return m_definition->m_attached_particle_systems.count;
}

c_particle_system_definition const *c_particle_sprite_definition_interface::get_attached_system_definition(
	long index) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_definition->m_attached_particle_systems, index, c_particle_system_definition const);
}

long c_particle_sprite_definition_interface::get_effect_location_count(void) const
{
	return m_definition->m_locations.count;
}

effect_location_definition const *c_particle_sprite_definition_interface::get_effect_locations(void) const
{
	return (effect_location_definition const *)tag_block_get_address(&m_definition->m_locations);
}

real c_particle_sprite_definition_interface::get_max_particle_radius(void) const
{
	c_function_definition const &definition = m_definition->m_scale.get_function();
	real range_min = definition.get_clamp_range_min();
	real range_max = definition.get_clamp_range_max();

	return MAX(range_min, range_max);
}

void c_particle_sprite_definition_interface::set_tag_index(
	long tag_index)
{
	c_particle_definition_interface::set_tag_index(tag_index);
	m_definition = c_particle_definition::get(tag_index);
}
