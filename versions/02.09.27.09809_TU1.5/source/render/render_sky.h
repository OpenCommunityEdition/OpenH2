#ifndef __RENDER_SKY_H__
#define __RENDER_SKY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_vector3d;
struct real_matrix4x3;

/* ---------- prototypes */

void render_sky_initialize_for_new_map(void);
void render_sky_prepare_for_window(void);
void render_sky(void);
void render_sky_submit_lens_flares(void);
bool render_sky_visible(void);
real render_sky_get_scale(void);
bool render_sky_cluster_is_visible_sky_cluster(long cluster_index);
bool render_sky_modify_node_matrices(real_vector3d const *offset, real_matrix4x3 const *node_matrices, real_matrix4x3 *destination_matrices, long node_count);

#endif // __RENDER_SKY_H__
