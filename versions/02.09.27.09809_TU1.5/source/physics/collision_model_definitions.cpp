/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "memory/static_arrays.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_model_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: check map storage and the region limit shared with collision queries. */
#include "cache/cache_file_tag_blocks.h"
#include "models/render_model_definitions.h"
#endif

/* ---------- public code */

#ifdef OPENH2_NATIVE
/* port: fixup and deterministic node selection pair physics blocks with BSPs by index. */
bool collision_model_definition_valid(collision_model_definition const *model, long size)
{
	if (!model || size < (long)sizeof(*model) || (unsigned long)model % alignof(collision_model_definition) ||
		model->nodes.count < 0 || model->nodes.count > k_maximum_collision_model_nodes ||
		model->regions.count > MAXIMUM_REGIONS_PER_MODEL || !cache_file_tag_block_valid<collision_model_region>(model->regions))
		return false;

	for (long i = 0; i < model->regions.count; i++)
	{
		collision_model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->regions, i, collision_model_region const);
		if (!cache_file_tag_block_valid<collision_model_permutation>(region->permutations))
			return false;
		for (long j = 0; j < region->permutations.count; j++)
		{
			collision_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, j, collision_model_permutation const);
			/* The iterator packs the BSP index into one byte of bsp_reference. */
			typedef long t_bsp_physics[k_collision_bsp_physics_definition_size / sizeof(long)];
			if (permutation->bsps.count > 0x100 || !cache_file_tag_block_valid<collision_model_bsp>(permutation->bsps) ||
				permutation->bsp_physics.count > permutation->bsps.count ||
				!cache_file_tag_block_valid<t_bsp_physics>(permutation->bsp_physics))
				return false;
			for (long k = 0; k < permutation->bsps.count; k++)
			{
				collision_model_bsp const *entry = TAG_BLOCK_GET_ELEMENT(&permutation->bsps, k, collision_model_bsp const);
				if (!VALID_INDEX(entry->node_index, model->nodes.count) ||
					!cache_file_tag_block_valid<collision_surface>(entry->bsp.surfaces) ||
					!cache_file_tag_block_valid<collision_edge>(entry->bsp.edges) ||
					!cache_file_tag_block_valid<collision_vertex>(entry->bsp.vertices) ||
					!cache_file_tag_block_valid<real_plane3d>(entry->bsp.bsp3d.planes))
					return false;
			}
		}
	}
	return true;
}
#endif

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
				s_collision_bsp_physics_definition *bsp_physics = collision_bsp_physics_get(&permutation->bsp_physics, bsp_physics_index);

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
