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

void import_structure_from_jms(wchar_t **arguments);
void import_structure_verbose_from_jms(wchar_t **arguments);
void import_structure_compatible_from_jms(wchar_t **arguments);
void structure_new_from_ass(wchar_t **arguments);
void import_structure(wchar_t **arguments);
void structure_new(wchar_t **arguments);
void import_structure_verbose(wchar_t **arguments);
void import_structure_old_portals(wchar_t **arguments);
void import_structure_overwrite(wchar_t **arguments);
void import_structure_compatible(wchar_t **arguments);
bool remap_connected_indices(array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, array_template<structure_builder_leaf> *leaves, array_template<long> *original_triangle_indices, connected_geometry const *connected, array_template<long> const *point_remap_table, array_template<long> const *vertex_remap_table, array_template<long> const *edge_remap_table, array_template<long> const *triangle_remap_table, unsigned long status_flags);

#endif // __IMPORT_STRUCTURE_H__
