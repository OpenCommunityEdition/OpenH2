/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/animations/model_node_search.h"

#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "source_control/source_control.h"
#include "tag_files/files.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/tool.h"

/* ---------- constants */

#define THIS_FILE ".\\animations\\model_node_search.cpp"

/* ---------- types */

struct s_find_model_nodes_data
{
	long file_count;
	bool mismatch;
	char name[256];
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

bool find_render_directory(s_file_reference const *directory, s_file_reference *render_directory, bool get_latest_files)
{
	bool success = false;
	s_file_reference search_directory;

	file_reference_copy(&search_directory, directory);
	file_reference_remove_name(&search_directory);

	{
		error_report_state error_state(false);
		s_file_reference previous_directory;
		char data_directory[256];

		if (get_latest_files)
		{
			match_assert(THIS_FILE, 205, source_control_logged_on());
		}

		while (true)
		{
			file_reference_copy(render_directory, &search_directory);
			file_reference_add_directory(render_directory, "render");

			if (get_latest_files)
			{
				char full_directory[256];

				file_reference_get_name(render_directory, FLAG(_name_directory_bit), data_directory);
				/* without the "data\" in front */
				csnzprintf(full_directory, sizeof(full_directory), "c:\\halo2\\data\\%s\\*.*", &data_directory[5]);
				source_control_update_file(full_directory);
			}

			if (file_exists(render_directory))
			{
				success = true;
				break;
			}

			file_reference_copy(&previous_directory, &search_directory);
			file_reference_remove_directory(&search_directory);
			if (file_references_equal(&search_directory, &previous_directory))
			{
				char filename[256];

				error(_error_log, "### ERROR couldn't find a '%s' directory above '%s' to load JMS files from", "render", file_reference_get_name(directory, FLAG(_name_directory_bit), filename));
				success = false;
				break;
			}
		}
	}

	return success;
}

bool find_model_nodes(s_file_reference const *directory, array_template<intermediate_node> *nodes, unsigned long *checksum)
{
	bool success = false;
	s_file_reference search_directory;
	s_file_reference models_directory;
	char filename[256];

	file_reference_copy(&search_directory, directory);

	{
		error_report_state error_state(false);

		if (find_render_directory(directory, &models_directory, false))
		{
			s_find_model_nodes_data data;

			csmemset(&data, 0, sizeof(data));
			data.checksum = checksum;
			data.nodes = nodes;
			data.errors = &error_state;
			use_import_definitions(find_model_nodes_import_definitions, NUMBEROF(find_model_nodes_import_definitions), &models_directory, &data, false);

			if (data.mismatch)
			{
				error(_error_log, "### ERROR found %d model JMS files but their node graphs don't all match", data.file_count);
			}
			else if (data.file_count == 0)
			{
				error(_error_log, "### ERROR couldn't find any model JMS files in directory '%s'", file_reference_get_name(&models_directory, FLAG(_name_directory_bit), filename));
			}
			else if (nodes->count == 0)
			{
				match_vassert(THIS_FILE, 170, false, "### ERROR unable to load any of the model JMS files, can't find node structure");
			}
			else
			{
				success = true;
			}
		}
	}

	return success;
}

static bool find_model_nodes_import_jms(s_file_reference *file, void *user_data)
{
	s_find_model_nodes_data *find_nodes_data = (s_find_model_nodes_data *)user_data;

	match_assert(THIS_FILE, 35, find_nodes_data);

	find_nodes_data->file_count++;
	if (!find_nodes_data->mismatch)
	{
		intermediate_geometry geometry(find_nodes_data->errors, 0);

		if (geometry.parse_jms(file))
		{
			if (!find_nodes_data->nodes->count)
			{
				find_nodes_data->nodes->copy_from(&geometry.nodes);
				*find_nodes_data->checksum = geometry.node_checksum;
				csstrnzcpy(find_nodes_data->name, geometry.name, sizeof(find_nodes_data->name));
			}
			else
			{
				if (geometry.nodes.count != find_nodes_data->nodes->count)
				{
					error(_error_silent, "### WARNING node count mismatch: %d != %d", geometry.nodes.count, find_nodes_data->nodes->count);
					error(_error_silent, "### ERROR model JMS node graphs do not match: '%s' != '%s'", geometry.name, find_nodes_data->name);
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

			error(_error_silent, "### WARNING unable to load model JMS file '%s'", file_reference_get_name(file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), filename));
		}
	}

	return true;
}
