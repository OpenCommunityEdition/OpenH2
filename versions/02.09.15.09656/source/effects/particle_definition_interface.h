#ifndef __PARTICLE_DEFINITION_INTERFACE_H__
#define __PARTICLE_DEFINITION_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct effect_location_definition;
struct s_shader_postprocess_definition_new;
class c_particle_definition;
class c_particle_location;
class c_particle_model_definition;
class c_particle_system;
class c_particle_system_definition;

/* ---------- classes */

/* What the particle systems see of the definition of a particle, be it a sprite or a model. */
class c_particle_definition_interface
{
public:
	/* The result is shared: it is good until the next call for the same kind of definition. */
	static c_particle_definition_interface const *get(long tag_index);

	virtual long get_collision_effect_type(void) const = 0;
	virtual long get_collision_effect(void) const = 0;
	virtual long get_death_effect_type(void) const = 0;
	virtual long get_death_effect(void) const = 0;
	virtual long get_birth_effect_type(void) const = 0;
	virtual long get_birth_effect(void) const = 0;
	virtual long get_attached_system_count(void) const = 0;
	virtual c_particle_system_definition const *get_attached_system_definition(long index) const = 0;
	virtual long get_effect_location_count(void) const = 0;
	virtual effect_location_definition const *get_effect_locations(void) const = 0;
	virtual s_shader_postprocess_definition_new const *get_postprocess_definition(void) const = 0;
	virtual void render(c_particle_system const *system, c_particle_location const *location, long layer_index, long pass_index) const = 0;
	virtual bool get_has_sweetener(void) const = 0;
	virtual bool get_particle_dies_at_rest(void) const = 0;
	virtual bool get_particle_dies_on_structure_collision(void) const = 0;
	virtual bool get_particle_dies_on_media_collision(void) const = 0;
	virtual bool get_particle_dies_on_air_collision(void) const = 0;
	virtual bool get_particle_lightmap_lit(void) const = 0;
	virtual bool get_particle_tint_from_diffuse_texture(void) const = 0;
	virtual real get_max_particle_radius(void) const = 0;

protected:
	virtual void set_tag_index(long tag_index);

	long m_tag_index;
};

class c_particle_sprite_definition_interface :
	public c_particle_definition_interface
{
public:
	virtual long get_collision_effect_type(void) const;
	virtual long get_collision_effect(void) const;
	virtual long get_death_effect_type(void) const;
	virtual long get_death_effect(void) const;
	virtual long get_birth_effect_type(void) const;
	virtual long get_birth_effect(void) const;
	virtual long get_attached_system_count(void) const;
	virtual c_particle_system_definition const *get_attached_system_definition(long index) const;
	virtual long get_effect_location_count(void) const;
	virtual effect_location_definition const *get_effect_locations(void) const;
	virtual s_shader_postprocess_definition_new const *get_postprocess_definition(void) const;
	virtual void render(c_particle_system const *system, c_particle_location const *location, long layer_index, long pass_index) const;
	virtual bool get_has_sweetener(void) const;
	virtual bool get_particle_dies_at_rest(void) const;
	virtual bool get_particle_dies_on_structure_collision(void) const;
	virtual bool get_particle_dies_on_media_collision(void) const;
	virtual bool get_particle_dies_on_air_collision(void) const;
	virtual bool get_particle_lightmap_lit(void) const;
	virtual bool get_particle_tint_from_diffuse_texture(void) const;
	virtual real get_max_particle_radius(void) const;

protected:
	virtual void set_tag_index(long tag_index);

	c_particle_definition const *m_definition;
};

class c_particle_model_definition_interface :
	public c_particle_definition_interface
{
public:
	virtual long get_collision_effect_type(void) const;
	virtual long get_collision_effect(void) const;
	virtual long get_death_effect_type(void) const;
	virtual long get_death_effect(void) const;
	virtual long get_birth_effect_type(void) const;
	virtual long get_birth_effect(void) const;
	virtual long get_attached_system_count(void) const;
	virtual c_particle_system_definition const *get_attached_system_definition(long index) const;
	virtual long get_effect_location_count(void) const;
	virtual effect_location_definition const *get_effect_locations(void) const;
	virtual s_shader_postprocess_definition_new const *get_postprocess_definition(void) const;
	virtual void render(c_particle_system const *system, c_particle_location const *location, long layer_index, long pass_index) const;
	virtual bool get_has_sweetener(void) const;
	virtual bool get_particle_dies_at_rest(void) const;
	virtual bool get_particle_dies_on_structure_collision(void) const;
	virtual bool get_particle_dies_on_media_collision(void) const;
	virtual bool get_particle_dies_on_air_collision(void) const;
	virtual bool get_particle_lightmap_lit(void) const;
	virtual bool get_particle_tint_from_diffuse_texture(void) const;
	virtual real get_max_particle_radius(void) const;

protected:
	virtual void set_tag_index(long tag_index);

	c_particle_model_definition const *m_definition;
};

#endif // __PARTICLE_DEFINITION_INTERFACE_H__
