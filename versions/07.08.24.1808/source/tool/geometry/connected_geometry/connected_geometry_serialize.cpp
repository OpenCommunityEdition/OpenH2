/* ---------- headers */

#include "tool/geometry/connected_geometry/connected_geometry_serialize.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"

/* ---------- constants */

enum
{
	CONNECTED_GEOMETRY_SERIALIZER_VERSION = 1
};

/* ---------- code */

c_connected_geometry_serializer::c_connected_geometry_serializer(connected_geometry *geometry, s_file_reference const *file, bool writing) :
	c_file_serializer(geometry->name, file, CONNECTED_GEOMETRY_SERIALIZER_VERSION, writing)
{
	m_geometry = geometry;
}

c_connected_geometry_serializer::~c_connected_geometry_serializer(void)
{
}

bool c_connected_geometry_serializer::serialize(void)
{
	progress_new(c_string_resource(0x12ee).c_str());
	begin();

	serialize_string(L"name", m_geometry->name, NUMBEROF(m_geometry->name));
	serialize_string(L"tag_path", m_geometry->tag_path, NUMBEROF(m_geometry->tag_path));
	serialize_dword(L"status_flags", &m_geometry->status_flags);
	serialize_long(L"parameter_flags", (long *)&m_geometry->parameter_flags);
	serialize_long(L"intermediate_geometry_count", &m_geometry->intermediate_geometry_count);
	serialize_long(L"intermediate_geometry_failed_count", &m_geometry->intermediate_geometry_failed_count);
	serialize_long(L"load_parameter_flags", (long *)&m_geometry->load_parameter_flags);
	serialize_long(L"forced_geometry_classification", &m_geometry->forced_geometry_classification);
	serialize_array(this, L"regions", &m_geometry->regions);
	serialize_array(this, L"materials", &m_geometry->materials);
	serialize_array(this, L"nodes", &m_geometry->nodes);
	serialize_array(this, L"markers", &m_geometry->markers);
	serialize_array(this, L"environment_object_palette", &m_geometry->environment_object_palette);
	serialize_array(this, L"environment_objects", &m_geometry->environment_objects);
	serialize_array(this, L"sections", &m_geometry->sections);
	serialize_long(L"breakable_surface_count", &m_geometry->breakable_surface_count);
	serialize_array(this, L"points", &m_geometry->points);
	serialize_array(this, L"vertices", &m_geometry->vertices);
	serialize_array(this, L"edges", &m_geometry->edges);
	serialize_array(this, L"triangles", &m_geometry->triangles);
	serialize_array(this, L"planes", &m_geometry->planes);
	serialize_real_rectangle3d(L"world_bounds", &m_geometry->world_bounds);
	serialize_real_orientation(L"orientation_to_model_space", &m_geometry->orientation_to_model_space);
	serialize_array(this, L"discarded_point_flags", &m_geometry->discarded_point_flags);
	serialize_array(this, L"discarded_vertex_flags", &m_geometry->discarded_vertex_flags);
	serialize_array(this, L"discarded_edge_flags", &m_geometry->discarded_edge_flags);
	serialize_array(this, L"discarded_triangle_flags", &m_geometry->discarded_triangle_flags);
	serialize_array(this, L"parsed_intermediate_materials", &m_geometry->parsed_intermediate_materials);
	serialize_bool(L"shader_collections_initialized", &m_geometry->shader_collections_initialized);
	serialize_array(this, L"shader_collections", &m_geometry->shader_collections);

	end();
	progress_done();

	return !error_occurred();
}

void serialize_element(c_serializer *serializer, long index, connected_material_property *property)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"material_property %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_word(L"property_type", (word *)&property->property_type);
	serializer->serialize_short(L"property_integer_value", &property->property_integer_value);
	serializer->serialize_real(L"property_real_value", &property->property_real_value);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_node *node)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"node %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string(L"name", node->name, NUMBEROF(node->name));
	serializer->serialize_long(L"parent_node_index", &node->parent_node_index);
	serializer->serialize_long(L"first_child_node_index", &node->first_child_node_index);
	serializer->serialize_long(L"next_sibling_node_index", &node->next_sibling_node_index);
	serializer->serialize_long(L"import_node_index", &node->import_node_index);
	serializer->serialize_real_orientation(L"default_orientation", &node->default_orientation);
	serializer->serialize_real_matrix4x3(L"default_transformation_from_root", &node->default_transformation_from_root);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_marker *marker)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"marker %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string(L"name", marker->name, NUMBEROF(marker->name));
	serializer->serialize_string(L"jms_filename", marker->jms_filename, NUMBEROF(marker->jms_filename));
	serializer->serialize_long(L"region_index", &marker->region_index);
	serializer->serialize_long(L"permutation_index", &marker->permutation_index);
	serializer->serialize_long(L"node_index", &marker->node_index);
	serializer->serialize_real_orientation(L"orientation", &marker->orientation);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_environment_object_palette_entry *entry)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"environment_object_palette_entry %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string(L"path", entry->name, NUMBEROF(entry->name));
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_environment_object *object)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"environment_object %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string(L"name", object->name, NUMBEROF(object->name));
	serializer->serialize_real_orientation(L"orientation", &object->orientation);
	serializer->serialize_long(L"xref_path_index", &object->xref_path_index);
	serializer->serialize_long(L"unique_identifier", &object->unique_identifier);
	serializer->serialize_dword(L"object_definition_tag", (dword *)&object->object_definition_tag);
	serializer->serialize_string(L"object_name", object->object_name, NUMBEROF(object->object_name));
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_triangle *triangle)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"triangle %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_long(L"section_index", &triangle->section_index);
	serializer->serialize_long(L"subsection_index", &triangle->subsection_index);
	serializer->serialize_long(L"most_influential_node_index", &triangle->most_influential_node_index);
	serializer->serialize_long(L"material_index", &triangle->material_index);

	{
		wchar_t textbuf[k_serializer_value_length];

		for (long triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
		{
			csnzprintf(textbuf, NUMBEROF(textbuf), L"vertex%d_index", triangle_vertex_index);
			serializer->serialize_long(textbuf, &triangle->vertex_indices[triangle_vertex_index]);
		}
	}

	{
		wchar_t textbuf[k_serializer_value_length];

		for (long triangle_edge_index = 0; triangle_edge_index < k_edges_per_triangle_count; triangle_edge_index++)
		{
			csnzprintf(textbuf, NUMBEROF(textbuf), L"edge%d_designator", triangle_edge_index);
			serializer->serialize_long(textbuf, &triangle->edge_designators[triangle_edge_index]);
		}
	}

	serializer->serialize_long(L"plane_designator", &triangle->plane_designator);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_plane *plane)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"plane %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_real_plane3d(L"plane", &plane->plane);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, unsigned long *value)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"element_%d", index);
	serializer->serialize_dword(namebuf, value);
}

void serialize_element(c_serializer *serializer, long index, shader_collection *collection)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"shader_collection %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string(L"name", collection->name, NUMBEROF(collection->name));
	serializer->serialize_string(L"name", collection->name, NUMBEROF(collection->name));
	serializer->serialize_bool(L"named_collection", &collection->named_collection);
	serializer->serialize_bool(L"invalid_directory", &collection->invalid_directory);
	serializer->serialize_bool(L"invalid_directory_warn_on_use", &collection->invalid_directory_warn_on_use);
	serializer->serialize_bool(L"index_was_cached", &collection->index_was_cached);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, long *value)
{
	char namebuf[k_serializer_value_length];

	/* the original forms the name but does not use it */
	csnzprintf(namebuf, NUMBEROF(namebuf), "element_%d", index);
	serializer->serialize_long(L"element", value);
}

void serialize_element(c_serializer *serializer, long index, s_file_reference *file)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"file_reference %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_file_reference(L"file_reference", file);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_permutation *permutation)
{
	wchar_t namebuf[k_serializer_value_length];
	wchar_t textbuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"permutation %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string(L"name", permutation->name, NUMBEROF(permutation->name));
	serialize_array(serializer, L"section_indices", &permutation->section_indices);

	for (long LOD_index = 0; LOD_index < MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION; LOD_index++)
	{
		csnzprintf(textbuf, NUMBEROF(textbuf), L"lod_%d_section_index", LOD_index);
		serializer->serialize_long(textbuf, &permutation->LOD_section_indices[LOD_index]);
	}

	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_material *material)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"material %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_long(L"type", &material->type);
	serializer->serialize_dword(L"flags", &material->flags);
	serializer->serialize_long(L"texcoord_usage", &material->texcoord_usage);
	serializer->serialize_long(L"breakable_surface_index", &material->breakable_surface_index);
	serializer->serialize_real_vector3d(L"conveyor_u", &material->conveyor_u);
	serializer->serialize_real_vector3d(L"conveyor_v", &material->conveyor_v);
	serializer->serialize_string(L"name", material->name, NUMBEROF(material->name));
	serializer->serialize_long(L"shader_group_tag", &material->shader_group_tag);
	serializer->serialize_string(L"shader_tag_path", material->shader_tag_path, NUMBEROF(material->shader_tag_path));
	serializer->serialize_long(L"material_permutation_index", &material->material_permutation_index);
	serialize_array(serializer, L"properties", &material->properties);
	serializer->serialize_long(L"original_parsed_intermediate_material_index", &material->original_parsed_intermediate_material_index);
	serializer->serialize_string(L"original_material_name", material->original_material_name, NUMBEROF(material->original_material_name));
	serializer->serialize_string(L"original_shader_name", material->original_shader_name, NUMBEROF(material->original_shader_name));
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_point *point)
{
	wchar_t namebuf[k_serializer_value_length];
	wchar_t textbuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"point %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_long(L"section_index", &point->section_index);
	serializer->serialize_real_point3d(L"position", &point->position);

	for (long node = 0; node < MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT; node++)
	{
		csnzprintf(textbuf, NUMBEROF(textbuf), L"node%d_index", node);
		serializer->serialize_long(textbuf, &point->node_indices[node]);
		csnzprintf(textbuf, NUMBEROF(textbuf), L"node%d_weight", node);
		serializer->serialize_real(textbuf, &point->node_weights[node]);
	}

	serializer->serialize_bool(L"precise", &point->precise);
	serialize_array(serializer, L"associated_vertex_indices", &point->associated_vertex_indices);
	serialize_array(serializer, L"adjacent_edge_designators", &point->adjacent_edge_designators);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_vertex *vertex)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"vertex %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_long(L"section_index", &vertex->section_index);
	serializer->serialize_long(L"material_index", &vertex->material_index);
	serializer->serialize_long(L"point_index", &vertex->point_index);

	{
		wchar_t textbuf[k_serializer_value_length];

		for (long texcoord_index = 0; texcoord_index < MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX; texcoord_index++)
		{
			csnzprintf(textbuf, NUMBEROF(textbuf), L"texcoord%d", texcoord_index);
			serializer->serialize_real_point2d(textbuf, &vertex->texcoords[texcoord_index]);
		}
	}

	serializer->serialize_bool(L"precise", &vertex->precise);
	serialize_array(serializer, L"adjacent_edge_designators", &vertex->associated_triangle_designators);
	serializer->serialize_real_vector3d(L"normal", &vertex->normal);

	{
		wchar_t textbuf[k_serializer_value_length];

		for (long tangent_space_index = 0; tangent_space_index < MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY; tangent_space_index++)
		{
			connected_vertex_tangent_space *tangent_space = &vertex->tangent_spaces[tangent_space_index];

			csnzprintf(textbuf, NUMBEROF(textbuf), L"tangent_space%d", tangent_space_index);

			serializer->begin_block(textbuf);
			serializer->serialize_long(L"tangent_space_type", &tangent_space->tangent_space_type);
			serializer->serialize_long(L"texcoord_index", &tangent_space->texcoord_index);
			serializer->serialize_real_vector3d(L"binormal", &tangent_space->binormal);
			serializer->serialize_real_vector3d(L"tangent", &tangent_space->tangent);
			serializer->end_block(textbuf);
		}
	}

	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_edge *edge)
{
	wchar_t namebuf[k_serializer_value_length];
	wchar_t textbuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"edge %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_long(L"section_index", &edge->section_index);

	for (long endpoint = 0; endpoint < k_vertices_per_line_count; endpoint++)
	{
		csnzprintf(textbuf, NUMBEROF(textbuf), L"point%d_index", endpoint);
		serializer->serialize_long(textbuf, &edge->point_indices[endpoint]);
	}

	serialize_array(serializer, L"adjacent_triangle_designators", &edge->adjacent_triangle_designators);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, parsed_intermediate_material *material)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"parsed_intermediate_material %d", index);
	serializer->begin_block(namebuf);
	serialize_array(serializer, L"section_indices", &material->section_indices);
	serializer->serialize_long(L"connected_material_index", &material->connected_material_index);
	serializer->serialize_bool(L"parse_success", &material->parse_success);
	serializer->serialize_long(L"type", &material->type);
	serializer->serialize_long(L"desired_geometry_classification", &material->desired_geometry_classification);
	serializer->serialize_long(L"texcoord_usage", &material->texcoord_usage);
	serializer->serialize_dword(L"flags", &material->flags);
	serializer->serialize_string(L"region_name", material->region_name, NUMBEROF(material->region_name));
	serializer->serialize_string(L"permutation_name", material->permutation_name, NUMBEROF(material->permutation_name));
	serializer->serialize_long(L"highest_lod_index", &material->highest_LOD_index);
	serializer->serialize_long(L"material_permutation_index", &material->material_permutation_index);
	serialize_array(serializer, L"properties", &material->properties);
	serializer->serialize_string(L"parsed_material_name", material->parsed_material_name, NUMBEROF(material->parsed_material_name));
	serializer->serialize_string(L"parsed_shader_name", material->parsed_shader_name, NUMBEROF(material->parsed_shader_name));
	serializer->serialize_string(L"original_material_name", material->original_material_name, NUMBEROF(material->original_material_name));
	serializer->serialize_string(L"original_shader_name", material->original_shader_name, NUMBEROF(material->original_shader_name));
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_region *region)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"region %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string(L"name", region->name, NUMBEROF(region->name));
	serialize_array(serializer, L"permutations", &region->permutations);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_section *section)
{
	wchar_t namebuf[k_serializer_value_length];

	csnzprintf(namebuf, NUMBEROF(namebuf), L"section %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string(L"name", section->name, NUMBEROF(section->name));
	serializer->serialize_string(L"intermediate_material_name", section->intermediate_material_name, NUMBEROF(section->intermediate_material_name));
	serialize_array(serializer, L"jms_files", &section->jms_files);
	serializer->serialize_long(L"region_index", &section->region_index);
	serializer->serialize_long(L"permutation_index", &section->permutation_index);
	serializer->serialize_long(L"highest_lod_index", &section->highest_LOD_index);
	serializer->serialize_long(L"node_index", &section->node_index);
	serializer->serialize_long(L"most_influential_node_index", &section->most_influential_node_index);
	serializer->serialize_long(L"desired_geometry_classification", &section->desired_geometry_classification);
	serializer->serialize_long(L"geometry_classification", &section->geometry_classification);
	serializer->serialize_dword(L"valid_lod_flags", &section->valid_LOD_flags);
	serializer->serialize_long(L"subsection_count", &section->subsection_count);
	serializer->serialize_long(L"first_point_index", &section->first_point_index);
	serializer->serialize_long(L"point_count", &section->point_count);
	serializer->serialize_long(L"first_vertex_index", &section->first_vertex_index);
	serializer->serialize_long(L"vertex_count", &section->vertex_count);
	serializer->serialize_long(L"first_edge_index", &section->first_edge_index);
	serializer->serialize_long(L"edge_count", &section->edge_count);
	serializer->serialize_long(L"first_triangle_index", &section->first_triangle_index);
	serializer->serialize_long(L"triangle_count", &section->triangle_count);
	serialize_array(serializer, L"temp_points", &section->temp_points);
	serialize_array(serializer, L"temp_vertices", &section->temp_vertices);
	serialize_array(serializer, L"temp_triangles", &section->temp_triangles);
	serializer->end_block(namebuf);
}
