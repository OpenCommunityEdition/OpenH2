#ifndef __LIGHT_VOLUMES_H__
#define __LIGHT_VOLUMES_H__
#pragma once

/* ---------- forward declarations */

struct render_animation;
struct render_lighting;

/* ---------- prototypes/LIGHT_VOLUMES.CPP */

void light_volumes_initialize(void);
void light_volumes_dispose(void);
void light_volumes_initialize_for_new_map(void);
void light_volumes_dispose_from_old_map(void);
long light_volume_new(long definition_index);
void light_volume_delete(long light_volume_index);
void light_volume_submit(long object_index, long widget_index, render_lighting const *lighting, render_animation const *animation);
void light_volume_render(long object_index, long widget_index);

#endif // __LIGHT_VOLUMES_H__
