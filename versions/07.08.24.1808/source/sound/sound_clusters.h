#ifndef __SOUND_CLUSTERS_H__
#define __SOUND_CLUSTERS_H__
#pragma once

/* ---------- headers */

#include "structures/structure_bsp_definitions.h"

/* ---------- prototypes */

#ifdef TAG_BUILD
void structure_sound_clusters_build(long structure_bsp_index, short structure_cluster::*palette_index_offset, short structure_cluster::*sound_cluster_index_offset, tag_block *out_structure_sound_clusters);
#endif

#endif // __SOUND_CLUSTERS_H__
