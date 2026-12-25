/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "memory/static_arrays.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_bsp_physics_definitions.h"
#include "physics/collision_model_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- public code */

void collision_model_fixup(long collision_model_definition_index)
{
	collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, collision_model_definition_index);

	for (long region_index = 0; region_index < collision_model->regions.count; region_index++)
	{
		collision_model_region *region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);

		for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			collision_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, collision_model_permutation);

			for (long bsp_physics_index = 0; bsp_physics_index < permutation->bsp_physics.count; bsp_physics_index++)
			{
				collision_model_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&permutation->bsps, bsp_physics_index, collision_model_bsp);
				s_collision_bsp_physics_definition *bsp_physics = TAG_BLOCK_GET_ELEMENT(&permutation->bsp_physics, bsp_physics_index, s_collision_bsp_physics_definition);

				collision_bsp_physics_fixup(bsp_physics, &bsp->bsp);
			}
		}
	}
}

void collision_model_flag_deterministic_nodes(long collision_model_definition_index, c_static_flags<k_maximum_collision_model_nodes> *flags)
{
	collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, collision_model_definition_index);

	for (long region_index = 0; region_index < collision_model->regions.count; region_index++)
	{
		collision_model_region *region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);

		for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			collision_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, collision_model_permutation);

			for (long bsp_index = 0; bsp_index < permutation->bsp_physics.count; bsp_index++)
			{
				collision_model_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&permutation->bsps, bsp_index, collision_model_bsp);

				if (bsp->node_index >= 0)
				{
					flags->set(bsp->node_index, true);
				}
			}
		}
	}
}
