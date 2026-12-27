/* ---------- headers */

#include "stdafx.h"
#include "sapien/area_visual_info.h"

#include "sapien/editor_facade_interface.h"

/* ---------- code */

void area_visual_info::render()
{
	render_firing_points(global_editor_facade->get_current_selection(), NULL);
}
