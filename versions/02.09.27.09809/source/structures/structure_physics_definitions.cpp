/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/breakable_surface_keys.h"
#include "physics/havok_utilities.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_mopp_code_size = MEG
};

/* ---------- globals */

TAG_BLOCK(breakable_surface_key_table_block, (8*1024), sizeof(struct s_strucure_physics_breakable_surface_key_value), NULL, NULL, NULL)
{
	{ _field_short_integer, "*instanced geometry index" },
	{ _field_short_integer, "*breakable surface index" },
	{ _field_long_integer, "*seed surface index" },
	{ _field_real, "*x0" },
	{ _field_real, "*x1" },
	{ _field_real, "*y0" },
	{ _field_real, "*y1" },
	{ _field_real, "*z0" },
	{ _field_real, "*z1" },
	FIELD_TERMINATOR
};

static TAG_DATA_DEFINITION(mopp_code_data, 0, 4, k_maximum_mopp_code_size, mopp_code_data_byte_swap, NULL);

static tag_field structure_physics_struct_fields[] =
{
	{ _field_data, "*mopp code", &mopp_code_data },
	FIELD_PAD(4),
	{ _field_real_point3d, "*mopp bounds min" },
	{ _field_real_point3d, "*mopp bounds max" },
	{ _field_data, "*breakable surfaces mopp code", &mopp_code_data },
	{ _field_block, "breakable surfaace key table", &breakable_surface_key_table_block },
	FIELD_TERMINATOR
};

static tag_field_set global_structure_physics_struct_block_field_sets[1] =
{
	TAG_FIELD_SET_FULL(structure_physics_struct_fields, 0, NULL, 0, sizeof(s_structure_physics), 0, 0)
};

static TAG_BLOCK_DEFINITION(global_structure_physics_struct_block, "global_structure_physics_struct", 1, global_structure_physics_struct_block_field_sets, NULL, NULL, NULL, NULL, NULL);

tag_struct_definition global_structure_physics_struct = { "global_structure_physics_struct", 'spdf', "structure physics", &global_structure_physics_struct_block };
