#ifndef __RENDER_TEXTURE_CAMERA_H__
#define __RENDER_TEXTURE_CAMERA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum string_id;
struct render_window;

/* ---------- prototypes */

void render_texture_camera_initialize_for_new_map(void);
void render_texture_camera_set_object_marker(long object_index, string_id marker_id, real vertical_field_of_view_degrees);
void render_texture_camera_off(void);
bool render_texture_camera_window(render_window const *inherited_window_stuff);
bool render_texture_camera_is_active(void);
long render_texture_camera_get_target(void);

/* ---------- globals */

extern bool g_render_texture_camera_view;
extern real g_render_texture_camera_scale;

#endif // __RENDER_TEXTURE_CAMERA_H__
