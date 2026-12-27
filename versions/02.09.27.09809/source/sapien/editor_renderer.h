#ifndef __EDITOR_RENDERER_H__
#define __EDITOR_RENDERER_H__
#pragma once

/* ---------- prototypes/EDITOR_RENDERER.CPP */

short name_index_from_object_index(long object_index);

void editor_initialize_camera();
void editor_initialize_objects_for_new_map();
void editor_dispose_objects_from_old_map();
void editor_initialize_markers();

#endif // __EDITOR_RENDERER_H__
