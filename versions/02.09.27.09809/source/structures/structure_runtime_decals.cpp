/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/decals.h"
#include "game/game.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_runtime_decals.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define DECAL_YAW_SCALE ((2.0f * _pi) / (2 * CHAR_MAX))
#define DECAL_PITCH_SCALE (_pi / (2 * CHAR_MAX))

/* ---------- public code */

void structure_decals_initialize(void)
{
}

void structure_decals_dispose(void)
{
}

void structure_decals_initialize_for_new_map(void)
{
}

void structure_decals_dispose_from_old_map(void)
{
}

void structure_decals_initialize_for_new_structure_bsp(void)
{
}

void structure_decals_dispose_from_old_structure_bsp(void)
{
#ifndef TAG_BUILD
	structure_bsp *structure = global_structure_bsp_get();

	if (structure->runtime_decals.count != 0)
	{
		short cluster_index;

		for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

			if (cluster->first_runtime_decal_index != NONE && cluster->runtime_decal_count > 0)
			{
				decals_delete_permanent_from_cluster(cluster_index);
			}
		}
	}
#endif
}

void structure_decals_change_pvs(unsigned long const *old_cluster_pvs, unsigned long const *new_cluster_pvs, long cluster_count)
{
#ifndef TAG_BUILD
	structure_bsp *structure = global_structure_bsp_get();

	if (structure->runtime_decals.count != 0)
	{
		short cluster_index;

		for (cluster_index = 0; cluster_index < cluster_count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

			if (cluster->first_runtime_decal_index != NONE && cluster->runtime_decal_count > 0)
			{
				if (BIT_VECTOR_TEST_FLAG(old_cluster_pvs, cluster_index) && !BIT_VECTOR_TEST_FLAG(new_cluster_pvs, cluster_index))
				{
					decals_delete_permanent_from_cluster(cluster_index);
				}
				else if (!BIT_VECTOR_TEST_FLAG(old_cluster_pvs, cluster_index) && BIT_VECTOR_TEST_FLAG(new_cluster_pvs, cluster_index))
				{
					long decal_index;

					for (decal_index = 0; decal_index < cluster->runtime_decal_count; decal_index++)
					{
						real_vector3d direction;
						structure_runtime_decal *decal = TAG_BLOCK_GET_ELEMENT(&structure->runtime_decals, cluster->first_runtime_decal_index + decal_index, structure_runtime_decal);
						long decal_definition_index = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->decal_palette, decal->palette_index, scenario_decal_palette_entry)->reference.index;

						{
							real_euler_angles2d angles;

							angles.yaw = decal->yaw * DECAL_YAW_SCALE;
							angles.pitch = decal->pitch * DECAL_PITCH_SCALE;
							vector3d_from_euler_angles2d(&direction, &angles);
						}

						decal_new(decal_definition_index, &decal->position, &direction, 1.0f, true, NONE, NULL, NULL);
					}
				}
			}
		}
	}
#endif
}

void structure_decals_reset(void)
{
	if (global_scenario_try_and_get() != NULL)
	{
		unsigned long empty_pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)] = { 0 };
		long cluster_count = global_structure_bsp_get()->clusters.count;

		csmemset(empty_pvs, 0, sizeof(empty_pvs));
		structure_decals_change_pvs(game_get_cluster_pvs(), empty_pvs, cluster_count);
		structure_decals_change_pvs(empty_pvs, game_get_cluster_pvs(), cluster_count);
	}
}
