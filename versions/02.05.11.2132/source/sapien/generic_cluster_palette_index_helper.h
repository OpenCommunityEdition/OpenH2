#ifndef __GENERIC_CLUSTER_PALETTE_INDEX_HELPER_H__
#define __GENERIC_CLUSTER_PALETTE_INDEX_HELPER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "sapien/cluster_palette_index_helper.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- constants */

#define GENERIC_CLUSTER_PALETTE_INDEX_HELPER_H "..\\..\\source\\sapien\\generic_cluster_palette_index_helper.h"

/* ---------- templates */

/* The index is a member of structure_cluster: offset is its address in a cluster at address 0. */
template<typename T>
class generic_cluster_palette_index_helper : public cluster_palette_index_helper
{
public:
	generic_cluster_palette_index_helper(T *index_offset) :
		offset(index_offset)
	{
		match_assert(GENERIC_CLUSTER_PALETTE_INDEX_HELPER_H, 20, (long)offset>=0 && (long)offset<sizeof(structure_cluster));
		match_assert(GENERIC_CLUSTER_PALETTE_INDEX_HELPER_H, 21, (long)offset+sizeof(T)>0 && (long)offset+sizeof(T)<=sizeof(structure_cluster));
	}

	virtual bool can_modify_index(structure_cluster *cluster)
	{
		return cluster != NULL;
	}

	virtual long get_index(structure_cluster *cluster)
	{
		return *(T *)((byte *)cluster + (long)offset);
	}

	virtual void set_index(structure_cluster *cluster, long index)
	{
		match_vwarn(GENERIC_CLUSTER_PALETTE_INDEX_HELPER_H, 32, false, "this doesn't work yet");
	}

private:
	T *offset;
};

#endif // __GENERIC_CLUSTER_PALETTE_INDEX_HELPER_H__
