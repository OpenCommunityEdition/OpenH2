#ifndef __SIMULATION_GAME_ENTITIES_H__
#define __SIMULATION_GAME_ENTITIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_simulation_entity_type
{
	_simulation_entity_type_slayer_engine_globals = 0,
	_simulation_entity_type_ctf_engine_globals,
	_simulation_entity_type_oddball_engine_globals,
	_simulation_entity_type_king_engine_globals,
	_simulation_entity_type_territories_engine_globals,
	_simulation_entity_type_juggernaut_engine_globals,
	_simulation_entity_type_game_engine_player,
	_simulation_entity_type_game_statborg,
	_simulation_entity_type_breakable_surface_group,
	_simulation_entity_type_unit,
	_simulation_entity_type_item,
	_simulation_entity_type_generic,
	_simulation_entity_type_vehicle,
	_simulation_entity_type_projectile,
	_simulation_entity_type_weapon,
	_simulation_entity_type_parented_vehicle,
	_simulation_entity_type_device,
	k_simulation_entity_type_count
};

/* ---------- prototypes */

bool simulation_entity_indices_are_equivalent(long entity1_index, long entity2_index);
void simulation_entity_delete(long entity_index, long object_index);
long simulation_entity_create(long entity_type, long object_index);
bool simulation_entity_create_collection(long entity_count, long const *entity_types, long const *object_indices, long *out_entity_indices);
void simulation_entity_update(long entity_index, long object_index, unsigned long flags);
void simulation_entity_force_update(long entity_index, long object_index, unsigned long flags);
void simulation_entity_object_detatch(long entity_index);
long simulation_entity_type_from_object_creation(long object_definition_index, bool top_level);
long simulation_entity_type_from_game_engine();
char const *simulation_entity_type_get_name(long entity_type);

#endif // __SIMULATION_GAME_ENTITIES_H__
