/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "models/render_model_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"
#include "architect/h2alang/h2alang.h"
#include "tool/bulk_import/bulk_import_framework.h"
#include "tool/geometry/import_render_model.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/geometry/render_geometry/prt_simulation.h"
#include "tool/tool.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\import_render_model.cpp"

enum
{
	_import_render_model_verbose_bit = 0,
	_import_render_model_accurate_bit,
	_import_render_model_prt_bit
};

/* ---------- prototypes */

static bool import_single_render_model(unsigned long flags, wchar_t const *name);
static bool import_render_model_from_directory(unsigned long flags, long tag_index, wchar_t const *directory_name, s_file_reference const *directory);
static bool bulk_import_render_model(wchar_t const *directory, wchar_t const *name, wchar_t const *message);

/* ---------- code */

void import_render_model(wchar_t **arguments)
{
	unsigned long flags = 0;

	import_single_render_model(flags, arguments[0]);
}

static bool import_single_render_model(unsigned long flags, wchar_t const *name)
{
	bool success = true;
	s_file_reference data_directory;
	wchar_t tag_path[256];
	wchar_t tag_name[256];

	if (tool_build_paths(name, "render", &data_directory, tag_path, tag_name))
	{
		long tag_index = NONE;

		{
			char tag_name_char[256];

			if (!WideCharToMultiByte(CP_UTF8, 0, tag_name, -1, tag_name_char, sizeof(tag_name_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 473, false);
			}

			tag_index = tag_load(RENDER_MODEL_DEFINITION_TAG, tag_name_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
		}

		if (tag_index != NONE)
		{
			render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);

			if (tag_import_check_previous_version(&render_model->import_info) &&
				tool_import_files_needed(&render_model->import_info, intermediate_geometry_import_definitions, k_intermediate_geometry_import_definition_count, &data_directory))
			{
			}
			else
			{
				success = false;
			}

			tag_unload(tag_index);
		}

		if (success)
		{
			char tag_name_char[256];

			if (!WideCharToMultiByte(CP_UTF8, 0, tag_name, -1, tag_name_char, sizeof(tag_name_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 500, false);
			}

			tag_index = tag_new(RENDER_MODEL_DEFINITION_TAG, tag_name_char);
			if (tag_index != NONE)
			{
				if (tool_can_save_tag(tag_index, false))
				{
					success = success && import_render_model_from_directory(flags, tag_index, tag_path, &data_directory);

					if (success)
					{
						tag_save(tag_index);
					}
					else
					{
						error(_error_silent, c_string_resource(3425).c_str(), c_string_converter(tag_name).get_wide()); // "### ERROR unable to import render model '%s'"
						success = false;
					}
				}
				else
				{
					error(_error_silent, c_string_resource(3426).c_str(), c_string_converter(tag_name).get_wide()); // "### ERROR render model '%s' is not writable (is it checked out from sourcesafe?)"
					success = false;
				}

				tag_unload(tag_index);
			}
			else
			{
				error(_error_silent, c_string_resource(3427).c_str(), c_string_converter(tag_name).get_wide()); // "### ERROR unable to create render model '%s'"
				success = false;
			}
		}
	}
	else
	{
		error(_error_silent, c_string_resource(5016).c_str(), name); // "### ERROR unable to find 'render' data directory for '%s'"
		success = false;
	}

	return success;
}

/* the importer of 2004 is not in this program */
static bool import_render_model_from_directory(unsigned long flags, long tag_index, wchar_t const *directory_name, s_file_reference const *directory)
{
	bool success = true;

	return success;
}

void import_render_model_verbose(wchar_t **arguments)
{
	unsigned long flags = FLAG(_import_render_model_verbose_bit);

	import_single_render_model(flags, arguments[0]);
}

void import_render_model_accurate(wchar_t **arguments)
{
	unsigned long flags = FLAG(_import_render_model_accurate_bit);

	import_single_render_model(flags, arguments[0]);
}

void import_render_model_overwrite(wchar_t **arguments)
{
	match_vassert(THIS_FILE, 612, false, "this command is only supported in the symbols build");
}

void import_render_model_prt(wchar_t **arguments)
{
	unsigned long flags = FLAG(_import_render_model_prt_bit);
	s_file_reference data_directory;
	wchar_t tag_path[256];
	wchar_t tag_name[256];

	import_single_render_model(flags, arguments[0]);
	if (tool_build_paths(arguments[0], "render", &data_directory, tag_path, tag_name))
	{
		simulate_render_model_prt(tag_name);
	}
}

void extract_render_model_data(wchar_t **arguments)
{
	unsigned long load_flags = FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit);
	long tag_index = tag_load(RENDER_MODEL_DEFINITION_TAG, (char const *)arguments[0], load_flags); // the name is wide: a bug of the original

	if (tag_index != NONE)
	{
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);
		tag_import_info *import_info = TAG_BLOCK_GET_ELEMENT(&render_model->import_info, 0, tag_import_info);

		wprintf(c_string_resource(3429).c_str(), c_string_converter(render_model->name.get_string()).get_wide()); // "name.......... \"%s\"\n"
		wprintf(c_string_resource(2928).c_str(), import_info->build); // "build number.. %d\n"
		wprintf(c_string_resource(2929).c_str(), c_string_converter(import_info->version).get_wide()); // "version....... %s\n"
		wprintf(c_string_resource(2930).c_str(), c_string_converter(import_info->import_date).get_wide()); // "date.......... %s\n"
		wprintf(c_string_resource(2931).c_str(), c_string_converter(import_info->culprit).get_wide()); // "user.......... %s\n"
		wprintf(c_string_resource(2932).c_str(), c_string_converter(import_info->import_time).get_wide()); // "time.......... %s\n"
		wprintf(c_string_resource(2933).c_str(), import_info->files.count); // "files......... %d\n"

		for (long file_index = 0; file_index < import_info->files.count; file_index++)
		{
			tag_import_file *import_file = TAG_BLOCK_GET_ELEMENT(&import_info->files, file_index, tag_import_file);
			char path[256];
			s_file_reference file;
			unsigned long error_code;

			wprintf(c_string_resource(2870).c_str()); // "\n"
			wprintf(c_string_resource(2934).c_str(), c_string_converter(import_file->path).get_wide()); // "extracting \"%s\"\n"
			wprintf(c_string_resource(2935).c_str(), c_string_converter(import_file->modification_date).get_wide()); // "    modification date.. %s\n"
			wprintf(c_string_resource(2936).c_str(), import_file->checksum); // "    checksum (CRC32)... %d\n"
			wprintf(c_string_resource(2937).c_str(), import_file->size); // "    size............... %d bytes\n"
			wprintf(c_string_resource(2938).c_str(), import_file->zipped_data.size); // "    compressed size.... %d bytes\n"

			csnzprintf(path, sizeof(path), "temp\\%s", tag_name_strip_path(import_file->path));
			file_reference_create_from_path(&file, path, false);
			if (file_create(&file) &&
				file_open(&file, FLAG(_permission_write_bit), &error_code) &&
				tag_import_extract_to_file(&render_model->import_info, file_index, &file))
			{
				wprintf(c_string_resource(2939).c_str()); // "    done.\n"
			}
			else
			{
				wprintf(c_string_resource(2940).c_str()); // "    FAILED!!\n"
			}
			file_close(&file);
		}
	}
	else
	{
		wprintf(c_string_resource(3430).c_str(), c_string_converter((char const *)arguments[0]).get_wide()); // "can't find \"%s\"\n"
	}
}

static bool bulk_import_render_model(wchar_t const *directory, wchar_t const *name, wchar_t const *message)
{
	wchar_t input_path[512];
	wchar_t *input_ptr[1];

	input_ptr[0] = input_path;
	csnzprintf(input_path, NUMBEROF(input_path), L"%s\\%s", directory, name);
	import_render_model(input_ptr);

	return true;
}

void bulk_render(wchar_t **arguments)
{
	bulk_import(arguments[0], bulk_import_render_model);
}
