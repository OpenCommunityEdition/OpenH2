#ifndef __VISIBILITY_PORTAL_TRAVERSAL_H__
#define __VISIBILITY_PORTAL_TRAVERSAL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_visibility_region;
struct visibility_projection;

/* ---------- prototypes */

void visibility_build_region_from_projections(long projection_count, visibility_projection const *projections, long initial_cluster_index, bool ignore_portal_volumes, bool region_is_rendered_camera, s_visibility_region *region);
void visibility_build_region_from_pvs(visibility_projection const *projection, long initial_cluster_reference, s_visibility_region *region);

/* ---------- globals */

extern long visibility_debug_portals_cluster_index;
extern bool visibility_perform_final_checks;
extern bool visibility_merge_working_portals;
extern long visibility_debug_light_cluster_intersections_mode;
extern bool visibility_debug_light_cluster_intersections;
extern bool visibility_debug_region_projections;
extern bool visibility_debug_working_portals;
extern bool visibility_debug_region_volumes;
extern bool visibility_debug_volume_intersections;
extern bool visibility_debug_region_volumes_by_cluster_index;
extern long visibility_debug_region_volumes_cluster_index;
extern bool visibility_debug_portals;
extern bool visibility_debug_subcluster_lighting;
extern bool visibility_debug_subcluster_cycle;
extern bool visibility_debug_subcluster_lighting_text_list;
extern bool visibility_dont_use_precomputed_lights;

#endif // __VISIBILITY_PORTAL_TRAVERSAL_H__
