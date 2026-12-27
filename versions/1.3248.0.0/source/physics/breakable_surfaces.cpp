#include "mcc/vista.h"
#include <string.h>

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cache/cache_files.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "game/game.h"
#include "game/materials.h"
#include "math/convex_hulls.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "networking/network_event.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "physics/breakable_surface_keys.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "sound/game_sound.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\breakable_surfaces.cpp"

enum
{
	MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO = 16
};

enum
{
	k_maximum_distributed_networking_breakable_surfaces = 256,
	k_maximum_distributed_networking_breakable_surface_groups = 8,
	k_maximum_distributed_networking_breakable_surfaces_per_group = 32
};

/* ---------- types */

struct s_breakable_surface_globals
{
	bool enabled;
	byte structure_bsp_flags[MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO][k_maximum_breakable_surfaces_per_structure_bsp / 8];
	byte instanced_geometry_instance_flags[MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO][k_maximum_instance_geometry_instances_per_structure_bsp];
};

void breakable_surface_effect(long instanced_geometry_instance_index, long breakable_surface_index, s_damage_data const *damage_data, long seed_surface_index);
long breakable_surface_list_index_get(long instanced_geometry_instance_index, long breakable_surface_index);
static long breakable_surface_list_index_to_group_index(long list_index);

s_breakable_surface_globals *breakable_surface_globals;

struct s_distributed_breakable_surface
{
	long instanced_geometry_instance_index;
	long breakable_surface_index;
};

// Partial layout inferred from MCC's surface list and group indexing.
struct s_breakable_surface_data
{
	long breakable_surface_simulation_surface_count;
	long breakable_surface_simulation_group_count;
	byte breakable_surface_structure_bsp_list_indices[k_maximum_breakable_surfaces_per_structure_bsp];
	byte breakable_surface_instance_list_indices[k_maximum_instance_geometry_instances_per_structure_bsp][k_maximum_breakable_surfaces_per_instanced_geometry_instance];
	long breakable_surface_group_entity_indices[k_maximum_distributed_networking_breakable_surface_groups];
	s_distributed_breakable_surface breakable_surface_list[k_maximum_distributed_networking_breakable_surfaces];
};

s_breakable_surface_data breakable_surface_data;

void breakable_surfaces_destroy_distributed_networking_groups();

/* ---------- public code */

void breakable_surfaces_enable(bool enable)
{
	match_assert(THIS_FILE, 178, breakable_surface_globals);

	breakable_surface_globals->enabled = enable;
}

byte const *breakable_surface_flags_get(long instanced_geometry_instance_index)
{
	match_assert(THIS_FILE, 266, breakable_surface_globals);
	match_assert(THIS_FILE, 267, global_structure_bsp_index>=0 && global_structure_bsp_index<MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO);

	if (instanced_geometry_instance_index == NONE)
	{
		return breakable_surface_globals->structure_bsp_flags[global_structure_bsp_index];
	}
	else
	{
		match_assert(THIS_FILE, 275, instanced_geometry_instance_index>=0 && instanced_geometry_instance_index<k_maximum_instance_geometry_instances_per_structure_bsp);

		return &breakable_surface_globals->instanced_geometry_instance_flags[global_structure_bsp_index][instanced_geometry_instance_index];
	}
}

bool breakable_surface_extant(long instanced_geometry_instance_index, long breakable_surface_index)
{
	match_assert(THIS_FILE, 285, breakable_surface_index==NONE || (breakable_surface_index>=0 && breakable_surface_index<(instanced_geometry_instance_index==NONE ? k_maximum_breakable_surfaces_per_structure_bsp : k_maximum_breakable_surfaces_per_instanced_geometry_instance)));

	return breakable_surface_index == NONE || BIT_VECTOR_TEST_FLAG((unsigned long const *)match_assert_return(THIS_FILE, 287, breakable_surface_flags_get(instanced_geometry_instance_index)), breakable_surface_index);
}

void breakable_surface_flags_set(long instanced_geometry_instance_index, long breakable_surface_index, bool value)
{
	if (!breakable_surface_globals->enabled)
	{
		error(_error_category_objects, _error_silent, "WARNING attempting to set a breakable surface flag when breakable surfaces are not enabled");
	}
	else
	{
		BIT_VECTOR_SET_FLAG((unsigned long *)match_assert_return(THIS_FILE, 301, breakable_surface_flags_get(instanced_geometry_instance_index)), breakable_surface_index, value);
	}
}

void distributed_client_breakable_surface_damage_effect(long instanced_geometry_instance_index, long breakable_surface_index, s_damage_data const *damage_data, long seed_surface_index)
{
	match_assert(THIS_FILE, 313, game_is_predicted());
	match_assert(THIS_FILE, 314, damage_data);

	if (breakable_surface_globals->enabled && damage_data->definition_index != NONE)
	{
		breakable_surface_effect(instanced_geometry_instance_index, breakable_surface_index, damage_data, seed_surface_index);
	}
}

/* ---------- private code */

long breakable_surface_group_get_entity_index(long group_index)
{
	long entity_index = NONE;

	if (group_index >= 0 && group_index < k_maximum_distributed_networking_breakable_surface_groups)
	{
		entity_index = breakable_surface_data.breakable_surface_group_entity_indices[group_index];
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: attempting to get an entity index with a bad group index 0x%08X", group_index));
	}

	return entity_index;
}

long breakable_surface_group_get_index(long instanced_geometry_instance_index, long breakable_surface_index)
{
	byte list_index = NONE;
	long group_index = NONE;

	match_assert(THIS_FILE, 567, breakable_surface_index==NONE || (breakable_surface_index>=0 && breakable_surface_index<(instanced_geometry_instance_index==NONE ? k_maximum_breakable_surfaces_per_structure_bsp : k_maximum_breakable_surfaces_per_instanced_geometry_instance)));

	list_index = breakable_surface_list_index_get(instanced_geometry_instance_index, breakable_surface_index);
	if (list_index != NONE)
	{
		group_index = breakable_surface_list_index_to_group_index(list_index);

		match_assert(THIS_FILE, 597, group_index < k_maximum_distributed_networking_breakable_surface_groups);
	}

	return group_index;
}

long breakable_surface_offset_get(long instanced_geometry_instance_index, long breakable_surface_index)
{
	byte list_index = NONE;

	match_assert(THIS_FILE, 616, breakable_surface_index==NONE || (breakable_surface_index>=0 && breakable_surface_index<(instanced_geometry_instance_index==NONE ? k_maximum_breakable_surfaces_per_structure_bsp : k_maximum_breakable_surfaces_per_instanced_geometry_instance)));

	list_index = breakable_surface_list_index_get(instanced_geometry_instance_index, breakable_surface_index);

	return list_index % k_maximum_distributed_networking_breakable_surfaces_per_group;
}

static long breakable_surface_list_index_to_group_index(long list_index)
{
	return list_index / k_maximum_distributed_networking_breakable_surfaces_per_group;
}

long breakable_surface_group_get_entity_index(long instanced_geometry_instance_index, long breakable_surface_index)
{
	byte list_index = NONE;
	long simulation_entity_index = NONE;

	match_assert(THIS_FILE, 544, breakable_surface_index==NONE || (breakable_surface_index>=0 && breakable_surface_index<(instanced_geometry_instance_index==NONE ? k_maximum_breakable_surfaces_per_structure_bsp : k_maximum_breakable_surfaces_per_instanced_geometry_instance)));

	list_index = breakable_surface_list_index_get(instanced_geometry_instance_index, breakable_surface_index);
	/* an original bug: a byte never equals NONE, so a surface that is not in the list (255) counts as one of the last group */
	if (list_index != NONE)
	{
		long group_index = breakable_surface_list_index_to_group_index(list_index);

		match_assert(THIS_FILE, 507, group_index < k_maximum_distributed_networking_breakable_surface_groups);

		simulation_entity_index = breakable_surface_data.breakable_surface_group_entity_indices[group_index];
	}

	return simulation_entity_index;
}

bool breakable_surface_valid(long instanced_geometry_instance_index, long breakable_surface_index, long surface_index)
{
	bool valid = false;
	collision_bsp *bsp = NULL;

	if (instanced_geometry_instance_index == NONE)
	{
		bsp = global_collision_bsp_get();
	}
	else
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();

		if (instanced_geometry_instance_index >= 0 && instanced_geometry_instance_index < structure_bsp->instanced_geometry_instances.count)
		{
			structure_instanced_geometry_instance *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, instanced_geometry_instance_index, structure_instanced_geometry_instance);
			structure_instanced_geometry_definition *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);

			bsp = &instanced_geometry_definition->bsp;
		}
	}

	if (bsp && surface_index >= 0 && surface_index < bsp->surfaces.count)
	{
		collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);

		if (TEST_BIT(surface->flags, _collision_surface_breakable_bit) && surface->breakable_surface_index == breakable_surface_index)
		{
			valid = true;
		}
	}

	return valid;
}

long breakable_surface_local_index_from_group_index_and_offset(long group_index, long offset)
{
	match_assert(THIS_FILE, 506, group_index != NONE);
	match_assert(THIS_FILE, 507, group_index < k_maximum_distributed_networking_breakable_surface_groups);
	match_assert(THIS_FILE, 508, offset != NONE);
	match_assert(THIS_FILE, 509, offset < k_maximum_distributed_networking_breakable_surfaces_per_group);

	return group_index * k_maximum_distributed_networking_breakable_surfaces_per_group + offset;
}

void breakable_surfaces_reset(void)
{
	memset(breakable_surface_globals, NONE, sizeof(s_breakable_surface_globals));
}

static void breakable_surfaces_initialize_distributed_networking_groups(void)
{
	breakable_surface_data.breakable_surface_simulation_group_count = 0;

	for (long group_index = 0; group_index < k_maximum_distributed_networking_breakable_surface_groups; group_index++)
	{
		breakable_surface_data.breakable_surface_group_entity_indices[group_index] = NONE;
	}
}

void breakable_surfaces_initialize_local_breakable_surfaces(void)
{
	for (long simulation_index = 0; simulation_index < k_maximum_distributed_networking_breakable_surfaces; simulation_index++)
	{
		breakable_surface_data.breakable_surface_list[simulation_index].breakable_surface_index = NONE;
		breakable_surface_data.breakable_surface_list[simulation_index].instanced_geometry_instance_index = NONE;
	}

	{
		long structure_bsp_surface_count = NUMBEROF(breakable_surface_data.breakable_surface_structure_bsp_list_indices);
		long instanced_geometry_instance_count = NUMBEROF(breakable_surface_data.breakable_surface_instance_list_indices);
		long instance_surface_count = NUMBEROF(breakable_surface_data.breakable_surface_instance_list_indices[0]);

		for (long surface_index = 0; surface_index < structure_bsp_surface_count; surface_index++)
		{
			breakable_surface_data.breakable_surface_structure_bsp_list_indices[surface_index] = NONE;
		}

		for (long instance_index = 0; instance_index < instanced_geometry_instance_count; instance_index++)
		{
			for (long instance_surface_index = 0; instance_surface_index < instance_surface_count; instance_surface_index++)
			{
				breakable_surface_data.breakable_surface_instance_list_indices[instance_index][instance_surface_index] = NONE;
			}
		}
	}
}

void breakable_surfaces_dispose_from_old_structure_bsp(void)
{
	breakable_surfaces_destroy_distributed_networking_groups();
	breakable_surfaces_initialize_local_breakable_surfaces();
}

long breakable_surface_list_index_get(long instanced_geometry_instance_index, long breakable_surface_index)
{
	byte list_index = NONE;

	match_assert(THIS_FILE, 1013, breakable_surface_index==NONE || (breakable_surface_index>=0 && breakable_surface_index<(instanced_geometry_instance_index==NONE ? k_maximum_breakable_surfaces_per_structure_bsp : k_maximum_breakable_surfaces_per_instanced_geometry_instance)));

	if (breakable_surface_index != NONE)
	{
		if (instanced_geometry_instance_index == NONE)
		{
			list_index = breakable_surface_data.breakable_surface_structure_bsp_list_indices[breakable_surface_index];
		}
		else
		{
			match_assert(THIS_FILE, 1023, instanced_geometry_instance_index>=0 && instanced_geometry_instance_index<k_maximum_instance_geometry_instances_per_structure_bsp);

			list_index = breakable_surface_data.breakable_surface_instance_list_indices[instanced_geometry_instance_index][breakable_surface_index];
		}
	}

	return list_index;
}

bool breakable_surface_get_indicies(long simulation_breakable_surface_index, long *instanced_geometry_instance_index, long *breakable_surface_index)
{
	bool result = false;

	match_assert(THIS_FILE, 630, instanced_geometry_instance_index);
	match_assert(THIS_FILE, 631, breakable_surface_index);

	if (simulation_breakable_surface_index != NONE && simulation_breakable_surface_index < k_maximum_distributed_networking_breakable_surfaces)
	{
		*instanced_geometry_instance_index = breakable_surface_data.breakable_surface_list[simulation_breakable_surface_index].instanced_geometry_instance_index;
		*breakable_surface_index = breakable_surface_data.breakable_surface_list[simulation_breakable_surface_index].breakable_surface_index;
		result = *instanced_geometry_instance_index != NONE || *breakable_surface_index != NONE;
	}

	return result;
}

void breakable_surfaces_initialize(void)
{
	match_assert(THIS_FILE, 127, !breakable_surface_globals);

	breakable_surface_globals = (s_breakable_surface_globals *)game_state_malloc("breakable surface breakable_surface_globals", NULL, sizeof(s_breakable_surface_globals));
	breakable_surfaces_initialize_distributed_networking_groups();
}

void breakable_surfaces_detach_from_simulation(void)
{
	breakable_surfaces_initialize_distributed_networking_groups();
}

long simulation_gamestate_entity_get_simulation_entity_index(long gamestate_index);
void simulation_entity_delete(long entity_index, long object_index, long gamestate_index);
void simulation_gamestate_entity_delete(long gamestate_index);

void breakable_surfaces_destroy_distributed_networking_groups(void)
{
	for (long group_index = 0; group_index < NUMBEROF(breakable_surface_data.breakable_surface_group_entity_indices); group_index++)
	{
		long gamestate_index = breakable_surface_data.breakable_surface_group_entity_indices[group_index];

		if (gamestate_index != NONE && !game_is_predicted())
		{
			if (!game_is_playback())
			{
				long entity_index = simulation_gamestate_entity_get_simulation_entity_index(gamestate_index);
				if (entity_index == NONE)
				{
					NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:action game engine globals [gamestate index 0x%08X] has no entity to delete", gamestate_index));
				}
				else
				{
					simulation_entity_delete(entity_index, group_index, gamestate_index);
				}
			}
			simulation_gamestate_entity_delete(gamestate_index);
		}
		breakable_surface_data.breakable_surface_group_entity_indices[group_index] = NONE;
	}

	breakable_surface_data.breakable_surface_simulation_group_count = 0;
}

void breakable_surfaces_create_distributed_networking_groups();

void breakable_surfaces_initialize_for_distributed_networking(void)
{
	match_assert(THIS_FILE, 198, game_is_distributed());

	breakable_surfaces_destroy_distributed_networking_groups();
	breakable_surfaces_create_distributed_networking_groups();
}

void breakable_surfaces_initialize_for_new_structure_bsp(void)
{
	if (game_is_distributed())
	{
		breakable_surfaces_initialize_for_distributed_networking();
	}
}

void breakable_surfaces_initialize_for_new_map(void)
{
	breakable_surfaces_reset();
}

void breakable_surfaces_dispose(void)
{
}

void breakable_surfaces_dispose_from_old_map(void)
{
}

bool simulation_gamestate_indices_are_equivalent(long gamestate_index, long other_gamestate_index);

void breakable_surface_group_set_entity_index(long group_index, long gamestate_index)
{
	if (group_index >= 0 && group_index < k_maximum_distributed_networking_breakable_surface_groups)
	{
		long existing_gamestate_index = breakable_surface_data.breakable_surface_group_entity_indices[group_index];

		if (gamestate_index != NONE && existing_gamestate_index != NONE)
		{
			match_assert(THIS_FILE, 594, simulation_gamestate_indices_are_equivalent(gamestate_index, existing_gamestate_index));
		}

		breakable_surface_data.breakable_surface_group_entity_indices[group_index] = gamestate_index;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: attempting to set an entity index with a bad group index 0x%08X", group_index));
	}
}

static void breakable_surface_list_index_set(long instanced_geometry_instance_index, long breakable_surface_index, long list_index)
{
	if (instanced_geometry_instance_index == NONE)
	{
		breakable_surface_data.breakable_surface_structure_bsp_list_indices[breakable_surface_index] = list_index;
	}
	else
	{
		match_assert(THIS_FILE, 1043, instanced_geometry_instance_index>=0 && instanced_geometry_instance_index<k_maximum_instance_geometry_instances_per_structure_bsp);

		breakable_surface_data.breakable_surface_instance_list_indices[instanced_geometry_instance_index][breakable_surface_index] = list_index;
	}

	breakable_surface_data.breakable_surface_list[list_index].breakable_surface_index = breakable_surface_index;
	breakable_surface_data.breakable_surface_list[list_index].instanced_geometry_instance_index = instanced_geometry_instance_index;
}

void register_breakable_surface_in_simulation(long instanced_geometry_instance_index, long breakable_surface_index, long simulation_breakable_surface_index, bool groups_created[])
{
	long group_index = breakable_surface_list_index_to_group_index(simulation_breakable_surface_index);

	match_assert(THIS_FILE, 1070, simulation_breakable_surface_index < k_maximum_distributed_networking_breakable_surfaces);
	match_assert(THIS_FILE, 1071, group_index < k_maximum_distributed_networking_breakable_surface_groups);

	breakable_surface_list_index_set(instanced_geometry_instance_index, breakable_surface_index, simulation_breakable_surface_index);

	if (!groups_created[group_index])
	{
		long *group_count = &breakable_surface_data.breakable_surface_simulation_group_count;

		simulation_action_breakable_surface_group_create(group_index);
		groups_created[group_index] = true;
		(*group_count)++;

		if (game_is_predicted())
		{
			breakable_surface_group_set_entity_index(group_index, group_index);
		}
	}
}

void breakable_surfaces_create_distributed_networking_groups(void)
{
	collision_bsp *bsp = global_collision_bsp_get();
	structure_bsp const *structure = global_structure_bsp_get();
	long next_list_index = 0;
	bool groups_created[k_maximum_distributed_networking_breakable_surface_groups] = { false };

	for (long surface_index = 0; surface_index < bsp->surfaces.count; surface_index++)
	{
		collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);

		if (TEST_BIT(surface->flags, _collision_surface_breakable_bit) && breakable_surface_group_get_entity_index(NONE, surface->breakable_surface_index) == NONE)
		{
			register_breakable_surface_in_simulation(NONE, surface->breakable_surface_index, next_list_index, groups_created);
			next_list_index++;
		}
	}

	for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1133, structure)->clusters, cluster_index, structure_cluster);

		for (long cluster_instance_index = 0; cluster_instance_index < cluster->instanced_geometry_indices.count; cluster_instance_index++)
		{
			long instanced_geometry_instance_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1137, cluster)->instanced_geometry_indices, cluster_instance_index, short);
			structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instanced_geometry_instance_index, structure_instanced_geometry_instance);
			match_assert(THIS_FILE, 1139, instance);
			structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

			for (long surface_index = 0; surface_index < definition->bsp.surfaces.count; surface_index++)
			{
				collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&definition->bsp.surfaces, surface_index, collision_surface);

				if (TEST_BIT(surface->flags, _collision_surface_breakable_bit) && breakable_surface_group_get_entity_index(instanced_geometry_instance_index, surface->breakable_surface_index) == NONE)
				{
					register_breakable_surface_in_simulation(instanced_geometry_instance_index, surface->breakable_surface_index, next_list_index, groups_created);
					next_list_index++;
				}
			}
		}
	}

	if (game_is_predicted())
	{
		breakable_surfaces_initialize_distributed_networking_groups();
	}

	breakable_surface_data.breakable_surface_simulation_surface_count = next_list_index;
}
