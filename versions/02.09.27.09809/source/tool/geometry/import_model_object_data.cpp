/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "models/model_definitions.h"
#include "tag_files/files.h"
#include "tool/geometry/import_model_object_data.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/tool.h"

/* ---------- constants */

enum
{
	_import_model_object_data_verbose_bit = 0
};

/* ---------- prototypes */

static bool import_model_object_data_callback(intermediate_geometry const *geometry, void *user_data);

/* ---------- code */

static bool import_model_object_data_callback(intermediate_geometry const *geometry, void *user_data)
{
	s_model_object_data *object_data = (s_model_object_data *)user_data;

	if (geometry->bounding_sphere.type != _intermediate_bounding_sphere_type_none)
	{
		/* the smaller of two spheres of one type wins, and an imported one wins over a computed one */
		if (object_data->bounding_sphere_type == _intermediate_bounding_sphere_type_none)
		{
			csmemcpy(object_data, &geometry->bounding_sphere, sizeof(*object_data));
		}
		else if (object_data->bounding_sphere_type == geometry->bounding_sphere.type)
		{
			if (object_data->bounding_sphere_radius > geometry->bounding_sphere.radius)
			{
				csmemcpy(object_data, &geometry->bounding_sphere, sizeof(*object_data));
			}
		}
		else if (geometry->bounding_sphere.type == _intermediate_bounding_sphere_type_imported && object_data->bounding_sphere_type == _intermediate_bounding_sphere_type_computed)
		{
			csmemcpy(object_data, &geometry->bounding_sphere, sizeof(*object_data));
		}
	}

	return true;
}

bool import_model_object_data(unsigned long flags, char const *model_path, s_model_object_data *object_data)
{
	bool success = true;
	s_file_reference data_directory;
	char tag_path[256];
	char tag_name[256];
	error_report_state error_state(TEST_FLAG(flags, _import_model_object_data_verbose_bit));

	object_data->bounding_sphere_type = 0;

	if (tool_build_paths(model_path, "render", &data_directory, tag_path, tag_name))
	{
		success = success && intermediate_geometry_enumerate_directory(&data_directory, import_model_object_data_callback, object_data, &error_state, TEST_FLAG(flags, _import_model_object_data_verbose_bit));
	}
	else
	{
		error(_error_silent, "### ERROR unable to find 'render' data directory for '%s'", model_path);
		success = false;
	}

	return success;
}

void verify_collision_directory(char **arguments)
{
	s_file_reference data_reference;
	char tag_path[256];
	char tag_name[256];

	if (!tool_build_paths(arguments[0], "collision", &data_reference, tag_path, tag_name))
	{
		error(_error_silent, "### ERROR unable to find 'collision' data directory for '%s'", arguments[0]);
	}
}
