/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "models/model_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tool/geometry/import_model_object_data.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/tool.h"
#include "architect/h2alang/h2alang.h"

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

bool import_model_object_data(unsigned long flags, wchar_t const *model_path, s_model_object_data *object_data)
{
	bool success = true;
	s_file_reference data_directory;
	wchar_t tag_path[256];
	wchar_t tag_name[256];
	error_report_state error_state(TEST_FLAG(flags, _import_model_object_data_verbose_bit));

	object_data->bounding_sphere_type = 0;

	if (tool_build_paths(model_path, "render", &data_directory, tag_path, tag_name))
	{
		success = success && intermediate_geometry_enumerate_directory(&data_directory, import_model_object_data_callback, object_data, &error_state, TEST_FLAG(flags, _import_model_object_data_verbose_bit));
	}
	else
	{
		/* a wide string for a narrow format: so in the original */
		error(_error_silent, "### ERROR unable to find 'render' data directory for '%s'", model_path);
		success = false;
	}

	return success;
}

/* the name is not known; the importer that it calls does nothing any more */
static long import_collision_data(s_file_reference const *data_reference, wchar_t const *tag_name, bool verbose)
{
	return NONE;
}

void verify_collision_directory(wchar_t **arguments)
{
	s_file_reference data_reference;
	wchar_t tag_path[256];
	wchar_t tag_name[256];
	bool verbose = false;

	if (tool_build_paths(arguments[0], "collision", &data_reference, tag_path, tag_name))
	{
		long tag_index = import_collision_data(&data_reference, tag_name, verbose);

		if (tag_index != NONE)
		{
			tag_save(tag_index);
			tag_unload(tag_index);
		}
	}
	else
	{
		error(_error_silent, c_string_resource(5014).c_str(), arguments[0]); // "### ERROR unable to find 'collision' data directory for '%s'"
	}
}
