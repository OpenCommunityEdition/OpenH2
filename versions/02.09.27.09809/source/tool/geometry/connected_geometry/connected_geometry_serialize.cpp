/* ---------- headers */

#include "tool/geometry/connected_geometry/connected_geometry_serialize.h"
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

void serialize_element(c_serializer *serializer, long index, connected_material_property *property)
{
	char namebuf[k_serializer_value_length];

	csnzprintf(namebuf, sizeof(namebuf), "material_property %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_word("property_type", (word *)&property->property_type);
	serializer->serialize_short("property_integer_value", &property->property_integer_value);
	serializer->serialize_real("property_real_value", &property->property_real_value);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_node *node)
{
	char namebuf[k_serializer_value_length];

	csnzprintf(namebuf, sizeof(namebuf), "node %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string("name", node->name, sizeof(node->name));
	serializer->serialize_long("parent_node_index", &node->parent_node_index);
	serializer->serialize_long("first_child_node_index", &node->first_child_node_index);
	serializer->serialize_long("next_sibling_node_index", &node->next_sibling_node_index);
	serializer->serialize_long("import_node_index", &node->import_node_index);
	serializer->serialize_real_orientation("default_orientation", &node->default_orientation);
	serializer->serialize_real_matrix4x3("default_transformation_from_root", &node->default_transformation_from_root);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_marker *marker)
{
	char namebuf[k_serializer_value_length];

	csnzprintf(namebuf, sizeof(namebuf), "marker %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string("name", marker->name, sizeof(marker->name));
	serializer->serialize_string("jms_filename", marker->jms_filename, sizeof(marker->jms_filename));
	serializer->serialize_long("region_index", &marker->region_index);
	serializer->serialize_long("permutation_index", &marker->permutation_index);
	serializer->serialize_long("node_index", &marker->node_index);
	serializer->serialize_real_orientation("orientation", &marker->orientation);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_environment_object_palette_entry *entry)
{
	char namebuf[k_serializer_value_length];

	csnzprintf(namebuf, sizeof(namebuf), "environment_object_palette_entry %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string("path", entry->name, sizeof(entry->name));
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_environment_object *object)
{
	char namebuf[k_serializer_value_length];

	csnzprintf(namebuf, sizeof(namebuf), "environment_object %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string("name", object->name, sizeof(object->name));
	serializer->serialize_real_orientation("orientation", &object->orientation);
	serializer->serialize_long("xref_path_index", &object->xref_path_index);
	serializer->serialize_long("unique_identifier", &object->unique_identifier);
	serializer->serialize_dword("object_definition_tag", (dword *)&object->object_definition_tag);
	serializer->serialize_string("object_name", object->object_name, sizeof(object->object_name));
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_triangle *triangle)
{
	char namebuf[k_serializer_value_length];
	char textbuf[k_serializer_value_length];
	long triangle_vertex_index;
	long triangle_edge_index;

	csnzprintf(namebuf, sizeof(namebuf), "triangle %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_long("section_index", &triangle->section_index);
	serializer->serialize_long("subsection_index", &triangle->subsection_index);
	serializer->serialize_long("most_influential_node_index", &triangle->most_influential_node_index);
	serializer->serialize_long("material_index", &triangle->material_index);

	for (triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
	{
		csnzprintf(textbuf, sizeof(textbuf), "vertex%d_index", triangle_vertex_index);
		serializer->serialize_long(textbuf, &triangle->vertex_indices[triangle_vertex_index]);
	}

	for (triangle_edge_index = 0; triangle_edge_index < k_edges_per_triangle_count; triangle_edge_index++)
	{
		csnzprintf(textbuf, sizeof(textbuf), "edge%d_designator", triangle_edge_index);
		serializer->serialize_long(textbuf, &triangle->edge_designators[triangle_edge_index]);
	}

	serializer->serialize_long("plane_designator", &triangle->plane_designator);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_plane *plane)
{
	char namebuf[k_serializer_value_length];

	csnzprintf(namebuf, sizeof(namebuf), "plane %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_real_plane3d("plane", &plane->plane);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, unsigned long *value)
{
	char textbuf[k_serializer_value_length];

	csnzprintf(textbuf, sizeof(textbuf), "element_%d", index);
	serializer->serialize_dword(textbuf, value);
}

void serialize_element(c_serializer *serializer, long index, shader_collection *collection)
{
	char namebuf[k_serializer_value_length];

	csnzprintf(namebuf, sizeof(namebuf), "shader_collection %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string("name", collection->name, sizeof(collection->name));
	serializer->serialize_string("name", collection->name, sizeof(collection->name));
	serializer->serialize_bool("named_collection", &collection->named_collection);
	serializer->serialize_bool("invalid_directory", &collection->invalid_directory);
	serializer->serialize_bool("invalid_directory_warn_on_use", &collection->invalid_directory_warn_on_use);
	serializer->serialize_bool("index_was_cached", &collection->index_was_cached);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, long *value)
{
	char textbuf[k_serializer_value_length];

	/* the original forms the name but does not use it */
	csnzprintf(textbuf, sizeof(textbuf), "element_%d", index);
	serializer->serialize_long("element", value);
}

void serialize_element(c_serializer *serializer, long index, s_file_reference *file)
{
	char namebuf[k_serializer_value_length];

	csnzprintf(namebuf, sizeof(namebuf), "file_reference %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_file_reference("file_reference", file);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_permutation *permutation)
{
	char namebuf[k_serializer_value_length];
	char textbuf[k_serializer_value_length];
	long LOD_index;

	csnzprintf(namebuf, sizeof(namebuf), "permutation %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string("name", permutation->name, sizeof(permutation->name));
	serialize_array(serializer, "section_indices", &permutation->section_indices);

	for (LOD_index = 0; LOD_index < MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION; LOD_index++)
	{
		csnzprintf(textbuf, sizeof(textbuf), "lod_%d_section_index", LOD_index);
		serializer->serialize_long(textbuf, &permutation->LOD_section_indices[LOD_index]);
	}

	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_material *material)
{
	char namebuf[k_serializer_value_length];

	csnzprintf(namebuf, sizeof(namebuf), "material %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_long("type", &material->type);
	serializer->serialize_dword("flags", &material->flags);
	serializer->serialize_long("texcoord_usage", &material->texcoord_usage);
	serializer->serialize_long("breakable_surface_index", &material->breakable_surface_index);
	serializer->serialize_real_vector3d("conveyor_u", &material->conveyor_u);
	serializer->serialize_real_vector3d("conveyor_v", &material->conveyor_v);
	serializer->serialize_string("name", material->name, sizeof(material->name));
	serializer->serialize_long("shader_group_tag", &material->shader_group_tag);
	serializer->serialize_string("shader_tag_path", material->shader_tag_path, sizeof(material->shader_tag_path));
	serializer->serialize_long("material_permutation_index", &material->material_permutation_index);
	serialize_array(serializer, "properties", &material->properties);
	serializer->serialize_long("original_parsed_intermediate_material_index", &material->original_parsed_intermediate_material_index);
	serializer->serialize_string("original_material_name", material->original_material_name, sizeof(material->original_material_name));
	serializer->serialize_string("original_shader_name", material->original_shader_name, sizeof(material->original_shader_name));
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_point *point)
{
	char namebuf[k_serializer_value_length];
	char textbuf[k_serializer_value_length];
	long node;

	csnzprintf(namebuf, sizeof(namebuf), "point %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_long("section_index", &point->section_index);
	serializer->serialize_real_point3d("position", &point->position);

	for (node = 0; node < MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT; node++)
	{
		csnzprintf(textbuf, sizeof(textbuf), "node%d_index", node);
		serializer->serialize_long(textbuf, &point->node_indices[node]);
		csnzprintf(textbuf, sizeof(textbuf), "node%d_weight", node);
		serializer->serialize_real(textbuf, &point->node_weights[node]);
	}

	serializer->serialize_bool("precise", &point->precise);
	serialize_array(serializer, "associated_vertex_indices", &point->associated_vertex_indices);
	serialize_array(serializer, "adjacent_edge_designators", &point->adjacent_edge_designators);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_vertex *vertex)
{
	char namebuf[k_serializer_value_length];
	char textbuf[k_serializer_value_length];
	long texcoord_index;
	long tangent_space_index;

	csnzprintf(namebuf, sizeof(namebuf), "vertex %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_long("section_index", &vertex->section_index);
	serializer->serialize_long("material_index", &vertex->material_index);
	serializer->serialize_long("point_index", &vertex->point_index);

	for (texcoord_index = 0; texcoord_index < MAXIMUM_TEXCOORDS_PER_CONNECTED_VERTEX; texcoord_index++)
	{
		csnzprintf(textbuf, sizeof(textbuf), "texcoord%d", texcoord_index);
		serializer->serialize_real_point2d(textbuf, &vertex->texcoords[texcoord_index]);
	}

	serializer->serialize_bool("precise", &vertex->precise);
	serialize_array(serializer, "adjacent_edge_designators", &vertex->associated_triangle_designators);
	serializer->serialize_real_vector3d("normal", &vertex->normal);

	for (tangent_space_index = 0; tangent_space_index < MAXIMUM_TANGENT_SPACES_PER_CONNECTED_GEOMETRY; tangent_space_index++)
	{
		csnzprintf(textbuf, sizeof(textbuf), "tangent_space%d", tangent_space_index);
		connected_vertex_tangent_space *tangent_space = &vertex->tangent_spaces[tangent_space_index];

		serializer->begin_block(textbuf);
		serializer->serialize_long("tangent_space_type", &tangent_space->tangent_space_type);
		serializer->serialize_long("texcoord_index", &tangent_space->texcoord_index);
		serializer->serialize_real_vector3d("binormal", &tangent_space->binormal);
		serializer->serialize_real_vector3d("tangent", &tangent_space->tangent);
		serializer->end_block(textbuf);
	}

	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_edge *edge)
{
	char namebuf[k_serializer_value_length];
	char textbuf[k_serializer_value_length];
	long endpoint;

	csnzprintf(namebuf, sizeof(namebuf), "edge %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_long("section_index", &edge->section_index);

	for (endpoint = 0; endpoint < k_vertices_per_line_count; endpoint++)
	{
		csnzprintf(textbuf, sizeof(textbuf), "point%d_index", endpoint);
		serializer->serialize_long(textbuf, &edge->point_indices[endpoint]);
	}

	serialize_array(serializer, "adjacent_triangle_designators", &edge->adjacent_triangle_designators);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, parsed_intermediate_material *material)
{
	char namebuf[k_serializer_value_length];

	csnzprintf(namebuf, sizeof(namebuf), "parsed_intermediate_material %d", index);
	serializer->begin_block(namebuf);
	serialize_array(serializer, "section_indices", &material->section_indices);
	serializer->serialize_long("connected_material_index", &material->connected_material_index);
	serializer->serialize_bool("parse_success", &material->parse_success);
	serializer->serialize_long("type", &material->type);
	serializer->serialize_long("desired_geometry_classification", &material->desired_geometry_classification);
	serializer->serialize_long("texcoord_usage", &material->texcoord_usage);
	serializer->serialize_dword("flags", &material->flags);
	serializer->serialize_string("region_name", material->region_name, sizeof(material->region_name));
	serializer->serialize_string("permutation_name", material->permutation_name, sizeof(material->permutation_name));
	serializer->serialize_long("highest_lod_index", &material->highest_LOD_index);
	serializer->serialize_long("material_permutation_index", &material->material_permutation_index);
	serialize_array(serializer, "properties", &material->properties);
	serializer->serialize_string("parsed_material_name", material->parsed_material_name, sizeof(material->parsed_material_name));
	serializer->serialize_string("parsed_shader_name", material->parsed_shader_name, sizeof(material->parsed_shader_name));
	serializer->serialize_string("original_material_name", material->original_material_name, sizeof(material->original_material_name));
	serializer->serialize_string("original_shader_name", material->original_shader_name, sizeof(material->original_shader_name));
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_region *region)
{
	char namebuf[k_serializer_value_length];

	csnzprintf(namebuf, sizeof(namebuf), "region %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string("name", region->name, sizeof(region->name));
	serialize_array(serializer, "permutations", &region->permutations);
	serializer->end_block(namebuf);
}

void serialize_element(c_serializer *serializer, long index, connected_section *section)
{
	char namebuf[k_serializer_value_length];

	csnzprintf(namebuf, sizeof(namebuf), "section %d", index);
	serializer->begin_block(namebuf);
	serializer->serialize_string("name", section->name, sizeof(section->name));
	serializer->serialize_string("intermediate_material_name", section->intermediate_material_name, sizeof(section->intermediate_material_name));
	serialize_array(serializer, "jms_files", &section->jms_files);
	serializer->serialize_long("region_index", &section->region_index);
	serializer->serialize_long("permutation_index", &section->permutation_index);
	serializer->serialize_long("highest_lod_index", &section->highest_LOD_index);
	serializer->serialize_long("node_index", &section->node_index);
	serializer->serialize_long("most_influential_node_index", &section->most_influential_node_index);
	serializer->serialize_long("desired_geometry_classification", &section->desired_geometry_classification);
	serializer->serialize_long("geometry_classification", &section->geometry_classification);
	serializer->serialize_dword("valid_lod_flags", &section->valid_LOD_flags);
	serializer->serialize_long("subsection_count", &section->subsection_count);
	serializer->serialize_long("first_point_index", &section->first_point_index);
	serializer->serialize_long("point_count", &section->point_count);
	serializer->serialize_long("first_vertex_index", &section->first_vertex_index);
	serializer->serialize_long("vertex_count", &section->vertex_count);
	serializer->serialize_long("first_edge_index", &section->first_edge_index);
	serializer->serialize_long("edge_count", &section->edge_count);
	serializer->serialize_long("first_triangle_index", &section->first_triangle_index);
	serializer->serialize_long("triangle_count", &section->triangle_count);
	serialize_array(serializer, "temp_points", &section->temp_points);
	serialize_array(serializer, "temp_vertices", &section->temp_vertices);
	serialize_array(serializer, "temp_triangles", &section->temp_triangles);
	serializer->end_block(namebuf);
}

bool c_connected_geometry_serializer::serialize(void)
{
	progress_new("serializing connected geometry");
	begin();

	serialize_string("name", m_geometry->name, sizeof(m_geometry->name));
	serialize_string("tag_path", m_geometry->tag_path, sizeof(m_geometry->tag_path));
	serialize_dword("status_flags", &m_geometry->status_flags);
	serialize_long("parameter_flags", (long *)&m_geometry->parameter_flags);
	serialize_long("intermediate_geometry_count", &m_geometry->intermediate_geometry_count);
	serialize_long("intermediate_geometry_failed_count", &m_geometry->intermediate_geometry_failed_count);
	serialize_long("load_parameter_flags", (long *)&m_geometry->load_parameter_flags);
	serialize_long("forced_geometry_classification", &m_geometry->forced_geometry_classification);
	serialize_array(this, "regions", &m_geometry->regions);
	serialize_array(this, "materials", &m_geometry->materials);
	serialize_array(this, "nodes", &m_geometry->nodes);
	serialize_array(this, "markers", &m_geometry->markers);
	serialize_array(this, "environment_object_palette", &m_geometry->environment_object_palette);
	serialize_array(this, "environment_objects", &m_geometry->environment_objects);
	serialize_array(this, "sections", &m_geometry->sections);
	serialize_long("breakable_surface_count", &m_geometry->breakable_surface_count);
	serialize_array(this, "points", &m_geometry->points);
	serialize_array(this, "vertices", &m_geometry->vertices);
	serialize_array(this, "edges", &m_geometry->edges);
	serialize_array(this, "triangles", &m_geometry->triangles);
	serialize_array(this, "planes", &m_geometry->planes);
	serialize_real_rectangle3d("world_bounds", &m_geometry->world_bounds);
	serialize_real_orientation("orientation_to_model_space", &m_geometry->orientation_to_model_space);
	serialize_array(this, "discarded_point_flags", &m_geometry->discarded_point_flags);
	serialize_array(this, "discarded_vertex_flags", &m_geometry->discarded_vertex_flags);
	serialize_array(this, "discarded_edge_flags", &m_geometry->discarded_edge_flags);
	serialize_array(this, "discarded_triangle_flags", &m_geometry->discarded_triangle_flags);
	serialize_array(this, "parsed_intermediate_materials", &m_geometry->parsed_intermediate_materials);
	serialize_bool("shader_collections_initialized", &m_geometry->shader_collections_initialized);
	serialize_array(this, "shader_collections", &m_geometry->shader_collections);

	end();
	progress_done();

	return !error_occurred();
}
