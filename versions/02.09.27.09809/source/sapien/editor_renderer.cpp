/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_renderer.h"
#include "sapien/editor.h"
#include "editor/editor_stubs.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "render/render_cameras.h"
#include "sapien/editor_names.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"

/* ---------- code */

short name_index_from_object_index(long object_index)
{
	return object_get(object_index)->object.name_index;
}

void editor_reregister_objects(void)
{
	scenario *scenario = global_scenario_get();

	for (long object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
	{
		if (object_type_definition_get((e_object_type)object_type)->placement_tag_block_offset != NONE)
		{
			tag_block *datums = scenario_get_object_type_scenario_datums(scenario, (e_object_type)object_type, NULL);

			for (long datum_index = 0; datum_index < datums->count; datum_index++)
			{
				s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element(datums, datum_index);

				editor_orphan_object((e_object_type)object_type, datum_index);
				editor_register_new_object((e_object_type)object_type, datum_index, scenario_object->object.object_identifier.find_object_index());
			}
		}
	}
}

void editor_initialize_camera()
{
	render_view_compute_fullscreen_bounds(&editor_render_camera.viewport_bounds, &editor_render_camera.window_bounds);
	render_camera_build(&editor_render_camera, NULL, NULL, NULL);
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
