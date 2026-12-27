/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "shaders/old_shader_definitions.h"
#include "shaders/old_shaders.h"
#include "tag_files/files.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"

#include <ctype.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "geometry\\connected_geometry\\connected_geometry_shader.cpp"

#define SHADER_COLLECTIONS_FILE_NAME "tags\\scenarios\\shaders\\shader_collections.txt"
#define SHADER_COLLECTIONS_DELIMITERS "\t "

static char const *const data_directory = "data\\";
static char const *const tags_directory = "tags\\";

/* ---------- prototypes */

static long find_shader_tags(shader_collection const *collection, char const *shader_name, unsigned long group_tag, long *out_shader_tag_group, char *out_shader_path);

/* ---------- code */

void connected_geometry::load_shader_collections(file_reference const *referring_file)
{
	match_assert(THIS_FILE, 38, shader_collections.count == 0);
	match_assert(THIS_FILE, 40, TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_using_collections_bit) || TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_using_directories_bit));

	if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_using_directories_bit))
	{
		file_reference directory;
		char directory_path[k_maximum_filename_length];

		file_reference_get_name(referring_file, FLAG(_name_directory_bit), directory_path);
		if (strncmp(directory_path, data_directory, strlen(data_directory)) == 0)
		{
			match_assert(THIS_FILE, 62, strlen(data_directory) == strlen(tags_directory));
			strncpy(directory_path, tags_directory, strlen(tags_directory));
		}
		else
		{
			error(_error_silent, "### ERROR can't find shaders because we are importing from path '%s' which is not in a '%s' directory", directory_path, data_directory);
		}

		file_reference_create_from_path(&directory, directory_path, true);
		file_reference_get_name(&directory, FLAG(_name_parent_directory_bit), directory_path);
		if (strcmp(directory_path, "render") == 0)
		{
			file_reference_remove_directory(&directory);
		}

		while (true)
		{
			char current_directory_name[k_maximum_filename_length];
			file_reference shader_directory;
			file_reference previous_directory;

			file_reference_get_name(&directory, FLAG(_name_parent_directory_bit), current_directory_name);
			file_reference_copy(&shader_directory, &directory);
			file_reference_add_directory(&shader_directory, "shaders");
			if (file_exists(&shader_directory))
			{
				shader_collection *collection = shader_collections.get_new_element();

				csstrnzcpy(collection->name, current_directory_name, sizeof(collection->name));
				collection->name_required = false;
				file_reference_get_name(&shader_directory, FLAG(_name_directory_bit), directory_path);
				match_assert(THIS_FILE, 104, strncmp(directory_path, tags_directory, strlen(tags_directory)) == 0);
				csstrnzcpy(collection->directory, directory_path + strlen(tags_directory), sizeof(collection->directory));
			}

			if (strcmp(current_directory_name, "objects") == 0)
			{
				break;
			}

			file_reference_copy(&previous_directory, &directory);
			file_reference_remove_directory(&directory);
			if (file_references_equal(&directory, &previous_directory))
			{
				break;
			}
		}
	}

	if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_using_collections_bit))
	{
		FILE *shader_collection_file = fopen(SHADER_COLLECTIONS_FILE_NAME, "r");

		if (shader_collection_file)
		{
			char linebuf[1024];

			while (fgets(linebuf, sizeof(linebuf), shader_collection_file))
			{
				char *comment = strchr(linebuf, ';');

				if (comment)
				{
					*comment = '\0';
				}

				shader_collection *collection = NULL;
				bool name_found = false;
				bool directory_found = false;
				char *token;

				for (token = strtok(linebuf, SHADER_COLLECTIONS_DELIMITERS); token; token = strtok(NULL, SHADER_COLLECTIONS_DELIMITERS))
				{
					char *token_end = token + csstrnlen(token, MAXIMUM_FILENAME_LENGTH) - 1;

					while (token_end >= token && isspace(*token_end))
					{
						token_end--;
					}

					if (token_end >= token)
					{
						token_end[1] = '\0';

						if (!name_found)
						{
							match_assert(THIS_FILE, 179, collection == NULL);
							collection = shader_collections.get_new_element();
							csstrnzcpy(collection->name, token, sizeof(collection->name));
							collection->name_required = strcmp(collection->name, "*") != 0;
							name_found = true;
						}
						else if (!directory_found)
						{
							csstrnzcpy(collection->directory, token, sizeof(collection->directory));
							directory_found = true;
						}
						else
						{
							error(_error_silent, "### WARNING: shader collection file may have an invalid entry");
							error(_error_silent, "    name: '%s' directory: '%s'", collection->name, collection->directory);
							error(_error_silent, "    (maybe the collection name or directory had a space in it?)");
							break;
						}
					}
				}

				if (name_found)
				{
					match_assert(THIS_FILE, 220, collection != NULL);

					if (!directory_found)
					{
						error(_error_silent, "### WARNING: shader collection file had no directory specified for name '%s'", collection->name);
						collection->invalid = true;
					}
					else
					{
						char collection_path[k_maximum_filename_length];
						file_reference directory;

						_snprintf(collection_path, MAXIMUM_FILENAME_LENGTH, "tags\\%s", collection->directory);
						collection_path[MAXIMUM_FILENAME_LENGTH] = '\0';
						file_reference_create_from_path(&directory, collection_path, true);
						if (!file_exists(&directory))
						{
							collection->directory_not_found = true;
							collection->invalid = true;
						}
					}
				}
			}

			fclose(shader_collection_file);
		}

		if (shader_collections.count == 0)
		{
			shader_collection *collection = shader_collections.get_new_element();

			csstrnzcpy(collection->name, "", sizeof(collection->name));
			/* an original bug: this is the size of one character, so the directory stays empty */
			csstrnzcpy(collection->directory, "scenarios\\shaders", sizeof(collection->directory[0]));
			collection->name_required = false;
			error(_error_silent, "### ERROR couldn't read any shader collections from file '%s'", SHADER_COLLECTIONS_FILE_NAME);
		}
	}

	shader_collections_initialized = true;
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

bool connected_geometry::prepare_shader_collection(long collection_index)
{
	shader_collection *collection = shader_collections.get_element(collection_index);

	bool result = false;

	if (collection->invalid)
	{
		if (collection->directory_not_found)
		{
			error(_error_silent, "### WARNING: shader collection '%s' directory '%s' was not found", collection->name, collection->directory);
			collection->directory_not_found = false;
		}
	}
	else
	{
		if (!collection->tag_file_index)
		{
			char description[1024];

			_snprintf(description, sizeof(description), "looking for shaders in collection '%s' (%s)", collection->name, collection->directory);
			progress_new(description);
			collection->tag_file_index = tag_file_index_build(NULL, NULL, collection->directory, false);
			progress_done();
		}

		result = collection->tag_file_index != NULL;
	}

	return result;
}

static long find_shader_tags(shader_collection const *collection, char const *shader_name, unsigned long group_tag, long *out_shader_tag_group, char *out_shader_path)
{
	long match_count = 0;
	tag_file_index_iterator iterator;
	tag_file_index_file file;

	tag_file_index_iterator_new(&iterator, collection->tag_file_index, group_tag, shader_name, false);
	while (tag_file_index_iterator_next(&iterator, &file))
	{
		/* of several matches the one with the shortest path wins */
		if (match_count == 0 || strlen(file.name) < strlen(out_shader_path))
		{
			csstrnzcpy(out_shader_path, file.name, k_maximum_filename_length);
			*out_shader_tag_group = file.group_tag;
		}

		match_count++;
	}

	return match_count;
}

long connected_geometry::find_shader_in_collection(long collection_index, char const *shader_name, long *out_shader_tag_group, char *out_shader_path)
{
	long match_count = 0;

	match_assert(THIS_FILE, 365, out_shader_path);

	if (prepare_shader_collection(collection_index))
	{
		shader_collection const *collection = shader_collections.get_element(collection_index);

		match_count = find_shader_tags(collection, shader_name, SHADER_DEFINITION_TAG, out_shader_tag_group, out_shader_path);
		if (match_count == 0)
		{
			match_count = find_shader_tags(collection, shader_name, OLD_SHADER_DEFINITION_TAG, out_shader_tag_group, out_shader_path);
		}
	}

	return match_count;
}

bool connected_geometry::locate_shader(char const *shader_name, file_reference const *referring_file, long *out_shader_tag_group, char *out_shader_path)
{
	bool found = false;

	match_assert(THIS_FILE, 401, shader_name);
	match_assert(THIS_FILE, 402, referring_file);
	match_assert(THIS_FILE, 403, out_shader_tag_group);
	match_assert(THIS_FILE, 404, out_shader_path);

	if (!shader_collections_initialized)
	{
		load_shader_collections(referring_file);
	}

	*out_shader_tag_group = NONE;
	csstrnzcpy(out_shader_path, "", k_maximum_filename_length);

	if (strcmp(shader_name, "") == 0 || strcmp(shader_name, "none") == 0)
	{
		/* the material has no shader */
	}
	else
	{
		long named_collection_index = NONE;
		char const *name_in_collection = NULL;

		if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_using_collections_bit))
		{
			for (long collection_index = 0; collection_index < shader_collections.count; collection_index++)
			{
				shader_collection const *collection = shader_collections.get_element(collection_index);
				long name_length = strlen(collection->name);

				if (collection->name_required && name_length > 0 && strncmp(shader_name, collection->name, name_length) == 0 && shader_name[name_length] == ' ')
				{
					long match_count = find_shader_in_collection(collection_index, &shader_name[name_length + 1], out_shader_tag_group, out_shader_path);

					if (match_count == 0)
					{
						error(_error_silent, "### WARNING: couldn't find shader '%s' in collection '%s' (%s)", shader_name, collection->name, collection->directory);
					}
					else
					{
						if (match_count > 1 && !TEST_FLAG(load_parameter_flags, _connected_geometry_load_legacy_shader_names_bit))
						{
							error(_error_silent, "### WARNING: found %d matches for shader '%s' in collection '%s' (%s)", match_count, shader_name, collection->name, collection->directory);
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
			for (long collection_index = 0; collection_index < shader_collections.count; collection_index++)
			{
				shader_collection const *collection = shader_collections.get_element(collection_index);

				if (!collection->name_required)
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
								if (!TEST_FLAG(load_parameter_flags, _connected_geometry_load_legacy_shader_names_bit))
								{
									error(_error_silent, "### WARNING: shader '%s' (%s) wasn't in a collection (but was found anyway)", shader_name, out_shader_path);
								}
							}
							else
							{
								shader_collection const *named_collection = shader_collections.get_element(named_collection_index);

								error(_error_silent, "### WARNING: shader '%s' (%s) was found outside its collection '%s' (%s)", shader_name, out_shader_path, named_collection->name, named_collection->directory);
							}
						}

						if (match_count > 1 && !TEST_FLAG(load_parameter_flags, _connected_geometry_load_legacy_shader_names_bit))
						{
							error(_error_silent, "### WARNING: found %d matches for shader '%s' in collection '%s' (%s)", match_count, shader_name, collection->name, collection->directory);
						}

						found = true;
						break;
					}
				}
			}

			if (!found)
			{
				error(_error_silent, "### ERROR unable to find shader '%s' anywhere", shader_name);
			}
		}
	}

	return found;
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
				error(_error_silent, "### ERROR shader '%s' is not valid, using default %s shader", material->shader_tag_path, TEST_FLAG(load_parameter_flags, _connected_geometry_load_environment_shaders_bit) ? "environment" : "model");
			}

			if (!TEST_FLAG(material->flags, _connected_material_has_shader_bit))
			{
				csstrnzcpy(material->name, "unknown", sizeof(material->name));
				if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_environment_shaders_bit))
				{
					material->shader_group_tag = 'senv';
					csstrnzcpy(material->shader_tag_path, "globals\\unknown", sizeof(material->shader_tag_path));
				}
				else
				{
					material->shader_group_tag = 'ssha';
					csstrnzcpy(material->shader_tag_path, "globals\\unknown", sizeof(material->shader_tag_path));
				}
				SET_FLAG(material->flags, _connected_material_has_shader_bit, true);

				if (!ensure_valid_shader(material))
				{
					error(_error_silent, "### ERROR unable to find the default %s shader '%s'", TEST_FLAG(load_parameter_flags, _connected_geometry_load_environment_shaders_bit) ? "environment" : "model", material->shader_tag_path);
				}
			}

			if (!TEST_FLAG(material->flags, _connected_material_has_shader_bit))
			{
				material->flags &= ~(FLAG(_connected_material_render_bit) | FLAG(_connected_material_render_two_sided_bit) | FLAG(_connected_material_render_shadow_casting_bit));
			}
		}
	}
}

bool connected_geometry::ensure_valid_shader(connected_material *material)
{
	bool valid = true;

	match_assert(THIS_FILE, 547, TEST_FLAG(material->flags, _connected_material_render_bit));

	if (TEST_FLAG(material->flags, _connected_material_has_shader_bit))
	{
		long shader_tag_index = tag_load(material->shader_group_tag, material->shader_tag_path, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

		if (shader_tag_index == NONE)
		{
			error(_error_silent, "### ERROR could not load shader tag '%s'", material->shader_tag_path);
			valid = false;
		}
		else if (material->shader_group_tag != SHADER_DEFINITION_TAG)
		{
			long shader_type = shader_type_from_tag(material->shader_group_tag);

			if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_environment_shaders_bit))
			{
				valid = shader_type_is_valid_for_environment(shader_type) == true;
			}
			else
			{
				valid = shader_type_is_valid_for_model(shader_type) == true;
			}

			if (!valid)
			{
				error(_error_silent, "### ERROR shader '%s' has type %s which cannot be used on %s", material->shader_tag_path, shader_name_from_type(shader_type), TEST_FLAG(load_parameter_flags, _connected_geometry_load_environment_shaders_bit) ? "the environment" : "render models");
			}

			tag_unload(shader_tag_index);
		}

		if (!valid)
		{
			SET_FLAG(material->flags, _connected_material_has_shader_bit, false);
		}
	}

	return valid;
}
