#ifndef __FOG_CLUSTER_PALETTE_INDEX_HELPER_H__
#define __FOG_CLUSTER_PALETTE_INDEX_HELPER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "sapien/cluster_palette_index_helper.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- classes */

/* A cluster has no index of its own into the fog palette: its fog region has it. */
class fog_cluster_palette_index_helper : public cluster_palette_index_helper
{
public:
	virtual bool can_modify_index(structure_cluster *cluster)
	{
		return get_fog_index(cluster) != NULL;
	}

	virtual long get_index(structure_cluster *cluster)
	{
		short *fog_index = get_fog_index(cluster);

		return fog_index ? *fog_index : NONE;
	}

	virtual void set_index(structure_cluster *cluster, long index)
	{
		short *fog_index = get_fog_index(cluster);

		if (fog_index)
		{
			*fog_index = (short)index;
		}
	}

	virtual void render(structure_bsp *structure, long cluster_index);

private:
	short *get_fog_index(structure_cluster *cluster)
	{
		short *fog_index = NULL;

		if (cluster->fog_designator != NONE)
		{
			short region_index;

			if (cluster->fog_designator & FLAG(_cluster_fog_designator_plane_bit))
			{
				region_index = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->fog_planes, cluster->fog_designator & MASK(_cluster_fog_designator_plane_bit), structure_fog_plane)->region_index;
			}
			else
			{
				region_index = cluster->fog_designator & MASK(_cluster_fog_designator_plane_bit);
			}

			structure_fog_region *fog_region = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->fog_regions, region_index, structure_fog_region);

			match_assert("..\\..\\source\\sapien\\fog_cluster_palette_index_helper.h", 57, fog_region);
			fog_index = &fog_region->fog_palette_index;
		}

		return fog_index;
	}
};

#endif // __FOG_CLUSTER_PALETTE_INDEX_HELPER_H__
