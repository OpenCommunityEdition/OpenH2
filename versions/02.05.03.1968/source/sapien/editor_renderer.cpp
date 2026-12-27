/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_renderer.h"
#include "sapien/editor.h"
#include "objects/objects.h"
#include "render/render_cameras.h"

/* ---------- code */

short name_index_from_object_index(long object_index)
{
	return object_get(object_index)->object.name_index;
}

void editor_initialize_camera()
{
	render_view_compute_fullscreen_bounds(&editor_render_camera.viewport_bounds, &editor_render_camera.window_bounds);
	render_camera_build(&editor_render_camera, NULL, NULL);
	render_camera_build_projection(&editor_render_camera, NULL, &editor_render_projection);
}

void editor_initialize_objects_for_new_map()
{
}

void editor_dispose_objects_from_old_map()
{
}

void editor_initialize_markers()
{
}
