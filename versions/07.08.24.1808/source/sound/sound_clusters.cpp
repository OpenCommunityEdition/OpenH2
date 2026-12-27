/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/static_arrays.h"
#include "sound/sound_clusters.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include <algorithm>

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_clusters.cpp"

enum
{
	k_maximum_sound_clusters = 512
};

/* ---------- globals */

extern tag_block_definition structure_bsp_sound_cluster_block;

/* ---------- public code */

/* A sound cluster is made of the clusters with the same entry of a palette that can be reached from each other. */
void structure_sound_clusters_build(long structure_bsp_index, short structure_cluster::*palette_index_offset, short structure_cluster::*sound_cluster_index_offset, tag_block *out_structure_sound_clusters)
{
	match_assert(THIS_FILE, 27, palette_index_offset!=NULL);
	match_assert(THIS_FILE, 28, sound_cluster_index_offset!=NULL);
	match_assert(THIS_FILE, 29, out_structure_sound_clusters);
	match_assert(THIS_FILE, 30, out_structure_sound_clusters->definition==&structure_bsp_sound_cluster_block);
	match_assert(THIS_FILE, 31, out_structure_sound_clusters->count==0);

	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);

	match_assert(THIS_FILE, 34, structure);

	c_static_flags<k_maximum_sound_clusters> marked_clusters(k_maximum_sound_clusters, 0);

	for (long cluster_index_iterator = 0; cluster_index_iterator < structure->clusters.count; cluster_index_iterator++)
	{
		TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 41, structure)->clusters, cluster_index_iterator, structure_cluster)->*sound_cluster_index_offset = NONE;
	}

	for (long cluster_index_iterator = 0; cluster_index_iterator < structure->clusters.count; cluster_index_iterator++)
	{
		if (!marked_clusters.test(cluster_index_iterator))
		{
			long sound_cluster_index = tag_block_add_element(out_structure_sound_clusters);

			if (sound_cluster_index == NONE)
			{
				error(_error_silent, "### ERROR: ran out of memory creating sound clusters");

				goto done;
			}

			long palette_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 55, structure)->clusters, cluster_index_iterator, structure_cluster)->*palette_index_offset;
			c_static_flags<k_maximum_sound_clusters> marked_enclosing_portals(k_maximum_sound_clusters, 0);

			c_static_stack<short, k_maximum_sound_clusters> enclosing_portals_stack;
			c_static_stack<short, k_maximum_sound_clusters> interior_clusters_stack;
			c_static_stack<long, k_maximum_sound_clusters> cluster_stack;

			cluster_stack.push_back(cluster_index_iterator);

			while (!cluster_stack.empty())
			{
				long current_cluster_index = *cluster_stack.get(cluster_stack.top());

				cluster_stack.pop();

				if (!marked_clusters.test(current_cluster_index))
				{
					marked_clusters.set(current_cluster_index, true);
					interior_clusters_stack.push_back((short)current_cluster_index);

					structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 75, structure)->clusters, current_cluster_index, structure_cluster);

					match_assert(THIS_FILE, 77, cluster->*sound_cluster_index_offset==NONE);

					cluster->*sound_cluster_index_offset = (short)sound_cluster_index;

					for (long index = 0; index < cluster->portal_indices.count; index++)
					{
						long portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 83, cluster)->portal_indices, index, short);
						cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 84, structure)->cluster_portals, portal_index, cluster_portal);
						bool exterior_side = portal->cluster_indices[0] == current_cluster_index;
						long adjacent_cluster_index = portal->cluster_indices[exterior_side];
						structure_cluster const *adjacent_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 88, structure)->clusters, adjacent_cluster_index, structure_cluster);

						if (!marked_clusters.test(adjacent_cluster_index) && adjacent_cluster->*palette_index_offset == palette_index)
						{
							cluster_stack.push_back(adjacent_cluster_index);
						}
						else if (!marked_enclosing_portals.test(portal_index))
						{
							marked_enclosing_portals.set(portal_index, true);
							enclosing_portals_stack.push_back((short)((portal_index & k_sound_portal_designator_index_mask) | (exterior_side ? k_sound_portal_designator_exterior_flag : 0)));
						}
					}
				}
			}

			s_structure_sound_cluster *sound_cluster = TAG_BLOCK_GET_ELEMENT(out_structure_sound_clusters, sound_cluster_index, s_structure_sound_cluster);

			sound_cluster->palette_index = (short)palette_index;

			if (tag_block_resize(&sound_cluster->portal_designators, enclosing_portals_stack.count()))
			{
				if (sound_cluster->portal_designators.count > 0)
				{
					short *designators = TAG_BLOCK_GET_RANGE(&sound_cluster->portal_designators, 0, sound_cluster->portal_designators.count, short);

					std::copy(enclosing_portals_stack.get_elements(), enclosing_portals_stack.get_elements() + enclosing_portals_stack.count(), designators);
				}
			}
			else
			{
				error(_error_silent, "### ERROR: ran out of memory adding portal designators to sound cluster");

				goto done;
			}

			if (tag_block_resize(&sound_cluster->interior_cluster_indices, interior_clusters_stack.count()))
			{
				/* the count of the portals, in the original too */
				if (sound_cluster->portal_designators.count > 0)
				{
					short *indices = TAG_BLOCK_GET_RANGE(&sound_cluster->interior_cluster_indices, 0, sound_cluster->interior_cluster_indices.count, short);

					std::copy(interior_clusters_stack.get_elements(), interior_clusters_stack.get_elements() + interior_clusters_stack.count(), indices);
				}
			}
			else
			{
				error(_error_silent, "### ERROR: ran out of memory adding interior cluster indices to sound cluster");

				goto done;
			}
		}
	}

done:
	return;
}
