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
	real_matrix4x3 node_matrix;
	array_template<hkShape const *> shapes;
};

struct s_multi_sphere_blueprint
{
	array_template<hkVector4> m_points;
	short material_index;
	short node_index;
	char name[256];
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
	bool build_primitive(short shape_type, short shape_index, s_physics_model_primitive *primitive, char const *name, long parsed_material_index, long node_index, hkShape const *shape);
	bool build_primitive_mass_distribution(s_physics_model_primitive *primitive, hkShape const *shape);
	bool update_or_add_rigid_body_blueprint(long node_index, long region_index, long permutation_index, short shape_type, short shape_index);
	bool build_rigid_bodies();
	hkShape const *build_rigid_body_shape(s_rigid_body_blueprint const *rigid_body_blueprint, real_point3d *bounding_sphere_offset, real *bounding_sphere_radius, long *motion_type);
	bool build_node_constraint_edges();

	bool preserve_old_physics_model();
	bool preserve_old_phantom_types();
	bool preserve_old_materials();
	bool preserve_old_primitives();
	bool preserve_old_rigid_bodies();
	bool preserve_old_nodes();
	long find_rigid_body_from_old_rigid_body(long old_rigid_body_index);

	long find_or_add_material(char const *name);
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
static bool bulk_import_physics_model(char const *directory, char const *name, char const *message);
bool parse_region_and_permutation(char const *material, char *region_name, unsigned long region_name_size, char *permutation_name, unsigned long permutation_name_size);
long get_motion_type_for_shape(hkShape const *shape);
static void mark_connected_nodes(s_physics_model_definition *physics_model, unsigned long *connected_nodes_bit_vector, long node_index);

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

static bool region_name_greater_than(void const *a, void const *b, void const *user_data)
{
	s_physics_model_region const *region_a = (s_physics_model_region const *)a;
	s_physics_model_region const *region_b = (s_physics_model_region const *)b;

	return strcmp(string_id_get_string_const(region_a->name), string_id_get_string_const(region_b->name)) > 0;
}

bool parse_region_and_permutation(char const *material, char *region_name, unsigned long region_name_size, char *permutation_name, unsigned long permutation_name_size)
{
	char const *source = material;
	char permutationbuf[k_maximum_intermediate_material_name_length];
	char regionbuf[k_maximum_intermediate_material_name_length];
	char *region = regionbuf;
	char *permutation = permutationbuf;

	match_assert(THIS_FILE, 535, strlen(material)<=k_maximum_intermediate_material_name_length);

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

	csstrnzcpy(region_name, regionbuf[0] == 0 ? "default" : regionbuf, region_name_size);
	csstrnzcpy(permutation_name, permutationbuf[0] == 0 ? "default" : permutationbuf, permutation_name_size);

	return true;
}

long c_physics_model_engineer::find_or_add_material(char const *name)
{
	long material_index;

	for (material_index = 0; material_index < m_physics_model->materials.count; material_index++)
	{
		s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&m_physics_model->materials, material_index, s_physics_model_material);

		if (!strcmp(name, string_id_get_string_const(material->local_name)))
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

			material->local_name = string_id_new(name);
			match_assert(THIS_FILE, 598, material->global_name==_string_id_empty_string);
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

long get_motion_type_for_shape(hkShape const *shape)
{
	long motion_type = 2;

	match_assert(THIS_FILE, 1583, shape!=NULL);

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

static void mark_connected_nodes(s_physics_model_definition *physics_model, unsigned long *connected_nodes_bit_vector, long node_index)
{
	match_assert(THIS_FILE, 1780, physics_model!=NULL);
	match_assert(THIS_FILE, 1781, connected_nodes_bit_vector!=NULL);
	match_assert(THIS_FILE, 1782, IN_RANGE(node_index, 0, MAXIMUM_NODES_PER_MODEL-1));

	BIT_VECTOR_SET_FLAG(connected_nodes_bit_vector, node_index, true);

	for (long edge_index = 0; edge_index < physics_model->node_constraint_edges.count; edge_index++)
	{
		s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&physics_model->node_constraint_edges, edge_index, s_physics_model_node_constraint_edge);

		if (edge->node_index_a == node_index && edge->node_index_b != NONE)
		{
			match_assert(THIS_FILE, 1793, IN_RANGE(edge->node_index_b, 0, MAXIMUM_NODES_PER_MODEL-1));
			if (!BIT_VECTOR_TEST_FLAG(connected_nodes_bit_vector, edge->node_index_b))
			{
				mark_connected_nodes(physics_model, connected_nodes_bit_vector, edge->node_index_b);
			}
		}
		else if (edge->node_index_b == node_index && edge->node_index_a != NONE)
		{
			match_assert(THIS_FILE, 1803, IN_RANGE(edge->node_index_a, 0, MAXIMUM_NODES_PER_MODEL-1));
			if (!BIT_VECTOR_TEST_FLAG(connected_nodes_bit_vector, edge->node_index_a))
			{
				mark_connected_nodes(physics_model, connected_nodes_bit_vector, edge->node_index_a);
			}
		}
	}
}

bool c_physics_model_engineer::build_node_constraint_edges()
{
	bool success = true;

	{
		c_physics_model_constraint_bodies_iterator iterator(m_physics_model_index);

		while (iterator.get())
		{
			s_physics_model_constraint_bodies *bodies = iterator.get();

			if (bodies->node_index_a == bodies->node_index_b)
			{
				error(_error_silent, "### ERROR consraint %s is attached to the same node on both ends", string_id_get_string_const(bodies->name));
				return false;
			}

			iterator.next();
		}
	}

	{
		c_physics_model_constraint_bodies_iterator iterator(m_physics_model_index);

		while (iterator.get())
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
					error(_error_silent, "### ERROR could not add another constraint to rigid body edge");
					success = false;
				}
			}
			else
			{
				error(_error_silent, "### ERROR could not add another rigid body edge to phyiscs model");
				success = false;
			}

			iterator.next();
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

		if (object_space_rigid_body_count && object_space_rigid_body_count != m_physics_model->rigid_bodies.count)
		{
			error(_error_silent, "### ERROR this physics model is invalid.  Either all the rigid bodies should be attached to the object space (bang) node or none of them them should be.");
		}

		if (root_node_index != NONE)
		{
			unsigned long nodes_connected_to_lowest_simulated_node[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_NODES_PER_MODEL)];

			csmemset(nodes_connected_to_lowest_simulated_node, 0, sizeof(nodes_connected_to_lowest_simulated_node));
			mark_connected_nodes(m_physics_model, nodes_connected_to_lowest_simulated_node, root_node_index);

			for (long rigid_body_index = 0; rigid_body_index < m_physics_model->rigid_bodies.count; rigid_body_index++)
			{
				s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&m_physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

				if (rigid_body->node_index != NONE)
				{
					match_assert(THIS_FILE, 1972, IN_RANGE(rigid_body->node_index, 0, MAXIMUM_NODES_PER_MODEL-1));

					if (!BIT_VECTOR_TEST_FLAG(nodes_connected_to_lowest_simulated_node, rigid_body->node_index))
					{
						long edge_index = tag_block_add_element(&m_physics_model->node_constraint_edges);

						if (edge_index == NONE)
						{
							error(_error_silent, "### ERROR could not add another constraint to rigid body edge");
							return false;
						}

						s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&m_physics_model->node_constraint_edges, edge_index, s_physics_model_node_constraint_edge);

						edge->node_index_a = rigid_body->node_index;
						edge->node_index_b = (short)root_node_index;
						mark_connected_nodes(m_physics_model, nodes_connected_to_lowest_simulated_node, rigid_body->node_index);
					}
				}
			}
		}
	}

	return success;
}

bool c_physics_model_engineer::preserve_old_phantom_types()
{
	match_assert(THIS_FILE, 2074, m_old_physics_model!=NULL);

	progress_new("preserving old phantom types");

	if (m_old_physics_model->phantom_types.count > 0)
	{
		bool result = tag_block_resize(&m_physics_model->phantom_types, m_old_physics_model->phantom_types.count);

		match_assert(THIS_FILE, 2082, result);
		match_assert(THIS_FILE, 2083, m_physics_model->phantom_types.definition!=NULL);
		match_assert(THIS_FILE, 2084, m_physics_model->phantom_types.definition->current_field_set!=NULL);
		match_assert(THIS_FILE, 2085, sizeof(s_physics_model_phantom_type)==m_physics_model->phantom_types.definition->current_field_set->element_size);
		match_assert(THIS_FILE, 2086, m_physics_model->phantom_types.address!=NULL);
		match_assert(THIS_FILE, 2087, m_old_physics_model->phantom_types.address!=NULL);

		csmemcpy(m_physics_model->phantom_types.address, m_old_physics_model->phantom_types.address, m_old_physics_model->phantom_types.count * sizeof(s_physics_model_phantom_type));
	}

	progress_done();

	return true;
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
			error(_error_silent, "### WARNING discarded unused old material '%s' ('%s')", string_id_get_string_const(old_material->local_name), string_id_get_string_const(old_material->global_name));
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
							primitive->phantom_block_index = old_primitive->phantom_block_index;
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
	match_assert(THIS_FILE, 2287, m_old_physics_model!=NULL);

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
			error(_error_silent, "### WARNING discarded unused old node ('%s')", old_node->name != NONE ? string_id_get_string_const(old_node->name) : "NONE");
		}
	}

	return true;
}

bool c_physics_model_engineer::import_jma(s_file_reference *file, void *user_data)
{
	c_physics_model_engineer *engineer = (c_physics_model_engineer *)user_data;
	intermediate_animation *animation = intermediate_animation_new_from_jma(file);

	if (animation)
	{
		if (global_version_number >= 16394 && animation->actors.count == 1)
		{
			intermediate_animation_actor *actor = animation->actors.get_element(0);

			if ((unsigned long)actor->frames.count > 1 && actor->nodes.count == engineer->m_physics_model->nodes.count)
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

					for (long frame_index = 0; (unsigned long)frame_index < actor->frames.count; frame_index++)
					{
						intermediate_animation_frame_node *frame_node = actor->frames.get_element(frame_index)->nodes.get_element(node_index);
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
							t_value = curve_length > 0.001f ? distance / curve_length : (real)point_index / (real)(curve->points.count - 1);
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

	return true;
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

bool c_physics_model_engineer::add_hinge_constraints()
{
	bool success = true;

	for (long constraint_index = 0; (unsigned long)constraint_index < m_geometry->hinge_constraints.count; constraint_index++)
	{
		intermediate_hinge_constraint const *source = m_geometry->hinge_constraints.get_element(constraint_index);

		if (source->is_limited)
		{
			long index = tag_block_add_element(&m_physics_model->limited_hinge_constraints);

			if (index == NONE)
			{
				error(_error_silent, "### ERROR couldn't another limited hinge constraint to physics model, exeeded maximum count");
				success = false;
				break;
			}

			s_physics_model_limited_hinge_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&m_physics_model->limited_hinge_constraints, index, s_physics_model_limited_hinge_constraint);

			constraint->bodies.name = string_id_new(source->name);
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
			long index = tag_block_add_element(&m_physics_model->hinge_constraints);

			if (index == NONE)
			{
				error(_error_silent, "### ERROR couldn't another hinge constraint to physics model, exeeded maximum count");
				success = false;
				break;
			}

			s_physics_model_hinge_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&m_physics_model->hinge_constraints, index, s_physics_model_hinge_constraint);

			constraint->bodies.name = string_id_new(source->name);
			constraint->bodies.node_index_a = (short)source->node_index_a;
			constraint->bodies.node_index_b = (short)source->node_index_b;
			matrix4x3_from_orientation(&constraint->bodies.transform_a, &source->orientation_a);
			matrix4x3_from_orientation(&constraint->bodies.transform_b, &source->orientation_b);
		}
	}

	return success;
}

bool c_physics_model_engineer::add_ragdoll_constraints()
{
	bool success = true;

	for (long constraint_index = 0; (unsigned long)constraint_index < m_geometry->ragdoll_constraints.count; constraint_index++)
	{
		intermediate_ragdoll_constraint const *source = m_geometry->ragdoll_constraints.get_element(constraint_index);
		long index = tag_block_add_element(&m_physics_model->ragdoll_constraints);

		if (index == NONE)
		{
			error(_error_silent, "### ERROR couldn't another ragdoll constraints to physics model, exeeded maximum count");
			success = false;
				break;
		}

		s_physics_model_ragdoll_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&m_physics_model->ragdoll_constraints, index, s_physics_model_ragdoll_constraint);

		constraint->bodies.name = string_id_new(source->name);
		constraint->pad = 0;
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

	return success;
}

bool c_physics_model_engineer::add_point_to_point_constraints()
{
	bool success = true;

	for (long constraint_index = 0; (unsigned long)constraint_index < m_geometry->point_to_point_constraints.count; constraint_index++)
	{
		intermediate_point_to_point_constraint const *source = m_geometry->point_to_point_constraints.get_element(constraint_index);

		if (!source->constraint_type)
		{
			long index = tag_block_add_element(&m_physics_model->ball_and_socket_constraints);

			if (index == NONE)
			{
				error(_error_silent, "### ERROR couldn't another ball socket constraint to physics model, exeeded maximum count");
				success = false;
				break;
			}

			s_physics_model_ball_and_socket_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&m_physics_model->ball_and_socket_constraints, index, s_physics_model_ball_and_socket_constraint);

			constraint->bodies.name = string_id_new(source->name);
			constraint->bodies.node_index_a = (short)source->node_index_a;
			constraint->bodies.node_index_b = (short)source->node_index_b;
			matrix4x3_from_orientation(&constraint->bodies.transform_a, &source->orientation_a);
			matrix4x3_from_orientation(&constraint->bodies.transform_b, &source->orientation_b);
		}
		else
		{
			real spring_length = source->spring_length * 0.01f;

			if (spring_length >= 0.01f)
			{
				long index = tag_block_add_element(&m_physics_model->stiff_spring_constraints);

				if (index == NONE)
				{
					error(_error_silent, "### ERROR couldn't another stiff spring constraints to physics model, exeeded maximum count");
					success = false;
					break;
				}

				s_physics_model_stiff_spring_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&m_physics_model->stiff_spring_constraints, index, s_physics_model_stiff_spring_constraint);

				constraint->bodies.name = string_id_new(source->name);
				constraint->bodies.node_index_a = (short)source->node_index_a;
				constraint->bodies.node_index_b = (short)source->node_index_b;
				matrix4x3_from_orientation(&constraint->bodies.transform_a, &source->orientation_a);
				matrix4x3_from_orientation(&constraint->bodies.transform_b, &source->orientation_b);
				constraint->spring_length = spring_length;
			}
			else
			{
				error(_error_silent, "### ERROR stiff spring constraint %s has a spring length of %f, must be at least %f", source->name, spring_length, 0.01f);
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

	for (long constraint_index = 0; (unsigned long)constraint_index < m_geometry->prismatic_constraints.count; constraint_index++)
	{
		intermediate_prismatic_constraint const *source = m_geometry->prismatic_constraints.get_element(constraint_index);
		long index = tag_block_add_element(&m_physics_model->prismatic_constraints);

		if (index == NONE)
		{
			error(_error_silent, "### ERROR couldn't another prismatic constraints to physics model, exceeded maximum count");
			success = false;
				break;
		}

		s_physics_model_prismatic_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&m_physics_model->prismatic_constraints, index, s_physics_model_prismatic_constraint);

		constraint->bodies.name = string_id_new(source->name);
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
			constraint->min_limit = -FLT_MAX;
			constraint->max_limit = FLT_MAX;
		}
	}

	return success;
}

bool c_physics_model_engineer::preserve_old_rigid_bodies()
{
	unsigned long unused_rigid_bodies[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_rigid_bodies_per_physics_model)];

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
					rigid_body->center_of_mass_offset = old_rigid_body->center_of_mass_offset;
					rigid_body->rigid_body_size = old_rigid_body->rigid_body_size;
					rigid_body->inertia_tensor_scale = old_rigid_body->inertia_tensor_scale;
					rigid_body->no_phantom_power_version_rigid_body_index = (short)find_rigid_body_from_old_rigid_body(old_rigid_body->no_phantom_power_version_rigid_body_index);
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

bool c_physics_model_engineer::preserve_old_physics_model()
{
	bool success = true;

	if (m_old_physics_model)
	{
		m_physics_model->flags = m_old_physics_model->flags;
		m_physics_model->mass = m_old_physics_model->mass;
		m_physics_model->high_frequency_deactivator_scale = m_old_physics_model->high_frequency_deactivator_scale;
		m_physics_model->low_frequency_deactivator_scale = m_old_physics_model->low_frequency_deactivator_scale;

		success = preserve_old_phantom_types() &&
			preserve_old_materials() &&
			preserve_old_primitives() &&
			preserve_old_rigid_bodies() &&
			preserve_old_nodes();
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

	qsort_elements(m_physics_model->regions.address, m_physics_model->regions.count, sizeof(s_physics_model_region), region_name_greater_than, NULL);

	for (long material_index = 0; material_index < m_parsed_materials.count; material_index++)
	{
		s_parsed_material *parsed_material = m_parsed_materials.get_element(material_index);

		parsed_material->region_index = find_or_add_region(parsed_material->region_name);
	}

	progress_done();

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

	match_assert(THIS_FILE, 1101, polyhedron_shape->m_rotatedVertices.useInternalStorage(polyhedron_shape->m_rotatedVertices.getSize())==polyhedron_shape->m_rotatedVertices.usesInternalStorage());

	if (!polyhedron_shape->m_rotatedVertices.usesInternalStorage())
	{
		long vertex_count = polyhedron_shape->m_rotatedVertices.getSize();
		long first_vertex_index = m_physics_model->polyhedron_vertices.count;

		if (!tag_block_resize(&m_physics_model->polyhedron_vertices, first_vertex_index + vertex_count))
		{
			error(_error_silent, "### ERROR couldn't add %d vertices for polyhedron '%s'", vertex_count, string_id_get_string_const(polyhedron->name));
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
	hkConvexVerticesShape *polyhedron_shape = &polyhedron->polyhedron_shape;
	long plane_count = polyhedron_shape->m_planeEquations.getSize();
	long first_plane_index = m_physics_model->polyhedron_planes.count;

	if (!tag_block_resize(&m_physics_model->polyhedron_planes, first_plane_index + plane_count))
	{
		error(_error_silent, "### ERROR couldn't add %d planes for polyhedron '%s'", plane_count, string_id_get_string_const(polyhedron->name));

		return false;
	}

	hkArray<hkVector4> plane_equations(TAG_BLOCK_GET_ELEMENT(&m_physics_model->polyhedron_planes, first_plane_index, hkVector4), plane_count, plane_count);

	hkArray<hkVector4>::copy(plane_equations.begin(), polyhedron_shape->m_planeEquations.begin(), plane_count);
	hkArray<hkVector4> &shape_plane_equations = polyhedron_shape->m_planeEquations;
	plane_equations.swap(shape_plane_equations);

	return true;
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

	match_assert(THIS_FILE, 1752, list_shape->m_childInfo.useInternalStorage(list_shape->m_childInfo.getSize())==list_shape->m_childInfo.usesInternalStorage());

	if (!list_shape->m_childInfo.usesInternalStorage())
	{
		long child_count = list_shape->m_childInfo.getSize();
		long first_child_index = m_physics_model->list_shapes.count;

		if (!tag_block_resize(&m_physics_model->list_shapes, first_child_index + child_count))
		{
			error(_error_silent, "### ERROR couldn't add %d child shapes for list", child_count);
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

hkShape const *c_physics_model_engineer::build_rigid_body_shape(s_rigid_body_blueprint const *rigid_body_blueprint, real_point3d *bounding_sphere_offset, real *bounding_sphere_radius, long *motion_type)
{
	hkShape const *result = invalid_shape;

	match_assert(THIS_FILE, 1606, bounding_sphere_offset!=NULL);
	match_assert(THIS_FILE, 1607, bounding_sphere_radius!=NULL);
	match_assert(THIS_FILE, 1608, motion_type!=NULL);
	match_assert(THIS_FILE, 1609, rigid_body_blueprint->shapes.count>0);

	if (rigid_body_blueprint->shapes.count == 1)
	{
		hkShape const *shape;
		short shape_type;
		short shape_index;

		result = *rigid_body_blueprint->shapes.get_element(0);
		shape_type = shape_type_from_pointer(result);
		shape_index = shape_index_from_pointer(result);
		shape = physics_model_get_shape_from_type_and_index(m_physics_model, shape_type, shape_index);

		if (shape->getType() == HK_SHAPE_TRANSFORM)
		{
			real_matrix4x3 matrix;

			matrix4x3_from_hkTransform(&matrix, &((hkTransformShape *)shape)->getTransform());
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
			error(_error_silent, "couldn't add list for rigid body");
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
					match_vassert(THIS_FILE, 1674, mopp_code, "havok couldn't create mopp code for list");

					if (mopp_code_data_add_mopp_code(&m_physics_model->mopp_codes, mopp_code) == NONE)
					{
						error(_error_silent, "couldn't add mopp code for rigid body");
					}
					else
					{
						long mopp_index = tag_block_add_element(&m_physics_model->mopps);

						if (mopp_index == NONE)
						{
							error(_error_silent, "couldn't add mopp for rigid body");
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
				error(_error_silent, "rigid body has invalid shape");
				success = false;
				break;
			}

			matrix4x3_transform_point(&rigid_body_blueprint->node_matrix, &bounding_sphere_offset, &rigid_body->bounding_sphere_model_position);
			rigid_body->bounding_sphere_radius = bounding_sphere_radius;
			rigid_body->motion_type = (short)motion_type;

			{
				s_physics_model_region *region = TAG_BLOCK_GET_ELEMENT(&m_physics_model->regions, rigid_body->region_index, s_physics_model_region);
				s_physics_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, rigid_body->permutation_index, s_physics_model_permutation);
				long index = tag_block_add_element(&permutation->rigid_body_indices);

				if (index == NONE)
				{
					error(_error_silent, "couldn't add rigid body (node #%d) to region '%s' permutation '%s'", rigid_body->node_index, rigid_body->region_index, rigid_body->permutation_index);
					success = false;
					break;
				}

				*TAG_BLOCK_GET_ELEMENT(&permutation->rigid_body_indices, index, short) = (short)rigid_body_index;
			}
		}
	}

	progress_done();

	return success;
}

bool c_physics_model_engineer::build(s_file_reference *directory)
{
	bool success;

	if (tag_import_check_previous_version(&m_physics_model->import_info) &&
		tool_import_files_needed(&m_physics_model->import_info, physics_model_import_definitions, NUMBEROF(physics_model_import_definitions), directory) &&
		tag_import_begin(&m_physics_model->import_info) &&
		use_import_definitions(physics_model_import_definitions, NUMBEROF(physics_model_import_definitions), directory, this, false))
	{
		physics_model_fixup(m_physics_model_index, false);

		success = build_rigid_bodies() &&
			build_node_constraint_edges() &&
			preserve_old_physics_model() &&
			m_report_state.write_to_tag(false, &m_physics_model->errors);
	}
	else
	{
		success = false;
	}
	tag_import_end(&m_physics_model->import_info);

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

		if (node_index != NONE)
		{
			intermediate_node const *node = m_geometry->nodes.get_element(node_index);
			real_orientation orientation = node->orientation;

			for (long parent_node_index = node->parent_node_index; parent_node_index != NONE; parent_node_index = node->parent_node_index)
			{
				node = m_geometry->nodes.get_element(parent_node_index);
				orientations_multiply(&node->orientation, &orientation, &orientation);
			}

			matrix4x3_from_orientation(&rigid_body_blueprint->node_matrix, &orientation);
		}
		else
		{
			rigid_body_blueprint->node_matrix = *global_identity4x3;
		}
	}

	match_assert(THIS_FILE, 1269, rigid_body_blueprint!=NULL);

	rigid_body_blueprint->shapes.new_element() = shape_pointer_from_type_and_index(shape_type, shape_index);

	return true;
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

c_physics_model_engineer::c_physics_model_engineer(long physics_model_index, long old_physics_model_index, bool verbose) :
	m_physics_model_index(physics_model_index),
	m_physics_model(physics_model_definition_get(physics_model_index)),
	m_old_physics_model(old_physics_model_index != NONE ? physics_model_definition_get(old_physics_model_index) : NULL),
	m_verbose(verbose),
	m_report_state(verbose),
	m_geometry(NULL)
{
}

bool c_physics_model_engineer::add_spheres()
{
	bool success = true;

	progress_new("adding spheres");

	char const *error_string = NULL;

	for (long sphere_index = 0; !error_string && sphere_index < m_geometry->spheres.count; sphere_index++)
	{
		intermediate_sphere const *source_sphere = m_geometry->spheres.get_element(sphere_index);

		progress_update(sphere_index, m_geometry->spheres.count);

		if (source_sphere->radius > 0.0f)
		{
			long selected_multi_sphere_blueprint_index = m_multi_sphere_blueprints.new_element_index();
			s_multi_sphere_blueprint *new_blueprint = m_multi_sphere_blueprints.get_element(selected_multi_sphere_blueprint_index);

			new_blueprint->material_index = (short)source_sphere->material_index;
			new_blueprint->node_index = (short)source_sphere->node_index;
			csstrnzcpy(new_blueprint->name, source_sphere->name, sizeof(new_blueprint->name));

			match_assert(THIS_FILE, 726, selected_multi_sphere_blueprint_index != NONE);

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

			match_vassert(THIS_FILE, 755, multi_sphere_blueprint->m_points.count == 1, "we don't yet support multispheres, why did this happen?");

			if (multi_sphere_blueprint->m_points.count == 1)
			{
				if (!tag_block_resize(&m_physics_model->spheres, m_physics_model->spheres.count + 1))
				{
					error(_error_silent, "### ERROR couldn't add sphere");
					success = false;
					break;
				}

				s_physics_model_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&m_physics_model->spheres, m_physics_model->spheres.count - 1, s_physics_model_sphere);
				real_matrix4x3 matrix = *global_identity4x3;
				hkVector4 const *point = multi_sphere_blueprint->m_points.get_element(0);

				real_point3d_from_hkVector4(&matrix.position, point);
				new(&sphere->sphere_shape) hkSphereShape((*point)(3));
				new(&sphere->transform_shape) hkTransformShape(&sphere->sphere_shape);
				sphere->sphere_shape.removeReference();
				hkTransform_from_matrix4x3(&sphere->transform_shape.getTransform(), &matrix);

				if (!csstricmp(multi_sphere_blueprint->name, "null"))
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
			else
			{
				match_assert(THIS_FILE, 795, multi_sphere_blueprint->m_points.count > 1);

				if (!tag_block_resize(&m_physics_model->multi_spheres, m_physics_model->multi_spheres.count + 1))
				{
					error(_error_silent, "### ERROR couldn't add multisphere");
					success = false;
					break;
				}

				s_physics_model_multi_sphere *multi_sphere = TAG_BLOCK_GET_ELEMENT(&m_physics_model->multi_spheres, m_physics_model->multi_spheres.count - 1, s_physics_model_multi_sphere);

				hkVector4 const *points = multi_sphere_blueprint->m_points.get_elements();
				long point_count = multi_sphere_blueprint->m_points.count;

				new(&multi_sphere->multi_sphere_shape) c_multi_sphere_shape(points, point_count);

				if (!csstricmp(multi_sphere_blueprint->name, "null"))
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

	progress_done();

	return success;
}

bool c_physics_model_engineer::add_pills()
{
	bool success = true;

	progress_new("adding pills");

	for (long pill_index = 0; pill_index < m_geometry->capsules.count; pill_index++)
	{
		if (!tag_block_resize(&m_physics_model->pills, m_physics_model->pills.count + 1))
		{
			error(_error_silent, "### ERROR couldn't add %d pills (%d)", m_geometry->capsules.count, m_physics_model->pills.count);
			success = false;
			break;
		}

		s_physics_model_pill *pill = TAG_BLOCK_GET_ELEMENT(&m_physics_model->pills, m_physics_model->pills.count - 1, s_physics_model_pill);
		intermediate_capsule const *source_pill = m_geometry->capsules.get_element(pill_index);
		real_matrix4x3 matrix;
		real_point3d bottom;
		real_point3d top;
		hkVector4 bottom_vector;
		hkVector4 top_vector;

		progress_update(pill_index, m_geometry->capsules.count);

		matrix4x3_from_orientation(&matrix, &source_pill->orientation);
		hkVector4_from_real_point3d(&bottom_vector, point_from_line3d(&matrix.position, &matrix.up, source_pill->radius, &bottom));
		hkVector4_from_real_point3d(&top_vector, point_from_line3d(&bottom, &matrix.up, source_pill->height, &top));
		new(&pill->pill_shape) hkCapsuleShape(bottom_vector, top_vector, source_pill->radius);

		if (!csstricmp(source_pill->name, "null"))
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

	progress_done();

	return success;
}

bool c_physics_model_engineer::add_boxes()
{
	bool success = true;

	progress_new("adding boxes");

	for (long box_index = 0; box_index < m_geometry->boxes.count; box_index++)
	{
		if (!tag_block_resize(&m_physics_model->boxes, m_physics_model->boxes.count + 1))
		{
			error(_error_silent, "### ERROR couldn't add %d boxes (%d)", m_geometry->boxes.count, m_physics_model->boxes.count);
			success = false;
			break;
		}

		s_physics_model_box *box = TAG_BLOCK_GET_ELEMENT(&m_physics_model->boxes, m_physics_model->boxes.count - 1, s_physics_model_box);
		intermediate_box const *source_box = m_geometry->boxes.get_element(box_index);
		real_matrix4x3 matrix;

		progress_update(box_index, m_geometry->boxes.count);

		new(&box->box_shape) hkBoxShape(hkVector4(source_box->width * 0.5f, source_box->length * 0.5f, source_box->height * 0.5f));
		new(&box->transform_shape) hkTransformShape(&box->box_shape);
		box->box_shape.setRadius(0.0f);
		box->box_shape.removeReference();

		matrix4x3_from_orientation(&matrix, &source_box->orientation);
		hkTransform_from_matrix4x3(&box->transform_shape.getTransform(), &matrix);

		if (!csstricmp(source_box->name, "null"))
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
			hkVector4 vertex0;
			hkVector4 vertex1;
			hkVector4 vertex2;

			matrix4x3_from_orientation(&matrix, &convex_shape->orientation);
			hkVector4_from_real_point3d(&vertex0, matrix4x3_transform_point(&matrix, convex_shape->points.get_element(0), &point));
			hkVector4_from_real_point3d(&vertex1, matrix4x3_transform_point(&matrix, convex_shape->points.get_element(1), &point));
			hkVector4_from_real_point3d(&vertex2, matrix4x3_transform_point(&matrix, convex_shape->points.get_element(2), &point));

			new(&triangle->triangle_shape) hkTriangleShape(vertex0, vertex1, vertex2);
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
		error(_error_silent, "couldn't add polyhedron '%s'", convex_shape->name);
		success = false;
	}
	else
	{
		s_physics_model_polyhedron *polyhedron = TAG_BLOCK_GET_ELEMENT(&m_physics_model->polyhedra, polyhedron_index, s_physics_model_polyhedron);
		hkConvexVerticesShapeCinfo construction_info;
		array_template<real_point3d> points;
		real_matrix4x3 matrix;

		points.resize(convex_shape->points.count);
		matrix4x3_from_orientation(&matrix, &convex_shape->orientation);
		matrix4x3_transform_points(&matrix, points.count, convex_shape->points.get_elements(), points.get_elements());

		if (!hkGeometryUtil::computePlanesFromVertices((float const *)points.get_elements(), points.count, sizeof(real_point3d), construction_info.m_planeEquations, construction_info.m_vertices))
		{
			error(_error_silent, "couldn't compute convex hull for polyhedron '%s'", convex_shape->name);
			success = false;
		}
		else
		{
			new(&polyhedron->polyhedron_shape) hkConvexVerticesShape(construction_info);
			polyhedron->polyhedron_shape.setRadius(0.0f);

			success = build_primitive(_physics_shape_type_polyhedron, (short)polyhedron_index, polyhedron, convex_shape->name, convex_shape->material_index, convex_shape->node_index, &polyhedron->polyhedron_shape) &&
				build_polyhedron_vertices(polyhedron) &&
				build_polyhedron_planes(polyhedron);
		}
	}

	return success;
}

void import_physics_model(char **arguments)
{
	s_file_reference jms_directory;
	char physics_model_path[256];
	char physics_model_name[256];

	tool_progress_set_persistent(false);

	bool allocator_was_initialized = havok_memory_allocator_is_initialized();
	bool update_memory_was_initialized = is_havok_update_memory_initialized();
	e_memory_allocator_type active_allocator = allocator_was_initialized ? havok_get_active_memory_allocator() : _memory_allocator_type_none;

	if (update_memory_was_initialized)
	{
		havok_memory_update_dispose();
	}
	if (allocator_was_initialized)
	{
		havok_set_active_memory_allocator(_memory_allocator_type_system);
	}
	else
	{
		havok_memory_temporary_initialize_system_allocator();
	}
	havok_prepare_fpu_for_update();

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

	havok_restore_fpu_from_update();

	if (allocator_was_initialized)
	{
		havok_set_active_memory_allocator(active_allocator);
	}
	else
	{
		havok_memory_temporary_dispose_system_allocator();
	}
	if (update_memory_was_initialized)
	{
		havok_memory_update_initialize();
	}
}

static bool bulk_import_physics_model(char const *directory, char const *name, char const *message)
{
	char path[512];
	char *arguments = path;

	csnzprintf(path, sizeof(path), "%s\\%s", directory, name);
	import_physics_model(&arguments);

	return true;
}

void bulk_physics(char **arguments)
{
	bulk_import(arguments[0], bulk_import_physics_model);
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
			break;
		}

		if (csstricmp(convex_shape->name, "null"))
		{
			if (convex_shape->points.count == 3)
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
	}

	progress_done();

	return success;
}

bool c_physics_model_engineer::import_geometry(intermediate_geometry *geometry)
{
	bool success;

	match_assert(THIS_FILE, 364, m_geometry==NULL);
	match_assert(THIS_FILE, 365, geometry);

	m_geometry = geometry;
	success = add_or_verify_nodes() &&
		add_materials_regions_and_permutations() &&
		add_spheres() &&
		add_pills() &&
		add_boxes() &&
		add_triangles_and_polyhedra() &&
		add_hinge_constraints() &&
		add_ragdoll_constraints() &&
		add_point_to_point_constraints() &&
		add_prismatic_constraints();
	m_geometry = NULL;

	return success;
}

bool c_physics_model_engineer::import_jms(s_file_reference *file, void *user_data)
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
