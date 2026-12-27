/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_utilities.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_physics_definitions.h"

/* ---------- globals */

static TAG_DATA_DEFINITION(mopp_code_data, 0, 4, k_maximum_mopp_code_size, mopp_code_data_byte_swap_data, NULL);

GLOBAL_TAG_BLOCK(global_structure_physics_block, MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO, sizeof(global_structure_physics), NULL, NULL, NULL)
{
	{ _field_data, "mopp code", &mopp_code_data },
	FIELD_TERMINATOR
};
