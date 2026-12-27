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
	k_maximum_machine_door_portal_associations = 128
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
void structure_get_cluster_potential_door_set(structure_bsp *structure, long cluster_index, c_static_flags<k_maximum_machine_door_portal_associations> *out_cluster_door_flags);
real structure_get_cluster_distance(structure_bsp *structure, long start_cluster_index, long end_cluster_index);
bool structure_cluster_is_in_door_pas(structure_bsp *structure, long door_occluder_index, long cluster_index);
long structure_get_machine_door_index(structure_bsp *structure, long door_occluder_index);
long structure_find_door_occluder_index(structure_bsp *structure, long machine_door_index);
long structure_get_closest_door_portal_cluster_index_index(structure_bsp *structure, long door_occluder_index, long source_cluster_index);
#ifdef TAG_BUILD
bool structure_audibility_new(structure_bsp *structure);
void structure_set_cluster_ai_deafening(structure_bsp *structure, long listener_cluster_index, long source_cluster_index, bool ai_deafening);
void structure_set_door_portal_pas(structure_bsp *structure, long door_occluder_index, c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> const *in_front_pas, c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> const *in_back_pas);
void structure_set_cluster_potential_door_set(structure_bsp *structure, long cluster_index, c_static_flags<k_maximum_machine_door_portal_associations> const *in_cluster_door_flags);
void structure_set_cluster_distance_bounds(structure_bsp *structure, real minimum_cluster_distance, real maximum_cluster_distance);
void structure_set_cluster_distance(structure_bsp *structure, long start_cluster_index, long end_cluster_index, real cluster_distance);
void structure_build_machine_door_index_mapping(structure_bsp *structure);
#endif

#endif // __STRUCTURE_AUDIBILITY_H__
