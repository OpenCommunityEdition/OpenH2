/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_portals.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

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
