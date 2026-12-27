/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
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
#include "tool/geometry/import_physics_model.h"
#include "tool/geometry/import_render_model.h"
#include "tool/tool.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\bulk_import\\bulk_import.cpp"

/* ---------- prototypes */

void bulk_import_models(char **arguments);
void bulk_import_scenery(char **arguments);
void bulk_import_crates(char **arguments);
/* an original bug: nobody writes the message that these functions pass on; nothing reads it either */

void bulk_import_model_folder(char **arguments);
void bulk_import_scenery_folder(char **arguments);
void bulk_import_crates_folder(char **arguments);

/* of tool/geometry/import_model_object_data.cpp */
bool import_model_object_data(unsigned long flags, char const *model_path, s_model_object_data *object_data);

static long bulk_import_open_tag(unsigned long group_tag, char const *data_path);
static bool bulk_import_model(char const *directory, char const *name, char const *message);
static bool bulk_import_object_of_group(char const *directory, char const *name, char const *message, unsigned long group_tag);
static bool bulk_import_scenery_object(char const *directory, char const *name, char const *message);
static bool bulk_import_crate_object(char const *directory, char const *name, char const *message);
static bool bulk_import_missing_model(char const *directory, char const *name, char const *message);
static bool bulk_import_missing_objects(char const *directory, char const *name, unsigned long object_type_flags, char const *message);

/* ---------- code */

static long bulk_import_open_tag(unsigned long group_tag, char const *data_path)
{
	s_file_reference data_directory;
	char tag_path[256];
	char tag_name[256];
	long tag_index = NONE;

	if (tool_build_paths(data_path, NULL, &data_directory, tag_path, tag_name))
	{
		tag_index = tag_load(group_tag, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
		if (tag_index == NONE)
		{
			tag_index = tag_new(group_tag, tag_name);
		}
		if (tag_index != NONE)
		{
			if (!tool_can_save_tag(tag_index, false))
			{
				error(_error_silent, "### ERROR '%s' is not writable (is it checked out from sourcesafe?)", tag_name);
				tag_unload(tag_index);
				tag_index = NONE;
			}
		}
		else
		{
			error(_error_silent, "### ERROR unable to open or create '%s'", tag_name);
		}
	}
	else
	{
		error(_error_silent, "### ERROR unable to find data directory for '%s'", data_path);
	}

	return tag_index;
}

static bool bulk_import_model(char const *directory, char const *name, char const *message)
{
	char input_path[512];
	char tag_path[512];
	char *input_ptr[1];
	s_model_object_data model_data;
	long tag_index;

	input_ptr[0] = input_path;
	csnzprintf(input_path, sizeof(input_path), "%s\\%s", directory, name);
	csnzprintf(tag_path, sizeof(tag_path), "%s\\%s", input_path, name);

	printf("\n... searching for render model: %s\n", input_path);
	import_render_model(input_ptr);
	printf("\n... searching for collision model: %s\n", input_path);
	import_collision_model(input_ptr);
	printf("\n... searching for physics model: %s\n", input_path);
	import_physics_model(input_ptr);
	import_model_object_data(0, input_path, &model_data);

	tag_index = bulk_import_open_tag(MODEL_DEFINITION_TAG, input_path);
	if (tag_index != NONE)
	{
		s_model_definition *model;

		printf("\n... setting references within model tag: %s\n", tag_path);
		model = model_definition_get(tag_index);
		if (model)
		{
			s_model_object_data *current_model_data;

			if (tag_exists(RENDER_MODEL_DEFINITION_TAG, tag_path))
			{
				printf("  ... adding references to render model tag: %s\n", tag_path);
				tag_reference_set(&model->render_model, RENDER_MODEL_DEFINITION_TAG, tag_path);
			}
			if (tag_exists(COLLISION_MODEL_DEFINITION_TAG, tag_path))
			{
				printf("  ... adding references to collision model tag: %s\n", tag_path);
				tag_reference_set(&model->collision_model, COLLISION_MODEL_DEFINITION_TAG, tag_path);
			}
			if (tag_exists(PHYSICS_MODEL_DEFINITION_TAG, tag_path))
			{
				printf("  ... adding references to physics model tag: %s\n", tag_path);
				tag_reference_set(&model->physics_model, PHYSICS_MODEL_DEFINITION_TAG, tag_path);
			}
			if (model->model_object_data.count == 0)
			{
				tag_block_add_element(&model->model_object_data);
			}
			current_model_data = (s_model_object_data *)tag_block_get_element(&model->model_object_data, 0);
			match_assert(THIS_FILE, 124, current_model_data);
			csmemcpy(current_model_data, &model_data, sizeof(model_data));
		}
		if (!tag_save(tag_index))
		{
			error(_error_silent, "### ERROR unable to save model tag '%s'", tag_path);
			tag_unload(tag_index);
		}
	}

	return true;
}

static bool bulk_import_object_of_group(char const *directory, char const *name, char const *message, unsigned long group_tag)
{
	if (bulk_import_model(directory, name, message))
	{
		char data_path[512];
		char tag_name[512];
		long tag_index;

		csnzprintf(data_path, sizeof(data_path), "%s\\%s", directory, name);
		csnzprintf(tag_name, sizeof(tag_name), "%s\\%s", data_path, name);
		tag_index = bulk_import_open_tag(group_tag, data_path);
		if (tag_index != NONE)
		{
			object_definition *object;

			printf("\n... setting references within scenery tag: %s\n", tag_name);
			object = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, tag_index);
			if (object && tag_exists(MODEL_DEFINITION_TAG, tag_name))
			{
				printf("  ... adding reference to model tag: %s\n", tag_name);
				tag_reference_set(&object->object.model, MODEL_DEFINITION_TAG, tag_name);
			}
			if (!tag_save(tag_index))
			{
				error(_error_silent, "### ERROR unable to save %s tag '%s'", tag_group_get(group_tag)->name, tag_name);
				tag_unload(tag_index);
			}
		}
	}

	return true;
}

static bool bulk_import_crate_object(char const *directory, char const *name, char const *message)
{
	return bulk_import_object_of_group(directory, name, message, 'bloc');
}

static bool bulk_import_scenery_object(char const *directory, char const *name, char const *message)
{
	return bulk_import_object_of_group(directory, name, message, 'scen');
}

static bool bulk_import_missing_model(char const *directory, char const *name, char const *message)
{
	char data_path[512];
	char tag_name[512];
	char *arguments[1];

	arguments[0] = data_path;
	csnzprintf(data_path, sizeof(data_path), "%s\\%s", directory, name);
	csnzprintf(tag_name, sizeof(tag_name), "%s\\%s", data_path, name);

	if (!tag_exists(MODEL_DEFINITION_TAG, tag_name))
	{
		long tag_index = tag_new(MODEL_DEFINITION_TAG, tag_name);

		if (tag_index != NONE)
		{
			s_model_definition *model;

			printf("\n... creating model: %s\n", tag_name);
			printf("\n... searching for render model: %s\n", data_path);
			import_render_model(arguments);
			printf("\n... searching for collision model: %s\n", data_path);
			import_collision_model(arguments);
			printf("\n... searching for physics model: %s\n", data_path);
			import_physics_model(arguments);

			printf("\n... setting references within model tag: %s\n", tag_name);
			model = model_definition_get(tag_index);
			if (model)
			{
				if (tag_exists(RENDER_MODEL_DEFINITION_TAG, tag_name))
				{
					printf("  ... adding references to render model tag: %s\n", tag_name);
					tag_reference_set(&model->render_model, RENDER_MODEL_DEFINITION_TAG, tag_name);
				}
				if (tag_exists(COLLISION_MODEL_DEFINITION_TAG, tag_name))
				{
					printf("  ... adding references to collision model tag: %s\n", tag_name);
					tag_reference_set(&model->collision_model, COLLISION_MODEL_DEFINITION_TAG, tag_name);
				}
				if (tag_exists(PHYSICS_MODEL_DEFINITION_TAG, tag_name))
				{
					printf("  ... adding references to physics model tag: %s\n", tag_name);
					tag_reference_set(&model->physics_model, PHYSICS_MODEL_DEFINITION_TAG, tag_name);
				}
			}
			if (!tag_save(tag_index))
			{
				error(_error_silent, "### ERROR unable to save model tag '%s'", tag_name);
				tag_unload(tag_index);
			}
		}
	}

	return true;
}

static bool bulk_import_missing_objects(char const *directory, char const *name, unsigned long object_type_flags, char const *message)
{
	if (bulk_import_missing_model(directory, name, message))
	{
		char input_path[256];
		char tag_path[256];

		csnzprintf(input_path, sizeof(input_path), "%s\\%s", directory, name);
		csnzprintf(tag_path, sizeof(tag_path), "%s\\%s", input_path, name);
		for (long object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			if (TEST_FLAG(object_type_flags, object_type))
			{
				unsigned long group_tag = object_type_definition_get((e_object_type)object_type)->group_tag;

				if (group_tag != NONE && !tag_exists(group_tag, tag_path))
				{
					long tag_index = tag_new(group_tag, tag_path);

					if (tag_index != NONE)
					{
						object_definition *object;

						printf("\n... setting references within %s tag: %s\n", tag_group_get(group_tag)->name, tag_path);
						object = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, tag_index);
						if (object && tag_exists(MODEL_DEFINITION_TAG, tag_path))
						{
							printf("  ... adding reference to model tag: %s\n", tag_path);
							tag_reference_set(&object->object.model, MODEL_DEFINITION_TAG, tag_path);
						}
						if (!tag_save(tag_index))
						{
							error(_error_silent, "### ERROR unable to save scenery tag '%s'", tag_path);
							tag_unload(tag_index);
						}
					}
				}
			}
		}
	}

	return true;
}

void bulk_import_models(char **arguments)
{
	bulk_import(arguments[0], bulk_import_model);
}

void bulk_import_scenery(char **arguments)
{
	bulk_import(arguments[0], bulk_import_scenery_object);
}

void bulk_import_crates(char **arguments)
{
	bulk_import(arguments[0], bulk_import_crate_object);
}

void bulk_import_model_folder(char **arguments)
{
	s_file_reference file;
	char directory[256];
	char name[256];
	char message[256];

	file_reference_create_from_path(&file, arguments[0], false);
	file_reference_get_name(&file, FLAG(_name_filename_bit), name);
	file_reference_get_name(&file, FLAG(_name_directory_bit), directory);
	bulk_import_model(directory, name, message);
}

void bulk_import_scenery_folder(char **arguments)
{
	s_file_reference file;
	char directory[256];
	char name[256];
	char message[256];

	file_reference_create_from_path(&file, arguments[0], false);
	file_reference_get_name(&file, FLAG(_name_filename_bit), name);
	file_reference_get_name(&file, FLAG(_name_directory_bit), directory);
	bulk_import_scenery_object(directory, name, message);
}

void bulk_import_crates_folder(char **arguments)
{
	s_file_reference file;
	char directory[256];
	char name[256];
	char message[256];

	file_reference_create_from_path(&file, arguments[0], false);
	file_reference_get_name(&file, FLAG(_name_filename_bit), name);
	file_reference_get_name(&file, FLAG(_name_directory_bit), directory);
	bulk_import_crate_object(directory, name, message);
}

bool bulk_import_object(char const *object_name, unsigned long object_type_flags)
{
	s_file_reference data_directory;
	char tag_name[256];
	char tag_path[256];
	char results[256];

	file_reference_create_from_path(&data_directory, object_name, true);
	file_reference_remove_directory(&data_directory);
	file_reference_get_name(&data_directory, FLAG(_name_parent_directory_bit), tag_name);
	file_reference_remove_directory(&data_directory);
	file_reference_get_name(&data_directory, FLAG(_name_directory_bit), tag_path);

	return bulk_import_missing_objects(tag_path, tag_name, object_type_flags, results);
}
