/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "physics/havok_math.h"
#include "physics/havok_sdk_shapes.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/havok_sdk_inertia.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"
#include "tool/geometry/import_physics_model.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/tool.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "geometry\\import_physics_model.cpp"

/* ---------- types */

/* What a material of the source file says: its shader is the material, its name the region and permutation. */
struct s_parsed_material
{
	char material_name[256];
	char region_name[256];
	char permutation_name[256];
	long material_index;
	long region_index;
	long permutation_index;
};

struct s_rigid_body_blueprint
{
	long node_index;
	long region_index;
	long permutation_index;
	array_template<hkShape const *> shapes;
};

class c_physics_model_engineer
{
public:
	c_physics_model_engineer(long physics_model_index, long old_physics_model_index, bool verbose);

	bool build(file_reference *directory);

	static bool import_jms(file_reference *file, void *user_data);

private:
	bool import_geometry(intermediate_geometry *geometry);

	bool add_or_verify_nodes();
	bool add_materials_regions_and_permutations();
	bool add_spheres();
	bool add_pills();
	bool add_boxes();
	bool add_triangles_and_polyhedra();
	bool add_triangle(intermediate_convex_shape const *convex_shape);
	bool add_polyhedron(intermediate_convex_shape const *convex_shape);

	bool build_polyhedron_vertices(s_physics_model_polyhedron *polyhedron);
	bool build_polyhedron_planes(s_physics_model_polyhedron *polyhedron);
	bool build_primitive(short shape_type, short shape_index, s_physics_model_primitive *primitive, char const *name, long parsed_material_index, long node_index, hkShape const *shape);
	bool build_primitive_mass_distribution(s_physics_model_primitive *primitive, hkShape const *shape);
	bool update_or_add_rigid_body_blueprint(long node_index, long region_index, long permutation_index, short shape_type, short shape_index);
	bool build_rigid_bodies();
	hkShape const *build_rigid_body_shape(s_rigid_body_blueprint const *rigid_body_blueprint);

	bool preserve_old_physics_model();
	bool preserve_old_materials();
	bool preserve_old_primitives();
	bool preserve_old_rigid_bodies();

	static bool parse_region_and_permutation(char const *string, char *region_name, char *permutation_name);
	long find_or_add_material(char const *name);
	long find_or_add_region(char const *name);
	long find_or_add_permutation(long region_index, char const *name);

	s_physics_model_definition *m_physics_model;
	s_physics_model_definition *m_old_physics_model;
	bool m_verbose;
	array_template<s_rigid_body_blueprint> m_rigid_body_blueprints;
	error_report_state m_report_state;
	intermediate_geometry *m_geometry;
	array_template<s_parsed_material> m_parsed_materials;
};

/* ---------- globals */

import_definition physics_model_import_definitions[] =
{
	{ "jms", c_physics_model_engineer::import_jms, NULL, NULL }
};

/* ---------- code */

void import_physics_model(char **arguments)
{
	file_reference jms_directory;
	char physics_model_path[256];
	char physics_model_name[256];

	tool_progress_set_persistent(false);

	if (!tool_build_paths(arguments[0], "physics", &jms_directory, physics_model_path, physics_model_name))
	{
		error(_error_silent, "### ERROR unable to find 'physics' data directory for '%s'", arguments[0]);
	}
	else
	{
		long old_tag_index = tag_load(PHYSICS_MODEL_DEFINITION_TAG, physics_model_name, 7);

		if (old_tag_index != NONE && (!tool_can_save_tag(old_tag_index, true) || !tag_rename(old_tag_index, "do not save this")))
		{
			error(_error_silent, "### ERROR physics model '%s' is read-only (did you check it out from sourcesafe?)", physics_model_name);
		}
		else
		{
			long tag_index = tag_new(PHYSICS_MODEL_DEFINITION_TAG, physics_model_name);

			if (tag_index == NONE)
			{
				error(_error_silent, "### ERROR unable to create physics model tag '%s'", physics_model_name);
			}
			else
			{
				c_physics_model_engineer engineer(tag_index, old_tag_index, false);

				if (engineer.build(&jms_directory))
				{
					tag_save(tag_index);
					printf("--- %s physics model '%s'.\n", old_tag_index == NONE ? "created" : "updated", physics_model_name);
				}

				tag_unload(tag_index);
			}

			if (old_tag_index != NONE)
			{
				tag_unload(old_tag_index);
			}
		}
	}
}

c_physics_model_engineer::c_physics_model_engineer(long physics_model_index, long old_physics_model_index, bool verbose) :
	m_physics_model(physics_model_definition_get(physics_model_index)),
	m_old_physics_model(old_physics_model_index != NONE ? physics_model_definition_get(old_physics_model_index) : NULL),
	m_verbose(verbose),
	m_report_state(verbose),
	m_geometry(NULL)
{
}

bool c_physics_model_engineer::build(file_reference *directory)
{
	bool success = tag_import_begin(&m_physics_model->import_info) &&
		use_import_definitions(physics_model_import_definitions, NUMBEROF(physics_model_import_definitions), directory, this) &&
		build_rigid_bodies() &&
		preserve_old_physics_model() &&
		m_report_state.write_to_tag(false, &m_physics_model->errors);

	tag_import_end(&m_physics_model->import_info);

	return success;
}

bool c_physics_model_engineer::import_jms(file_reference *file, void *user_data)
{
	c_physics_model_engineer *engineer = (c_physics_model_engineer *)user_data;
	bool success = false;
	intermediate_geometry geometry(&engineer->m_report_state, 0);

	if (geometry.parse_jms(file) &&
		tag_import_add_file(&engineer->m_physics_model->import_info, file) &&
		engineer->import_geometry(&geometry))
	{
		success = true;
	}

	return success;
}

bool c_physics_model_engineer::import_geometry(intermediate_geometry *geometry)
{
	bool success;

	match_assert(THIS_FILE, 215, m_geometry==NULL);
	match_assert(THIS_FILE, 216, geometry);

	m_geometry = geometry;
	success = add_or_verify_nodes() &&
		add_materials_regions_and_permutations() &&
		add_spheres() &&
		add_pills() &&
		add_boxes() &&
		add_triangles_and_polyhedra();
	m_geometry = NULL;

	return success;
}

bool c_physics_model_engineer::add_or_verify_nodes()
{
	bool success = true;

	if (m_physics_model->nodes.count == 0)
	{
		progress_new("adding nodes");

		if (!tag_block_resize(&m_physics_model->nodes, m_geometry->nodes.count))
		{
			error(_error_silent, "### ERROR could't add %d nodes", m_geometry->nodes.count);
			success = false;
		}
		else
		{
			for (long node_index = 0; node_index < m_physics_model->nodes.count; node_index++)
			{
				s_physics_model_node *node = TAG_BLOCK_GET_ELEMENT(&m_physics_model->nodes, node_index, s_physics_model_node);
				intermediate_node const *source_node = m_geometry->nodes.get_element(node_index);

				progress_update(node_index, m_physics_model->nodes.count);

				node->name = string_id_new(source_node->name);
				node->parent_node_index = (short)source_node->parent_node_index;
				node->next_sibling_node_index = (short)source_node->next_sibling_node_index;
				node->first_child_node_index = (short)source_node->first_child_node_index;
			}
		}

		progress_done();
	}
	else
	{
		progress_new("updating nodes");

		if (m_physics_model->nodes.count != m_geometry->nodes.count)
		{
			error(_error_silent, "### ERROR node counts didn't match (%d!=%d)", m_physics_model->nodes.count, m_geometry->nodes.count);
			success = false;
		}
		else
		{
			for (long node_index = 0; node_index < m_physics_model->nodes.count; node_index++)
			{
				s_physics_model_node *node = TAG_BLOCK_GET_ELEMENT(&m_physics_model->nodes, node_index, s_physics_model_node);
				intermediate_node const *source_node = m_geometry->nodes.get_element(node_index);

				progress_update(node_index, m_physics_model->nodes.count);

				if (strcmp(string_id_get_string_const(node->name), source_node->name) ||
					node->parent_node_index != source_node->parent_node_index ||
					node->next_sibling_node_index != source_node->next_sibling_node_index ||
					node->first_child_node_index != source_node->first_child_node_index)
				{
					error(_error_silent, "### ERROR nodes #%d don't match ({'%s', #%d, #%d, #%d}!={'%s', #%d, #%d, #%d})",
						node_index,
						string_id_get_string_const(node->name),
						node->parent_node_index,
						node->next_sibling_node_index,
						node->first_child_node_index,
						source_node->name,
						source_node->parent_node_index,
						source_node->next_sibling_node_index,
						source_node->first_child_node_index);
					success = false;
					break;
				}
			}
		}

		progress_done();
	}

	return success;
}

bool c_physics_model_engineer::add_materials_regions_and_permutations()
{
	bool success = true;

	progress_new("parsing materials");

	m_parsed_materials.resize(m_geometry->materials.count);
	for (long material_index = 0; material_index < m_parsed_materials.count; material_index++)
	{
		s_parsed_material *parsed_material = m_parsed_materials.get_element(material_index);
		intermediate_material const *material = m_geometry->materials.get_element(material_index);

		progress_update(material_index, m_parsed_materials.count);

		csstrnzcpy(parsed_material->material_name, material->shader_name, sizeof(parsed_material->material_name));
		parse_region_and_permutation(material->name, parsed_material->region_name, parsed_material->permutation_name);

		parsed_material->material_index = find_or_add_material(parsed_material->material_name);
		parsed_material->region_index = find_or_add_region(parsed_material->region_name);
		parsed_material->permutation_index = find_or_add_permutation(parsed_material->region_index, parsed_material->permutation_name);

		if (parsed_material->material_index == NONE || parsed_material->region_index == NONE || parsed_material->permutation_index == NONE)
		{
			success = false;
			break;
		}
	}

	progress_done();

	return success;
}

bool c_physics_model_engineer::parse_region_and_permutation(char const *string, char *region_name, char *permutation_name)
{
	char const *source = string;
	char *permutation = permutation_name;
	char *region = region_name;

	while (isspace(*source))
	{
		source++;
	}

	while (*source && !isspace(*source))
	{
		*permutation++ = *source++;
	}
	*permutation = 0;

	while (isspace(*source))
	{
		source++;
	}

	while (*source && !isspace(*source))
	{
		*region++ = *source++;
	}
	*region = 0;

	if (!*region_name)
	{
		strcpy(region_name, "default");
	}

	if (!*permutation_name)
	{
		strcpy(permutation_name, "default");
	}

	return true;
}

long c_physics_model_engineer::find_or_add_material(char const *name)
{
	long material_index;

	for (material_index = 0; material_index < m_physics_model->materials.count; material_index++)
	{
		s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&m_physics_model->materials, material_index, s_physics_model_material);

		if (!strcmp(name, string_id_get_string_const(material->name)))
		{
			break;
		}
	}

	if (material_index >= m_physics_model->materials.count)
	{
		material_index = tag_block_add_element(&m_physics_model->materials);
		if (material_index == NONE)
		{
			error(_error_silent, "### ERROR couldn't add material '%s' (%d materials)", name, m_physics_model->materials.count);
		}
		else
		{
			s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&m_physics_model->materials, material_index, s_physics_model_material);

			material->name = string_id_new(name);
			match_assert(THIS_FILE, 406, material->global_name==_string_id_empty_string);
		}
	}

	return material_index;
}

long c_physics_model_engineer::find_or_add_region(char const *name)
{
	long region_index;

	for (region_index = 0; region_index < m_physics_model->regions.count; region_index++)
	{
		s_physics_model_region *region = TAG_BLOCK_GET_ELEMENT(&m_physics_model->regions, region_index, s_physics_model_region);

		if (!strcmp(name, string_id_get_string_const(region->name)))
		{
			break;
		}
	}

	if (region_index >= m_physics_model->regions.count)
	{
		region_index = tag_block_add_element(&m_physics_model->regions);
		if (region_index == NONE)
		{
			error(_error_silent, "### ERROR couldn't add region '%s' (%d regions)", name, m_physics_model->regions.count);
		}
		else
		{
			s_physics_model_region *region = TAG_BLOCK_GET_ELEMENT(&m_physics_model->regions, region_index, s_physics_model_region);

			region->name = string_id_new(name);
		}
	}

	return region_index;
}

long c_physics_model_engineer::find_or_add_permutation(long region_index, char const *name)
{
	long permutation_index = NONE;

	if (region_index != NONE)
	{
		s_physics_model_region *region = TAG_BLOCK_GET_ELEMENT(&m_physics_model->regions, region_index, s_physics_model_region);

		for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			s_physics_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_physics_model_permutation);

			if (!strcmp(name, string_id_get_string_const(permutation->name)))
			{
				break;
			}
		}

		if (permutation_index >= region->permutations.count)
		{
			permutation_index = tag_block_add_element(&region->permutations);
			if (permutation_index == NONE)
			{
				error(_error_silent, "### ERROR couldn't add permutation '%s' to region '%s' (%d permutations)", name, string_id_get_string_const(region->name), region->permutations.count);
			}
			else
			{
				s_physics_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_physics_model_permutation);

				permutation->name = string_id_new(name);
			}
		}
	}

	return permutation_index;
}

bool c_physics_model_engineer::add_spheres()
{
	bool success = true;
	long first_sphere_index = m_physics_model->spheres.count;

	progress_new("adding spheres");

	if (!tag_block_resize(&m_physics_model->spheres, m_physics_model->spheres.count + m_geometry->spheres.count))
	{
		error(_error_silent, "### ERROR couldn't add %d spheres (%d)", m_geometry->spheres.count, m_physics_model->spheres.count);
		success = false;
	}
	else
	{
		for (long sphere_index = 0; sphere_index < m_geometry->spheres.count; sphere_index++)
		{
			s_physics_model_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&m_physics_model->spheres, first_sphere_index + sphere_index, s_physics_model_sphere);
			intermediate_sphere const *source_sphere = m_geometry->spheres.get_element(sphere_index);
			real_matrix4x3 matrix;

			progress_update(sphere_index, m_geometry->spheres.count);

			new(&sphere->sphere_shape) hkSphereShape(source_sphere->radius);
			new(&sphere->transform_shape) hkTransformShape(&sphere->sphere_shape);
			sphere->sphere_shape.removeReference();

			matrix4x3_from_orientation(&matrix, &source_sphere->orientation);
			hkTransform_from_matrix4x3(&sphere->transform_shape.getTransform(), &matrix);

			if (!build_primitive(_physics_shape_type_sphere, (short)sphere_index, sphere, source_sphere->name, source_sphere->material_index, source_sphere->node_index, &sphere->transform_shape))
			{
				success = false;
				break;
			}
		}
	}

	progress_done();

	return success;
}

bool c_physics_model_engineer::add_pills()
{
	bool success = true;
	long first_pill_index = m_physics_model->pills.count;

	progress_new("adding pills");

	if (!tag_block_resize(&m_physics_model->pills, m_physics_model->pills.count + m_geometry->capsules.count))
	{
		error(_error_silent, "### ERROR couldn't add %d pills (%d)", m_geometry->capsules.count, m_physics_model->pills.count);
		success = false;
	}
	else
	{
		for (long pill_index = 0; pill_index < m_geometry->capsules.count; pill_index++)
		{
			s_physics_model_pill *pill = TAG_BLOCK_GET_ELEMENT(&m_physics_model->pills, first_pill_index + pill_index, s_physics_model_pill);
			intermediate_capsule const *source_pill = m_geometry->capsules.get_element(pill_index);
			real_matrix4x3 matrix;
			real_point3d top;
			hkVector4 bottom_vector;
			hkVector4 top_vector;

			progress_update(pill_index, m_geometry->capsules.count);

			matrix4x3_from_orientation(&matrix, &source_pill->orientation);
			hkVector4_from_real_point3d(&bottom_vector, &matrix.position);
			hkVector4_from_real_point3d(&top_vector, point_from_line3d(&matrix.position, &matrix.up, (source_pill->height), &top));
			new(&pill->pill_shape) hkLineSegmentShape(source_pill->radius, bottom_vector, top_vector);

			if (!build_primitive(_physics_shape_type_pill, (short)pill_index, pill, source_pill->name, source_pill->material_index, source_pill->node_index, &pill->pill_shape))
			{
				success = false;
				break;
			}
		}
	}

	progress_done();

	return success;
}

bool c_physics_model_engineer::add_boxes()
{
	bool success = true;
	long first_box_index = m_physics_model->boxes.count;

	progress_new("adding boxes");

	if (!tag_block_resize(&m_physics_model->boxes, m_physics_model->boxes.count + m_geometry->boxes.count))
	{
		error(_error_silent, "### ERROR couldn't add %d boxes (%d)", m_geometry->boxes.count, m_physics_model->boxes.count);
		success = false;
	}
	else
	{
		for (long box_index = 0; box_index < m_geometry->boxes.count; box_index++)
		{
			s_physics_model_box *box = TAG_BLOCK_GET_ELEMENT(&m_physics_model->boxes, first_box_index + box_index, s_physics_model_box);
			intermediate_box const *source_box = m_geometry->boxes.get_element(box_index);
			real_matrix4x3 matrix;

			progress_update(box_index, m_geometry->boxes.count);

			new(&box->box_shape) hkBoxShape(hkVector4(source_box->width * 0.5f, source_box->length * 0.5f, source_box->height * 0.5f));
			new(&box->transform_shape) hkTransformShape(&box->box_shape);
			box->box_shape.setRadius(0.0f);
			box->box_shape.removeReference();

			matrix4x3_from_orientation(&matrix, &source_box->orientation);
			hkTransform_from_matrix4x3(&box->transform_shape.getTransform(), &matrix);

			if (!build_primitive(_physics_shape_type_box, (short)box_index, box, source_box->name, source_box->material_index, source_box->node_index, &box->transform_shape))
			{
				success = false;
				break;
			}
		}
	}

	progress_done();

	return success;
}

bool c_physics_model_engineer::add_triangles_and_polyhedra()
{
	bool success = true;

	progress_new("adding triangles and polyhedra");

	for (long convex_shape_index = 0; convex_shape_index < m_geometry->convex_shapes.count; convex_shape_index++)
	{
		intermediate_convex_shape const *convex_shape = m_geometry->convex_shapes.get_element(convex_shape_index);

		progress_update(convex_shape_index, m_geometry->convex_shapes.count);

		if (convex_shape->points.count < 3)
		{
			error(_error_silent, "### ERROR couldn't add triangle or polyhedron '%s' (only %d points)", convex_shape->name, convex_shape->points.count);
			success = false;
		}
		else if (convex_shape->points.count == 3)
		{
			if (!add_triangle(convex_shape))
			{
				success = false;
			}
		}
		else if (!add_polyhedron(convex_shape))
		{
			success = false;
		}

		if (!success)
		{
			break;
		}
	}

	progress_done();

	return success;
}

bool c_physics_model_engineer::add_triangle(intermediate_convex_shape const *convex_shape)
{
	bool success = true;
	long triangle_index = tag_block_add_element(&m_physics_model->triangles);

	if (triangle_index == NONE)
	{
		error(_error_silent, "couldn't add triangle '%s'", convex_shape->name);
		success = false;
	}
	else
	{
		s_physics_model_triangle *triangle = TAG_BLOCK_GET_ELEMENT(&m_physics_model->triangles, triangle_index, s_physics_model_triangle);

		{
			real_matrix4x3 matrix;
			real_point3d point;
			hkVector4 vertices[3];

			matrix4x3_from_orientation(&matrix, &convex_shape->orientation);
			hkVector4_from_real_point3d(&vertices[0], matrix4x3_transform_point(&matrix, convex_shape->points.get_element(0), &point));
			hkVector4_from_real_point3d(&vertices[1], matrix4x3_transform_point(&matrix, convex_shape->points.get_element(1), &point));
			hkVector4_from_real_point3d(&vertices[2], matrix4x3_transform_point(&matrix, convex_shape->points.get_element(2), &point));

			new(&triangle->triangle_shape) hkTriangleShape(vertices[0], vertices[1], vertices[2]);
		}
		triangle->triangle_shape.setRadius(0.0f);

		if (!build_primitive(_physics_shape_type_triangle, (short)triangle_index, triangle, convex_shape->name, convex_shape->material_index, convex_shape->node_index, &triangle->triangle_shape))
		{
			success = false;
		}
	}

	return success;
}

bool c_physics_model_engineer::add_polyhedron(intermediate_convex_shape const *convex_shape)
{
	long polyhedron_index = tag_block_add_element(&m_physics_model->polyhedra);

	if (polyhedron_index == NONE)
	{
		error(_error_silent, "couldn't add polyhedron '%s'", convex_shape->name);
		return false;
	}

	s_physics_model_polyhedron *polyhedron = TAG_BLOCK_GET_ELEMENT(&m_physics_model->polyhedra, polyhedron_index, s_physics_model_polyhedron);

	{
		array_template<real_point3d> points;
		real_matrix4x3 matrix;

		points.resize(convex_shape->points.count);
		matrix4x3_from_orientation(&matrix, &convex_shape->orientation);
		matrix4x3_transform_points(&matrix, points.count, convex_shape->points.get_elements(), points.get_elements());

		new(&polyhedron->polyhedron_shape) hkConvexVerticesShape((hkReal const *)points.get_elements(), sizeof(real_point3d), points.count);
		polyhedron->polyhedron_shape.setRadius(0.0f);
	}

	bool success = build_primitive(_physics_shape_type_polyhedron, (short)polyhedron_index, polyhedron, convex_shape->name, convex_shape->material_index, convex_shape->node_index, &polyhedron->polyhedron_shape) &&
		build_polyhedron_vertices(polyhedron) &&
		build_polyhedron_planes(polyhedron);

	return success;
}

bool c_physics_model_engineer::build_polyhedron_vertices(s_physics_model_polyhedron *polyhedron)
{
	bool success = true;
	hkConvexVerticesShape *polyhedron_shape = &polyhedron->polyhedron_shape;

	if (polyhedron_shape->m_rotatedVertices.useInternalStorage(polyhedron_shape->m_rotatedVertices.getSize()) && !polyhedron_shape->m_rotatedVertices.usesInternalStorage())
	{
		hkArray<hkConvexVerticesShape::FourVectors> rotated_vertices(polyhedron_shape->m_rotatedVertices.getInternalStorage(), polyhedron_shape->m_rotatedVertices.getSize());

		hkArray<hkConvexVerticesShape::FourVectors>::copy(rotated_vertices.begin(), polyhedron->polyhedron_shape.m_rotatedVertices.begin(), polyhedron_shape->m_rotatedVertices.getSize());

		rotated_vertices.swap(polyhedron_shape->m_rotatedVertices);
	}

	match_assert(THIS_FILE, 796, polyhedron_shape->m_rotatedVertices.useInternalStorage(polyhedron_shape->m_rotatedVertices.getSize())==polyhedron_shape->m_rotatedVertices.usesInternalStorage());

	if (!polyhedron_shape->m_rotatedVertices.usesInternalStorage())
	{
		long vertex_count = polyhedron->polyhedron_shape.m_rotatedVertices.getSize();
		long first_vertex_index = m_physics_model->polyhedron_vertices.count;

		if (!tag_block_resize(&m_physics_model->polyhedron_vertices, first_vertex_index + vertex_count))
		{
			error(_error_silent, "### ERROR couldn't add %d vertices for polyhedron '%s'", vertex_count, string_id_get_string_const(polyhedron->name));
			success = false;
		}
		else
		{
			hkArray<hkConvexVerticesShape::FourVectors> rotated_vertices(TAG_BLOCK_GET_ELEMENT(&m_physics_model->polyhedron_vertices, first_vertex_index, hkConvexVerticesShape::FourVectors), vertex_count);

			hkArray<hkConvexVerticesShape::FourVectors>::copy(rotated_vertices.begin(), polyhedron->polyhedron_shape.m_rotatedVertices.begin(), vertex_count);

			rotated_vertices.swap(polyhedron->polyhedron_shape.m_rotatedVertices);
		}
	}

	return success;
}

bool c_physics_model_engineer::build_polyhedron_planes(s_physics_model_polyhedron *polyhedron)
{
	bool success = true;
	long first_plane_index = m_physics_model->polyhedron_planes.count;
	long plane_count = polyhedron->polyhedron_shape.m_planeEquations.getSize();

	if (!tag_block_resize(&m_physics_model->polyhedron_planes, first_plane_index + plane_count))
	{
		error(_error_silent, "### ERROR couldn't add %d planes for polyhedron '%s'", plane_count, string_id_get_string_const(polyhedron->name));
		success = false;
	}
	else
	{
		hkArray<hkVector4> plane_equations(TAG_BLOCK_GET_ELEMENT(&m_physics_model->polyhedron_planes, first_plane_index, hkVector4), plane_count);

		hkArray<hkVector4>::copy(plane_equations.begin(), polyhedron->polyhedron_shape.m_planeEquations.begin(), plane_count);

		plane_equations.swap(polyhedron->polyhedron_shape.m_planeEquations);
	}

	return success;
}

bool c_physics_model_engineer::build_primitive(short shape_type, short shape_index, s_physics_model_primitive *primitive, char const *name, long parsed_material_index, long node_index, hkShape const *shape)
{
	bool success = true;
	s_parsed_material *parsed_material = m_parsed_materials.get_element(parsed_material_index);

	primitive->name = string_id_new(name);
	primitive->material_index = (short)parsed_material->material_index;

	if (!build_primitive_mass_distribution(primitive, shape) ||
		!update_or_add_rigid_body_blueprint(node_index, parsed_material->region_index, parsed_material->permutation_index, shape_type, shape_index))
	{
		success = false;
	}

	return success;
}

bool c_physics_model_engineer::build_primitive_mass_distribution(s_physics_model_primitive *primitive, hkShape const *shape)
{
	bool success = true;

	primitive->mass_distribution_index = (short)tag_block_add_element(&m_physics_model->mass_distributions);
	if (primitive->mass_distribution_index == NONE)
	{
		error(_error_silent, "### ERROR couldn't add mass distribution for primitive '%s'", string_id_get_string_const(primitive->name));
		success = false;
	}
	else
	{
		s_physics_model_mass_distribution *mass_distribution = TAG_BLOCK_GET_ELEMENT(&m_physics_model->mass_distributions, primitive->mass_distribution_index, s_physics_model_mass_distribution);
		hkMassProperties mass_properties;

		hkInertiaTensorComputer::computeShapeVolumeMassProperties(shape, 1.0f, mass_properties);
		primitive->volume = mass_properties.m_volume;
		mass_distribution->center_of_mass = mass_properties.m_centerOfMass;
		mass_distribution->inertia_tensor = mass_properties.m_inertiaTensor;
	}

	return success;
}

bool c_physics_model_engineer::update_or_add_rigid_body_blueprint(long node_index, long region_index, long permutation_index, short shape_type, short shape_index)
{
	s_rigid_body_blueprint *rigid_body_blueprint = NULL;
	long rigid_body_blueprint_index;

	for (rigid_body_blueprint_index = 0; rigid_body_blueprint_index < m_rigid_body_blueprints.count; rigid_body_blueprint_index++)
	{
		rigid_body_blueprint = m_rigid_body_blueprints.get_element(rigid_body_blueprint_index);

		if (rigid_body_blueprint->node_index == node_index &&
			rigid_body_blueprint->region_index == region_index &&
			rigid_body_blueprint->permutation_index == permutation_index)
		{
			break;
		}
	}

	if (rigid_body_blueprint_index >= m_rigid_body_blueprints.count)
	{
		rigid_body_blueprint = &m_rigid_body_blueprints.new_element();
		rigid_body_blueprint->node_index = node_index;
		rigid_body_blueprint->region_index = region_index;
		rigid_body_blueprint->permutation_index = permutation_index;
	}

	match_assert(THIS_FILE, 927, rigid_body_blueprint);

	rigid_body_blueprint->shapes.new_element() = shape_pointer_from_type_and_index(shape_type, shape_index);

	return true;
}

bool c_physics_model_engineer::build_rigid_bodies()
{
	bool success = true;

	progress_new("building rigid bodies");

	if (!tag_block_resize(&m_physics_model->rigid_bodies, m_rigid_body_blueprints.count))
	{
		error(_error_silent, "couldn't add %d rigid bodies", m_rigid_body_blueprints.count);
		success = false;
	}
	else
	{
		for (long rigid_body_index = 0; rigid_body_index < m_physics_model->rigid_bodies.count; rigid_body_index++)
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&m_physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
			s_rigid_body_blueprint const *rigid_body_blueprint = m_rigid_body_blueprints.get_element(rigid_body_index);

			progress_update(rigid_body_index, m_physics_model->rigid_bodies.count);

			rigid_body->node_index = (short)rigid_body_blueprint->node_index;
			rigid_body->region_index = (short)rigid_body_blueprint->region_index;
			rigid_body->permutation_index = (short)rigid_body_blueprint->permutation_index;
			rigid_body->shape = (hkShape *)build_rigid_body_shape(rigid_body_blueprint);
			rigid_body->motion_type = 3;

			if (rigid_body->shape)
			{
				s_physics_model_region *region = TAG_BLOCK_GET_ELEMENT(&m_physics_model->regions, rigid_body->region_index, s_physics_model_region);
				s_physics_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, rigid_body->permutation_index, s_physics_model_permutation);
				long index = tag_block_add_element(&permutation->rigid_body_indices);

				if (index != NONE)
				{
					*TAG_BLOCK_GET_ELEMENT(&permutation->rigid_body_indices, index, short) = (short)rigid_body_index;
				}
				else
				{
					error(_error_silent, "couldn't add rigid body (node #%d) to region '%s' permutation '%s'", rigid_body->node_index, rigid_body->region_index, rigid_body->permutation_index);
					success = false;
					break;
				}
			}
			else
			{
				success = false;
				break;
			}
		}
	}

	progress_done();

	return success;
}

hkShape const *c_physics_model_engineer::build_rigid_body_shape(s_rigid_body_blueprint const *rigid_body_blueprint)
{
	hkShape const *shape = NULL;

	match_assert(THIS_FILE, 1020, rigid_body_blueprint->shapes.count>0);

	if (rigid_body_blueprint->shapes.count == 1)
	{
		shape = rigid_body_blueprint->shapes.element(0);
	}
	else
	{
		long list_index = tag_block_add_element(&m_physics_model->lists);

		if (list_index == NONE)
		{
			error(_error_silent, "couldn't add list for rigid body");
		}
		else
		{
			hkListShape *list = TAG_BLOCK_GET_ELEMENT(&m_physics_model->lists, list_index, hkListShape);
			hkShape **list_shapes = NULL;

			if (list->m_childShapes.useInternalStorage(rigid_body_blueprint->shapes.count))
			{
				list_shapes = list->m_childShapes.getInternalStorage();
			}
			else
			{
				long first_child_shape_index = tag_block_resize(&m_physics_model->list_shapes, m_physics_model->list_shapes.count + rigid_body_blueprint->shapes.count);

				if (first_child_shape_index == NONE)
				{
					error(_error_silent, "couldn't add list shapes for rigid body");
				}
				else
				{
					list_shapes = TAG_BLOCK_GET_ELEMENT(&m_physics_model->list_shapes, first_child_shape_index, hkShape *);
				}
			}

			if (list_shapes)
			{
				new(list) hkListShape(list_shapes, rigid_body_blueprint->shapes.count);

				for (long child_shape_index = 0; child_shape_index < list->m_childShapes.getSize(); child_shape_index++)
				{
					list->m_childShapes[child_shape_index] = (hkShape *)rigid_body_blueprint->shapes.element(child_shape_index);
				}

				shape = shape_pointer_from_type_and_index(_physics_shape_type_list, (short)list_index);
			}
		}
	}

	return shape;
}

bool c_physics_model_engineer::preserve_old_physics_model()
{
	bool success = true;

	if (m_old_physics_model)
	{
		m_physics_model->flags = m_old_physics_model->flags;
		m_physics_model->mass = m_old_physics_model->mass;

		success = preserve_old_materials() &&
			preserve_old_primitives() &&
			preserve_old_rigid_bodies();
	}

	return success;
}

bool c_physics_model_engineer::preserve_old_materials()
{
	progress_new("preserving old materials");

	for (long old_material_index = 0; old_material_index < m_old_physics_model->materials.count; old_material_index++)
	{
		s_physics_model_material *old_material = TAG_BLOCK_GET_ELEMENT(&m_old_physics_model->materials, old_material_index, s_physics_model_material);
		long material_index;

		progress_update(old_material_index, m_old_physics_model->materials.count);

		for (material_index = 0; material_index < m_physics_model->materials.count; material_index++)
		{
			s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&m_physics_model->materials, material_index, s_physics_model_material);

			if (material->name == old_material->name)
			{
				match_assert(THIS_FILE, 1125, material->global_name==_string_id_empty_string);
				break;
			}
		}

		if (material_index >= m_physics_model->materials.count)
		{
			error(_error_silent, "### WARNING discarded unused old material '%s' ('%s')", string_id_get_string_const(old_material->name), string_id_get_string_const(old_material->global_name));
		}
	}

	progress_done();

	return true;
}

bool c_physics_model_engineer::preserve_old_primitives()
{
	unsigned long primitive_unmatched_flags[k_physics_primitive_shape_type_count][BIT_VECTOR_SIZE_IN_LONGS(k_maximum_shapes_per_physics_model)];

	progress_new("preserving old shapes");
	csmemset(primitive_unmatched_flags, NONE, sizeof(primitive_unmatched_flags));

	for (long old_type = 0; old_type < k_physics_primitive_shape_type_count; old_type++)
	{
		tag_block const *old_primitives = physics_model_get_primitives((s_physics_model_definition const *)m_old_physics_model, (short)old_type);

		progress_update(old_type, k_physics_primitive_shape_type_count);

		for (long old_primitive_index = 0; old_primitive_index < old_primitives->count; old_primitive_index++)
		{
			s_physics_model_primitive const *old_primitive = physics_model_get_primitive(old_primitives, (short)old_primitive_index);
			long shape_type;

			for (shape_type = 0; shape_type < k_physics_primitive_shape_type_count; shape_type++)
			{
				tag_block *primitives = physics_model_get_primitives(m_physics_model, (short)shape_type);
				long primitive_index;

				for (primitive_index = 0; primitive_index < primitives->count; primitive_index++)
				{
					if (BIT_VECTOR_TEST_FLAG(primitive_unmatched_flags[shape_type], primitive_index))
					{
						s_physics_model_primitive *primitive = physics_model_get_primitive(primitives, (short)primitive_index);

						if (primitive->name == old_primitive->name)
						{
							primitive->relative_mass_scale = old_primitive->relative_mass_scale;
							primitive->friction = old_primitive->friction;
							primitive->restitution = old_primitive->restitution;
							BIT_VECTOR_SET_FLAG(primitive_unmatched_flags[shape_type], primitive_index, false);
							break;
						}
					}
				}

				if (primitive_index < primitives->count)
				{
					break;
				}
			}

			if (shape_type >= k_physics_primitive_shape_type_count)
			{
				error(_error_silent, "### WARNING discarded unused old '%s' primitive '%s'", physics_shape_type_string((short)old_type), string_id_get_string_const(old_primitive->name));
			}
		}
	}

	progress_done();

	return true;
}

bool c_physics_model_engineer::preserve_old_rigid_bodies()
{
	unsigned long unused_rigid_bodies[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_shapes_per_physics_model)];

	progress_new("preserving old rigid bodies");
	csmemset(unused_rigid_bodies, NONE, sizeof(unused_rigid_bodies));

	for (long old_rigid_body_index = 0; old_rigid_body_index < m_old_physics_model->rigid_bodies.count; old_rigid_body_index++)
	{
		s_physics_model_rigid_body *old_rigid_body = TAG_BLOCK_GET_ELEMENT(&m_old_physics_model->rigid_bodies, old_rigid_body_index, s_physics_model_rigid_body);
		string_id old_node_name = old_rigid_body->node_index != NONE ? TAG_BLOCK_GET_ELEMENT(&m_old_physics_model->nodes, old_rigid_body->node_index, s_physics_model_node)->name : (string_id)NONE;
		s_physics_model_region *old_region = TAG_BLOCK_GET_ELEMENT(&m_old_physics_model->regions, old_rigid_body->region_index, s_physics_model_region);
		s_physics_model_permutation *old_permutation = TAG_BLOCK_GET_ELEMENT(&old_region->permutations, old_rigid_body->permutation_index, s_physics_model_permutation);
		long rigid_body_index;

		progress_update(old_rigid_body_index, m_old_physics_model->rigid_bodies.count);

		for (rigid_body_index = 0; rigid_body_index < m_physics_model->rigid_bodies.count; rigid_body_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(unused_rigid_bodies, rigid_body_index))
			{
				s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&m_physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
				string_id node_name = rigid_body->node_index != NONE ? TAG_BLOCK_GET_ELEMENT(&m_physics_model->nodes, rigid_body->node_index, s_physics_model_node)->name : (string_id)NONE;
				s_physics_model_region *region = TAG_BLOCK_GET_ELEMENT(&m_physics_model->regions, rigid_body->region_index, s_physics_model_region);
				s_physics_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, rigid_body->permutation_index, s_physics_model_permutation);

				if (node_name == old_node_name && region->name == old_region->name && permutation->name == old_permutation->name)
				{
					rigid_body->flags = old_rigid_body->flags;
					rigid_body->motion_type = old_rigid_body->motion_type;
					rigid_body->linear_damping = old_rigid_body->linear_damping;
					rigid_body->angular_damping = old_rigid_body->angular_damping;
					BIT_VECTOR_SET_FLAG(unused_rigid_bodies, rigid_body_index, false);
					break;
				}
			}
		}

		if (rigid_body_index >= m_physics_model->rigid_bodies.count)
		{
			error(_error_silent, "### WARNING discarded unused old rigid body ('%s' '%s' '%s')",
				old_node_name != NONE ? string_id_get_string_const(old_node_name) : "NONE",
				string_id_get_string_const(old_region->name),
				string_id_get_string_const(old_permutation->name));
		}
	}

	progress_done();

	return true;
}
