#ifndef __SECTOR_ANALYSIS_H__
#define __SECTOR_ANALYSIS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct ai_point3d;
struct firing_position_ref;
struct pathfinding_data;
union real_point3d;
union real_vector3d;

/* ---------- prototypes */

bool firing_position_get_normal(firing_position_ref firing_position_index, real_vector3d *normal);
bool runtime_cornering_get_info(pathfinding_data *pf_data, long link_index, ai_point3d const *search_point, long search_sector_index, real_vector3d *target_vector, real_point3d *marker_point_out, real_vector3d *alignment_out, char *corner_out);
bool runtime_cornering_get_entry(long actor_index, ai_point3d const *search_point, long search_sector_index, real_point3d const *marker_point, real_vector3d const *alignment, short corner_type, bool open, ai_point3d *destination_point_out, long *destination_sector_index_out);
bool runtime_cornering_get_test_point(real_point3d const *point, real_vector3d const *alignment, long sector_index, short corner_type, bool open, real_point3d *point_out, long *sector_index_out);
#ifdef TAG_BUILD
void sector_analysis_begin(void);
void sector_analysis_end(void);
void sector_analysis_clear(void);
void sector_analysis_store(pathfinding_data *pf_data);
void structure_attach_sectors(void);
#endif

#endif // __SECTOR_ANALYSIS_H__
