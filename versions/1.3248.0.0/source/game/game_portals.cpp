#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_portals.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_portals.cpp"

enum
{
	MAXIMUM_MACHINE_DOOR_PORTALS_PER_STRUCTURE = 128
};

/* ---------- macros */

#define structure_portal_device_mapping_get_portal_index(portal_device_mapping, index) TAG_BLOCK_GET_ELEMENT(&(portal_device_mapping)->game_portal_to_portal_map, index, short)

/* ---------- public code */

short game_get_machine_door_portal_index(word index)
{
	structure_bsp *structure = global_structure_bsp_get();
	s_structure_portal_device_map *portal_device_mapping = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 22, structure)->portal_device_mapping, 0, s_structure_portal_device_map);

	return *match_assert_return(THIS_FILE, 24, structure_portal_device_mapping_get_portal_index(portal_device_mapping, index));
}
