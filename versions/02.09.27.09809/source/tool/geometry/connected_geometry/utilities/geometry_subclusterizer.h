#ifndef __GEOMETRY_SUBCLUSTERIZER_H__
#define __GEOMETRY_SUBCLUSTERIZER_H__
#pragma once

/* ---------- headers */

#include "memory/array.h"

/* ---------- types */

class connected_geometry;
struct structure_builder_cluster;

/* ---------- prototypes */

bool divide_geometry_by_subclusters(array_template<structure_builder_cluster> const *clusters, array_template<long> const *connected_triangle_subcluster_indices, connected_geometry *connected);
bool build_geometry_subclusters(array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, connected_geometry const *connected, long maximum_subcluster_volume, long not_in_world_section_index, bool merge, bool verbose);

#endif // __GEOMETRY_SUBCLUSTERIZER_H__
