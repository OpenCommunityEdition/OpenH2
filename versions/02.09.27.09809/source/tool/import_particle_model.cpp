/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "effects/particle_model_definitions.h"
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
#include "tool/import_particle_model.h"
#include "tool/tool.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\import_particle_model.cpp"

/* ---------- classes */

/* Makes a particle model of the render geometry of the objects that a JMI file lists. */
class c_particle_model_importer
{
public:
	c_particle_model_importer(char const *jmi_path);

	~c_particle_model_importer()
	{
	}

	bool import_model(char const *directory, char const *object_name, char const *object_directory);

	long get_tag_index(void) const
	{
		return m_tag_index;
	}

private:
	bool load_geometry(char const *source_name, error_report_state *error_state);
	bool process_geometry(void);

	connected_geometry *m_geometry;
	long m_tag_index;
};

/* ---------- prototypes */

void import_particle_model_from_jmi(char const *jmi_path);
static bool import_particle_model_object(char const *directory, char const *name, char const *object_directory);

/* ---------- globals */

static c_particle_model_importer *g_particle_model_importer;

/* ---------- code */

void import_particle_model(char **arguments)
{
	import_particle_model_from_jmi(arguments[0]);
}

void import_particle_model_from_jmi(char const *jmi_path)
{
	c_particle_model_definition *definition;

	match_assert(THIS_FILE, 44, g_particle_model_importer==NULL);

	g_particle_model_importer = new c_particle_model_importer(jmi_path);

	definition = (c_particle_model_definition *)tag_get(PARTICLE_MODEL_DEFINITION_TAG, g_particle_model_importer->get_tag_index());
	definition->clear();
	bulk_import(jmi_path, import_particle_model_object);
	tag_save(g_particle_model_importer->get_tag_index());

	delete g_particle_model_importer;
}

static bool import_particle_model_object(char const *directory, char const *name, char const *object_directory)
{
	return g_particle_model_importer->import_model(directory, name, object_directory);
}

c_particle_model_importer::c_particle_model_importer(char const *jmi_path)
{
	char tag_path[k_maximum_filename_length];
	char *extension;

	match_assert(THIS_FILE, 69, jmi_path!=NULL);

	strncpy(tag_path, jmi_path, sizeof(tag_path));
	extension = strrchr(tag_path, '.');
	if (extension)
	{
		*extension = '\0';
	}

	m_geometry = NULL;
	m_tag_index = tag_load(PARTICLE_MODEL_DEFINITION_TAG, tag_path, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
	if (m_tag_index == NONE)
	{
		m_tag_index = tag_new(PARTICLE_MODEL_DEFINITION_TAG, tag_path);
	}
}

bool c_particle_model_importer::import_model(char const *directory, char const *object_name, char const *object_directory)
{
	c_particle_model_definition *definition = (c_particle_model_definition *)tag_get(PARTICLE_MODEL_DEFINITION_TAG, get_tag_index());
	string_id model_name = string_id_new(object_name);
	error_report_state error_state(false);
	char input_path[512];
	long model_index;
	bool success;

	m_geometry = new connected_geometry();

	csnzprintf(input_path, sizeof(input_path), "%s\\%s", directory, object_name);
	success = load_geometry(input_path, &error_state);
	if (success)
	{
		success = process_geometry();
	}

	model_index = definition->new_model(model_name);
	if (model_index != NONE)
	{
		c_particle_model &model = definition->get_model(model_index);
		long first_vertex_index = definition->get_vertex_count();
		array_template<s_particle_model_vertex> new_vertices;
		long vertex_index;
		long triangle_index;

		new_vertices.resize_fill(m_geometry->vertices.size(), 0);
		for (vertex_index = 0; vertex_index < (long)new_vertices.size(); vertex_index++)
		{
			s_particle_model_vertex &vertex = new_vertices.element(vertex_index);
			connected_vertex const &source_vertex = m_geometry->vertices.element(vertex_index);

			vertex.position = m_geometry->points.element(source_vertex.point_index).position;
			vertex.texcoord = source_vertex.texcoords[0];
			vertex.normal = source_vertex.normal;
			vertex.tangent = source_vertex.tangent_spaces[0].tangent;
			vertex.binormal = source_vertex.tangent_spaces[0].binormal;
		}
		definition->add_vertices(new_vertices.get_element(0), new_vertices.size());

		array_template<word> new_indices;

		new_indices.resize_fill(k_vertices_per_triangle_count * m_geometry->triangles.size(), 0);
		for (triangle_index = 0; triangle_index < m_geometry->triangles.size(); triangle_index++)
		{
			connected_triangle triangle = m_geometry->triangles.element(triangle_index);

			new_indices.element(k_vertices_per_triangle_count * triangle_index) = (word)(first_vertex_index + triangle.vertex_indices[0]);
			new_indices.element(k_vertices_per_triangle_count * triangle_index + 1) = (word)(first_vertex_index + triangle.vertex_indices[1]);
			new_indices.element(k_vertices_per_triangle_count * triangle_index + 2) = (word)(first_vertex_index + triangle.vertex_indices[2]);
		}
		model.set_index_range((word)definition->get_index_count(), (word)new_indices.size());
		definition->add_indices(new_indices.get_element(0), new_indices.size());
	}
	else
	{
		success = false;
	}

	delete m_geometry;
	m_geometry = NULL;

	return success;
}

bool c_particle_model_importer::load_geometry(char const *source_name, error_report_state *error_state)
{
	bool success = true;
	s_file_reference directory;
	char tag_directory_name[k_maximum_filename_length];
	char tag_name[k_maximum_filename_length];

	if (tool_build_paths(source_name, "render", &directory, tag_directory_name, tag_name))
	{
		connected_geometry_load_parameters parameters;

		m_geometry->setup(source_name, NULL, global_identity_orientation, error_state, 0);

		memset(&parameters, 0, sizeof(parameters));
		parameters.flags = FLAG(_connected_geometry_load_sections_bit) | FLAG(_connected_geometry_load_shaders_bit) | FLAG(_connected_geometry_load_shaders_using_directories_bit);
		parameters.forced_geometry_classification = 1;
		intermediate_geometry_load_directory(&directory, m_geometry, false, &parameters, NULL);

		if (m_geometry->intermediate_geometry_failed_count > 0)
		{
			error(_error_silent, "### ERROR some JMS files failed to load");
		}

		if (m_geometry->intermediate_geometry_count == 0)
		{
			char directory_name[k_maximum_filename_length];

			file_reference_get_name(&directory, FLAG(_name_directory_bit), directory_name);
			error(_error_silent, "### ERROR couldn't load any JMS files from directory '%s'", directory_name);
			success = false;
		}
	}

	return success;
}

bool c_particle_model_importer::process_geometry(void)
{
	bool success = m_geometry->build();

	if (success)
	{
		connected_geometry_process_parameters parameters;
		real size = MAX(m_geometry->world_bounds.x1 - m_geometry->world_bounds.x0,
			MAX(m_geometry->world_bounds.y1 - m_geometry->world_bounds.y0, m_geometry->world_bounds.z1 - m_geometry->world_bounds.z0));
		real tolerance;
		real distance_tolerance;

		memset(&parameters, 0, sizeof(parameters));
		tolerance = size * (1.0f / 512.0f);
		parameters.flags = FLAG(_connected_geometry_process_weld_points_bit) |
			FLAG(_connected_geometry_process_weld_vertices_bit) |
			FLAG(_connected_geometry_process_build_tangent_space_bit) |
			FLAG(_connected_geometry_process_remove_degenerate_triangles_bit) |
			FLAG(_connected_geometry_process_compute_world_bounds_bit);
		parameters.point_precise_position_tolerance = 1.0f / 32768.0f;
		parameters.point_coarse_position_tolerance = PIN(tolerance, 1.0f / 16384.0f, 1.0f / 1024.0f);
		parameters.point_node_weight_tolerance = 1.0f / 64.0f;
		parameters.vertex_texcoord_tolerances[0] = 1.0f / 1024.0f;
		parameters.vertex_texcoord_tolerances[1] = 1.0f / 1024.0f;
		parameters.vertex_normal_tolerance = 1.0f;
		parameters.triangle_tangent_space_tolerance = 60.0f;
		parameters.vertex_tangent_space_tolerance = 60.0f;
		distance_tolerance = MIN(tolerance, 1.0f / 2048.0f);
		parameters.plane_builder_flags = 0;
		parameters.tiny_geometry_size = 1.0f / 256.0f;
		parameters.tiny_add_point_distance_tolerance = 0.5f * distance_tolerance;
		parameters.tiny_move_point_distance_tolerance = distance_tolerance;
		parameters.large_geometry_size = 1.0f / 16.0f;
		parameters.large_add_point_distance_tolerance = 2.0f * distance_tolerance;
		parameters.large_move_point_distance_tolerance = 4.0f * distance_tolerance;
		parameters.add_triangle_normal_angle_tolerance = 0.125f;
		parameters.merge_plane_normal_angle_tolerance = 0.25f;
		parameters.merge_plane_tolerance_scale = 1.0f;
		parameters.node_weight_epsilon = 1.0f / 64.0f;

		success = m_geometry->process(&parameters);
	}

	return success;
}
