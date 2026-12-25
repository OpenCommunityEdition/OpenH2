#ifndef __BREAKABLE_SURFACES_H__
#define __BREAKABLE_SURFACES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_breakable_surfaces_per_structure_bsp = 256,
	k_maximum_breakable_surfaces_per_instanced_geometry_instance = 8
};

/* ---------- forward declarations */

struct s_damage_data;

/* ---------- types */

struct s_breakable_surface_definition
{
	real maximum_vitality;
	tag_reference effect;
	tag_reference sound;
	/* c_particle_system_definition */
	tag_block particle_effects;
	real particle_density;
};

/* ---------- prototypes */

bool breakable_surface_extant(long instanced_geometry_instance_index, long breakable_surface_index);
void breakable_surface_damage(long instanced_geometry_instance_index, long breakable_surface_index, s_damage_data const *damage_data, long seed_surface_index);
byte const *breakable_surface_flags_get(long instanced_geometry_instance_index);
void breakable_surface_damage_area_of_effect(s_damage_data const *damage_data);
void breakable_surfaces_initialize(void);
void breakable_surfaces_dispose(void);
void breakable_surfaces_initialize_for_new_map(void);
void breakable_surfaces_dispose_from_old_map(void);
void breakable_surfaces_initialize_for_new_structure_bsp(void);
void breakable_surfaces_dispose_from_old_structure_bsp(void);
void breakable_surfaces_reset(void);
void breakable_surfaces_enable(bool enable);
void breakable_surfaces_initialize_for_distributed_networking(void);
long breakable_surface_group_get_entity_index(long group_index);
long breakable_surface_group_get_entity_index(long instanced_geometry_instance_index, long breakable_surface_index);
void breakable_surface_group_set_entity_index(long group_index, long entity_index);
long breakable_surface_offset_get(long instanced_geometry_instance_index, long breakable_surface_index);
long breakable_surface_group_get_index(long instanced_geometry_instance_index, long breakable_surface_index);
void distributed_client_breakable_surface_damage_effect(long instanced_geometry_instance_index, long breakable_surface_index, s_damage_data const *damage_data, long seed_surface_index);
long breakable_surface_local_index_from_group_index_and_offset(long group_index, long offset);
bool breakable_surface_get_indicies(long simulation_breakable_surface_index, long *instanced_geometry_instance_index, long *breakable_surface_index);
void breakable_surface_flags_set(long instanced_geometry_instance_index, long breakable_surface_index, bool value);
bool breakable_surface_valid(long instanced_geometry_instance_index, long breakable_surface_index, long surface_index);
void breakable_surfaces_detach_from_simulation(void);

/* ---------- globals */

extern bool breakable_surface_effect_enabled;

#endif // __BREAKABLE_SURFACES_H__
