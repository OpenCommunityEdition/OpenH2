/* ---------- headers */

#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "tag_files/files.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"

#include <ctype.h>
#include <stdio.h>
#include <vector>
#include <wchar.h>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\connected_geometry_shader.cpp"

enum
{
	k_maximum_shader_path_length = 260
};

/* ---------- prototypes */

static long find_shader_tags(shader_collection const *collection, wchar_t const *shader_name, unsigned long group_tag, long *out_shader_tag_group, wchar_t *out_shader_path);

/* ---------- code */

void connected_geometry::load_shader_collections(s_file_reference const *referring_file)
{
	match_assert(THIS_FILE, 46, shader_collections.count == 0);
	match_assert(THIS_FILE, 48, TEST_BIT(load_parameter_flags, _connected_geometry_load_shaders_using_collections_bit) || TEST_BIT(load_parameter_flags, _connected_geometry_load_shaders_using_directories_bit));

	if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_using_directories_bit))
	{
		char const *data_directory = "data\\";
		char const *tags_directory = "tags\\";
		char const *render_directory = "render";
		char const *shaders_directory = "shaders";
		char const *objects_directory = "objects";
		s_file_reference current_directory;
		bool done = false;
		char directory_path[k_maximum_filename_length];

		file_reference_get_directory(referring_file, directory_path);
		if (strncmp(directory_path, data_directory, strlen(data_directory)) == 0)
		{
			match_assert(THIS_FILE, 70, strlen(data_directory) == strlen(tags_directory));
			strncpy_s(directory_path, NUMBEROF(directory_path), tags_directory, strlen(tags_directory));
		}
		else
		{
			error(_error_silent, c_string_resource(3490).c_str(), c_string_converter(directory_path).get_wide(), c_string_converter(data_directory).get_wide());
		}

		file_reference_create_from_path(&current_directory, directory_path, true);
		file_reference_get_parent_directory(&current_directory, directory_path);
		if (strcmp(directory_path, render_directory) == 0)
		{
			file_reference_remove_directory(&current_directory);
		}

		do
		{
			char current_directory_name[k_maximum_filename_length];
			s_file_reference shader_directory;

			file_reference_get_parent_directory(&current_directory, current_directory_name);
			file_reference_copy(&shader_directory, &current_directory);
			file_reference_add_directory(&shader_directory, shaders_directory);
			if (file_exists(&shader_directory))
			{
				shader_collection *collection = shader_collections.get_new_element();
				char directory_path[k_maximum_filename_length];

				if (!MultiByteToWideChar(CP_UTF8, 0, current_directory_name, NONE, collection->name, NUMBEROF(collection->name)))
				{
					match_assert(THIS_FILE, 110, false);
				}

				collection->named_collection = false;
				file_reference_get_directory(&shader_directory, directory_path);
				match_assert(THIS_FILE, 116, strncmp(directory_path, tags_directory, strlen(tags_directory)) == 0);

				if (!MultiByteToWideChar(CP_UTF8, 0, &directory_path[strlen(tags_directory)], NONE, collection->directory, NUMBEROF(collection->directory)))
				{
					match_assert(THIS_FILE, 120, false);
				}
			}

			if (strcmp(current_directory_name, objects_directory) == 0)
			{
				done = true;
			}
			else
			{
				s_file_reference previous_directory;

				file_reference_copy(&previous_directory, &current_directory);
				file_reference_remove_directory(&current_directory);
				if (file_references_equal(&current_directory, &previous_directory))
				{
					done = true;
				}
			}
		} while (!done);
	}

	if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_using_collections_bit))
	{
		std::vector<char *> shader_collections_paths;
		s_file_reference directory;
		s_find_file_data find_data;
		s_file_reference file;
		/* not used; the name is a guess */
		long file_count = 0;

		file_reference_create_from_path(&directory, "tags\\scenarios\\shaders", true);
		find_files_start_with_search_spec(&find_data, 0, &directory, "*.shader_collections");
		while (find_files_next(&find_data, &file, NULL))
		{
			char file_name[k_maximum_shader_path_length] = "";
			bool already_found;

			file_reference_get_name(&file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), file_name);
			already_found = false;
			for (unsigned long path_index = 0; path_index < shader_collections_paths.size(); path_index++)
			{
				already_found = strcmp(shader_collections_paths[path_index], file_name) == 0;
			}

			if (!already_found)
			{
				char *stored_file_name = new char[k_maximum_shader_path_length];

				strcpy_s(stored_file_name, k_maximum_shader_path_length, file_name);
				shader_collections_paths.push_back(stored_file_name);
			}
		}

		find_files_end(&find_data);

		if (shader_collections_paths.size() <= 0)
		{
			error(_error_silent, c_string_resource(0x144f).c_str());
		}

		for (unsigned long path_index = 0; path_index < shader_collections_paths.size(); path_index++)
		{
			FILE *shader_collection_file = NULL;

			if (fopen_s(&shader_collection_file, shader_collections_paths[path_index], "r") == 0)
			{
				wchar_t linebuf[1024];

				while (fgetws(linebuf, NUMBEROF(linebuf), shader_collection_file))
				{
					wchar_t *comment = wcschr(linebuf, ';');

					if (comment)
					{
						*comment = '\0';
					}

					shader_collection *collection = NULL;
					wchar_t const *separators = L"\t ";
					wchar_t *token;
					wchar_t *context = NULL;
					bool name_found = false;
					bool directory_found = false;
					/* never set; the name is a guess */
					bool invalid_entry = false;

					token = wcstok_s(linebuf, separators, &context);
					while (token && !invalid_entry)
					{
						wchar_t *token_end = token + csstrnlen(token, k_maximum_filename_length - 1) - 1;

						while (token_end >= token && isspace(*token_end))
						{
							token_end--;
						}

						if (token_end >= token)
						{
							token_end[1] = '\0';

							if (!name_found)
							{
								shader_collection *other_collection = shader_collections.begin();

								for (other_collection = shader_collections.begin(); other_collection != shader_collections.end(); other_collection++)
								{
									wchar_t const *other_name = other_collection->name;

									if (wcscmp(token, other_name) == 0)
									{
										error(_error_silent, c_string_resource(0x1450).c_str(), c_string_converter(token).get_wide(), c_string_converter(shader_collections_paths[path_index]).get_wide());
									}
								}

								if (!invalid_entry)
								{
									match_assert(THIS_FILE, 264, collection == NULL);
									collection = shader_collections.get_new_element();
									csstrnzcpy(collection->name, token, NUMBEROF(collection->name));
									if (wcscmp(collection->name, L"*") == 0)
									{
										collection->named_collection = false;
									}
									else
									{
										collection->named_collection = true;
									}

									name_found = true;
								}
							}
							else if (!directory_found)
							{
								csstrnzcpy(collection->directory, token, NUMBEROF(collection->directory));
								directory_found = true;
							}
							else
							{
								error(_error_silent, c_string_resource(3491).c_str());
								error(_error_silent, c_string_resource(3492).c_str(), c_string_converter(collection->name).get_wide(), c_string_converter(collection->directory).get_wide());
								error(_error_silent, c_string_resource(3493).c_str());
								break;
							}
						}

						token = wcstok_s(NULL, separators, &context);
					}

					if (name_found)
					{
						match_assert(THIS_FILE, 306, collection != NULL);

						if (!directory_found)
						{
							error(_error_silent, c_string_resource(3494).c_str(), c_string_converter(collection->name).get_wide());
							collection->invalid_directory = true;
						}
						else
						{
							s_file_reference collection_directory;
							char collection_path[k_maximum_shader_path_length];

							csnzprintf(collection_path, NUMBEROF(collection_path), "tags\\%s", c_string_converter(collection->directory).get_utf8());
							file_reference_create_from_path(&collection_directory, collection_path, true);
							if (!file_exists(&collection_directory))
							{
								collection->invalid_directory = true;
								collection->invalid_directory_warn_on_use = true;
							}
						}
					}
				}

				fclose(shader_collection_file);
			}

			delete[] shader_collections_paths[path_index];
		}

		if (shader_collections.count == 0)
		{
			shader_collection *collection = shader_collections.get_new_element();

			csstrnzcpy(collection->name, L"", NUMBEROF(collection->name));
			/* an original bug: this is the size of one character, so the directory stays empty */
			csstrnzcpy(collection->directory, L"scenarios\\shaders", sizeof(collection->directory[0]) / sizeof(wchar_t));
			collection->named_collection = false;
			error(_error_silent, c_string_resource(3495).c_str(), c_string_converter(L"scenarios\\shaders").get_wide());
		}
	}

	shader_collections_initialized = true;
}

bool connected_geometry::prepare_shader_collection(long collection_index)
{
	shader_collection *collection = shader_collections.get_element(collection_index);
	bool result = false;

	if (collection->invalid_directory)
	{
		if (collection->invalid_directory_warn_on_use)
		{
			error(_error_silent, c_string_resource(3499).c_str(), c_string_converter(collection->name).get_wide(), c_string_converter(collection->directory).get_wide());
			collection->invalid_directory_warn_on_use = false;
		}
	}
	else
	{
		if (!collection->tag_file_index)
		{
			wchar_t progress_string[1024];
			char shader_directory_char[k_maximum_shader_path_length];

			csnzprintf(progress_string, NUMBEROF(progress_string), c_string_resource(0x1412).c_str(), c_string_converter(collection->name).get_wide(), c_string_converter(collection->directory).get_wide());
			progress_new(progress_string);

			if (!WideCharToMultiByte(CP_UTF8, 0, collection->directory, NONE, shader_directory_char, NUMBEROF(shader_directory_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 407, false);
			}

			collection->tag_file_index = tag_file_index_build(NULL, NULL, shader_directory_char, false);
			progress_done();
		}

		result = collection->tag_file_index != NULL;
	}

	return result;
}

long connected_geometry::find_shader_in_collection(long collection_index, wchar_t const *shader_name, long *out_shader_tag_group, wchar_t *out_shader_path)
{
	long match_count = 0;

	match_assert(THIS_FILE, 511, out_shader_path);

	if (prepare_shader_collection(collection_index))
	{
		shader_collection const *collection = shader_collections.get_element(collection_index);

		match_count = find_shader_tags(collection, shader_name, SHADER_DEFINITION_TAG, out_shader_tag_group, out_shader_path);
	}

	return match_count;
}

static long find_shader_tags(shader_collection const *collection, wchar_t const *shader_name, unsigned long group_tag, long *out_shader_tag_group, wchar_t *out_shader_path)
{
	tag_file_index_iterator iterator;
	tag_file_index_file found_file;
	long match_count = 0;
	char shader_name_char[k_maximum_shader_path_length];

	if (!WideCharToMultiByte(CP_UTF8, 0, shader_name, NONE, shader_name_char, NUMBEROF(shader_name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 453, false);
	}

	tag_file_index_iterator_new(&iterator, collection->tag_file_index, group_tag, shader_name_char, false);
	while (tag_file_index_iterator_next(&iterator, &found_file))
	{
		wchar_t name_wide[k_maximum_filename_length];

		if (!MultiByteToWideChar(CP_UTF8, 0, found_file.name, NONE, name_wide, NUMBEROF(name_wide)))
		{
			match_assert(THIS_FILE, 468, false);
		}

		/* of several matches the one with the shortest path wins */
		if (match_count == 0)
		{
			csstrnzcpy(out_shader_path, name_wide, k_maximum_filename_length);
			*out_shader_tag_group = found_file.group_tag;
			match_count++;
		}
		else if (wcslen(name_wide) < wcslen(out_shader_path))
		{
			if (!MultiByteToWideChar(CP_UTF8, 0, found_file.name, NONE, out_shader_path, k_maximum_filename_length))
			{
				match_assert(THIS_FILE, 486, false);
			}

			*out_shader_tag_group = found_file.group_tag;
			match_count++;
		}
		else if (wcslen(name_wide) == wcslen(out_shader_path))
		{
			error(_error_silent, c_string_resource(3500).c_str(), c_string_converter(found_file.name).get_wide(), c_string_converter(collection->name).get_wide(), c_string_converter(collection->directory).get_wide());
		}
	}

	return match_count;
}

bool connected_geometry::locate_shader(wchar_t const *shader_name, s_file_reference const *referring_file, long *out_shader_tag_group, wchar_t *out_shader_path)
{
	bool found = false;

	match_assert(THIS_FILE, 536, shader_name);
	match_assert(THIS_FILE, 537, referring_file);
	match_assert(THIS_FILE, 538, out_shader_tag_group);
	match_assert(THIS_FILE, 539, out_shader_path);

	if (!shader_collections_initialized)
	{
		load_shader_collections(referring_file);
	}

	*out_shader_tag_group = NONE;
	csstrnzcpy(out_shader_path, L"", k_maximum_filename_length);

	if (wcscmp(shader_name, L"") == 0 || wcscmp(shader_name, L"none") == 0)
	{
		/* the material has no shader */
	}
	else
	{
		long named_collection_index = NONE;
		wchar_t const *name_in_collection = NULL;
		long collection_index;

		if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_using_collections_bit))
		{
			for (collection_index = 0; collection_index < shader_collections.count; collection_index++)
			{
				shader_collection const *collection = shader_collections.get_element(collection_index);
				long name_length = wcslen(collection->name);

				if (collection->named_collection && name_length > 0 && wcsncmp(shader_name, collection->name, name_length) == 0 && shader_name[name_length] == ' ')
				{
					long match_count = find_shader_in_collection(collection_index, &shader_name[name_length + 1], out_shader_tag_group, out_shader_path);

					if (match_count == 0)
					{
						error(_error_silent, c_string_resource(3501).c_str(), c_string_converter(shader_name).get_wide(), c_string_converter(collection->name).get_wide(), c_string_converter(collection->directory).get_wide());
					}
					else
					{
						if (match_count > 1 && !TEST_FLAG(load_parameter_flags, _connected_geometry_load_legacy_shader_names_bit))
						{
							error(_error_silent, c_string_resource(3502).c_str(), match_count, c_string_converter(shader_name).get_wide(), c_string_converter(collection->name).get_wide(), c_string_converter(collection->directory).get_wide());
						}

						found = true;
					}

					named_collection_index = collection_index;
					name_in_collection = &shader_name[name_length + 1];
					break;
				}
			}
		}

		if (!found)
		{
			for (collection_index = 0; collection_index < shader_collections.count; collection_index++)
			{
				shader_collection const *collection = shader_collections.get_element(collection_index);

				if (!collection->named_collection)
				{
					long match_count = find_shader_in_collection(collection_index, shader_name, out_shader_tag_group, out_shader_path);

					if (match_count == 0 && name_in_collection)
					{
						match_count = find_shader_in_collection(collection_index, name_in_collection, out_shader_tag_group, out_shader_path);
					}

					if (match_count > 0)
					{
						if (!TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_using_directories_bit))
						{
							if (named_collection_index == NONE)
							{
								if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_legacy_shader_names_bit))
								{
									/* the names of old files have no collections */
								}
								else
								{
									error(_error_silent, c_string_resource(3503).c_str(), c_string_converter(shader_name).get_wide(), c_string_converter(out_shader_path).get_wide());
								}
							}
							else
							{
								shader_collection const *named_collection = shader_collections.get_element(named_collection_index);

								error(_error_silent, c_string_resource(3504).c_str(), c_string_converter(shader_name).get_wide(), c_string_converter(out_shader_path).get_wide(), c_string_converter(named_collection->name).get_wide(), c_string_converter(named_collection->directory).get_wide());
							}
						}

						if (match_count > 1 && !TEST_FLAG(load_parameter_flags, _connected_geometry_load_legacy_shader_names_bit))
						{
							error(_error_silent, c_string_resource(3502).c_str(), match_count, c_string_converter(shader_name).get_wide(), c_string_converter(collection->name).get_wide(), c_string_converter(collection->directory).get_wide());
						}

						found = true;
						break;
					}
				}
			}
		}

		if (!found)
		{
			error(_error_silent, c_string_resource(3505).c_str(), c_string_converter(shader_name).get_wide());
		}
	}

	return found;
}

bool connected_geometry::ensure_valid_shader(connected_material *material)
{
	bool valid = true;

	match_assert(THIS_FILE, 682, TEST_BIT(material->flags, _connected_material_render_bit));

	if (TEST_FLAG(material->flags, _connected_material_has_shader_bit))
	{
		long shader_tag_index;
		char shader_tag_path_char[k_maximum_shader_path_length];

		if (!WideCharToMultiByte(CP_UTF8, 0, material->shader_tag_path, NONE, shader_tag_path_char, NUMBEROF(shader_tag_path_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 691, false);
		}

		shader_tag_index = tag_load(material->shader_group_tag, shader_tag_path_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

		if (shader_tag_index == NONE)
		{
			char new_shader_tag_path[k_maximum_shader_path_length];
			wchar_t new_shader_tag_path_wide[k_maximum_shader_path_length];

			architect_get_personal_directory(new_shader_tag_path_wide, NUMBEROF(new_shader_tag_path_wide));

			if (!WideCharToMultiByte(CP_UTF8, 0, new_shader_tag_path_wide, NONE, new_shader_tag_path, NUMBEROF(new_shader_tag_path), NULL, NULL))
			{
				match_assert(THIS_FILE, 706, false);
			}

			csnzprintf(new_shader_tag_path, NUMBEROF(new_shader_tag_path), "%s\\tags\\%s", new_shader_tag_path, material->shader_tag_path);
			shader_tag_index = tag_load(material->shader_group_tag, new_shader_tag_path, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

			if (shader_tag_index == NONE)
			{
				char local_new_shader_tag_path[k_maximum_shader_path_length];
				wchar_t local_new_shader_tag_path_wide[k_maximum_shader_path_length];

				architect_get_tools_directory(local_new_shader_tag_path_wide, NUMBEROF(local_new_shader_tag_path_wide));

				if (!WideCharToMultiByte(CP_UTF8, 0, local_new_shader_tag_path_wide, NONE, local_new_shader_tag_path, NUMBEROF(local_new_shader_tag_path), NULL, NULL))
				{
					match_assert(THIS_FILE, 719, false);
				}

				csnzprintf(local_new_shader_tag_path, NUMBEROF(local_new_shader_tag_path), "%s\\tags\\%s", local_new_shader_tag_path, material->shader_tag_path);
				shader_tag_index = tag_load(material->shader_group_tag, local_new_shader_tag_path, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

				if (shader_tag_index == NONE)
				{
					error(_error_silent, c_string_resource(3507).c_str(), c_string_converter(material->shader_tag_path).get_wide());
					valid = false;
				}
			}
		}

		if (!valid)
		{
			SET_FLAG(material->flags, _connected_material_has_shader_bit, false);
		}
	}

	return valid;
}

void connected_geometry::ensure_valid_shaders()
{
	for (long material_index = 0; material_index < materials.count; material_index++)
	{
		connected_material *material = materials.get_element(material_index);

		if (TEST_FLAG(material->flags, _connected_material_render_bit))
		{
			if (TEST_FLAG(material->flags, _connected_material_has_shader_bit) && !ensure_valid_shader(material))
			{
				error(_error_silent, c_string_resource(3508).c_str(), c_string_converter(material->shader_tag_path).get_wide(), TEST_FLAG(load_parameter_flags, _connected_geometry_load_environment_shaders_bit) ? c_string_resource(3509) : c_string_resource(3510));
			}

			if (!TEST_FLAG(material->flags, _connected_material_has_shader_bit))
			{
				csstrnzcpy(material->name, L"unknown", NUMBEROF(material->name));
				material->shader_group_tag = SHADER_DEFINITION_TAG;
				csstrnzcpy(material->shader_tag_path, L"shaders\\invalid", NUMBEROF(material->shader_tag_path));
				SET_FLAG(material->flags, _connected_material_has_shader_bit, true);

				if (!ensure_valid_shader(material))
				{
					error(_error_silent, c_string_resource(3511).c_str(), TEST_FLAG(load_parameter_flags, _connected_geometry_load_environment_shaders_bit) ? c_string_resource(3509) : c_string_resource(3510), material->shader_tag_path);
				}
			}

			if (!TEST_FLAG(material->flags, _connected_material_has_shader_bit))
			{
				material->flags &= ~(FLAG(_connected_material_render_bit) | FLAG(_connected_material_render_two_sided_bit) | FLAG(_connected_material_render_shadow_casting_bit));
			}
		}
	}
}

void connected_geometry::delete_shader_collections()
{
	if (shader_collections_initialized)
	{
		for (long collection_index = 0; collection_index < shader_collections.count; collection_index++)
		{
			shader_collection *collection = shader_collections.get_element(collection_index);

			if (collection->tag_file_index)
			{
				tag_file_index_free(collection->tag_file_index);
			}
		}

		shader_collections.clear();
		shader_collections_initialized = false;
	}
}
