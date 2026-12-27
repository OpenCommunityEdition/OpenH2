/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility_portal_activation.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\visibility\\visibility_portal_activation.cpp"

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
static void portal_activation_door_portal_search_for_doors(void);

/* ---------- globals */

static unsigned long *g_active_portal_bitvector;

/* ---------- public code */

void portal_activation_initialize(void)
{
	g_active_portal_bitvector = (unsigned long *)game_state_malloc("visibility active portals", NULL, k_active_portal_bitvector_size);
	match_assert(THIS_FILE, 44, g_active_portal_bitvector);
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
}

void portal_activation_dispose_from_old_structure_bsp(void)
{
	portal_activation_clear_portals();
}

void portal_activation_set_portal_active(long structure_portal_index, bool active)
{
	match_assert(THIS_FILE, 90, structure_portal_index>=0 && structure_portal_index<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE);

	BIT_VECTOR_SET_FLAG(g_active_portal_bitvector, structure_portal_index, active);
}

bool portal_activation_portal_is_active(long structure_portal_index)
{
	match_assert(THIS_FILE, 97, structure_portal_index>=0 && structure_portal_index<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE);

	return BIT_VECTOR_TEST_FLAG(g_active_portal_bitvector, structure_portal_index);
}

/* ---------- private code */

static void portal_activation_setup_portals(void)
{
	portal_activation_door_portal_search_for_doors();
	portal_activation_deactivate_all_no_way_portals();
}

static void portal_activation_deactivate_all_no_way_portals(void)
{
	structure_bsp *structure = global_structure_bsp_get();

	for (long portal_index = 0; portal_index < structure->cluster_portals.count; portal_index++)
	{
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);

		if (TEST_FLAG(portal->flags, _cluster_portal_no_way_bit))
		{
			portal_activation_set_portal_active(portal_index, false);
		}
	}
}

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

static void portal_activation_door_portal_search_for_doors(void)
{
	structure_bsp *structure = global_structure_bsp_get();
	s_structure_portal_device_map *portal_device_mapping;

	portal_activation_clear_portals();

	portal_device_mapping = TAG_BLOCK_GET_ELEMENT(&structure->portal_device_mapping, 0, s_structure_portal_device_map);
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
