/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "game/game_portals.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_audibility.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility_portal_activation.h"

/* ---------- constants */

#define THIS_FILE "..\\visibility\\visibility_portal_activation.cpp"

enum
{
	k_active_portal_bitvector_size = BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE) * sizeof(unsigned long)
};

/* ---------- types */

struct s_structure_portal_device_machine_association
{
	c_object_identifier object_identifier;
	short first_game_portal_index;
	word game_portal_index_count;
};

/* ---------- prototypes */

static void portal_activation_setup_portals(void);
static void portal_activation_deactivate_all_no_way_portals(void);
static void portal_activation_clear_portals(void);
#ifdef TAG_BUILD
void portal_activation_initialize_for_saved_game(long game_state_proc_flags);
#endif
static void portal_activation_door_portal_search_for_doors(void);
#ifdef TAG_BUILD
static bool portal_owner_compare_function(short index1, short index2, void const *compare_data);
#endif

/* ---------- globals */

static unsigned long *g_active_portal_bitvector;

/* ---------- public code */

void portal_activation_initialize(void)
{
	g_active_portal_bitvector = (unsigned long *)game_state_malloc("visibility active portals", NULL, k_active_portal_bitvector_size);
	match_malloc_assert(THIS_FILE, 44, g_active_portal_bitvector);
}

void portal_activation_dispose(void)
{
}

void portal_activation_initialize_for_new_map(void)
{
}

void portal_activation_dispose_from_old_map(void)
{
}

void portal_activation_initialize_for_new_structure_bsp(void)
{
	csmemset(g_active_portal_bitvector, 0xFF, k_active_portal_bitvector_size);
	portal_activation_setup_portals();
#ifdef TAG_BUILD
	structure_build_machine_door_index_mapping(global_structure_bsp_get());
#endif
}

void portal_activation_dispose_from_old_structure_bsp(void)
{
	portal_activation_clear_portals();
}

void portal_activation_set_portal_active(long structure_portal_index, bool active)
{
	match_assert(THIS_FILE, 90, structure_portal_index>=0 && structure_portal_index<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE);

	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 91, g_active_portal_bitvector), structure_portal_index, active);
}

bool portal_activation_portal_is_active(long structure_portal_index)
{
	match_assert(THIS_FILE, 97, structure_portal_index>=0 && structure_portal_index<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE);

	return BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 98, g_active_portal_bitvector), structure_portal_index);
}

/* ---------- private code */

static void portal_activation_setup_portals(void)
{
#ifdef TAG_BUILD
	game_portals_reset();
#endif
	portal_activation_door_portal_search_for_doors();
	portal_activation_deactivate_all_no_way_portals();
}

static void portal_activation_deactivate_all_no_way_portals(void)
{
	structure_bsp *structure = global_structure_bsp_get();

	for (long portal_index = 0; portal_index < structure->cluster_portals.count; portal_index++)
	{
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 136, structure)->cluster_portals, portal_index, cluster_portal);

		if (TEST_FLAG(portal->flags, _cluster_portal_no_way_bit))
		{
			portal_activation_set_portal_active(portal_index, false);
		}
	}
}

#ifdef TAG_BUILD
void portal_activation_initialize_for_saved_game(long game_state_proc_flags)
{
	portal_activation_door_portal_search_for_doors();
}
#endif

static void portal_activation_clear_portals(void)
{
	c_object_iterator<device_datum> iterator;

	iterator.begin(_object_mask_machine, 0);
	while (iterator.next())
	{
		machine_datum *machine = machine_get(iterator.get_index());

		machine->machine.door_machine_first_portal_index = NONE;
		machine->machine.door_machine_portal_index_count = 0;
	}
}

#ifdef TAG_BUILD
static bool portal_owner_compare_function(short index1, short index2, void const *compare_data)
{
	c_static_array<long, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> *portal_owners = (c_static_array<long, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> *)compare_data;

	match_assert(THIS_FILE, 160, index1>=0 && index1<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE);
	match_assert(THIS_FILE, 161, index2>=0 && index2<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE);

	return (*portal_owners)[index1] > (*portal_owners)[index2];
}

/* Finds the nearest door that covers each door portal, and numbers the portals of each door in a row. */
static void portal_activation_door_portal_search_for_doors(void)
{
	structure_bsp *structure = global_structure_bsp_get();
	c_static_array<long, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> portal_machine_owners;

	portal_activation_clear_portals();
	portal_machine_owners.set_all(NONE);

	for (long portal_index = 0; portal_index < structure->cluster_portals.count; portal_index++)
	{
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 203, structure)->cluster_portals, portal_index, cluster_portal);

		if (TEST_FLAG(portal->flags, _cluster_portal_door_bit))
		{
			long best_object_index = NONE;
			real best_distance = REAL_MAX;

			for (long side_index = 0; side_index < 2; side_index++)
			{
				long cluster_index = portal->cluster_indices[side_index];
				long state;

				for (long object_index = cluster_get_first_collideable_object(&state, cluster_index);
					object_index != NONE;
					object_index = cluster_get_next_collideable_object(&state))
				{
					object_datum *object = object_get(object_index);
					e_object_type object_type = object->object.object_identifier.get_type();

					if (object_type == _object_type_machine)
					{
						machine_datum *machine = machine_get(object_index);
						machine_definition *machine_definition = machine_definition_get(machine->definition_index);
						match_assert(THIS_FILE, 224, machine_definition);

						if (machine_definition->machine.type == _machine_door)
						{
							real_point3d center;
							real radius;

							object_get_bounding_sphere(object_index, &center, &radius);

							if (point_in_sphere(&portal->centroid, &center, portal->bounding_radius + radius) &&
								sphere_intersects_cluster_portal(structure, portal_index, &center, radius) &&
								distance3d(&center, &portal->centroid) < best_distance)
							{
								best_distance = distance3d(&center, &portal->centroid);
								best_object_index = object_index;
							}
						}
					}
				}
			}

			portal_machine_owners[portal_index] = best_object_index;
		}
	}

	c_static_array<short, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> sorted_portal_machine_owners;
	s_structure_portal_device_map *portal_device_mapping = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 254, structure)->portal_device_mapping, 0, s_structure_portal_device_map);
	tag_block_resize(&portal_device_mapping->device_to_portal_map, 0);
	tag_block_resize(&portal_device_mapping->game_portal_to_portal_map, 0);

	for (short portal_index = 0; portal_index < MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE; portal_index++)
	{
		sorted_portal_machine_owners[portal_index] = portal_index;
	}

	qsort_2byte(sorted_portal_machine_owners.get_elements(), MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE, portal_owner_compare_function, &portal_machine_owners);

	long last_owner_index = LONG_MIN;

	for (short sorted_index = 0; sorted_index < MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE; sorted_index++)
	{
		long portal_owner = portal_machine_owners[sorted_portal_machine_owners[sorted_index]];

		if (portal_owner != NONE)
		{
			word portal_block_index = UNSIGNED_SHORT_MAX;

			if (game_portals_add_machine_door_portal(sorted_portal_machine_owners[sorted_index], &portal_block_index))
			{
				match_assert(THIS_FILE, 277, portal_owner>=last_owner_index);

				portal_activation_set_portal_active(sorted_portal_machine_owners[sorted_index], false);

				if (portal_owner != last_owner_index)
				{
					long association_index = tag_block_add_element(&portal_device_mapping->device_to_portal_map);

					if (association_index != NONE)
					{
						machine_datum *machine = machine_get(portal_owner);
						machine_definition *machine_definition = machine_definition_get(machine->definition_index);
						s_structure_portal_device_machine_association *association = TAG_BLOCK_GET_ELEMENT(&portal_device_mapping->device_to_portal_map, association_index, s_structure_portal_device_machine_association);

						association->object_identifier = machine->object.object_identifier;
						association->first_game_portal_index = portal_block_index;
						association->game_portal_index_count = 1;
						machine->machine.door_machine_first_portal_index = association->first_game_portal_index;
						machine->machine.door_machine_portal_index_count = association->game_portal_index_count;

						match_assert(THIS_FILE, 301, machine->machine.door_machine_first_portal_index>=0 && machine->machine.door_machine_first_portal_index<portal_device_mapping->game_portal_to_portal_map.count);
						match_assert(THIS_FILE, 303, machine->machine.door_machine_first_portal_index + machine->machine.door_machine_portal_index_count<= portal_device_mapping->game_portal_to_portal_map.count);

						if (fabs(machine_definition->machine.door_occlusion_lower_bound - machine_definition->machine.door_occlusion_upper_bound) < k_real_epsilon)
						{
							error(
								_error_category_sound,
								_error_silent,
								"'%s.%s' will occlude but does not have a valid occlusion range [%.2f, %.2f]",
								tag_get_name(machine->definition_index),
								tag_group_get(tag_get_group_tag(machine->definition_index))->name,
								machine_definition->machine.door_occlusion_lower_bound,
								machine_definition->machine.door_occlusion_upper_bound);
						}
					}
					else
					{
						error(_error_silent, "ran out of device to portal mappings");
					}

					last_owner_index = portal_owner;
				}
				else
				{
					s_structure_portal_device_machine_association *association = TAG_BLOCK_GET_ELEMENT(&portal_device_mapping->device_to_portal_map, portal_device_mapping->device_to_portal_map.count - 1, s_structure_portal_device_machine_association);

					association->game_portal_index_count++;
					machine_datum *machine = machine_get(portal_owner);

					machine->machine.door_machine_portal_index_count = association->game_portal_index_count;
				}
			}
			else
			{
				error(_error_silent, "couldn't add_machine_door_portal_index");
			}
		}
	}
}
#else
static void portal_activation_door_portal_search_for_doors(void)
{
	structure_bsp *structure = global_structure_bsp_get();
	s_structure_portal_device_map *portal_device_mapping;

	portal_activation_clear_portals();

	portal_device_mapping = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 343, structure)->portal_device_mapping, 0, s_structure_portal_device_map);
	match_assert(THIS_FILE, 344, portal_device_mapping);
	for (long association_index = 0; association_index < portal_device_mapping->device_to_portal_map.count; association_index++)
	{
		s_structure_portal_device_machine_association *portal_device_association = TAG_BLOCK_GET_ELEMENT(&portal_device_mapping->device_to_portal_map, association_index, s_structure_portal_device_machine_association);
		c_object_iterator<device_datum> iterator;

		iterator.begin(_object_mask_machine, 0);
		while (iterator.next())
		{
			machine_datum *machine = machine_get(iterator.get_index());

			if (portal_device_association->object_identifier.is_equal(&machine->object.object_identifier))
			{
				machine->machine.door_machine_first_portal_index = portal_device_association->first_game_portal_index;
				machine->machine.door_machine_portal_index_count = portal_device_association->game_portal_index_count;
				break;
			}
		}
	}
}
#endif
