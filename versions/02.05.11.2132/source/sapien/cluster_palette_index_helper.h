#ifndef __CLUSTER_PALETTE_INDEX_HELPER_H__
#define __CLUSTER_PALETTE_INDEX_HELPER_H__
#pragma once

/* ---------- forward declarations */

struct structure_bsp;
struct structure_cluster;

/* ---------- classes */

/* Reads and writes the index into one of the scenario's palettes that a cluster has. */
class cluster_palette_index_helper
{
public:
	virtual bool can_modify_index(structure_cluster *cluster) = 0;
	virtual long get_index(structure_cluster *cluster) = 0;
	virtual void set_index(structure_cluster *cluster, long index) = 0;
	virtual void render(structure_bsp *structure, long cluster_index);
};

#endif // __CLUSTER_PALETTE_INDEX_HELPER_H__
