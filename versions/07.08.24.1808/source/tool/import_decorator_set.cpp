/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "decorators/decorator_definitions.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/bulk_import/bulk_import_framework.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/import_decorator_set.h"
#include "tool/tool.h"
#include "architect/h2alang/h2alang.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\import_decorator_set.cpp"

/* ---------- classes */

/* Makes the models of a decorator set of the render geometry of the objects that a JMI file lists. */
class c_decorator_set_importer
{
public:
	c_decorator_set_importer(wchar_t const *jmi_path);

	~c_decorator_set_importer(void)
	{
	}

	bool import_model(wchar_t const *directory, wchar_t const *object_name, wchar_t const *message);

	c_decorator_set_definition *get_definition(void) const
	{
		return c_decorator_set_definition::get_writable(m_tag_index);
	}

	bool load_geometry(wchar_t const *source_name, error_report_state *error_state);
	bool process_geometry(void);
	c_decorator_model_definition *find_model(string_id name);

	connected_geometry *m_geometry;
	long m_tag_index;
};

/* ---------- prototypes */

void import_decorator_set_from_jmi(wchar_t const *jmi_path);
static c_decorator_set_importer *get_decorator_set_importer(void);
static bool import_decorator_set_object(wchar_t const *directory, wchar_t const *name, wchar_t const *message);

/* ---------- globals */

static c_decorator_set_importer *g_decorator_importer;

/* ---------- code */

void import_decorator_set(wchar_t **arguments)
{
	import_decorator_set_from_jmi(arguments[0]);
}

void import_decorator_set_from_jmi(wchar_t const *jmi_path)
{
	c_decorator_set_definition *definition;

	match_assert(THIS_FILE, 46, g_decorator_importer==NULL);

	g_decorator_importer = new c_decorator_set_importer(jmi_path);

	definition = g_decorator_importer->get_definition();
	definition->delete_model_geometry();
	bulk_import(jmi_path, import_decorator_set_object);

	// a model that the JMI file no longer has goes, unless a permutation uses it
	for (long model_index = definition->get_model_count() - 1; model_index >= 0; model_index--)
	{
		c_decorator_model_definition &model = definition->get_model(model_index);

		if (model.get_index_count() == 0)
		{
			bool unreferenced = true;

			for (long class_index = 0; class_index < definition->get_class_count(); class_index++)
			{
				c_decorator_class_definition &decorator_class = definition->get_class(class_index);

				if (decorator_class.get_type() == _decorator_type_model)
				{
					for (long permutation_index = 0; permutation_index < decorator_class.get_permutation_count(); permutation_index++)
					{
						c_decorator_permutation_definition &permutation = decorator_class.get_permutation(permutation_index);

						if (permutation.get_index() == model_index)
						{
							unreferenced = false;
							wprintf(c_string_resource(3052).c_str(),
								c_string_converter(string_id_get_string_const(model.get_name())).get_wide(),
								c_string_converter(string_id_get_string_const(permutation.get_name())).get_wide(),
								c_string_converter(string_id_get_string_const(decorator_class.get_name())).get_wide());
						}
					}
				}
			}

			if (unreferenced)
			{
				wprintf(c_string_resource(3053).c_str(), c_string_converter(string_id_get_string_const(model.get_name())).get_wide());
				definition->delete_model(model_index);

				for (long class_index = 0; class_index < definition->get_class_count(); class_index++)
				{
					c_decorator_class_definition &decorator_class = definition->get_class(class_index);

					if (decorator_class.get_type() == _decorator_type_model)
					{
						for (long permutation_index = 0; permutation_index < decorator_class.get_permutation_count(); permutation_index++)
						{
							c_decorator_permutation_definition &permutation = decorator_class.get_permutation(permutation_index);

							if (permutation.get_index() > model_index)
							{
								permutation.set_index(permutation.get_index() - 1);
							}
						}
					}
				}
			}
		}
	}

	tag_save(g_decorator_importer->m_tag_index);

	delete g_decorator_importer;
}

static c_decorator_set_importer *get_decorator_set_importer(void)
{
	return g_decorator_importer;
}

static bool import_decorator_set_object(wchar_t const *directory, wchar_t const *name, wchar_t const *message)
{
	return get_decorator_set_importer()->import_model(directory, name, message);
}

c_decorator_set_importer::c_decorator_set_importer(wchar_t const *jmi_path)
{
	wchar_t tag_path[k_maximum_filename_length];
	wchar_t *extension = NULL;

	match_assert(THIS_FILE, 129, jmi_path!=NULL);

	wcsncpy_s(tag_path, NUMBEROF(tag_path), jmi_path, NUMBEROF(tag_path));
	extension = wcsrchr(tag_path, L'.');
	if (extension)
	{
		*extension = L'\0';
	}

	char tag_path_char[k_maximum_filename_length];

	m_geometry = NULL;

	if (!WideCharToMultiByte(CP_UTF8, 0, tag_path, NONE, tag_path_char, sizeof(tag_path_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 144, false);
	}

	m_tag_index = tag_load(DECORATOR_SET_DEFINITION_TAG, tag_path_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
	if (m_tag_index == NONE)
	{
		m_tag_index = tag_new(DECORATOR_SET_DEFINITION_TAG, tag_path_char);
	}
}

bool c_decorator_set_importer::import_model(wchar_t const *directory, wchar_t const *object_name, wchar_t const *message)
{
	bool success = true;
	c_decorator_set_definition *definition = get_definition();
	c_decorator_model_definition *model = NULL;
	char object_name_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, object_name, NONE, object_name_char, sizeof(object_name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 183, false);
	}

	string_id model_name = string_id_new(object_name_char);
	error_report_state error_state(false);
	wchar_t input_path[512];
	wchar_t *source_name = input_path;

	m_geometry = new connected_geometry();

	csnzprintf(input_path, NUMBEROF(input_path), L"%s\\%s", directory, object_name);
	success = load_geometry(input_path, &error_state);
	if (success)
	{
		success = process_geometry();
	}

	model = find_model(model_name);
	if (!model)
	{
		long model_index = definition->add_model(model_name);

		model = &definition->get_model(model_index);
	}

	if (model)
	{
		long first_vertex_index = definition->get_vertex_count();
		array_template<s_decorator_model_vertex> new_vertices;

		new_vertices.resize(m_geometry->vertices.count);
		for (long vertex_index = 0; vertex_index < new_vertices.count; vertex_index++)
		{
			s_decorator_model_vertex *vertex = &new_vertices.element(vertex_index);
			connected_vertex *source_vertex = &m_geometry->vertices.element(vertex_index);
			connected_point *source_point = &m_geometry->points.element(source_vertex->point_index);

			vertex->position = source_point->position;
			vertex->texcoord = source_vertex->texcoords[0];
			vertex->normal = source_vertex->normal;
			vertex->tangent = source_vertex->tangent_spaces[0].tangent;
			vertex->binormal = source_vertex->tangent_spaces[0].binormal;
		}
		definition->append_model_vertices(&new_vertices.element(0), new_vertices.size());

		array_template<word> new_indices;

		new_indices.resize(m_geometry->triangles.size() * k_vertices_per_triangle_count);
		for (long triangle_index = 0; triangle_index < m_geometry->triangles.size(); triangle_index++)
		{
			connected_triangle triangle = m_geometry->triangles.element(triangle_index);

			new_indices.element(triangle_index * k_vertices_per_triangle_count) = (word)(triangle.vertex_indices[0] + first_vertex_index);
			new_indices.element(triangle_index * k_vertices_per_triangle_count + 1) = (word)(triangle.vertex_indices[1] + first_vertex_index);
			new_indices.element(triangle_index * k_vertices_per_triangle_count + 2) = (word)(triangle.vertex_indices[2] + first_vertex_index);
		}
		model->set_indices((word)definition->get_index_count(), (word)new_indices.size());
		definition->append_model_indices(&new_indices.element(0), new_indices.size());
	}
	else
	{
		success = false;
	}

	delete m_geometry;
	m_geometry = NULL;

	return success;
}

bool c_decorator_set_importer::load_geometry(wchar_t const *source_name, error_report_state *error_state)
{
	bool success = true;
	connected_geometry_load_parameters load_parameters;
	s_file_reference data_directory;
	wchar_t tag_path[k_maximum_filename_length];
	wchar_t tag_name[k_maximum_filename_length];

	if (tool_build_paths(source_name, "render", &data_directory, tag_path, tag_name))
	{
		m_geometry->setup(source_name, NULL, global_identity_orientation, error_state, 0);

		csmemset(&load_parameters, 0, sizeof(load_parameters));
		load_parameters.flags = FLAG(_connected_geometry_load_sections_bit) | FLAG(_connected_geometry_load_shaders_bit) | FLAG(_connected_geometry_load_shaders_using_directories_bit);
		load_parameters.forced_geometry_classification = 1;
		intermediate_geometry_load_directory(&data_directory, m_geometry, false, &load_parameters, NULL);

		if (m_geometry->intermediate_geometry_failed_count > 0)
		{
			error(_error_silent, c_string_resource(3054).c_str());
		}

		if (m_geometry->intermediate_geometry_count == 0)
		{
			char directory_name[k_maximum_filename_length];

			file_reference_get_directory(&data_directory, directory_name);
			error(_error_silent, c_string_resource(3055).c_str(), c_string_converter(directory_name).get_wide());
			success = false;
		}
	}

	return success;
}

bool c_decorator_set_importer::process_geometry(void)
{
	bool success = true;

	success = m_geometry->build();

	if (success)
	{
		connected_geometry_process_parameters process_parameters;
		unsigned long flags = FLAG(_connected_geometry_process_weld_points_bit) |
			FLAG(_connected_geometry_process_weld_vertices_bit) |
			FLAG(_connected_geometry_process_build_tangent_space_bit) |
			FLAG(_connected_geometry_process_remove_degenerate_triangles_bit) |
			FLAG(_connected_geometry_process_compute_world_bounds_bit);
		real size = MAX(m_geometry->world_bounds.x1 - m_geometry->world_bounds.x0,
			MAX(m_geometry->world_bounds.y1 - m_geometry->world_bounds.y0, m_geometry->world_bounds.z1 - m_geometry->world_bounds.z0));
		real distance_tolerance;

		csmemset(&process_parameters, 0, sizeof(process_parameters));
		process_parameters.flags = flags;
		process_parameters.point_precise_position_tolerance = 1.0f / 32768.0f;
		process_parameters.point_coarse_position_tolerance = PIN(size / 512.0f, 1.0f / 16384.0f, 1.0f / 1024.0f);
		process_parameters.point_node_weight_tolerance = 1.0f / 64.0f;
		process_parameters.vertex_texcoord_tolerances[0] = 1.0f / 1024.0f;
		process_parameters.vertex_texcoord_tolerances[1] = 1.0f / 1024.0f;
		process_parameters.vertex_normal_tolerance = 1.0f;
		process_parameters.triangle_tangent_space_tolerance = 60.0f;
		process_parameters.vertex_tangent_space_tolerance = 60.0f;
		distance_tolerance = MIN(size / 512.0f, 1.0f / 2048.0f);
		process_parameters.plane_builder_flags = 0;
		process_parameters.tiny_geometry_size = 1.0f / 256.0f;
		process_parameters.tiny_add_point_distance_tolerance = 0.5f * distance_tolerance;
		process_parameters.tiny_move_point_distance_tolerance = 1.0f * distance_tolerance;
		process_parameters.large_geometry_size = 1.0f / 16.0f;
		process_parameters.large_add_point_distance_tolerance = 2.0f * distance_tolerance;
		process_parameters.large_move_point_distance_tolerance = 4.0f * distance_tolerance;
		process_parameters.add_triangle_normal_angle_tolerance = 0.125f;
		process_parameters.merge_plane_normal_angle_tolerance = 0.25f;
		process_parameters.merge_plane_tolerance_scale = 1.0f;
		process_parameters.node_weight_epsilon = 1.0f / 64.0f;

		success = m_geometry->process(&process_parameters);
	}

	return success;
}

c_decorator_model_definition *c_decorator_set_importer::find_model(string_id name)
{
	c_decorator_set_definition *definition = get_definition();

	for (long model_index = 0; model_index < definition->get_model_count(); model_index++)
	{
		c_decorator_model_definition &model = definition->get_model(model_index);

		if (model.get_name() == name)
		{
			return &definition->get_model(model_index);
		}
	}

	return NULL;
}
