/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/animations/model_node_search.h"

#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "tag_files/files.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/tool.h"
#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE ".\\animations\\model_node_search.cpp"

/* ---------- types */

struct s_find_model_nodes_data
{
	long file_count;
	bool mismatch;
	wchar_t name[256];
	error_report_state *errors;
	array_template<intermediate_node> *nodes;
	unsigned long *checksum;
};

/* ---------- prototypes */

static bool find_model_nodes_import_jms(s_file_reference *file, void *user_data);

/* ---------- globals */

static import_definition find_model_nodes_import_definitions[] =
{
	{ "jms", find_model_nodes_import_jms }
};

/* ---------- code */

static bool find_model_nodes_import_jms(s_file_reference *file, void *user_data)
{
	s_find_model_nodes_data *find_nodes_data = (s_find_model_nodes_data *)user_data;

	match_assert(THIS_FILE, 37, find_nodes_data);

	find_nodes_data->file_count++;
	if (find_nodes_data->mismatch)
	{
	}
	else
	{
		intermediate_geometry geometry(find_nodes_data->errors, 0);

		if (geometry.parse_jms(file))
		{
			bool unused = false; // so in the original

			if (!find_nodes_data->nodes->count)
			{
				find_nodes_data->nodes->copy_from(&geometry.nodes);
				*find_nodes_data->checksum = geometry.node_checksum;
				csstrnzcpy(find_nodes_data->name, geometry.name, NUMBEROF(find_nodes_data->name));
			}
			else
			{
				bool mismatch = false;

				if (geometry.nodes.count != find_nodes_data->nodes->count)
				{
					error(_error_silent, c_string_resource(3319).c_str(), geometry.nodes.count, find_nodes_data->nodes->count); // "### WARNING node count mismatch: %d != %d"
					mismatch = true;
				}

				if (mismatch)
				{
					error(_error_silent, c_string_resource(3320).c_str(), c_string_converter(geometry.name).get_wide(), c_string_converter(find_nodes_data->name).get_wide()); // "### ERROR model JMS node graphs do not match: '%s' != '%s'"
					find_nodes_data->mismatch = true;
				}

				if (!find_nodes_data->mismatch)
				{
					for (long node_index = 0; node_index < geometry.nodes.count; node_index++)
					{
						intermediate_node *node = find_nodes_data->nodes->get_element(node_index);
						intermediate_node const *geometry_node = geometry.nodes.get_element(node_index);

						node->bounds_minimum.x = MIN(node->bounds_minimum.x, geometry_node->bounds_minimum.x);
						node->bounds_minimum.y = MIN(node->bounds_minimum.y, geometry_node->bounds_minimum.y);
						node->bounds_minimum.z = MIN(node->bounds_minimum.z, geometry_node->bounds_minimum.z);
						node->bounds_maximum.x = MAX(node->bounds_maximum.x, geometry_node->bounds_maximum.x);
						node->bounds_maximum.y = MAX(node->bounds_maximum.y, geometry_node->bounds_maximum.y);
						node->bounds_maximum.z = MAX(node->bounds_maximum.z, geometry_node->bounds_maximum.z);
					}
				}
			}
		}
		else
		{
			char filename[256];

			error(_error_silent, c_string_resource(3321).c_str(), c_string_converter(file_reference_get_path(file, filename)).get_wide()); // "### WARNING unable to load model JMS file '%s'"
		}
	}

	return true;
}

bool find_model_nodes(s_file_reference const *directory, array_template<intermediate_node> *nodes, unsigned long *checksum)
{
	bool success = false;
	s_file_reference search_directory;

	file_reference_copy(&search_directory, directory);

	error_report_state error_state(false);
	s_file_reference models_directory;

	if (find_render_directory(directory, &models_directory, false))
	{
		s_find_model_nodes_data data;

		csmemset(&data, 0, sizeof(data));
		data.nodes = nodes;
		data.checksum = checksum;
		data.errors = &error_state;
		use_import_definitions(find_model_nodes_import_definitions, NUMBEROF(find_model_nodes_import_definitions), &models_directory, &data, false);

		if (data.mismatch)
		{
			error(_error_log, c_string_resource(3322).c_str(), data.file_count); // "### ERROR found %d model JMS files but their node graphs don't all match"
		}
		else if (data.file_count == 0)
		{
			char filename[256];

			error(_error_log, c_string_resource(3323).c_str(), c_string_converter(file_reference_get_directory(&models_directory, filename)).get_wide()); // "### ERROR couldn't find any model JMS files in directory '%s'"
		}
		else if (nodes->count == 0)
		{
			match_vassert(THIS_FILE, 172, false, "### ERROR unable to load any of the model JMS files, can't find node structure");
		}
		else
		{
			success = true;
		}
	}

	return success;
}

bool find_render_directory(s_file_reference const *directory, s_file_reference *render_directory, bool get_latest_files)
{
	bool success = false;
	s_file_reference search_directory;

	file_reference_copy(&search_directory, directory);
	file_reference_remove_name(&search_directory);

	error_report_state error_state(false);
	bool searching = true;

	while (searching)
	{
		file_reference_copy(render_directory, &search_directory);
		file_reference_add_directory(render_directory, "render");

		if (get_latest_files)
		{
			char data_directory[256];
			char full_directory[256];

			/* 2004 fetched the files of this directory from source control: only the path is left */
			file_reference_get_directory(render_directory, data_directory);
			csnzprintf(full_directory, sizeof(full_directory), "c:\\halo2\\data\\%s\\*.*", &data_directory[5]);
		}

		if (file_exists(render_directory))
		{
			searching = false;
			success = true;
		}

		if (searching)
		{
			s_file_reference previous_directory;

			file_reference_copy(&previous_directory, &search_directory);
			file_reference_remove_directory(&search_directory);
			if (file_references_equal(&search_directory, &previous_directory))
			{
				char filename[256];

				error(_error_log, c_string_resource(3324).c_str(), c_string_converter("render").get_wide(), c_string_converter(file_reference_get_directory(directory, filename)).get_wide()); // "### ERROR couldn't find a '%s' directory above '%s' to load JMS files from"
				searching = false;
				success = false;
			}
		}
	}

	return success;
}
