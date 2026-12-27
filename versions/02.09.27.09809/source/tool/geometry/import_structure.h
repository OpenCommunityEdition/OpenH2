#ifndef __IMPORT_STRUCTURE_H__
#define __IMPORT_STRUCTURE_H__
#pragma once

/* ---------- headers */

#include "memory/array.h"

/* ---------- types */

class connected_geometry;
struct structure_builder_cluster;
struct structure_builder_leaf;

/* ---------- prototypes */

void import_structure_from_jms(char **arguments);
void import_structure_verbose_from_jms(char **arguments);
void import_structure_compatible_from_jms(char **arguments);
void structure_new_from_ass(char **arguments);
void import_structure(char **arguments);
void structure_new(char **arguments);
void import_structure_verbose(char **arguments);
void import_structure_overwrite(char **arguments);
void import_structure_compatible(char **arguments);
bool remap_connected_indices(array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, array_template<structure_builder_leaf> *leaves, array_template<long> *original_triangle_indices, connected_geometry *connected, array_template<long> const *point_remap_table, array_template<long> const *vertex_remap_table, array_template<long> const *edge_remap_table, array_template<long> const *triangle_remap_table, unsigned long status_flags);

#endif // __IMPORT_STRUCTURE_H__
