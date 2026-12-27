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

#define THIS_FILE "..\\structures\\structure_runtime_decals.cpp"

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
	structure_bsp *structure = global_structure_bsp_get();

	if (structure->runtime_decals.count != 0)
	{
		short cluster_index;

		for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 55, structure)->clusters, cluster_index, structure_cluster);

			if (cluster->first_runtime_decal_index != NONE && cluster->runtime_decal_count > 0)
			{
				decals_delete_permanent_from_cluster(cluster_index);
			}
		}
	}
}

void structure_decals_change_pvs(unsigned long const *old_cluster_pvs, unsigned long const *new_cluster_pvs, long cluster_count)
{
	structure_bsp *structure = global_structure_bsp_get();

	if (structure->runtime_decals.count != 0)
	{
		short cluster_index;

		for (cluster_index = 0; cluster_index < cluster_count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 81, structure)->clusters, cluster_index, structure_cluster);

			match_assert(THIS_FILE, 83, cluster);

			if (cluster->first_runtime_decal_index != NONE && cluster->runtime_decal_count > 0)
			{
				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 88, old_cluster_pvs), cluster_index) && !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 89, new_cluster_pvs), cluster_index))
				{
					decals_delete_permanent_from_cluster(cluster_index);
				}
				else if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 94, old_cluster_pvs), cluster_index) && BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 95, new_cluster_pvs), cluster_index))
				{
					long decal_index;

					for (decal_index = 0; decal_index < cluster->runtime_decal_count; decal_index++)
					{
						structure_runtime_decal const *decal = structure_bsp_get_runtime_decal(structure, cluster->first_runtime_decal_index + decal_index);
						{

							match_assert(THIS_FILE, 103, decal);

							long decal_definition_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 104, global_scenario_get())->decal_palette, decal->palette_index, scenario_decal_palette_entry)->reference.index;
							real_vector3d direction;
							real_euler_angles2d angles;

							angles.yaw = decal->yaw * DECAL_YAW_SCALE;
							angles.pitch = decal->pitch * DECAL_PITCH_SCALE;
							vector3d_from_euler_angles2d(&direction, &angles);
							decal_new(decal_definition_index, &decal->position, &direction, 1.0f, true, NONE, NULL, NULL);
						}
					}
				}
			}
		}
	}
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
