#ifndef __STRUCTURE_AUDIBILITY_H__
#define __STRUCTURE_AUDIBILITY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_door_occluders_per_structure_bsp = 128
};

/* ---------- types */

/* What can be heard from where. A PAS is a bit vector of clusters, and every door occluder has one for each side. */
struct s_structure_audibility
{
	long door_occluder_count;
	real minimum_cluster_distance;
	real maximum_cluster_distance;
	tag_block door_portals_encoded_pas;
	tag_block cluster_door_portal_encoded_pas;
	tag_block ai_deafening_encoded_pas;
	tag_block cluster_to_cluster_encoded_distances;
	tag_block door_to_machine_door_index_mapping;
};

/* ---------- prototypes */

bool structure_get_cluster_ai_deafening(structure_bsp *structure, long listener_cluster_index, long source_cluster_index);
void structure_get_door_portal_pas(structure_bsp *structure, long door_occluder_index, c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> *out_front_pas, c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> *out_back_pas);
void structure_get_cluster_potential_door_set(structure_bsp *structure, long cluster_index, c_static_flags<k_maximum_door_occluders_per_structure_bsp> *out_cluster_door_flags);
real structure_get_cluster_distance(structure_bsp *structure, long start_cluster_index, long end_cluster_index);
bool structure_cluster_is_in_door_pas(structure_bsp *structure, long door_occluder_index, long cluster_index);
long structure_get_machine_door_index(structure_bsp *structure, long door_occluder_index);
long structure_find_door_occluder_index(structure_bsp *structure, long machine_door_index);
long structure_get_closest_door_portal_cluster_index_index(structure_bsp *structure, long door_occluder_index, long source_cluster_index);

#endif // __STRUCTURE_AUDIBILITY_H__
