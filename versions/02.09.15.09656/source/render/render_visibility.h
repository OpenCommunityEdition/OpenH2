#ifndef __RENDER_VISIBILITY_H__
#define __RENDER_VISIBILITY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_point3d;
struct render_camera;
struct render_projection;
struct visibility_projection;

/* ---------- prototypes */

long render_visible_clusters_iterate(void (*function)(long cluster_index, short flags), long user_index);
long render_visible_objects_iterate(void (*function)(long object_index, short flags), long user_index);
long render_lit_objects_iterate(void (*function)(long object_index, short flags), long user_index);
long render_visibility_get_visible_light_count(void);
long render_visibility_get_visible_light(long light_index);
long render_sphere_visible(real_point3d const *center, real radius);
void render_visibility_build_projection(render_camera const *camera, render_projection const *projection, long camera_cluster_reference, visibility_projection *visibility_projection);
void visibility_profile_display(char *buffer, long buffer_size);
long render_visible_lights_iterate(void (*function)(long light_index, short flags), long user_index);

/* ---------- globals */

extern bool debug_pvs_activation;
extern bool debug_pvs_render_all;
extern bool debug_pvs;
extern bool debug_portals;

#endif // __RENDER_VISIBILITY_H__
