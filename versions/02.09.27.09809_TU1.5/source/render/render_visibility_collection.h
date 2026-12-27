#ifndef __RENDER_VISIBILITY_COLLECTION_H__
#define __RENDER_VISIBILITY_COLLECTION_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

struct location;
struct real_matrix4x3;
struct render_camera;
struct render_projection;

/* ---------- prototypes */

void render_visibility_camera_collection_compute(render_camera const *camera, long camera_cluster_index, render_projection const *projection, long forced_object_index);
void render_visibility_reset_visible_clusters_for_frame(void);
void render_visibility_add_current_visible_clusters_to_frame_visible_clusters(void);
void render_visibility_predict_resources_for_pvs(long camera_cluster_index);
void render_visibility_predict_resources_for_cluster(long camera_cluster_index);
void render_visibility_predict_resources_for_view(real_matrix4x3 const *view);
bool render_visibility_location_visible_in_frame(location const *location);
unsigned long *render_visibility_get_visible_clusters_bitvector_frame(void);

#endif // __RENDER_VISIBILITY_COLLECTION_H__
