/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "cseries/cseries_errors.h"
#include "architect/h2alang/h2alang.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/bulk_import/bulk_import.h"
#include "tool/bulk_import/bulk_import_framework.h"
#include "tool/geometry/import_collision_model.h"
#include "tool/geometry/import_model_object_data.h"
#include "tool/geometry/import_physics_model.h"
#include "tool/geometry/import_render_model.h"
#include "tool/tool.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\bulk_import\\bulk_import.cpp"

/* ---------- prototypes */

void bulk_import_models(wchar_t **arguments);
void bulk_import_scenery(wchar_t **arguments);
void bulk_import_crates(wchar_t **arguments);
/* an original bug: nobody writes the message that these functions pass on; nothing reads it either */

void bulk_import_model_folder(wchar_t **arguments);
void bulk_import_scenery_folder(wchar_t **arguments);
void bulk_import_crates_folder(wchar_t **arguments);

static long bulk_import_open_tag(unsigned long group_tag, wchar_t const *data_path);
static bool bulk_import_model(wchar_t const *directory, wchar_t const *name, wchar_t const *message);
static bool bulk_import_object_of_group(wchar_t const *directory, wchar_t const *name, wchar_t const *message, unsigned long group_tag);
static bool bulk_import_scenery_object(wchar_t const *directory, wchar_t const *name, wchar_t const *message);
static bool bulk_import_crate_object(wchar_t const *directory, wchar_t const *name, wchar_t const *message);
static bool bulk_import_missing_model(char const *directory, char const *name, wchar_t const *message);
static bool bulk_import_missing_objects(char const *directory, char const *name, unsigned long object_type_flags, wchar_t const *message);

/* ---------- code */

static bool bulk_import_model(wchar_t const *directory, wchar_t const *name, wchar_t const *message)
{
	wchar_t input_path[512];
	wchar_t tag_path[512];
	wchar_t *input_ptr[1];
	s_model_object_data model_data;
	long tag_index;

	input_ptr[0] = input_path;
	csnzprintf(input_path, NUMBEROF(input_path), L"%s\\%s", directory, name);
	csnzprintf(tag_path, NUMBEROF(tag_path), L"%s\\%s", input_path, name);

	wprintf(c_string_resource(3328).c_str(), c_string_converter(input_path).get_wide()); // "\n... searching for render model: %s\n"
	import_render_model(input_ptr);
	wprintf(c_string_resource(3329).c_str(), c_string_converter(input_path).get_wide()); // "\n... searching for collision model: %s\n"
	import_collision_model(input_ptr);
	wprintf(c_string_resource(3330).c_str(), c_string_converter(input_path).get_wide()); // "\n... searching for physics model: %s\n"
	import_physics_model(input_ptr);
	import_model_object_data(0, input_path, &model_data);

	tag_index = bulk_import_open_tag(MODEL_DEFINITION_TAG, input_path);
	if (tag_index != NONE)
	{
		wprintf(c_string_resource(3331).c_str(), c_string_converter(tag_path).get_wide()); // "\n... setting references within model tag: %s\n"

		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, tag_index);

		if (model)
		{
			char tag_path_char[512];

			if (!WideCharToMultiByte(CP_UTF8, 0, tag_path, -1, tag_path_char, sizeof(tag_path_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 111, false);
			}

			if (tag_exists(RENDER_MODEL_DEFINITION_TAG, tag_path_char))
			{
				wprintf(c_string_resource(3332).c_str(), c_string_converter(tag_path).get_wide()); // "  ... adding references to render model tag: %s\n"
				tag_reference_set(&model->render_model, RENDER_MODEL_DEFINITION_TAG, tag_path_char);
			}
			if (tag_exists(COLLISION_MODEL_DEFINITION_TAG, tag_path_char))
			{
				wprintf(c_string_resource(3333).c_str(), c_string_converter(tag_path).get_wide()); // "  ... adding references to collision model tag: %s\n"
				tag_reference_set(&model->collision_model, COLLISION_MODEL_DEFINITION_TAG, tag_path_char);
			}
			if (tag_exists(PHYSICS_MODEL_DEFINITION_TAG, tag_path_char))
			{
				wprintf(c_string_resource(3334).c_str(), c_string_converter(tag_path).get_wide()); // "  ... adding references to physics model tag: %s\n"
				tag_reference_set(&model->physics_model, PHYSICS_MODEL_DEFINITION_TAG, tag_path_char);
			}
			if (model->model_object_data.count == 0)
			{
				tag_block_add_element(&model->model_object_data);
			}

			s_model_object_data *current_model_data = (s_model_object_data *)tag_block_get_element(&model->model_object_data, 0);

			match_assert(THIS_FILE, 135, current_model_data);
			csmemcpy(current_model_data, &model_data, sizeof(model_data));
		}
		if (!tag_save(tag_index))
		{
			error(_error_silent, c_string_resource(3335).c_str(), c_string_converter(tag_path).get_wide()); // "### ERROR unable to save model tag '%s'"
			tag_unload(tag_index);
		}
	}

	return true;
}

static long bulk_import_open_tag(unsigned long group_tag, wchar_t const *data_path)
{
	long tag_index = NONE;
	s_file_reference data_directory;
	wchar_t tag_path[256];
	wchar_t tag_name[256];

	if (tool_build_paths(data_path, NULL, &data_directory, tag_path, tag_name))
	{
		char tag_name_char[256];

		if (!WideCharToMultiByte(CP_UTF8, 0, tag_name, -1, tag_name_char, sizeof(tag_name_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 41, false);
		}

		tag_index = tag_load(group_tag, tag_name_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
		if (tag_index == NONE)
		{
			tag_index = tag_new(group_tag, tag_name_char);
		}
		if (tag_index != NONE)
		{
			if (!tool_can_save_tag(tag_index, false))
			{
				error(_error_silent, c_string_resource(3325).c_str(), c_string_converter(tag_name).get_wide()); // "### ERROR '%s' is not writable (is it checked out from sourcesafe?)"
				tag_unload(tag_index);
				tag_index = NONE;
			}
		}
		else
		{
			error(_error_silent, c_string_resource(3326).c_str(), c_string_converter(tag_name).get_wide()); // "### ERROR unable to open or create '%s'"
		}
	}
	else
	{
		error(_error_silent, c_string_resource(3327).c_str(), c_string_converter(data_path).get_wide()); // "### ERROR unable to find data directory for '%s'"
	}

	return tag_index;
}

void bulk_import_model_folder(wchar_t **arguments)
{
	s_file_reference data_directory;
	char tag_path[256];
	char tag_name[256];
	wchar_t results[256];
	wchar_t tag_path_wide[260];
	wchar_t tag_name_wide[260];

	file_reference_create_from_path(&data_directory, (char const *)arguments[0], false); // the path is wide: a bug of the original
	file_reference_get_name(&data_directory, FLAG(_name_filename_bit), tag_name);
	file_reference_get_name(&data_directory, FLAG(_name_directory_bit), tag_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, tag_path, -1, tag_path_wide, NUMBEROF(tag_path_wide)))
	{
		match_assert(THIS_FILE, 351, false);
	}

	if (!MultiByteToWideChar(CP_UTF8, 0, tag_name, -1, tag_name_wide, NUMBEROF(tag_name_wide)))
	{
		match_assert(THIS_FILE, 356, false);
	}

	bulk_import_model(tag_path_wide, tag_name_wide, results);
}

void bulk_import_models(wchar_t **arguments)
{
	bulk_import(arguments[0], bulk_import_model);
}

void bulk_import_scenery_folder(wchar_t **arguments)
{
	s_file_reference data_directory;
	char tag_path[256];
	char tag_name[256];
	wchar_t results[256];
	wchar_t tag_path_wide[260];
	wchar_t tag_name_wide[260];

	file_reference_create_from_path(&data_directory, (char const *)arguments[0], false); // the path is wide: a bug of the original
	file_reference_get_name(&data_directory, FLAG(_name_filename_bit), tag_name);
	file_reference_get_name(&data_directory, FLAG(_name_directory_bit), tag_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, tag_path, -1, tag_path_wide, NUMBEROF(tag_path_wide)))
	{
		match_assert(THIS_FILE, 384, false);
	}

	if (!MultiByteToWideChar(CP_UTF8, 0, tag_name, -1, tag_name_wide, NUMBEROF(tag_name_wide)))
	{
		match_assert(THIS_FILE, 389, false);
	}

	bulk_import_scenery_object(tag_path_wide, tag_name_wide, results);
}

static bool bulk_import_scenery_object(wchar_t const *directory, wchar_t const *name, wchar_t const *message)
{
	return bulk_import_object_of_group(directory, name, message, 'scen');
}

static bool bulk_import_object_of_group(wchar_t const *directory, wchar_t const *name, wchar_t const *message, unsigned long group_tag)
{
	if (bulk_import_model(directory, name, message))
	{
		wchar_t input_path[512];
		wchar_t tag_path[512];
		wchar_t *input_ptr = input_path; // unused in the original as well

		csnzprintf(input_path, NUMBEROF(input_path), L"%s\\%s", directory, name);
		csnzprintf(tag_path, NUMBEROF(tag_path), L"%s\\%s", input_path, name);

		long tag_index = bulk_import_open_tag(group_tag, input_path);

		if (tag_index != NONE)
		{
			wprintf(c_string_resource(3336).c_str(), c_string_converter(tag_path).get_wide()); // "\n... setting references within scenery tag: %s\n"

			object_definition *object = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, tag_index);

			if (object)
			{
				char tag_path_char[512];

				if (!WideCharToMultiByte(CP_UTF8, 0, tag_path, -1, tag_path_char, sizeof(tag_path_char), NULL, NULL))
				{
					match_assert(THIS_FILE, 177, false);
				}

				if (tag_exists(MODEL_DEFINITION_TAG, tag_path_char))
				{
					wprintf(c_string_resource(3337).c_str(), c_string_converter(tag_path).get_wide()); // "  ... adding reference to model tag: %s\n"
					tag_reference_set(&object->object.model, MODEL_DEFINITION_TAG, tag_path_char);
				}
			}
			if (!tag_save(tag_index))
			{
				tag_group *group = tag_group_get(group_tag);

				error(_error_silent, c_string_resource(3338).c_str(), c_string_converter(group->name).get_wide(), c_string_converter(tag_path).get_wide()); // "### ERROR unable to save %s tag '%s'"
				tag_unload(tag_index);
			}
		}
	}

	return true;
}

void bulk_import_crates_folder(wchar_t **arguments)
{
	s_file_reference data_directory;
	char tag_path[256];
	char tag_name[256];
	wchar_t results[256];
	wchar_t tag_path_wide[260];
	wchar_t tag_name_wide[260];

	file_reference_create_from_path(&data_directory, (char const *)arguments[0], false); // the path is wide: a bug of the original
	file_reference_get_name(&data_directory, FLAG(_name_filename_bit), tag_name);
	file_reference_get_name(&data_directory, FLAG(_name_directory_bit), tag_path);

	if (!MultiByteToWideChar(CP_UTF8, 0, tag_path, -1, tag_path_wide, NUMBEROF(tag_path_wide)))
	{
		match_assert(THIS_FILE, 410, false);
	}

	if (!MultiByteToWideChar(CP_UTF8, 0, tag_name, -1, tag_name_wide, NUMBEROF(tag_name_wide)))
	{
		match_assert(THIS_FILE, 415, false);
	}

	bulk_import_crate_object(tag_path_wide, tag_name_wide, results);
}

static bool bulk_import_crate_object(wchar_t const *directory, wchar_t const *name, wchar_t const *message)
{
	return bulk_import_object_of_group(directory, name, message, 'bloc');
}

void bulk_import_scenery(wchar_t **arguments)
{
	bulk_import(arguments[0], bulk_import_scenery_object);
}

void bulk_import_crates(wchar_t **arguments)
{
	bulk_import(arguments[0], bulk_import_crate_object);
}

bool bulk_import_object(char const *object_name, unsigned long object_type_flags)
{
	s_file_reference data_directory;
	char tag_path[256];
	char tag_name[256];
	wchar_t results[256];

	file_reference_create_from_path(&data_directory, object_name, true);
	file_reference_remove_directory(&data_directory);
	file_reference_get_name(&data_directory, FLAG(_name_parent_directory_bit), tag_name);
	file_reference_remove_directory(&data_directory);
	file_reference_get_name(&data_directory, FLAG(_name_directory_bit), tag_path);

	return bulk_import_missing_objects(tag_path, tag_name, object_type_flags, results);
}

static bool bulk_import_missing_objects(char const *directory, char const *name, unsigned long object_type_flags, wchar_t const *message)
{
	if (bulk_import_missing_model(directory, name, message))
	{
		char input_path[256];
		char tag_path[256];

		csnzprintf(input_path, sizeof(input_path), "%s\\%s", directory, name);
		csnzprintf(tag_path, sizeof(tag_path), "%s\\%s", input_path, name);
		for (e_object_type object_type = _object_type_biped; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
		{
			if (TEST_FLAG(object_type_flags, object_type))
			{
				unsigned long group_tag = object_type_definition_get(object_type)->group_tag;

				if (group_tag != NONE && !tag_exists(group_tag, tag_path))
				{
					long tag_index = tag_new(group_tag, tag_path);

					if (tag_index != NONE)
					{
						wprintf(c_string_resource(3340).c_str(), c_string_converter(tag_group_get(group_tag)->name).get_wide(), c_string_converter(tag_path).get_wide()); // "\n... setting references within %s tag: %s\n"

						object_definition *object = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, tag_index);

						if (object && tag_exists(MODEL_DEFINITION_TAG, tag_path))
						{
							wprintf(c_string_resource(3337).c_str(), c_string_converter(tag_path).get_wide()); // "  ... adding reference to model tag: %s\n"
							tag_reference_set(&object->object.model, MODEL_DEFINITION_TAG, tag_path);
						}
						if (!tag_save(tag_index))
						{
							error(_error_silent, c_string_resource(3341).c_str(), c_string_converter(tag_path).get_wide()); // "### ERROR unable to save scenery tag '%s'"
							tag_unload(tag_index);
						}
					}
				}
			}
		}
	}

	return true;
}

static bool bulk_import_missing_model(char const *directory, char const *name, wchar_t const *message)
{
	char input_path[512];
	char tag_path[512];
	char *input_ptr = input_path;

	csnzprintf(input_path, sizeof(input_path), "%s\\%s", directory, name);
	csnzprintf(tag_path, sizeof(tag_path), "%s\\%s", input_path, name);

	if (!tag_exists(MODEL_DEFINITION_TAG, tag_path))
	{
		long tag_index = tag_new(MODEL_DEFINITION_TAG, tag_path);

		if (tag_index != NONE)
		{
			wprintf(c_string_resource(3339).c_str(), c_string_converter(tag_path).get_wide()); // "\n... creating model: %s\n"

			wchar_t *input_ptr_wide[1];

			input_ptr_wide[0] = new wchar_t[512];
			wcsncpy(input_ptr_wide[0], c_string_converter(input_ptr).get_wide(), 512);

			wprintf(c_string_resource(3328).c_str(), c_string_converter(input_path).get_wide()); // "\n... searching for render model: %s\n"
			import_render_model(input_ptr_wide);
			wprintf(c_string_resource(3329).c_str(), c_string_converter(input_path).get_wide()); // "\n... searching for collision model: %s\n"
			import_collision_model(input_ptr_wide);
			wprintf(c_string_resource(3330).c_str(), c_string_converter(input_path).get_wide()); // "\n... searching for physics model: %s\n"
			import_physics_model(input_ptr_wide);
			delete input_ptr_wide[0];

			wprintf(c_string_resource(3331).c_str(), c_string_converter(tag_path).get_wide()); // "\n... setting references within model tag: %s\n"

			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, tag_index);

			if (model)
			{
				if (tag_exists(RENDER_MODEL_DEFINITION_TAG, tag_path))
				{
					wprintf(c_string_resource(3332).c_str(), c_string_converter(tag_path).get_wide()); // "  ... adding references to render model tag: %s\n"
					tag_reference_set(&model->render_model, RENDER_MODEL_DEFINITION_TAG, tag_path);
				}
				if (tag_exists(COLLISION_MODEL_DEFINITION_TAG, tag_path))
				{
					wprintf(c_string_resource(3333).c_str(), c_string_converter(tag_path).get_wide()); // "  ... adding references to collision model tag: %s\n"
					tag_reference_set(&model->collision_model, COLLISION_MODEL_DEFINITION_TAG, tag_path);
				}
				if (tag_exists(PHYSICS_MODEL_DEFINITION_TAG, tag_path))
				{
					wprintf(c_string_resource(3334).c_str(), c_string_converter(tag_path).get_wide()); // "  ... adding references to physics model tag: %s\n"
					tag_reference_set(&model->physics_model, PHYSICS_MODEL_DEFINITION_TAG, tag_path);
				}
			}
			if (!tag_save(tag_index))
			{
				error(_error_silent, c_string_resource(3335).c_str(), c_string_converter(tag_path).get_wide()); // "### ERROR unable to save model tag '%s'"
				tag_unload(tag_index);
			}
		}
	}

	return true;
}
