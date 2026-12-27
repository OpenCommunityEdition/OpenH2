/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lens_flares.h"
#include "tag_files/tag_groups.h"

/* ---------- public code */

long cluster_index_from_point(structure_bsp const *structure_bsp, real_point3d const *point)
{
	long leaf_index = small_bsp3d_test_point(&TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, collision_bsp)->bsp3d, 0, point);
	long cluster_index = NONE;

	if (leaf_index != NONE)
	{
		cluster_index = TAG_BLOCK_GET_ELEMENT(&structure_bsp->leaves, leaf_index, structure_leaf)->cluster_index;
	}

	return cluster_index;
}

void structure_lens_flares_place(void)
{
	build_structure_lens_flares(global_structure_bsp_get());
}

bool build_structure_lens_flares(structure_bsp *structure_bsp)
{
	bool success = true;

	return success;
}
