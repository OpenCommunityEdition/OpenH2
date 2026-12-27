/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_portals.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\game\\game_portals.cpp"

enum
{
	MAXIMUM_MACHINE_DOOR_PORTALS_PER_STRUCTURE = 128
};

/* ---------- public code */

short game_get_machine_door_portal_index(word machine_door_portal_index)
{
	structure_bsp *structure = global_structure_bsp_get();
	s_structure_portal_device_map *portal_device_mapping = TAG_BLOCK_GET_ELEMENT(&structure->portal_device_mapping, 0, s_structure_portal_device_map);

	return *TAG_BLOCK_GET_ELEMENT(&portal_device_mapping->game_portal_to_portal_map, machine_door_portal_index, short);
}

word game_get_machine_door_portal_indices_count(void)
{
	structure_bsp *structure = global_structure_bsp_get();
	s_structure_portal_device_map *portal_device_mapping = TAG_BLOCK_GET_ELEMENT(&structure->portal_device_mapping, 0, s_structure_portal_device_map);

	return (word)portal_device_mapping->game_portal_to_portal_map.count;
}

#ifdef TAG_BUILD

void game_portals_reset(void)
{
	structure_bsp *structure = global_structure_bsp_get();

	tag_block_delete_all_elements(&structure->portal_device_mapping);
	tag_block_resize(&structure->portal_device_mapping, 1);
}

bool game_portals_add_machine_door_portal(short portal_index, word *out_game_portal_index)
{
	structure_bsp *structure = global_structure_bsp_get();
	s_structure_portal_device_map *portal_device_mapping;
	long game_portal_index;

	match_assert(THIS_FILE, 53, IN_RANGE(portal_index, 0, structure->cluster_portals.count-1));
	match_assert(THIS_FILE, 54, out_game_portal_index);

	portal_device_mapping = TAG_BLOCK_GET_ELEMENT(&structure->portal_device_mapping, 0, s_structure_portal_device_map);
	game_portal_index = tag_block_add_element(&portal_device_mapping->game_portal_to_portal_map);
	if (game_portal_index != NONE)
	{
		*out_game_portal_index = (word)game_portal_index;
		*TAG_BLOCK_GET_ELEMENT(&portal_device_mapping->game_portal_to_portal_map, game_portal_index, short) = portal_index;

		return true;
	}

	error(_error_silent, "machine doors referenced too many portals: %d", MAXIMUM_MACHINE_DOOR_PORTALS_PER_STRUCTURE);

	return false;
}

#endif // TAG_BUILD
