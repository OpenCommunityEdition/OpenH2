/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_memory_interface.h"
#include "physics/havok_referenced_object.h"
#include "physics/havok_tag_shapes.h"
#include "physics/physics_model_shapes.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "cseries/sort.h"
#include "errors/error_report.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "models/model_definitions.h"
#include "physics/havok.h"
#include "physics/havok_memory.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"
#include "tool/animations/intermediate_animation.h"
#include "tool/bulk_import/bulk_import_framework.h"
#include "tool/geometry/import_physics_model.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/tool.h"
#include "architect/h2alang/h2alang.h"

#include <hkcollide2/shape/convexvertices/hkConvexVerticesShapeCinfo.h>
#include <hkcollide2/shape/mopp/hkMoppFitToleranceRequirements.h>
#include <hkcollide2/shape/mopp/hkMoppUtility.h>
#include <hkgeometryutil2/hkGeometryUtil.h>
#include <hkutilities2/inertia/hkInertiaTensorComputer.h>

#include <ctype.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\import_physics_model.cpp"

enum
{
	k_maximum_intermediate_material_name_length = 256
};

/* ---------- structures */

/* What a material of the source file says: its shader is the material, its name the region and permutation. */
struct s_parsed_material
{
	wchar_t material_name[256];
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
	real_matrix4x3 node_matrix;
	array_template<hkShape const *> shapes;
};

struct s_multi_sphere_blueprint
{
	array_template<hkVector4> m_points;
	short material_index;
	short node_index;
	wchar_t name[256];
};

class c_physics_model_engineer
{
public:
	c_physics_model_engineer(long physics_model_index, long old_physics_model_index, bool verbose);

	bool build(s_file_reference *directory);

	static bool import_jms(s_file_reference *file, void *user_data);
	static bool import_jma(s_file_reference *file, void *user_data);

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
	bool add_hinge_constraints();
	bool add_ragdoll_constraints();
	bool add_point_to_point_constraints();
	bool add_prismatic_constraints();

	bool build_polyhedron_vertices(s_physics_model_polyhedron *polyhedron);
	bool build_polyhedron_planes(s_physics_model_polyhedron *polyhedron);
	bool build_list_child_shapes(hkListShape *list_shape);
	bool build_primitive(short shape_type, short shape_index, s_physics_model_primitive *primitive, wchar_t const *name, long parsed_material_index, long node_index, hkShape const *shape);
	bool build_primitive_mass_distribution(s_physics_model_primitive *primitive, hkShape const *shape);
	bool update_or_add_rigid_body_blueprint(long node_index, long region_index, long permutation_index, short shape_type, short shape_index);
	bool build_rigid_bodies();
	hkShape const *build_rigid_body_shape(s_rigid_body_blueprint const *rigid_body_blueprint, real_point3d *bounding_sphere_offset, real *bounding_sphere_radius, long *motion_type);
	bool build_node_constraint_edges();

	bool name_is_null(wchar_t const *name, long material_index);

	bool preserve_old_physics_model();
	bool preserve_old_phantom_types();
	bool preserve_old_materials();
	bool preserve_old_primitives();
	bool preserve_old_rigid_bodies();
	bool preserve_old_nodes();
	long find_rigid_body_from_old_rigid_body(long old_rigid_body_index);
	long find_rigid_body_from_node(long node_index);

	long find_or_add_material(wchar_t const *name);
	long find_or_add_region(char const *name);
	long find_or_add_permutation(long region_index, char const *name);

	long m_physics_model_index;
	s_physics_model_definition *m_physics_model;
	s_physics_model_definition *m_old_physics_model;
	bool m_verbose;
	array_template<s_rigid_body_blueprint> m_rigid_body_blueprints;
	array_template<s_multi_sphere_blueprint> m_multi_sphere_blueprints;
	error_report_state m_report_state;
	intermediate_geometry *m_geometry;
	array_template<s_parsed_material> m_parsed_materials;
};

/* ---------- prototypes */

static bool region_name_greater_than(void const *a, void const *b, void const *user_data);
static bool bulk_import_physics_model(wchar_t const *directory, wchar_t const *name, wchar_t const *message);
bool parse_region_and_permutation(wchar_t const *material, char *region_name, unsigned long region_name_size, char *permutation_name, unsigned long permutation_name_size);
long get_motion_type_for_shape(hkShape const *shape);
static void mark_connected_nodes(s_physics_model_definition *physics_model, long *connected_nodes_bit_vector, long node_index);

/* physics_model_definitions.cpp */
hkShape *physics_model_fixup_shape_pointer(s_physics_model_definition const *physics_model, hkShape const *shape);
hkShape *physics_model_get_shape_from_type_and_index(s_physics_model_definition const *physics_model, short shape_type, short shape_index);
hkShape const *shape_pointer_from_type_and_index(short shape_type, short shape_index);
short shape_type_from_pointer(hkShape const *shape);
short shape_index_from_pointer(hkShape const *shape);

/* ---------- globals */

hkShape const *invalid_shape = (hkShape const *)NONE;

import_definition physics_model_import_definitions[] =
{
	{ "jms", c_physics_model_engineer::import_jms, NULL, NULL },
	{ "jmh", c_physics_model_engineer::import_jma, NULL, NULL }
};

/* ---------- code */

void import_physics_model(wchar_t **arguments)
{
	s_file_reference jms_directory;
	wchar_t physics_model_path[256];
	wchar_t physics_model_name[256];
	bool verbose = false;

	tool_progress_set_persistent(verbose);

	bool allocator_was_initialized = havok_memory_allocator_is_initialized();
	bool update_memory_was_initialized = is_havok_update_memory_initialized();
	e_memory_allocator_type active_allocator = allocator_was_initialized ? havok_get_active_memory_allocator() : _memory_allocator_type_none;

	if (update_memory_was_initialized)
	{
		havok_memory_update_dispose();
	}
	allocator_was_initialized ? havok_set_active_memory_allocator(_memory_allocator_type_system) : havok_memory_temporary_initialize_system_allocator();
	havok_prepare_fpu_for_update();

	if (!tool_build_paths(arguments[0], "physics", &jms_directory, physics_model_path, physics_model_name))
	{
		error(_error_silent, c_string_resource(5015).c_str(), arguments[0]); // "### ERROR unable to find 'physics' data directory for '%s'"
	}
	else
	{
		char physics_model_name_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, physics_model_name, -1, physics_model_name_char, sizeof(physics_model_name_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 165, false);
		}

		long old_tag_index = tag_load(PHYSICS_MODEL_DEFINITION_TAG, physics_model_name_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

		if (old_tag_index != NONE && (!tool_can_save_tag(old_tag_index, true) || !tag_rename(old_tag_index, "do not save this")))
		{
			error(_error_silent, c_string_resource(3372).c_str(), c_string_converter(physics_model_name).get_wide());
		}
		else
		{
			long tag_index = tag_new(PHYSICS_MODEL_DEFINITION_TAG, physics_model_name_char);

			if (tag_index == NONE)
			{
				error(_error_silent, c_string_resource(3373).c_str(), c_string_converter(physics_model_name).get_wide());
			}
			else
			{
				c_physics_model_engineer engineer(tag_index, old_tag_index, verbose);

				if (engineer.build(&jms_directory))
				{
					tag_save(tag_index);
					wprintf(c_string_resource(3374).c_str(), old_tag_index == NONE ? c_string_resource(3368) : c_string_resource(3369), c_string_converter(physics_model_name).get_wide()); // "--- %s physics model '%s'.\n", "created", "updated"
				}

				tag_unload(tag_index);
			}

			if (old_tag_index != NONE)
			{
				tag_unload(old_tag_index);
			}
		}
	}

	havok_restore_fpu_from_update();
	allocator_was_initialized ? havok_set_active_memory_allocator(active_allocator) : havok_memory_temporary_dispose_system_allocator();
	if (update_memory_was_initialized)
	{
		havok_memory_update_initialize();
	}
}

c_physics_model_engineer::c_physics_model_engineer(long physics_model_index, long old_physics_model_index, bool verbose) :
	m_physics_model_index(physics_model_index),
	m_physics_model((s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, physics_model_index)),
	m_old_physics_model(old_physics_model_index != NONE ? (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, old_physics_model_index) : NULL),
	m_verbose(verbose),
	m_report_state(verbose),
	m_geometry(NULL)
{
}

bool c_physics_model_engineer::build(s_file_reference *directory)
{
	bool success = true;

	success = success && tag_import_check_previous_version(&m_physics_model->import_info);
	success = success && tool_import_files_needed(&m_physics_model->import_info, physics_model_import_definitions, NUMBEROF(physics_model_import_definitions), directory);
	success = success && tag_import_begin(&m_physics_model->import_info);
	success = success && use_import_definitions(physics_model_import_definitions, NUMBEROF(physics_model_import_definitions), directory, this, false);

	if (success)
	{
		physics_model_fixup(m_physics_model_index, false);
	}

	success = success && build_rigid_bodies();
	success = success && build_node_constraint_edges();
	success = success && preserve_old_physics_model();
	success = success && m_report_state.write_to_tag(false, &m_physics_model->errors);
	tag_import_end(&m_physics_model->import_info);

	return success;
}

bool c_physics_model_engineer::import_jms(s_file_reference *file, void *user_data)
{
	bool success = true;
	c_physics_model_engineer *engineer = (c_physics_model_engineer *)user_data;
	intermediate_geometry geometry(&engineer->m_report_state, 0);

	success = success && geometry.parse_jms(file);
	success = success && tag_import_add_file(&engineer->m_physics_model->import_info, file);
	success = success && engineer->import_geometry(&geometry);

	return success;
}

bool c_physics_model_engineer::import_jma(s_file_reference *file, void *user_data)
{
	c_physics_model_engineer *engineer = (c_physics_model_engineer *)user_data;
	intermediate_animation *animation = intermediate_animation_new_from_jma(file);
	bool success = true;

	if (animation)
	{
		if (global_version_number >= 16394 && animation->actors.size() == 1)
		{
			intermediate_animation_actor *actor = animation->actors.get_element(0);

			if (actor->frames.size() > 1 && actor->nodes.size() == engineer->m_physics_model->nodes.count)
			{
				for (long node_index = 0; node_index < engineer->m_physics_model->nodes.count; node_index++)
				{
					intermediate_animation_actor_node *node = actor->nodes.get_element(node_index);
					long curve_index = tag_block_add_element(&engineer->m_physics_model->point_to_path_curves);
					s_physics_model_point_to_path_curve *curve = TAG_BLOCK_GET_ELEMENT(&engineer->m_physics_model->point_to_path_curves, curve_index, s_physics_model_point_to_path_curve);
					char name[1024];

					csnzprintf(name, sizeof(name), "%s", node->name);
					string_id_convert_string(name);
					curve->name = string_id_new(name);
					curve->node_index = (short)node_index;

					real curve_length = 0.0f;

					for (long frame_index = 0; frame_index < actor->frames.size(); frame_index++)
					{
						intermediate_animation_frame *frame = actor->frames.get_element(frame_index);
						intermediate_animation_frame_node const *frame_node = frame->nodes.get_element(node_index);
						long point_index = tag_block_add_element(&curve->points);
						s_physics_model_point_to_path_curve_point *point = TAG_BLOCK_GET_ELEMENT(&curve->points, point_index, s_physics_model_point_to_path_curve_point);
						real_matrix4x3 matrix;

						matrix4x3_from_orientation(&matrix, &frame_node->orientation);
						point->position = matrix.position;

						if (frame_index > 0)
						{
							s_physics_model_point_to_path_curve_point *previous_point = TAG_BLOCK_GET_ELEMENT(&curve->points, point_index - 1, s_physics_model_point_to_path_curve_point);

							curve_length += distance3d(&previous_point->position, &point->position);
						}
					}

					real distance = 0.0f;

					for (long point_index = 0; point_index < curve->points.count; point_index++)
					{
						s_physics_model_point_to_path_curve_point *point = TAG_BLOCK_GET_ELEMENT(&curve->points, point_index, s_physics_model_point_to_path_curve_point);
						real t_value = 0.0f;

						if (point_index == curve->points.count - 1)
						{
							t_value = 1.0f;
						}
						else if (point_index > 1)
						{
							s_physics_model_point_to_path_curve_point *previous_point = TAG_BLOCK_GET_ELEMENT(&curve->points, point_index - 1, s_physics_model_point_to_path_curve_point);

							distance += distance3d(&previous_point->position, &point->position);
							if (curve_length > 0.001f)
							{
								t_value = distance / curve_length;
							}
							else
							{
								t_value = (real)point_index / (curve->points.count - 1);
							}
						}

						point->t_value = t_value;
					}

					if (curve_length < 0.001f)
					{
						tag_block_delete_element(&engineer->m_physics_model->point_to_path_curves, curve_index);
					}
				}
			}
		}

		intermediate_animation_delete(animation);
	}

	return success;
}

bool c_physics_model_engineer::import_geometry(intermediate_geometry *geometry)
{
	bool success = true;

	match_assert(THIS_FILE, 369, m_geometry==NULL);
	match_assert(THIS_FILE, 370, geometry);

	m_geometry = geometry;
	success = success && add_or_verify_nodes();
	success = success && add_materials_regions_and_permutations();
	success = success && add_spheres();
	success = success && add_pills();
	success = success && add_boxes();
	success = success && add_triangles_and_polyhedra();
	success = success && add_hinge_constraints();
	success = success && add_ragdoll_constraints();
	success = success && add_point_to_point_constraints();
	success = success && add_prismatic_constraints();
	m_geometry = NULL;

	return success;
}

bool c_physics_model_engineer::add_or_verify_nodes()
{
	bool success = true;

	if (m_physics_model->nodes.count == 0)
	{
		progress_new(c_string_resource(4814).c_str()); // "adding nodes"

		if (!tag_block_resize(&m_physics_model->nodes, m_geometry->nodes.count))
		{
			error(_error_silent, c_string_resource(3375).c_str(), m_geometry->nodes.count); // "### ERROR could't add %d nodes"
			success = false;
		}
		else
		{
			for (long node_index = 0; node_index < m_physics_model->nodes.count; node_index++)
			{
				s_physics_model_node *node = TAG_BLOCK_GET_ELEMENT(&m_physics_model->nodes, node_index, s_physics_model_node);
				intermediate_node const *source_node = m_geometry->nodes.get_element(node_index);

				progress_update(node_index, m_physics_model->nodes.count);

				char name_char[260];

				if (!WideCharToMultiByte(CP_UTF8, 0, source_node->name, -1, name_char, sizeof(name_char), NULL, NULL))
				{
					match_assert(THIS_FILE, 415, false);
				}

				node->name = string_id_new(name_char);
				node->parent_node_index = (short)source_node->parent_node_index;
				node->next_sibling_node_index = (short)source_node->next_sibling_node_index;
				node->first_child_node_index = (short)source_node->first_child_node_index;
			}
		}

		progress_done();
	}
	else
	{
		progress_new(c_string_resource(4815).c_str()); // "updating nodes"

		if (m_physics_model->nodes.count != m_geometry->nodes.count)
		{
			error(_error_silent, c_string_resource(3376).c_str(), m_physics_model->nodes.count, m_geometry->nodes.count); // "### ERROR node counts didn't match (%d!=%d)"
			success = false;
		}
		else
		{
			for (long node_index = 0; node_index < m_physics_model->nodes.count; node_index++)
			{
				s_physics_model_node *node = TAG_BLOCK_GET_ELEMENT(&m_physics_model->nodes, node_index, s_physics_model_node);
				intermediate_node const *source_node = m_geometry->nodes.get_element(node_index);

				progress_update(node_index, m_physics_model->nodes.count);

				char name_char[260];

				if (!WideCharToMultiByte(CP_UTF8, 0, source_node->name, -1, name_char, sizeof(name_char), NULL, NULL))
				{
					match_assert(THIS_FILE, 447, false);
				}

				if (strcmp(string_id_get_string_const(node->name), name_char) ||
					node->parent_node_index != source_node->parent_node_index ||
					node->next_sibling_node_index != source_node->next_sibling_node_index ||
					node->first_child_node_index != source_node->first_child_node_index)
				{
					error(_error_silent, c_string_resource(3377).c_str(),
						node_index,
						c_string_converter(string_id_get_string_const(node->name)).get_wide(),
						node->parent_node_index,
						node->next_sibling_node_index,
						node->first_child_node_index,
						c_string_converter(source_node->name).get_wide(),
						source_node->parent_node_index,
						source_node->next_sibling_node_index,
						source_node->first_child_node_index); // "### ERROR nodes #%d don't match ({'%s', #%d, #%d, #%d}!={'%s', #%d, #%d, #%d})"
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

	progress_new(c_string_resource(4816).c_str()); // "parsing materials"

	m_parsed_materials.resize(m_geometry->materials.count);
	for (long material_index = 0; material_index < m_parsed_materials.count; material_index++)
	{
		s_parsed_material *parsed_material = m_parsed_materials.get_element(material_index);
		intermediate_material const *material = m_geometry->materials.get_element(material_index);

		progress_update(material_index, m_parsed_materials.count);

		csstrnzcpy(parsed_material->material_name, material->shader_name, NUMBEROF(parsed_material->material_name));
		parse_region_and_permutation(material->name, parsed_material->region_name, sizeof(parsed_material->region_name), parsed_material->permutation_name, sizeof(parsed_material->permutation_name));

		parsed_material->material_index = find_or_add_material(parsed_material->material_name);
		parsed_material->region_index = find_or_add_region(parsed_material->region_name);
		parsed_material->permutation_index = find_or_add_permutation(parsed_material->region_index, parsed_material->permutation_name);

		if (parsed_material->material_index == NONE || parsed_material->region_index == NONE || parsed_material->permutation_index == NONE)
		{
			success = false;
			break;
		}
	}

	qsort_elements(tag_block_get_address(&m_physics_model->regions), m_physics_model->regions.count, sizeof(s_physics_model_region), region_name_greater_than, NULL);

	for (long material_index = 0; material_index < m_parsed_materials.count; material_index++)
	{
		s_parsed_material *parsed_material = m_parsed_materials.get_element(material_index);

		parsed_material->region_index = find_or_add_region(parsed_material->region_name);
	}

	progress_done();

	return success;
}

static bool region_name_greater_than(void const *a, void const *b, void const *user_data)
{
	s_physics_model_region const *region_a = (s_physics_model_region const *)a;
	s_physics_model_region const *region_b = (s_physics_model_region const *)b;

	return strcmp(string_id_get_string_const(region_a->name), string_id_get_string_const(region_b->name)) > 0;
}

/* the names of the regions and permutations are not wide */
bool parse_region_and_permutation(wchar_t const *material, char *region_name, unsigned long region_name_size, char *permutation_name, unsigned long permutation_name_size)
{
	wchar_t const *source = material;
	char regionbuf[k_maximum_intermediate_material_name_length];
	char permutationbuf[k_maximum_intermediate_material_name_length];
	char *region = regionbuf;
	char *permutation = permutationbuf;

	match_assert(THIS_FILE, 550, wcslen(material)<=k_maximum_intermediate_material_name_length);

	while (isspace(*source))
	{
		source++;
	}

	if (tolower(source[0]) == 'l' && isdigit(source[1]))
	{
		while (*source && !isspace(*source))
		{
			source++;
		}

		while (isspace(*source))
		{
			source++;
		}
	}

	while (*source && !isspace(*source))
	{
		*permutation++ = (char)*source++;
	}
	*permutation++ = 0;

	while (isspace(*source))
	{
		source++;
	}

	while (*source && !isspace(*source))
	{
		*region++ = (char)*source++;
	}
	*region++ = 0;

	regionbuf[region_name_size - 1] = 0;
	permutationbuf[permutation_name_size - 1] = 0;

	csstrnzcpy(region_name, regionbuf[0] == 0 ? "default" : regionbuf, region_name_size);
	region_name[region_name_size - 1] = 0;
	csstrnzcpy(permutation_name, permutationbuf[0] == 0 ? "default" : permutationbuf, permutation_name_size);
	permutation_name[permutation_name_size - 1] = 0;

	return true;
}

long c_physics_model_engineer::find_or_add_material(wchar_t const *name)
{
	long material_index;

	for (material_index = 0; material_index < m_physics_model->materials.count; material_index++)
	{
		s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&m_physics_model->materials, material_index, s_physics_model_material);

		char name_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, name_char, sizeof(name_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 600, false);
		}

		if (!strcmp(name_char, string_id_get_string_const(material->local_name)))
		{
			break;
		}
	}

	if (material_index >= m_physics_model->materials.count)
	{
		material_index = tag_block_add_element(&m_physics_model->materials);
		if (material_index == NONE)
		{
			error(_error_silent, c_string_resource(3378).c_str(), c_string_converter(name).get_wide(), m_physics_model->materials.count); // "### ERROR couldn't add material '%s' (%d materials)"
		}
		else
		{
			s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&m_physics_model->materials, material_index, s_physics_model_material);

			char name_char[260];

			if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, name_char, sizeof(name_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 624, false);
			}

			material->local_name = string_id_new(name_char);
			match_assert(THIS_FILE, 627, material->global_name==_string_id_empty_string);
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
			error(_error_silent, c_string_resource(3379).c_str(), c_string_converter(name).get_wide(), m_physics_model->regions.count); // "### ERROR couldn't add region '%s' (%d regions)"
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
				error(_error_silent, c_string_resource(3380).c_str(), c_string_converter(name).get_wide(), c_string_converter(string_id_get_string_const(region->name)).get_wide(), region->permutations.count); // "### ERROR couldn't add permutation '%s' to region '%s' (%d permutations)"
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

	progress_new(c_string_resource(4817).c_str()); // "adding spheres"

	long unused = 0; // so in the original
	char const *error_string = NULL;

	for (long sphere_index = 0; !error_string && sphere_index < m_geometry->spheres.count; sphere_index++)
	{
		intermediate_sphere const *source_sphere = m_geometry->spheres.get_element(sphere_index);

		progress_update(sphere_index, m_geometry->spheres.count);

		if (source_sphere->radius > 0.0f)
		{
			long selected_multi_sphere_blueprint_index = NONE;

			if (selected_multi_sphere_blueprint_index == NONE)
			{
				selected_multi_sphere_blueprint_index = m_multi_sphere_blueprints.new_element_index();

				s_multi_sphere_blueprint *new_blueprint = m_multi_sphere_blueprints.get_element(selected_multi_sphere_blueprint_index);

				new_blueprint->material_index = (short)source_sphere->material_index;
				new_blueprint->node_index = (short)source_sphere->node_index;
				csstrnzcpy(new_blueprint->name, source_sphere->name, NUMBEROF(new_blueprint->name));
			}

			match_assert(THIS_FILE, 755, selected_multi_sphere_blueprint_index != NONE);

			{
				s_multi_sphere_blueprint *multi_sphere_blueprint = m_multi_sphere_blueprints.get_element(selected_multi_sphere_blueprint_index);
				hkVector4 &point = multi_sphere_blueprint->m_points.new_element();
				real_matrix4x3 matrix;

				matrix4x3_from_orientation(&matrix, &source_sphere->orientation);
				hkVector4_from_real_point3d(&point, &matrix.position);
				point(3) = source_sphere->radius;
			}
		}
		else
		{
			error_string = "can not import spheres with radius less than or equal to 0";
			success = false;
		}
	}

	if (success)
	{
		long new_sphere_index = 0;
		long new_multi_sphere_index = 0;

		for (long blueprint_index = 0; blueprint_index < m_multi_sphere_blueprints.count; blueprint_index++)
		{
			s_multi_sphere_blueprint *multi_sphere_blueprint = m_multi_sphere_blueprints.get_element(blueprint_index);

			match_vassert(THIS_FILE, 784, multi_sphere_blueprint->m_points.count == 1, "we don't yet support multispheres, why did this happen?");

			if (multi_sphere_blueprint->m_points.count == 1)
			{
				if (!tag_block_resize(&m_physics_model->spheres, m_physics_model->spheres.count + 1))
				{
					error(_error_silent, c_string_resource(3381).c_str()); // "### ERROR couldn't add sphere"
					success = false;
					break;
				}
				else
				{
					s_physics_model_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&m_physics_model->spheres, m_physics_model->spheres.count - 1, s_physics_model_sphere);
					real_matrix4x3 matrix = *global_identity4x3;
					hkVector4 *point = &multi_sphere_blueprint->m_points.element(0);

					real_point3d_from_hkVector4(&matrix.position, point);
					new(&sphere->sphere_shape) hkSphereShape((*point)(3));
					new(&sphere->transform_shape) hkTransformShape(&sphere->sphere_shape);
					sphere->sphere_shape.removeReference();
					hkTransform_from_matrix4x3(&sphere->transform_shape.getTransform(), &matrix);

					if (name_is_null(multi_sphere_blueprint->name, multi_sphere_blueprint->material_index))
					{
						tag_block_resize(&m_physics_model->spheres, m_physics_model->spheres.count - 1);
					}
					else
					{
						if (!build_primitive(_physics_shape_type_sphere, (short)new_sphere_index++, sphere, multi_sphere_blueprint->name, multi_sphere_blueprint->material_index, multi_sphere_blueprint->node_index, &sphere->transform_shape))
						{
							success = false;
							break;
						}
					}
				}
			}
			else
			{
				match_assert(THIS_FILE, 824, multi_sphere_blueprint->m_points.count > 1);

				if (!tag_block_resize(&m_physics_model->multi_spheres, m_physics_model->multi_spheres.count + 1))
				{
					error(_error_silent, c_string_resource(3382).c_str()); // "### ERROR couldn't add multisphere"
					success = false;
					break;
				}
				else
				{
					s_physics_model_multi_sphere *multi_sphere = TAG_BLOCK_GET_ELEMENT(&m_physics_model->multi_spheres, m_physics_model->multi_spheres.count - 1, s_physics_model_multi_sphere);

					hkVector4 const *points = multi_sphere_blueprint->m_points.elements;
					long point_count = multi_sphere_blueprint->m_points.count;

					new(&multi_sphere->multi_sphere_shape) c_multi_sphere_shape(points, point_count);

					if (name_is_null(multi_sphere_blueprint->name, multi_sphere_blueprint->material_index))
					{
						tag_block_resize(&m_physics_model->multi_spheres, m_physics_model->multi_spheres.count - 1);
					}
					else
					{
						if (!build_primitive(_physics_shape_type_multi_sphere, (short)new_multi_sphere_index++, multi_sphere, multi_sphere_blueprint->name, multi_sphere_blueprint->material_index, multi_sphere_blueprint->node_index, &multi_sphere->multi_sphere_shape))
						{
							success = false;
							break;
						}
					}
				}
			}
		}
	}

	progress_done();

	return success;
}

bool c_physics_model_engineer::add_pills()
{
	bool success = true;

	progress_new(c_string_resource(4818).c_str()); // "adding pills"

	for (long pill_index = 0; pill_index < m_geometry->capsules.count; pill_index++)
	{
		if (!tag_block_resize(&m_physics_model->pills, m_physics_model->pills.count + 1))
		{
			error(_error_silent, c_string_resource(3383).c_str(), m_geometry->capsules.count, m_physics_model->pills.count); // "### ERROR couldn't add %d pills (%d)"
			success = false;
			break;
		}
		else
		{
			s_physics_model_pill *pill = TAG_BLOCK_GET_ELEMENT(&m_physics_model->pills, m_physics_model->pills.count - 1, s_physics_model_pill);
			intermediate_capsule const *source_pill = m_geometry->capsules.get_element(pill_index);
			real_matrix4x3 matrix;
			real_point3d bottom_point;
			real_point3d top_point;

			progress_update(pill_index, m_geometry->capsules.count);

			hkVector4 bottom;
			hkVector4 top;

			matrix4x3_from_orientation(&matrix, &source_pill->orientation);
			point_from_line3d(&matrix.position, &matrix.up, (source_pill->radius), &bottom_point);
			hkVector4_from_real_point3d(&bottom, &bottom_point);
			point_from_line3d(&bottom_point, &matrix.up, (source_pill->height), &top_point);
			hkVector4_from_real_point3d(&top, &top_point);
			new(&pill->pill_shape) hkCapsuleShape(bottom, top, source_pill->radius);

			if (name_is_null(source_pill->name, source_pill->material_index))
			{
				tag_block_resize(&m_physics_model->pills, m_physics_model->pills.count - 1);
			}
			else
			{
				if (!build_primitive(_physics_shape_type_pill, (short)pill_index, pill, source_pill->name, source_pill->material_index, source_pill->node_index, &pill->pill_shape))
				{
					success = false;
					break;
				}
			}
		}
	}

	progress_done();

	return success;
}

bool c_physics_model_engineer::add_boxes()
{
	bool success = true;

	progress_new(c_string_resource(4819).c_str()); // "adding boxes"

	for (long box_index = 0; box_index < m_geometry->boxes.count; box_index++)
	{
		if (!tag_block_resize(&m_physics_model->boxes, m_physics_model->boxes.count + 1))
		{
			error(_error_silent, c_string_resource(3384).c_str(), m_geometry->boxes.count, m_physics_model->boxes.count); // "### ERROR couldn't add %d boxes (%d)"
			success = false;
			break;
		}
		else
		{
			s_physics_model_box *box = TAG_BLOCK_GET_ELEMENT(&m_physics_model->boxes, m_physics_model->boxes.count - 1, s_physics_model_box);
			intermediate_box const *source_box = m_geometry->boxes.get_element(box_index);

			progress_update(box_index, m_geometry->boxes.count);

			new(&box->box_shape) hkBoxShape(hkVector4(source_box->width * 0.5f, source_box->length * 0.5f, source_box->height * 0.5f));
			new(&box->transform_shape) hkTransformShape(&box->box_shape);
			box->box_shape.setRadius(0.0f);
			box->box_shape.removeReference();

			real_matrix4x3 matrix;

			matrix4x3_from_orientation(&matrix, &source_box->orientation);
			hkTransform_from_matrix4x3(&box->transform_shape.getTransform(), &matrix);

			if (name_is_null(source_box->name, source_box->material_index))
			{
				tag_block_resize(&m_physics_model->boxes, m_physics_model->boxes.count - 1);
			}
			else
			{
				if (!build_primitive(_physics_shape_type_box, (short)box_index, box, source_box->name, source_box->material_index, source_box->node_index, &box->transform_shape))
				{
					success = false;
					break;
				}
			}
		}
	}

	progress_done();

	return success;
}

bool c_physics_model_engineer::add_triangles_and_polyhedra()
{
	bool success = true;

	progress_new(c_string_resource(4820).c_str()); // "adding triangles and polyhedra"

	for (long convex_shape_index = 0; convex_shape_index < m_geometry->convex_shapes.count; convex_shape_index++)
	{
		intermediate_convex_shape const *convex_shape = m_geometry->convex_shapes.get_element(convex_shape_index);

		progress_update(convex_shape_index, m_geometry->convex_shapes.count);

		if (convex_shape->points.count < 3)
		{
			error(_error_silent, c_string_resource(3385).c_str(), c_string_converter(convex_shape->name).get_wide(), convex_shape->points.count); // "### ERROR couldn't add triangle or polyhedron '%s' (only %d points)"
			success = false;
			break;
		}
		else if (name_is_null(convex_shape->name, convex_shape->material_index))
		{
		}
		else if (convex_shape->points.count == 3)
		{
			if (!add_triangle(convex_shape))
			{
				success = false;
				break;
			}
		}
		else
		{
			if (!add_polyhedron(convex_shape))
			{
				success = false;
				break;
			}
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
		error(_error_silent, c_string_resource(3386).c_str(), c_string_converter(convex_shape->name).get_wide()); // "couldn't add triangle '%s'"
		success = false;
	}
	else
	{
		s_physics_model_triangle *triangle = TAG_BLOCK_GET_ELEMENT(&m_physics_model->triangles, triangle_index, s_physics_model_triangle);

		{
			real_matrix4x3 matrix;
			real_point3d p;
			hkVector4 point0;
			hkVector4 point1;
			hkVector4 point2;

			matrix4x3_from_orientation(&matrix, &convex_shape->orientation);
			hkVector4_from_real_point3d(&point0, matrix4x3_transform_point(&matrix, convex_shape->points.get_element(0), &p));
			hkVector4_from_real_point3d(&point1, matrix4x3_transform_point(&matrix, convex_shape->points.get_element(1), &p));
			hkVector4_from_real_point3d(&point2, matrix4x3_transform_point(&matrix, convex_shape->points.get_element(2), &p));

			new(&triangle->triangle_shape) hkTriangleShape(point0, point1, point2);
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
	bool success = true;
	long polyhedron_index = tag_block_add_element(&m_physics_model->polyhedra);

	if (polyhedron_index == NONE)
	{
		error(_error_silent, c_string_resource(3387).c_str(), c_string_converter(convex_shape->name).get_wide()); // "couldn't add polyhedron '%s'"
		success = false;
	}
	else
	{
		s_physics_model_polyhedron *polyhedron = TAG_BLOCK_GET_ELEMENT(&m_physics_model->polyhedra, polyhedron_index, s_physics_model_polyhedron);
		hkConvexVerticesShapeCinfo convex_vertices_shape_construction_info;
		array_template<real_point3d> points;
		real_matrix4x3 matrix;

		points.resize(convex_shape->points.count);
		matrix4x3_from_orientation(&matrix, &convex_shape->orientation);
		matrix4x3_transform_points(&matrix, points.count, convex_shape->points.get_elements(), points.get_elements());

		if (!hkGeometryUtil::computePlanesFromVertices((float const *)points.get_elements(), points.count, sizeof(real_point3d), convex_vertices_shape_construction_info.m_planeEquations, convex_vertices_shape_construction_info.m_vertices))
		{
			error(_error_silent, c_string_resource(3388).c_str(), c_string_converter(convex_shape->name).get_wide()); // "couldn't compute convex hull for polyhedron '%s'"
			success = false;
		}
		else
		{
			new(&polyhedron->polyhedron_shape) hkConvexVerticesShape(convex_vertices_shape_construction_info);
			polyhedron->polyhedron_shape.setRadius(0.0f);

			success = success && build_primitive(_physics_shape_type_polyhedron, (short)polyhedron_index, polyhedron, convex_shape->name, convex_shape->material_index, convex_shape->node_index, &polyhedron->polyhedron_shape);
			success = success && build_polyhedron_vertices(polyhedron);
			success = success && build_polyhedron_planes(polyhedron);
		}
	}

	return success;
}

bool c_physics_model_engineer::build_polyhedron_vertices(s_physics_model_polyhedron *polyhedron)
{
	bool success = true;
	hkConvexVerticesShape *polyhedron_shape = &polyhedron->polyhedron_shape;

	if (polyhedron_shape->m_rotatedVertices.useInternalStorage(polyhedron_shape->m_rotatedVertices.getSize()) && !polyhedron_shape->m_rotatedVertices.usesInternalStorage())
	{
		hkArray<hkConvexVerticesShape::FourVectors> rotated_vertices(polyhedron_shape->m_rotatedVertices.getInternalStorage(), polyhedron_shape->m_rotatedVertices.getSize(), polyhedron_shape->m_rotatedVertices.getSize());

		hkArray<hkConvexVerticesShape::FourVectors>::copy(rotated_vertices.begin(), polyhedron_shape->m_rotatedVertices.begin(), polyhedron_shape->m_rotatedVertices.getSize());
		rotated_vertices.swap(polyhedron_shape->m_rotatedVertices);
	}

	match_assert(THIS_FILE, 1130, polyhedron_shape->m_rotatedVertices.useInternalStorage(polyhedron_shape->m_rotatedVertices.getSize())==polyhedron_shape->m_rotatedVertices.usesInternalStorage());

	if (!polyhedron_shape->m_rotatedVertices.usesInternalStorage())
	{
		long vertex_count = polyhedron_shape->m_rotatedVertices.getSize();
		long first_vertex_index = m_physics_model->polyhedron_vertices.count;

		if (!tag_block_resize(&m_physics_model->polyhedron_vertices, m_physics_model->polyhedron_vertices.count + vertex_count))
		{
			error(_error_silent, c_string_resource(3389).c_str(), vertex_count, c_string_converter(string_id_get_string_const(polyhedron->name)).get_wide()); // "### ERROR couldn't add %d vertices for polyhedron '%s'"
			success = false;
		}
		else
		{
			hkArray<hkConvexVerticesShape::FourVectors> rotated_vertices(TAG_BLOCK_GET_ELEMENT(&m_physics_model->polyhedron_vertices, first_vertex_index, hkConvexVerticesShape::FourVectors), vertex_count, vertex_count);

			hkArray<hkConvexVerticesShape::FourVectors>::copy(rotated_vertices.begin(), polyhedron_shape->m_rotatedVertices.begin(), vertex_count);
			rotated_vertices.swap(polyhedron_shape->m_rotatedVertices);
		}
	}

	return success;
}

bool c_physics_model_engineer::build_polyhedron_planes(s_physics_model_polyhedron *polyhedron)
{
	bool success = true;
	hkConvexVerticesShape *polyhedron_shape = &polyhedron->polyhedron_shape;
	long plane_count = polyhedron_shape->m_planeEquations.getSize();
	long first_plane_index = m_physics_model->polyhedron_planes.count;

	if (!tag_block_resize(&m_physics_model->polyhedron_planes, m_physics_model->polyhedron_planes.count + plane_count))
	{
		error(_error_silent, c_string_resource(3390).c_str(), plane_count, c_string_converter(string_id_get_string_const(polyhedron->name)).get_wide()); // "### ERROR couldn't add %d planes for polyhedron '%s'"
		success = false;
	}
	else
	{
		hkArray<hkVector4> plane_equations(TAG_BLOCK_GET_ELEMENT(&m_physics_model->polyhedron_planes, first_plane_index, hkVector4), plane_count, plane_count);

		hkArray<hkVector4>::copy(plane_equations.begin(), polyhedron_shape->m_planeEquations.begin(), plane_count);
		plane_equations.swap(polyhedron_shape->m_planeEquations);
	}

	return success;
}

bool c_physics_model_engineer::build_primitive(short shape_type, short shape_index, s_physics_model_primitive *primitive, wchar_t const *name, long parsed_material_index, long node_index, hkShape const *shape)
{
	bool success = true;
	s_parsed_material *parsed_material = m_parsed_materials.get_element(parsed_material_index);

	char name_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, name_char, sizeof(name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 1195, false);
	}

	primitive->name = string_id_new(name_char);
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
		error(_error_silent, c_string_resource(3391).c_str(), c_string_converter(string_id_get_string_const(primitive->name)).get_wide()); // "### ERROR couldn't add mass distribution for primitive '%s'"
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
	bool success = true;
	long rigid_body_blueprint_index;

	for (rigid_body_blueprint_index = 0; rigid_body_blueprint_index < m_rigid_body_blueprints.count; rigid_body_blueprint_index++)
	{
		rigid_body_blueprint = &m_rigid_body_blueprints.element(rigid_body_blueprint_index);

		if (rigid_body_blueprint->node_index == node_index &&
			rigid_body_blueprint->region_index == region_index &&
			rigid_body_blueprint->permutation_index == permutation_index)
		{
			break;
		}
	}

	if (success && rigid_body_blueprint_index >= m_rigid_body_blueprints.count)
	{
		rigid_body_blueprint = &m_rigid_body_blueprints.new_element();
		rigid_body_blueprint->node_index = node_index;
		rigid_body_blueprint->region_index = region_index;
		rigid_body_blueprint->permutation_index = permutation_index;

		if (node_index != NONE)
		{
			intermediate_node const *node = m_geometry->nodes.get_element(node_index);
			real_orientation orientation = node->orientation;
			long parent_node_index = node->parent_node_index;

			while (parent_node_index != NONE)
			{
				intermediate_node const *parent_node = m_geometry->nodes.get_element(parent_node_index);

				orientations_multiply(&parent_node->orientation, &orientation, &orientation);
				parent_node_index = parent_node->parent_node_index;
			}

			matrix4x3_from_orientation(&rigid_body_blueprint->node_matrix, &orientation);
		}
		else
		{
			rigid_body_blueprint->node_matrix = *global_identity4x3;
		}
	}

	if (success)
	{
		match_assert(THIS_FILE, 1303, rigid_body_blueprint!=NULL);

		rigid_body_blueprint->shapes.new_element() = shape_pointer_from_type_and_index(shape_type, shape_index);
	}

	return success;
}

/* shapes with this name are not imported; the original does not look at the material */
bool c_physics_model_engineer::name_is_null(wchar_t const *name, long material_index)
{
	bool result = false;

	if (_wcsicmp(name, L"null") == 0)
	{
		result = true;
	}

	return result;
}

bool c_physics_model_engineer::add_hinge_constraints()
{
	bool success = true;

	for (long constraint_index = 0; constraint_index < m_geometry->hinge_constraints.size(); constraint_index++)
	{
		intermediate_hinge_constraint const *source = m_geometry->hinge_constraints.get_element(constraint_index);

		if (source->is_limited)
		{
			long index = tag_block_add_element(&m_physics_model->limited_hinge_constraints);

			if (index != NONE)
			{
				s_physics_model_limited_hinge_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&m_physics_model->limited_hinge_constraints, index, s_physics_model_limited_hinge_constraint);

				char name_char[260];

				if (!WideCharToMultiByte(CP_UTF8, 0, source->name, -1, name_char, sizeof(name_char), NULL, NULL))
				{
					match_assert(THIS_FILE, 1345, false);
				}

				constraint->bodies.name = string_id_new(name_char);
				constraint->bodies.node_index_a = (short)source->node_index_a;
				constraint->bodies.node_index_b = (short)source->node_index_b;
				matrix4x3_from_orientation(&constraint->bodies.transform_a, &source->orientation_a);
				matrix4x3_from_orientation(&constraint->bodies.transform_b, &source->orientation_b);
				constraint->limit_friction = source->friction_limit;
				constraint->limit_min_angle = source->minimum_angle;
				constraint->limit_max_angle = source->maximum_angle;
			}
			else
			{
				error(_error_silent, c_string_resource(3393).c_str()); // "### ERROR couldn't another limited hinge constraint to physics model, exeeded maximum count"
				success = false;
				break;
			}
		}
		else
		{
			long index = tag_block_add_element(&m_physics_model->hinge_constraints);

			if (index != NONE)
			{
				s_physics_model_hinge_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&m_physics_model->hinge_constraints, index, s_physics_model_hinge_constraint);

				char name_char[260];

				if (!WideCharToMultiByte(CP_UTF8, 0, source->name, -1, name_char, sizeof(name_char), NULL, NULL))
				{
					match_assert(THIS_FILE, 1374, false);
				}

				constraint->bodies.name = string_id_new(name_char);
				constraint->bodies.node_index_a = (short)source->node_index_a;
				constraint->bodies.node_index_b = (short)source->node_index_b;
				matrix4x3_from_orientation(&constraint->bodies.transform_a, &source->orientation_a);
				matrix4x3_from_orientation(&constraint->bodies.transform_b, &source->orientation_b);
			}
			else
			{
				error(_error_silent, c_string_resource(3394).c_str()); // "### ERROR couldn't another hinge constraint to physics model, exeeded maximum count"
				success = false;
				break;
			}
		}
	}

	return success;
}

bool c_physics_model_engineer::add_ragdoll_constraints()
{
	bool success = true;

	for (long constraint_index = 0; constraint_index < m_geometry->ragdoll_constraints.size(); constraint_index++)
	{
		intermediate_ragdoll_constraint const *source = m_geometry->ragdoll_constraints.get_element(constraint_index);
		long index = tag_block_add_element(&m_physics_model->ragdoll_constraints);

		if (index != NONE)
		{
			s_physics_model_ragdoll_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&m_physics_model->ragdoll_constraints, index, s_physics_model_ragdoll_constraint);

			char name_char[260];

			if (!WideCharToMultiByte(CP_UTF8, 0, source->name, -1, name_char, sizeof(name_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 1412, false);
			}

			constraint->bodies.name = string_id_new(name_char);
			constraint->pad.clear();
			constraint->bodies.node_index_a = (short)source->node_index_a;
			constraint->bodies.node_index_b = (short)source->node_index_b;
			matrix4x3_from_orientation(&constraint->bodies.transform_a, &source->orientation_a);
			matrix4x3_from_orientation(&constraint->bodies.transform_b, &source->orientation_b);
			constraint->min_twist = source->minimum_twist;
			constraint->max_twist = source->maximum_twist;
			constraint->min_cone = source->minimum_cone;
			constraint->max_cone = source->maximum_cone;
			constraint->min_plane = source->minimum_plane;
			constraint->max_plane = source->maximum_plane;
		}
		else
		{
			error(_error_silent, c_string_resource(3395).c_str()); // "### ERROR couldn't another ragdoll constraints to physics model, exeeded maximum count"
			success = false;
			break;
		}
	}

	return success;
}

bool c_physics_model_engineer::add_point_to_point_constraints()
{
	bool success = true;

	for (long constraint_index = 0; constraint_index < m_geometry->point_to_point_constraints.size(); constraint_index++)
	{
		intermediate_point_to_point_constraint const *source = m_geometry->point_to_point_constraints.get_element(constraint_index);

		if (!source->constraint_type)
		{
			long index = tag_block_add_element(&m_physics_model->ball_and_socket_constraints);

			if (index != NONE)
			{
				s_physics_model_ball_and_socket_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&m_physics_model->ball_and_socket_constraints, index, s_physics_model_ball_and_socket_constraint);

				char name_char[260];

				if (!WideCharToMultiByte(CP_UTF8, 0, source->name, -1, name_char, sizeof(name_char), NULL, NULL))
				{
					match_assert(THIS_FILE, 1458, false);
				}

				constraint->bodies.name = string_id_new(name_char);
				constraint->bodies.node_index_a = (short)source->node_index_a;
				constraint->bodies.node_index_b = (short)source->node_index_b;
				matrix4x3_from_orientation(&constraint->bodies.transform_a, &source->orientation_a);
				matrix4x3_from_orientation(&constraint->bodies.transform_b, &source->orientation_b);
			}
			else
			{
				error(_error_silent, c_string_resource(3396).c_str()); // "### ERROR couldn't another ball socket constraint to physics model, exeeded maximum count"
				success = false;
				break;
			}
		}
		else
		{
			real spring_length = source->spring_length * 0.01f;
			real minimum_spring_length = 0.01f;

			if (spring_length >= minimum_spring_length)
			{
				long index = tag_block_add_element(&m_physics_model->stiff_spring_constraints);

				if (index != NONE)
				{
					s_physics_model_stiff_spring_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&m_physics_model->stiff_spring_constraints, index, s_physics_model_stiff_spring_constraint);

					char name_char[260];

					if (!WideCharToMultiByte(CP_UTF8, 0, source->name, -1, name_char, sizeof(name_char), NULL, NULL))
					{
						match_assert(THIS_FILE, 1489, false);
					}

					constraint->bodies.name = string_id_new(name_char);
					constraint->bodies.node_index_a = (short)source->node_index_a;
					constraint->bodies.node_index_b = (short)source->node_index_b;
					matrix4x3_from_orientation(&constraint->bodies.transform_a, &source->orientation_a);
					matrix4x3_from_orientation(&constraint->bodies.transform_b, &source->orientation_b);
					constraint->spring_length = spring_length;
				}
				else
				{
					error(_error_silent, c_string_resource(3397).c_str()); // "### ERROR couldn't another stiff spring constraints to physics model, exeeded maximum count"
					success = false;
					break;
				}
			}
			else
			{
				error(_error_silent, c_string_resource(3398).c_str(), c_string_converter(source->name).get_wide(), spring_length, minimum_spring_length); // "### ERROR stiff spring constraint %s has a spring length of %f, must be at least %f"
				success = false;
				break;
			}
		}
	}

	return success;
}

bool c_physics_model_engineer::add_prismatic_constraints()
{
	bool success = true;

	for (long constraint_index = 0; constraint_index < m_geometry->prismatic_constraints.size(); constraint_index++)
	{
		intermediate_prismatic_constraint const *source = m_geometry->prismatic_constraints.get_element(constraint_index);
		long index = tag_block_add_element(&m_physics_model->prismatic_constraints);

		if (index != NONE)
		{
			s_physics_model_prismatic_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&m_physics_model->prismatic_constraints, index, s_physics_model_prismatic_constraint);

			char name_char[260];

			if (!WideCharToMultiByte(CP_UTF8, 0, source->name, -1, name_char, sizeof(name_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 1538, false);
			}

			constraint->bodies.name = string_id_new(name_char);
			constraint->bodies.node_index_a = (short)source->node_index_a;
			constraint->bodies.node_index_b = (short)source->node_index_b;
			matrix4x3_from_orientation(&constraint->bodies.transform_a, &source->orientation_a);
			matrix4x3_from_orientation(&constraint->bodies.transform_b, &source->orientation_b);
			constraint->max_friction_force = source->friction_limit;
			if (source->is_limited)
			{
				constraint->min_limit = source->minimum_limit * 0.01f;
				constraint->max_limit = source->maximum_limit * 0.01f;
			}
			else
			{
				constraint->min_limit = REAL_MIN;
				constraint->max_limit = REAL_MAX;
			}
		}
		else
		{
			error(_error_silent, c_string_resource(3399).c_str()); // "### ERROR couldn't another prismatic constraints to physics model, exceeded maximum count"
			success = false;
			break;
		}
	}

	return success;
}

bool c_physics_model_engineer::build_rigid_bodies()
{
	bool success = true;

	progress_new(c_string_resource(4821).c_str()); // "building rigid bodies"

	if (!tag_block_resize(&m_physics_model->rigid_bodies, m_rigid_body_blueprints.count))
	{
		error(_error_silent, c_string_resource(3400).c_str(), m_rigid_body_blueprints.count); // "couldn't add %d rigid bodies"
		success = false;
	}
	else
	{
		for (long rigid_body_index = 0; rigid_body_index < m_physics_model->rigid_bodies.count; rigid_body_index++)
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&m_physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
			s_rigid_body_blueprint const *rigid_body_blueprint = &m_rigid_body_blueprints.element(rigid_body_index);
			real_point3d bounding_sphere_offset;
			real bounding_sphere_radius;
			long motion_type;

			progress_update(rigid_body_index, m_physics_model->rigid_bodies.count);

			rigid_body->node_index = (short)rigid_body_blueprint->node_index;
			rigid_body->region_index = (short)rigid_body_blueprint->region_index;
			rigid_body->permutation_index = (short)rigid_body_blueprint->permutation_index;
			rigid_body->shape = build_rigid_body_shape(rigid_body_blueprint, &bounding_sphere_offset, &bounding_sphere_radius, &motion_type);

			if (rigid_body->shape == invalid_shape)
			{
				error(_error_silent, c_string_resource(3401).c_str()); // "rigid body has invalid shape"
				success = false;
				break;
			}
			else
			{
				matrix4x3_transform_point(&rigid_body_blueprint->node_matrix, &bounding_sphere_offset, &rigid_body->bounding_sphere_model_position);
				rigid_body->bounding_sphere_radius = bounding_sphere_radius;
				rigid_body->motion_type = (short)motion_type;

				s_physics_model_region *region = TAG_BLOCK_GET_ELEMENT(&m_physics_model->regions, rigid_body->region_index, s_physics_model_region);
				s_physics_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, rigid_body->permutation_index, s_physics_model_permutation);
				long index = tag_block_add_element(&permutation->rigid_body_indices);

				if (index == NONE)
				{
					error(_error_silent, c_string_resource(3402).c_str(), rigid_body->node_index, rigid_body->region_index, rigid_body->permutation_index); // "couldn't add rigid body (node #%d) to region '%s' permutation '%s'"
					success = false;
					break;
				}
				else
				{
					*TAG_BLOCK_GET_ELEMENT(&permutation->rigid_body_indices, index, short) = (short)rigid_body_index;
				}
			}
		}
	}

	progress_done();

	return success;
}

long get_motion_type_for_shape(hkShape const *shape)
{
	long motion_type = 2;

	match_assert(THIS_FILE, 1647, shape!=NULL);

	if (shape->getType() == HK_SHAPE_TRANSFORM)
	{
		shape = static_cast<hkTransformShape const *>(shape)->getChildShape();
	}

	if (shape->getType() == HK_SHAPE_SPHERE)
	{
		motion_type = 0;
	}

	return motion_type;
}

hkShape const *c_physics_model_engineer::build_rigid_body_shape(s_rigid_body_blueprint const *rigid_body_blueprint, real_point3d *bounding_sphere_offset, real *bounding_sphere_radius, long *motion_type)
{
	hkShape const *result = invalid_shape;

	match_assert(THIS_FILE, 1670, bounding_sphere_offset!=NULL);
	match_assert(THIS_FILE, 1671, bounding_sphere_radius!=NULL);
	match_assert(THIS_FILE, 1672, motion_type!=NULL);
	match_assert(THIS_FILE, 1673, rigid_body_blueprint->shapes.count>0);

	if (rigid_body_blueprint->shapes.count == 1)
	{
		short shape_type;
		short shape_index;
		hkShape const *shape;

		result = *rigid_body_blueprint->shapes.get_element(0);
		shape_type = shape_type_from_pointer(result);
		shape_index = shape_index_from_pointer(result);
		shape = physics_model_get_shape_from_type_and_index(m_physics_model, shape_type, shape_index);

		if (shape->getType() == HK_SHAPE_TRANSFORM)
		{
			hkTransformShape const *transform_shape = (hkTransformShape const *)shape;
			real_matrix4x3 matrix;

			matrix4x3_from_hkTransform(&matrix, &transform_shape->getTransform());
			*bounding_sphere_offset = matrix.position;
		}
		else
		{
			*bounding_sphere_offset = *global_origin3d;
		}

		*bounding_sphere_radius = calculate_havok_shape_bounding_sphere_radius(shape);
		*motion_type = get_motion_type_for_shape(shape);
	}
	else
	{
		long list_index = tag_block_add_element(&m_physics_model->lists);

		if (list_index == NONE)
		{
			error(_error_silent, c_string_resource(3403).c_str()); // "couldn't add list for rigid body"
		}
		else
		{
			hkListShape *list_shape = TAG_BLOCK_GET_ELEMENT(&m_physics_model->lists, list_index, hkListShape);
			array_template<hkShape *> list_shapes;

			list_shapes.resize(rigid_body_blueprint->shapes.count);
			for (long shape_index = 0; shape_index < rigid_body_blueprint->shapes.count; shape_index++)
			{
				*list_shapes.get_element(shape_index) = physics_model_fixup_shape_pointer(m_physics_model, *rigid_body_blueprint->shapes.get_element(shape_index));
			}

			new(list_shape) hkListShape(list_shapes.get_elements(), list_shapes.count);

			if (build_list_child_shapes(list_shape))
			{
				if (list_shape->m_childInfo.usesInternalStorage())
				{
					result = shape_pointer_from_type_and_index(_physics_shape_type_list, (short)list_index);
				}
				else
				{
					hkMoppFitToleranceRequirements requirements;
					hkMoppCode *mopp_code;

					requirements.setAbsoluteFitToleranceOfTriangles(0.0625f);
					mopp_code = hkMoppUtility::buildCode(list_shape, requirements);
					match_vassert(THIS_FILE, 1738, mopp_code, "havok couldn't create mopp code for list");

					if (mopp_code_data_add_mopp_code(&m_physics_model->mopp_codes, mopp_code) == NONE)
					{
						error(_error_silent, c_string_resource(3404).c_str()); // "couldn't add mopp code for rigid body"
					}
					else
					{
						long mopp_index = tag_block_add_element(&m_physics_model->mopps);

						if (mopp_index == NONE)
						{
							error(_error_silent, c_string_resource(3405).c_str()); // "couldn't add mopp for rigid body"
						}
						else
						{
							hkMoppBvTreeShape *mopp_shape = TAG_BLOCK_GET_ELEMENT(&m_physics_model->mopps, mopp_index, hkMoppBvTreeShape);

							new(mopp_shape) hkMoppBvTreeShape(list_shape, mopp_code);
							list_shape->removeReference();
							mopp_code->removeReference();

							mopp_shape->m_shapeCollection = (hkShapeCollection const *)shape_pointer_from_type_and_index(_physics_shape_type_list, (short)list_index);
							result = shape_pointer_from_type_and_index(_physics_shape_type_mopp, (short)mopp_index);
						}
					}

					mopp_code->removeReference();
				}

				*bounding_sphere_offset = *global_origin3d;
				*bounding_sphere_radius = calculate_havok_shape_bounding_sphere_radius(list_shape);
				*motion_type = get_motion_type_for_shape(list_shape);

				if (result != invalid_shape)
				{
					for (long shape_index = 0; shape_index < rigid_body_blueprint->shapes.count; shape_index++)
					{
						list_shape->m_childInfo[shape_index].m_shape->removeReference();
						list_shape->m_childInfo[shape_index].m_shape = (hkShape *)*rigid_body_blueprint->shapes.get_element(shape_index);
					}
				}
			}
		}
	}

	return result;
}

bool c_physics_model_engineer::build_list_child_shapes(hkListShape *list_shape)
{
	bool success = true;
	if (list_shape->m_childInfo.useInternalStorage(list_shape->m_childInfo.getSize()) && !list_shape->m_childInfo.usesInternalStorage())
	{
		hkArray<hkListShape::ChildInfo> child_shapes(list_shape->m_childInfo.getInternalStorage(), list_shape->m_childInfo.getSize(), list_shape->m_childInfo.getSize());

		hkArray<hkListShape::ChildInfo>::copy(child_shapes.begin(), list_shape->m_childInfo.begin(), list_shape->m_childInfo.getSize());
		child_shapes.swap(list_shape->m_childInfo);
	}

	match_assert(THIS_FILE, 1816, list_shape->m_childInfo.useInternalStorage(list_shape->m_childInfo.getSize())==list_shape->m_childInfo.usesInternalStorage());

	if (!list_shape->m_childInfo.usesInternalStorage())
	{
		long child_count = list_shape->m_childInfo.getSize();
		long first_child_index = m_physics_model->list_shapes.count;

		if (!tag_block_resize(&m_physics_model->list_shapes, m_physics_model->list_shapes.count + child_count))
		{
			error(_error_silent, c_string_resource(3406).c_str(), child_count); // "### ERROR couldn't add %d child shapes for list"
			success = false;
		}
		else
		{
			hkArray<hkListShape::ChildInfo> child_shapes(TAG_BLOCK_GET_ELEMENT(&m_physics_model->list_shapes, first_child_index, hkListShape::ChildInfo), child_count, child_count);

			hkArray<hkListShape::ChildInfo>::copy(child_shapes.begin(), list_shape->m_childInfo.begin(), child_count);
			child_shapes.swap(list_shape->m_childInfo);
		}
	}

	return success;
}

bool c_physics_model_engineer::build_node_constraint_edges()
{
	bool success = true;

	{
		for (c_physics_model_constraint_bodies_iterator iterator(m_physics_model_index); iterator.get(); iterator.next())
		{
			s_physics_model_constraint_bodies *bodies = iterator.get();

			if (bodies->node_index_a == bodies->node_index_b)
			{
				error(_error_silent, c_string_resource(3407).c_str(), c_string_converter(string_id_get_string_const(bodies->name)).get_wide()); // "### ERROR consraint %s is attached to the same node on both ends"
				success = false;
				break;
			}
		}
	}

	if (success)
	{
		for (c_physics_model_constraint_bodies_iterator iterator(m_physics_model_index); iterator.get(); iterator.next())
		{
			s_physics_model_constraint_bodies *bodies = iterator.get();
			long edge_index = NONE;

			for (long index = 0; index < m_physics_model->node_constraint_edges.count; index++)
			{
				s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&m_physics_model->node_constraint_edges, index, s_physics_model_node_constraint_edge);

				if ((edge->node_index_a == bodies->node_index_a && edge->node_index_b == bodies->node_index_b) ||
					(edge->node_index_a == bodies->node_index_b && edge->node_index_b == bodies->node_index_a))
				{
					edge_index = index;
					break;
				}
			}

			if (edge_index == NONE)
			{
				edge_index = tag_block_add_element(&m_physics_model->node_constraint_edges);
			}

			if (edge_index != NONE)
			{
				s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&m_physics_model->node_constraint_edges, edge_index, s_physics_model_node_constraint_edge);
				long constraint_index;

				edge->node_index_a = bodies->node_index_a;
				edge->node_index_b = bodies->node_index_b;

				constraint_index = tag_block_add_element(&edge->constraint_references);
				if (constraint_index != NONE)
				{
					s_physics_model_node_constraint_edge_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&edge->constraint_references, constraint_index, s_physics_model_node_constraint_edge_constraint);

					constraint->constraint_reference = *iterator.get_physics_model_constraint_reference();
					constraint->flags = 0;

					if (m_old_physics_model)
					{
						for (long old_edge_index = 0; old_edge_index < m_old_physics_model->node_constraint_edges.count; old_edge_index++)
						{
							s_physics_model_node_constraint_edge *old_edge = TAG_BLOCK_GET_ELEMENT(&m_old_physics_model->node_constraint_edges, old_edge_index, s_physics_model_node_constraint_edge);

							for (long old_constraint_index = 0; old_constraint_index < old_edge->constraint_references.count; old_constraint_index++)
							{
								s_physics_model_node_constraint_edge_constraint *old_constraint = TAG_BLOCK_GET_ELEMENT(&old_edge->constraint_references, old_constraint_index, s_physics_model_node_constraint_edge_constraint);

								if (old_constraint->constraint_reference.constraint_type != NONE &&
									old_constraint->constraint_reference.constraint_type_index != NONE &&
									constraint->constraint_reference.constraint_type != NONE &&
									constraint->constraint_reference.constraint_type_index != NONE &&
									old_constraint->constraint_reference.constraint_type == constraint->constraint_reference.constraint_type)
								{
									s_physics_model_constraint_bodies *old_bodies = physics_model_constraint_reference_get_constraint_bodies(m_old_physics_model, &old_constraint->constraint_reference);

									if (old_bodies->name == bodies->name)
									{
										constraint->flags = old_constraint->flags;
										constraint->friction = old_constraint->friction;
									}
								}
							}
						}
					}
				}
				else
				{
					error(_error_silent, c_string_resource(3408).c_str()); // "### ERROR could not add another constraint to rigid body edge"
					success = false;
				}
			}
			else
			{
				error(_error_silent, c_string_resource(3409).c_str()); // "### ERROR could not add another rigid body edge to phyiscs model"
				success = false;
			}
		}
	}

	if (success)
	{
		long root_node_index = NONE;
		long object_space_rigid_body_count = 0;

		for (long rigid_body_index = 0; rigid_body_index < m_physics_model->rigid_bodies.count; rigid_body_index++)
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&m_physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

			if (rigid_body->node_index != NONE)
			{
				if (root_node_index == NONE || rigid_body->node_index < root_node_index)
				{
					root_node_index = rigid_body->node_index;
				}
			}
			else
			{
				object_space_rigid_body_count++;
			}
		}

		if (!object_space_rigid_body_count || object_space_rigid_body_count == m_physics_model->rigid_bodies.count)
		{
		}
		else
		{
			error(_error_silent, c_string_resource(3410).c_str()); // "### ERROR this physics model is invalid.  Either all the rigid bodies should be attached to the object space (bang) node or none of them them should be."
		}

		if (success && root_node_index != NONE)
		{
			long nodes_connected_to_lowest_simulated_node[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_NODES_PER_MODEL)];

			csmemset(nodes_connected_to_lowest_simulated_node, 0, sizeof(nodes_connected_to_lowest_simulated_node));
			mark_connected_nodes(m_physics_model, nodes_connected_to_lowest_simulated_node, root_node_index);

			for (long rigid_body_index = 0; rigid_body_index < m_physics_model->rigid_bodies.count; rigid_body_index++)
			{
				s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&m_physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

				if (rigid_body->node_index != NONE)
				{
					match_assert(THIS_FILE, 2036, IN_RANGE(rigid_body->node_index, 0, MAXIMUM_NODES_PER_MODEL-1));

					if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2038, nodes_connected_to_lowest_simulated_node), rigid_body->node_index))
					{
						long edge_index = tag_block_add_element(&m_physics_model->node_constraint_edges);

						if (edge_index != NONE)
						{
							s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&m_physics_model->node_constraint_edges, edge_index, s_physics_model_node_constraint_edge);

							edge->node_index_a = rigid_body->node_index;
							edge->node_index_b = (short)root_node_index;
							mark_connected_nodes(m_physics_model, nodes_connected_to_lowest_simulated_node, rigid_body->node_index);
						}
						else
						{
							error(_error_silent, c_string_resource(3408).c_str()); // "### ERROR could not add another constraint to rigid body edge"
							success = false;
							break;
						}
					}
				}
			}
		}
	}

	return success;
}

static void mark_connected_nodes(s_physics_model_definition *physics_model, long *connected_nodes_bit_vector, long node_index)
{
	match_assert(THIS_FILE, 1844, physics_model!=NULL);
	match_assert(THIS_FILE, 1845, connected_nodes_bit_vector!=NULL);
	match_assert(THIS_FILE, 1846, IN_RANGE(node_index, 0, MAXIMUM_NODES_PER_MODEL-1));

	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1848, connected_nodes_bit_vector), node_index, true);

	for (long edge_index = 0; edge_index < physics_model->node_constraint_edges.count; edge_index++)
	{
		s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&physics_model->node_constraint_edges, edge_index, s_physics_model_node_constraint_edge);

		if (edge->node_index_a == node_index && edge->node_index_b != NONE)
		{
			match_assert(THIS_FILE, 1857, IN_RANGE(edge->node_index_b, 0, MAXIMUM_NODES_PER_MODEL-1));
			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1859, connected_nodes_bit_vector), edge->node_index_b))
			{
				mark_connected_nodes(physics_model, connected_nodes_bit_vector, edge->node_index_b);
			}
		}
		else if (edge->node_index_b == node_index && edge->node_index_a != NONE)
		{
			match_assert(THIS_FILE, 1867, IN_RANGE(edge->node_index_a, 0, MAXIMUM_NODES_PER_MODEL-1));
			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1869, connected_nodes_bit_vector), edge->node_index_a))
			{
				mark_connected_nodes(physics_model, connected_nodes_bit_vector, edge->node_index_a);
			}
		}
	}
}

bool c_physics_model_engineer::preserve_old_physics_model()
{
	bool success = true;

	if (m_old_physics_model)
	{
		m_physics_model->flags = m_old_physics_model->flags;
		m_physics_model->mass = m_old_physics_model->mass;
		m_physics_model->high_frequency_deactivator_scale = m_old_physics_model->high_frequency_deactivator_scale;
		m_physics_model->low_frequency_deactivator_scale = m_old_physics_model->low_frequency_deactivator_scale;

		success = success && preserve_old_phantom_types();
		success = success && preserve_old_materials();
		success = success && preserve_old_primitives();
		success = success && preserve_old_rigid_bodies();
		success = success && preserve_old_nodes();
	}

	return success;
}

bool c_physics_model_engineer::preserve_old_phantom_types()
{
	match_assert(THIS_FILE, 2138, m_old_physics_model!=NULL);

	progress_new(c_string_resource(4822).c_str()); // "preserving old phantom types"

	if (m_old_physics_model->phantom_types.count > 0)
	{
		bool result = tag_block_resize(&m_physics_model->phantom_types, m_old_physics_model->phantom_types.count);

		match_assert(THIS_FILE, 2146, result);
		match_assert(THIS_FILE, 2147, m_physics_model->phantom_types.definition!=NULL);
		match_assert(THIS_FILE, 2148, m_physics_model->phantom_types.definition->current_field_set!=NULL);
		match_assert(THIS_FILE, 2149, sizeof(s_physics_model_phantom_type)==m_physics_model->phantom_types.definition->current_field_set->element_size);
		match_assert(THIS_FILE, 2150, m_physics_model->phantom_types.offset_from_base_address!=NONE);
		match_assert(THIS_FILE, 2151, m_old_physics_model->phantom_types.offset_from_base_address!=NONE);

		csmemcpy(tag_block_get_address(&m_physics_model->phantom_types), tag_block_get_address(&m_old_physics_model->phantom_types), m_old_physics_model->phantom_types.count * sizeof(s_physics_model_phantom_type));
	}

	progress_done();

	return true;
}

bool c_physics_model_engineer::preserve_old_materials()
{
	progress_new(c_string_resource(4823).c_str()); // "preserving old materials"

	for (long old_material_index = 0; old_material_index < m_old_physics_model->materials.count; old_material_index++)
	{
		s_physics_model_material *old_material = TAG_BLOCK_GET_ELEMENT(&m_old_physics_model->materials, old_material_index, s_physics_model_material);
		long material_index;

		progress_update(old_material_index, m_old_physics_model->materials.count);

		for (material_index = 0; material_index < m_physics_model->materials.count; material_index++)
		{
			s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&m_physics_model->materials, material_index, s_physics_model_material);

			if (material->local_name == old_material->local_name)
			{
				material->global_name = old_material->global_name;
				material->phantom_type_block_index = old_material->phantom_type_block_index;
				material->flags = old_material->flags;
				break;
			}
		}

		if (material_index >= m_physics_model->materials.count)
		{
			error(_error_silent, c_string_resource(3411).c_str(), c_string_converter(string_id_get_string_const(old_material->local_name)).get_wide(), c_string_converter(string_id_get_string_const(old_material->global_name)).get_wide()); // "### WARNING discarded unused old material '%s' ('%s')"
		}
	}

	progress_done();

	return true;
}

bool c_physics_model_engineer::preserve_old_primitives()
{
	byte primitive_unmatched_flags[k_physics_primitive_shape_type_count][BIT_VECTOR_SIZE_IN_BYTES(k_maximum_shapes_per_physics_model)];
	long primitive_index = 0;
	long shape_type = 0;

	progress_new(c_string_resource(4824).c_str()); // "preserving old shapes"
	csmemset(primitive_unmatched_flags, NONE, sizeof(primitive_unmatched_flags));

	for (long old_type = 0; old_type < k_physics_primitive_shape_type_count; old_type++)
	{
		tag_block const *old_primitives = physics_model_get_primitives((s_physics_model_definition const *)m_old_physics_model, (short)old_type);

		progress_update(old_type, k_physics_primitive_shape_type_count);

		for (long old_primitive_index = 0; old_primitive_index < old_primitives->count; old_primitive_index++)
		{
			s_physics_model_primitive const *old_primitive = physics_model_get_primitive(old_primitives, (short)old_primitive_index);

			for (shape_type = 0; shape_type < k_physics_primitive_shape_type_count; shape_type++)
			{
				tag_block *primitives = physics_model_get_primitives(m_physics_model, (short)shape_type);

				for (primitive_index = 0; primitive_index < primitives->count; primitive_index++)
				{
					if (BIT_VECTOR_TEST_FLAG((unsigned long *)match_assert_return(THIS_FILE, 2225, primitive_unmatched_flags[shape_type]), primitive_index))
					{
						s_physics_model_primitive *primitive = physics_model_get_primitive(primitives, (short)primitive_index);

						if (primitive->name == old_primitive->name)
						{
							primitive->relative_mass_scale = old_primitive->relative_mass_scale;
							primitive->friction = old_primitive->friction;
							primitive->restitution = old_primitive->restitution;
							primitive->phantom_block_index = old_primitive->phantom_block_index;
							BIT_VECTOR_SET_FLAG((unsigned long *)match_assert_return(THIS_FILE, 2235, primitive_unmatched_flags[shape_type]), primitive_index, false);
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
				error(_error_silent, c_string_resource(3412).c_str(), c_string_converter(physics_shape_type_string((short)old_type)).get_wide(), c_string_converter(string_id_get_string_const(old_primitive->name)).get_wide()); // "### WARNING discarded unused old '%s' primitive '%s'"
			}
		}
	}

	progress_done();

	return true;
}

bool c_physics_model_engineer::preserve_old_rigid_bodies()
{
	byte rigid_body_unmatched_flags[BIT_VECTOR_SIZE_IN_BYTES(k_maximum_rigid_bodies_per_physics_model)];

	progress_new(c_string_resource(4825).c_str()); // "preserving old rigid bodies"
	csmemset(rigid_body_unmatched_flags, NONE, sizeof(rigid_body_unmatched_flags));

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
			if (BIT_VECTOR_TEST_FLAG((unsigned long *)match_assert_return(THIS_FILE, 2281, rigid_body_unmatched_flags), rigid_body_index))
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
					rigid_body->center_of_mass_offset = old_rigid_body->center_of_mass_offset;
					rigid_body->rigid_body_size = old_rigid_body->rigid_body_size;
					rigid_body->inertia_tensor_scale = old_rigid_body->inertia_tensor_scale;
					rigid_body->no_phantom_power_version_rigid_body_index = (short)find_rigid_body_from_old_rigid_body(old_rigid_body->no_phantom_power_version_rigid_body_index);
					BIT_VECTOR_SET_FLAG((unsigned long *)match_assert_return(THIS_FILE, 2300, rigid_body_unmatched_flags), rigid_body_index, false);
					break;
				}
			}
		}

		if (rigid_body_index >= m_physics_model->rigid_bodies.count)
		{
			// "### WARNING discarded unused old rigid body ('%s' '%s' '%s')", "NONE"
			error(_error_silent, c_string_resource(3413).c_str(),
				old_node_name != NONE ? c_string_resource(string_id_get_string_const(old_node_name)) : c_string_resource(3414),
				c_string_converter(string_id_get_string_const(old_region->name)).get_wide(),
				c_string_converter(string_id_get_string_const(old_permutation->name)).get_wide());
		}
	}

	progress_done();

	return true;
}

long c_physics_model_engineer::find_rigid_body_from_old_rigid_body(long old_rigid_body_index)
{
	long result = NONE;

	if (old_rigid_body_index != NONE)
	{
		s_physics_model_rigid_body *old_rigid_body = TAG_BLOCK_GET_ELEMENT(&m_old_physics_model->rigid_bodies, old_rigid_body_index, s_physics_model_rigid_body);
		string_id old_node_name = old_rigid_body->node_index != NONE ? TAG_BLOCK_GET_ELEMENT(&m_old_physics_model->nodes, old_rigid_body->node_index, s_physics_model_node)->name : (string_id)NONE;
		s_physics_model_region *old_region = TAG_BLOCK_GET_ELEMENT(&m_old_physics_model->regions, old_rigid_body->region_index, s_physics_model_region);
		s_physics_model_permutation *old_permutation = TAG_BLOCK_GET_ELEMENT(&old_region->permutations, old_rigid_body->permutation_index, s_physics_model_permutation);

		for (long rigid_body_index = 0; rigid_body_index < m_physics_model->rigid_bodies.count; rigid_body_index++)
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&m_physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
			string_id node_name = rigid_body->node_index != NONE ? TAG_BLOCK_GET_ELEMENT(&m_physics_model->nodes, rigid_body->node_index, s_physics_model_node)->name : (string_id)NONE;
			s_physics_model_region *region = TAG_BLOCK_GET_ELEMENT(&m_physics_model->regions, rigid_body->region_index, s_physics_model_region);
			s_physics_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, rigid_body->permutation_index, s_physics_model_permutation);

			if (node_name == old_node_name && region->name == old_region->name && permutation->name == old_permutation->name)
			{
				result = rigid_body_index;
				break;
			}
		}
	}

	return result;
}

bool c_physics_model_engineer::preserve_old_nodes()
{
	match_assert(THIS_FILE, 2353, m_old_physics_model!=NULL);

	for (long old_node_index = 0; old_node_index < m_old_physics_model->nodes.count; old_node_index++)
	{
		s_physics_model_node *old_node = TAG_BLOCK_GET_ELEMENT(&m_old_physics_model->nodes, old_node_index, s_physics_model_node);
		bool found = false;

		for (long node_index = 0; node_index < m_physics_model->nodes.count; node_index++)
		{
			s_physics_model_node *node = TAG_BLOCK_GET_ELEMENT(&m_physics_model->nodes, node_index, s_physics_model_node);

			if (old_node->name == node->name)
			{
				node->flags = old_node->flags;
				found = true;
				break;
			}
		}

		if (!found)
		{
			error(_error_silent, c_string_resource(3415).c_str(), old_node->name != NONE ? c_string_resource(string_id_get_string_const(old_node->name)) : c_string_resource(3414)); // "### WARNING discarded unused old node ('%s')", "NONE"
		}
	}

	return true;
}

/* nobody calls it, the name is ours */
long c_physics_model_engineer::find_rigid_body_from_node(long node_index)
{
	long result = NONE;

	for (long rigid_body_index = 0; rigid_body_index < m_physics_model->rigid_bodies.count; rigid_body_index++)
	{
		s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&m_physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

		if (rigid_body->node_index == node_index)
		{
			result = rigid_body_index;
			break;
		}
	}

	return result;
}

static bool bulk_import_physics_model(wchar_t const *directory, wchar_t const *name, wchar_t const *message)
{
	wchar_t input_path[512];
	wchar_t *input_ptr[1];

	input_ptr[0] = input_path;
	csnzprintf(input_path, NUMBEROF(input_path), L"%s\\%s", directory, name);
	import_physics_model(input_ptr);

	return true;
}

void bulk_physics(wchar_t **arguments)
{
	bulk_import(arguments[0], bulk_import_physics_model);
}
