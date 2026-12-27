/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "tag_files/files.h"
#include "tool/geometry/import_collision_model.h"
#include "tool/geometry/import_physics_model.h"
#include "tool/geometry/import_render_model.h"
#include "tool/geometry/import_structure.h"
#include "tool/geometry/monitor_geometry_changes.h"
#include "tool/tool.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\monitor_geometry_changes.cpp"

/* ---------- prototypes */

static bool import_changed_file(s_file_reference *file, void *user_data);
static bool extract_model_argument(wchar_t const *path, wchar_t *argument, long maximum_argument_length);
static bool extract_structure_argument(wchar_t const *path, wchar_t *argument, long maximum_argument_length);

/* ---------- globals */

static import_definition monitor_models_definitions[] =
{
	{ "jms", import_changed_file, NULL, NULL }
};

static file_importer monitor_models_importers[] =
{
	{ "render", import_render_model, extract_model_argument },
	{ "collision", import_collision_model, extract_model_argument },
	{ "physics", import_physics_model, extract_model_argument }
};

static import_definition monitor_structures_definitions[] =
{
	{ "ass", import_changed_file, NULL, NULL }
};

static file_importer monitor_structures_importers[] =
{
	{ "structure", structure_new_from_ass, extract_structure_argument }
};

static file_importer_table monitor_models_importer_table =
{
	monitor_models_importers,
	NUMBEROF(monitor_models_importers)
};

static file_importer_table monitor_structures_importer_table =
{
	monitor_structures_importers,
	NUMBEROF(monitor_structures_importers)
};

/* ---------- code */

static bool import_changed_file(s_file_reference *file, void *user_data)
{
	bool result = false;
	char parent_directory[256];

	file_reference_get_parent_directory(file, parent_directory);

	file_importer_table const *file_import_table = (file_importer_table const *)user_data;

	match_assert(THIS_FILE, 109, file_import_table);

	for (long importer_index = 0; importer_index < file_import_table->count; importer_index++)
	{
		file_importer const *file_importer = &file_import_table->importers[importer_index];

		if (csstricmp(parent_directory, file_importer->directory_name) == 0)
		{
			char file_path[256];
			wchar_t arg_string[256];
			wchar_t file_path_wide[256];

			match_assert(THIS_FILE, 118, file_importer->extract_argument_function);
			match_assert(THIS_FILE, 119, file_importer->import_function);

			file_reference_get_fullpath(file, file_path);

			if (!MultiByteToWideChar(CP_UTF8, 0, file_path, -1, file_path_wide, NUMBEROF(file_path_wide)))
			{
				match_assert(THIS_FILE, 125, false);
			}

			result = file_importer->extract_argument_function(file_path_wide, arg_string, NUMBEROF(arg_string));

			if (result)
			{
				wchar_t *argv = arg_string;

				file_importer->import_function(&argv);
			}
		}
	}

	return result;
}

static bool extract_model_argument(wchar_t const *path, wchar_t *argument, long maximum_argument_length)
{
	s_file_reference temp_reference;
	char temp_reference_name[256];

	if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, temp_reference_name, sizeof(temp_reference_name), NULL, NULL))
	{
		match_assert(THIS_FILE, 152, false);
	}

	file_reference_create_from_path(&temp_reference, temp_reference_name, false);
	file_reference_remove_name(&temp_reference);
	file_reference_remove_directory(&temp_reference);
	file_reference_get_fullpath(&temp_reference, temp_reference_name);

	char *separator = strchr(temp_reference_name, '\\');

	csnzprintf(argument, maximum_argument_length, L"%S", separator ? separator + 1 : temp_reference_name);

	return true;
}

static bool extract_structure_argument(wchar_t const *path, wchar_t *argument, long maximum_argument_length)
{
	wchar_t const *separator = wcschr(path, '\\');

	csnzprintf(argument, maximum_argument_length, L"%s", separator ? separator + 1 : path);

	return true;
}

void monitor_models(wchar_t **arguments)
{
	s_file_reference data_reference;

	file_reference_create_from_path(&data_reference, "data", true);
	data_change_watch_with_import_definitions(monitor_models_definitions, NUMBEROF(monitor_models_definitions), &data_reference, &monitor_models_importer_table);
}

void monitor_structures(wchar_t **arguments)
{
	s_file_reference data_reference;

	file_reference_create_from_path(&data_reference, "data", true);
	data_change_watch_with_import_definitions(monitor_structures_definitions, NUMBEROF(monitor_structures_definitions), &data_reference, &monitor_structures_importer_table);
}
