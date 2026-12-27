/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/decals.h"
#include "math/real_math.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_runtime_decals.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\structures\\structure_runtime_decals.cpp"


/* ---------- types */

struct structure_decals_globals_definition
{
	bool reset_decals;
	byte pad[3];
};

/* ---------- globals */

static structure_decals_globals_definition *structure_decals_globals;

/* ---------- public code */

void structure_decals_initialize(void)
{
	structure_decals_globals = (structure_decals_globals_definition *)game_state_malloc("structure decals", NULL, sizeof(*structure_decals_globals));
	match_assert(THIS_FILE, 28, structure_decals_globals);
}

void structure_decals_dispose(void)
{
}

void structure_decals_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 42, structure_decals_globals);
	structure_decals_globals->reset_decals = false;
}

void structure_decals_dispose_from_old_map(void)
{
}

void structure_decals_initialize_for_new_structure_bsp(void)
{
	match_assert(THIS_FILE, 57, structure_decals_globals);
	structure_decals_globals->reset_decals = true;
}

void structure_decals_dispose_from_old_structure_bsp(void)
{
#ifndef TAG_BUILD
	structure_bsp *structure = global_structure_bsp_get();

	if (structure->runtime_decals.count)
	{
		short cluster_count = (short)structure->clusters.count;
		short cluster_index;

		for (cluster_index = 0; cluster_index < cluster_count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
			bool cluster_has_decals = cluster->first_runtime_decal_index != NONE && cluster->runtime_decal_count;

			if (cluster_has_decals)
			{
				decals_delete_permanent_from_cluster(cluster_index);
			}
		}
	}
#endif
}

void structure_decals_update(unsigned long *old_combined_pvs, unsigned long *new_combined_pvs, short cluster_count)
{
#ifdef _XBOX
	structure_bsp *structure_bsp = global_structure_bsp_get();

	match_assert(THIS_FILE, 98, structure_decals_globals);

	if (structure_bsp->runtime_decals.count)
	{
		short cluster_index;

		for (cluster_index = 0; cluster_index < cluster_count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, structure_cluster);
			bool has_decals = cluster->first_runtime_decal_index != NONE && cluster->runtime_decal_count;
			bool erase_cluster = has_decals && !structure_decals_globals->reset_decals && BIT_VECTOR_TEST_FLAG(old_combined_pvs, cluster_index) && !BIT_VECTOR_TEST_FLAG(new_combined_pvs, cluster_index);
			bool create_decals = has_decals && (!BIT_VECTOR_TEST_FLAG(old_combined_pvs, cluster_index) || structure_decals_globals->reset_decals) && BIT_VECTOR_TEST_FLAG(new_combined_pvs, cluster_index);

			if (erase_cluster)
			{
				decals_delete_permanent_from_cluster(cluster_index);
			}
			else if (create_decals)
			{
				long decal_index;

				for (decal_index = 0; decal_index < cluster->runtime_decal_count; decal_index++)
				{
					structure_runtime_decal *runtime_decal = TAG_BLOCK_GET_ELEMENT(&structure_bsp->runtime_decals, cluster->first_runtime_decal_index + decal_index, structure_runtime_decal);
					long decal_definition_index = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->decal_palette, runtime_decal->palette_index, scenario_decal_palette_entry)->reference.index;
					real_vector3d direction;

					{
						real_euler_angles2d direction_angles;

						direction_angles.yaw = runtime_decal->yaw * DECAL_YAW_SCALE;
						direction_angles.pitch = runtime_decal->pitch * DECAL_PITCH_SCALE;
						vector3d_from_euler_angles2d(&direction, &direction_angles);
					}

					decal_new(decal_definition_index, &runtime_decal->position, &direction, 1.0f, true, NONE, NULL);
				}
			}
		}
	}

	structure_decals_globals->reset_decals = false;
#endif
}
