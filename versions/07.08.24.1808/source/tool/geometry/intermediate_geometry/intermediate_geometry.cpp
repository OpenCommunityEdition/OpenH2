/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "tag_files/tag_import_definitions.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/skeletons/intermediate_skeleton.h"
#include "tool/tool.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\intermediate_geometry\\intermediate_geometry.cpp"

static real const k_maximum_vertex_position = 1000000.0f;
static real const k_maximum_vertex_texcoord = 1000.0f;

/* ---------- macros */

#define ADD_POINT_TO_NODE_BOUNDS(node, point) \
	(node)->bounds_minimum.x = MIN((node)->bounds_minimum.x, (point)->x); \
	(node)->bounds_minimum.y = MIN((node)->bounds_minimum.y, (point)->y); \
	(node)->bounds_minimum.z = MIN((node)->bounds_minimum.z, (point)->z); \
	(node)->bounds_maximum.x = MAX((node)->bounds_maximum.x, (point)->x); \
	(node)->bounds_maximum.y = MAX((node)->bounds_maximum.y, (point)->y); \
	(node)->bounds_maximum.z = MAX((node)->bounds_maximum.z, (point)->z)

/* ---------- types */

struct intermediate_geometry_import_data
{
	bool verbose;
	connected_geometry *geometry;
	tag_block *import_info;
	connected_geometry_load_parameters parameters;
};

struct intermediate_geometry_enumerate_data
{
	error_report_state *error_state;
	bool verbose;
	intermediate_geometry_callback callback;
	void *user_data;
};

/* ---------- prototypes */

static bool intermediate_geometry_import_jms(s_file_reference *file, void *user_data);
static bool intermediate_geometry_enumerate_jms(s_file_reference *file, void *user_data);

/* ---------- globals */

import_definition intermediate_geometry_import_definitions[] =
{
	{ "jms", intermediate_geometry_import_jms }
};

short const k_intermediate_geometry_import_definition_count = NUMBEROF(intermediate_geometry_import_definitions);

import_definition intermediate_geometry_enumerate_definitions[] =
{
	{ "jms", intermediate_geometry_enumerate_jms }
};

/* ---------- code */

intermediate_geometry::intermediate_geometry()
{
	reset();
}

intermediate_geometry::intermediate_geometry(error_report_state *error_state, unsigned long flags)
{
	reset();
	setup(error_state, flags);
}

void intermediate_geometry::reset()
{
	csstrnzcpy(name, L"", NUMBEROF(name));
	file_reference_create(&file, 0);
	csmemset(&bounding_sphere, 0, sizeof(bounding_sphere));
	node_checksum = NONE;
	version = NONE;
	flags = 0;
	error_state = NULL;
}

void intermediate_geometry::setup(error_report_state *error_state, unsigned long flags)
{
	match_assert(THIS_FILE, 116, VALID_BITS(flags, NUMBER_OF_INTERMEDIATE_GEOMETRY_FLAGS));
	match_assert(THIS_FILE, 117, error_state);

	this->flags = flags;
	this->error_state = error_state;
}

intermediate_geometry::~intermediate_geometry()
{
	materials.clear();
	nodes.clear();
	markers.clear();
	vertices.clear();
	triangles.clear();
}

bool intermediate_geometry::parse_jms(s_file_reference *file)
{
	bool success = true;

	char name_char[k_maximum_filename_length];

	file_reference_copy(&this->file, file);
	file_reference_get_name(&this->file, FLAG(_name_filename_bit), name_char);
	if (!MultiByteToWideChar(CP_UTF8, 0, name_char, -1, name, NUMBEROF(name)))
	{
		match_assert(THIS_FILE, 136, false);
	}
	_wcslwr_s(name, NUMBEROF(name));

	success = success && parse();
	if (success)
	{
		fix();
		assert_is_valid();
	}

	return success;
}

void intermediate_geometry::fix()
{
	fix_nodes();
	compute_node_bounds();
	if (!TEST_FLAG(flags, _intermediate_geometry_nodes_only_bit))
	{
		fix_materials();
		fix_markers();
		fix_vertices();
		fix_triangles();
	}
}

void intermediate_geometry::fix_orientations()
{
	long node_index;

	for (node_index = nodes.count - 1; node_index >= 0; node_index--)
	{
		intermediate_node *node = &nodes.elements[node_index];

		if (node->parent_node_index != NONE)
		{
			intermediate_node const *parent_node = &nodes.elements[node->parent_node_index];
			real_orientation parent_to_world;

			orientation_inverse(&parent_node->orientation, &parent_to_world);
			orientations_multiply(&parent_to_world, &node->orientation, &node->orientation);
		}
	}
}

inline void intermediate_geometry::remap_node_index(long *node_index, array_template<long> const *node_remap) const
{
	if (*node_index != NONE && nodes.is_valid_index(*node_index))
	{
		*node_index = node_remap->element(*node_index);
	}
}

void intermediate_geometry::remap_node_indices(array_template<long> const *node_remap)
{
	for (long index = 0; index < markers.count; index++)
	{
		intermediate_marker *marker = markers.get_element(index);

		remap_node_index(&marker->node_index, node_remap);
	}

	for (long index = 0; index < vertices.count; index++)
	{
		intermediate_vertex *vertex = vertices.get_element(index);
		for (long node_num = 0; node_num < MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX; node_num++)
		{
			remap_node_index(&vertex->node_indices[node_num], node_remap);
		}
	}

	for (long index = 0; index < spheres.count; index++)
	{
		intermediate_sphere *sphere = spheres.get_element(index);

		remap_node_index(&sphere->node_index, node_remap);
	}

	for (long index = 0; index < boxes.count; index++)
	{
		intermediate_box *box = boxes.get_element(index);

		remap_node_index(&box->node_index, node_remap);
	}

	for (long index = 0; index < capsules.count; index++)
	{
		intermediate_capsule *capsule = capsules.get_element(index);

		remap_node_index(&capsule->node_index, node_remap);
	}

	for (long index = 0; index < convex_shapes.count; index++)
	{
		intermediate_convex_shape *convex_shape = convex_shapes.get_element(index);

		remap_node_index(&convex_shape->node_index, node_remap);
	}

	for (long index = 0; index < hinge_constraints.count; index++)
	{
		intermediate_hinge_constraint *constraint = hinge_constraints.get_element(index);

		remap_node_index(&constraint->node_index_a, node_remap);
		remap_node_index(&constraint->node_index_b, node_remap);
	}

	for (long index = 0; index < ragdoll_constraints.count; index++)
	{
		intermediate_ragdoll_constraint *constraint = ragdoll_constraints.get_element(index);

		remap_node_index(&constraint->node_index_a, node_remap);
		remap_node_index(&constraint->node_index_b, node_remap);
	}

	for (long index = 0; index < point_to_point_constraints.count; index++)
	{
		intermediate_point_to_point_constraint *constraint = point_to_point_constraints.get_element(index);

		remap_node_index(&constraint->node_index_a, node_remap);
		remap_node_index(&constraint->node_index_b, node_remap);
	}

	for (long index = 0; index < prismatic_constraints.count; index++)
	{
		intermediate_prismatic_constraint *constraint = prismatic_constraints.get_element(index);

		remap_node_index(&constraint->node_index_a, node_remap);
		remap_node_index(&constraint->node_index_b, node_remap);
	}
}

void intermediate_geometry::compute_node_bounds()
{
	if (nodes.count > 0)
	{
		long node_index;
		real_orientation *absolute_orientations = new real_orientation[nodes.count];

		for (node_index = 0; node_index < nodes.count; node_index++)
		{
			intermediate_node *node = nodes.get_element(node_index);
			long child_node_index;

			if (node->parent_node_index != NONE && format.worldspace_nodes)
			{
				orientations_multiply(&absolute_orientations[node->parent_node_index], &node->orientation, &absolute_orientations[node_index]);
			}
			else
			{
				absolute_orientations[node_index] = node->orientation;
			}

			set_real_point3d(&node->bounds_minimum, REAL_MAX, REAL_MAX, REAL_MAX);
			set_real_point3d(&node->bounds_maximum, REAL_MIN, REAL_MIN, REAL_MIN);

			for (child_node_index = node->first_child_node_index; child_node_index != NONE; )
			{
				intermediate_node const *child_node = nodes.get_element(child_node_index);

				ADD_POINT_TO_NODE_BOUNDS(node, &child_node->orientation.translation);
				child_node_index = child_node->next_sibling_node_index;
			}
		}

		for (long marker_index = 0; marker_index < markers.count; marker_index++)
		{
			intermediate_marker *marker = markers.get_element(marker_index);

			if (marker->node_index != NONE)
			{
				intermediate_node *node;

				/* does nothing, also in the original: for a breakpoint? */
				if (marker->node_index == 6)
				{
					marker->node_index = 6;
				}

				node = nodes.get_element(marker->node_index);
				ADD_POINT_TO_NODE_BOUNDS(node, &marker->orientation.translation);
			}
		}

		for (long vertex_index = 0; vertex_index < vertices.count; vertex_index++)
		{
			intermediate_vertex *vertex = vertices.get_element(vertex_index);
			for (long node_num = 0; node_num < MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX; node_num++)
			{
				if (vertex->node_indices[node_num] != NONE)
				{
					real_matrix4x3 node_matrix;
					real_point3d node_point;
					intermediate_node *node;

					matrix4x3_from_orientation(&node_matrix, &absolute_orientations[vertex->node_indices[node_num]]);
					matrix4x3_inverse_transform_point(&node_matrix, &vertex->position, &node_point);
					node = nodes.get_element(vertex->node_indices[node_num]);

					/* as above */
					if (vertex->node_indices[node_num] == 6)
					{
						vertex->node_indices[node_num] = 6;
					}

					ADD_POINT_TO_NODE_BOUNDS(node, &node_point);
				}
			}
		}

		for (node_index = 0; node_index < nodes.count; node_index++)
		{
			intermediate_node *node = nodes.get_element(node_index);

			if (node->bounds_minimum.x > node->bounds_maximum.x ||
				node->bounds_minimum.y > node->bounds_maximum.y ||
				node->bounds_minimum.z > node->bounds_maximum.z)
			{
				set_real_point3d(&node->bounds_minimum, -_real_epsilon, -_real_epsilon, -_real_epsilon);
				set_real_point3d(&node->bounds_maximum, _real_epsilon, _real_epsilon, _real_epsilon);
			}
		}

		delete [] absolute_orientations;
	}
}

void intermediate_geometry::fix_nodes()
{
	if (nodes.count > 0)
	{
		intermediate_skeleton skeleton;
		long node_index;

		skeleton.create(nodes.elements, nodes.size());
		skeleton.process_sorted_order();
		skeleton.apply_node_remap(nodes.elements, nodes.size());
		node_checksum = skeleton.get_checksum();

		if (format.worldspace_nodes)
		{
			fix_orientations();
		}
		remap_node_indices(&skeleton.original_to_sorted_indices);

		for (node_index = 0; node_index < nodes.count; node_index++)
		{
			intermediate_node *node = nodes.get_element(node_index);

			if (!valid_real_orientation(&node->orientation))
			{
				match_report_warning(THIS_FILE, 196)(error_state, "*node had bad orientation",
					"JMS '%s' node '%s' had bad orientation", name, node->name);
				node->orientation = *global_identity_orientation;
			}
			node->orientation.scale = 1.0f;
		}
	}
}

void intermediate_geometry::fix_markers()
{
	long marker_index;

	for (marker_index = 0; marker_index < markers.count; marker_index++)
	{
		intermediate_marker *marker = markers.get_element(marker_index);

		if (!nodes.is_valid_index(marker->node_index))
		{
			match_report_warning(THIS_FILE, 478)(error_state, "*marker had invalid node index",
				"JMS '%s' marker '%s' has invalid node index %d not in [0,%d)", name, marker->name, marker->node_index, nodes.count);
			marker->node_index = NONE;
		}

		if (!valid_real_orientation(&marker->orientation))
		{
			match_report_warning(THIS_FILE, 492)(error_state, "*marker had bad orientation",
				"JMS '%s' marker '%s' has bad orientation", name, marker->name);
			marker->orientation = *global_identity_orientation;
		}

		marker->orientation.scale = MAX(marker->orientation.scale, 0.0f);
	}
}

void intermediate_geometry::fix_materials()
{
	if (materials.count == 0 && triangles.count > 0)
	{
		intermediate_material *material = materials.get_new_element();

		csstrnzcpy(material->name, L"none", NUMBEROF(material->name));
		csstrnzcpy(material->shader_name, L"none", NUMBEROF(material->shader_name));
	}
}

void intermediate_geometry::fix_vertices()
{
	long invalid_position_count = 0;
	long invalid_normal_count = 0;
	long zero_length_normal_count = 0;
	long invalid_node_index_count = 0;
	long invalid_node_weight_count = 0;
	long worldspace_attached_count = 0;
	long invalid_texcoord_count = 0;
	long vertex_index;

	for (vertex_index = 0; vertex_index < vertices.count; vertex_index++)
	{
		intermediate_vertex *vertex = vertices.get_element(vertex_index);
		long texcoord_index;
		bool invalid_texcoord;

		fix_vertex_nodes(vertex_index, &invalid_node_index_count, &invalid_node_weight_count, &worldspace_attached_count);

		if (!valid_real_point3d(&vertex->position) ||
			vertex->position.x < -k_maximum_vertex_position || vertex->position.x > k_maximum_vertex_position ||
			vertex->position.y < -k_maximum_vertex_position || vertex->position.y > k_maximum_vertex_position ||
			vertex->position.z < -k_maximum_vertex_position || vertex->position.z > k_maximum_vertex_position)
		{
			vertex->position = *global_origin3d;
			invalid_position_count++;
		}

		// the original tests the normal with the function for points as well
		if (!valid_real_point3d((real_point3d const *)&vertex->normal))
		{
			vertex->normal = *global_up3d;
			invalid_normal_count++;
		}
		else if (normalize3d(&vertex->normal) < _real_epsilon)
		{
			vertex->normal = *global_up3d;
			zero_length_normal_count++;
		}

		invalid_texcoord = false;
		for (texcoord_index = 0; texcoord_index < MAXIMUM_TEXCOORDS_PER_INTERMEDIATE_VERTEX; texcoord_index++)
		{
			if (!valid_real_point2d(&vertex->texcoords[texcoord_index]) ||
				vertex->texcoords[texcoord_index].x < -k_maximum_vertex_texcoord || vertex->texcoords[texcoord_index].x > k_maximum_vertex_texcoord ||
				vertex->texcoords[texcoord_index].y < -k_maximum_vertex_texcoord || vertex->texcoords[texcoord_index].y > k_maximum_vertex_texcoord)
			{
				vertex->texcoords[texcoord_index] = *global_origin2d;
				invalid_texcoord = true;
			}
		}
		if (invalid_texcoord)
		{
			invalid_texcoord_count++;
		}
	}

	if (invalid_position_count)
	{
		match_report_warning(THIS_FILE, 579)(error_state, "*JMS had vertices with invalid positions",
			"JMS '%s' had %d vertices with invalid positions", name, invalid_position_count);
	}
	if (invalid_normal_count)
	{
		match_report_warning(THIS_FILE, 589)(error_state, "*JMS had vertices with invalid positions",
			"JMS '%s' had %d vertices with invalid normals", name, invalid_normal_count);
	}
	if (zero_length_normal_count)
	{
		match_report_warning(THIS_FILE, 599)(error_state, "*JMS had vertices with zero-length normals",
			"JMS '%s' had %d vertices with zero-length normals", name, zero_length_normal_count);
	}
	if (invalid_node_index_count)
	{
		match_report_warning(THIS_FILE, 609)(error_state, "*JMS had vertices with invalid node indices",
			"JMS '%s' had %d vertices with invalid node indices", name, invalid_node_index_count);
	}
	if (invalid_node_weight_count)
	{
		match_report_warning(THIS_FILE, 619)(error_state, "*JMS had vertices with invalid node weights",
			"JMS '%s' had %d vertices with invalid node weights", name, invalid_node_weight_count);
	}
	if (worldspace_attached_count)
	{
		match_report_warning(THIS_FILE, 629)(error_state, "*JMS had vertices not attached to valid nodes",
			"JMS '%s' had %d vertices not attached to valid nodes", name, worldspace_attached_count);
	}
	if (invalid_texcoord_count)
	{
		match_report_warning(THIS_FILE, 639)(error_state, "*JMS had vertices with invalid texcoords",
			"JMS '%s' had %d vertices with invalid texcoords", name, invalid_texcoord_count);
	}
}

void intermediate_geometry::fix_vertex_nodes(long vertex_index, long *out_invalid_node_index_count, long *out_invalid_node_weight_count, long *out_worldspace_attached_count)
{
	intermediate_vertex *vertex = vertices.get_element(vertex_index);
	array_template<intermediate_node_influence> influences;
	real node_weight_sum = 0.0f;
	bool unused = false; // never read, also in the original; the name is a guess
	bool removed_influence = false;

	match_assert(THIS_FILE, 663, out_invalid_node_index_count);
	match_assert(THIS_FILE, 664, out_invalid_node_weight_count);
	match_assert(THIS_FILE, 665, out_worldspace_attached_count);

	bool invalid_node_index = false;
	bool invalid_node_weight = false;

	for (long node_num = 0; node_num < MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX; node_num++)
	{
		if (vertex->node_indices[node_num] == NONE)
		{
			vertex->node_weights[node_num] = 0.0f;
		}
		else if (nodes.is_valid_index(vertex->node_indices[node_num]))
		{
			real const tolerance = 1.0f / 128.0f;
			real weight = vertex->node_weights[node_num];

			if (!valid_real(weight) || weight < -tolerance || weight > tolerance + 1.0f)
			{
				vertex->node_indices[node_num] = NONE;
				vertex->node_weights[node_num] = 0.0f;
				invalid_node_weight = true;
				removed_influence = true;
			}
		}
		else
		{
			vertex->node_indices[node_num] = NONE;
			vertex->node_weights[node_num] = 0.0f;
			invalid_node_index = true;
			removed_influence = true;
		}

		if (vertex->node_indices[node_num] != NONE)
		{
			intermediate_node_influence *influence = influences.get_new_element();

			influence->node_index = vertex->node_indices[node_num];
			influence->node_weight = PIN(vertex->node_weights[node_num], 0.0f, 1.0f);
			node_weight_sum += influence->node_weight;
		}
	}

	if (invalid_node_index)
	{
		(*out_invalid_node_index_count)++;
	}
	if (invalid_node_weight)
	{
		(*out_invalid_node_weight_count)++;
	}

	/* merge the influences of the same node */
	for (long influence_index = influences.count - 1; influence_index >= 0; influence_index--)
	{
		for (long other_index = influences.count - 1; other_index > influence_index; other_index--)
		{
			intermediate_node_influence *influence = influences.get_element(influence_index);
			intermediate_node_influence *other = influences.get_element(other_index);

			if (other->node_index == influence->node_index)
			{
				influence->node_weight += other->node_weight;
				influences.delete_element(other_index);
			}
		}
	}

	for (long influence_index = 0; influence_index < influences.count; influence_index++)
	{
		intermediate_node_influence *influence = influences.get_element(influence_index);

		if (node_weight_sum < _real_epsilon)
		{
			influence->node_weight = 1.0f / influences.count;
		}
		else
		{
			match_assert(THIS_FILE, 767, node_weight_sum>0.0f);

			influence->node_weight = PIN(influence->node_weight / node_weight_sum, 0.0f, 1.0f);
		}
	}

	if (influences.count > 0)
	{
		influences.sort(compare_node_influences_by_weight, this);

		csmemset(vertex->node_indices, NONE, sizeof(vertex->node_indices));
		csmemset(vertex->node_weights, 0, sizeof(vertex->node_weights));
		for (long influence_index = 0; influence_index < influences.count; influence_index++)
		{
			intermediate_node_influence *influence = influences.get_element(influence_index);

			vertex->node_indices[influence_index] = influence->node_index;
			vertex->node_weights[influence_index] = influence->node_weight;
		}
	}
	else if (nodes.count > 0)
	{
		csmemset(vertex->node_indices, NONE, sizeof(vertex->node_indices));
		csmemset(vertex->node_weights, 0, sizeof(vertex->node_weights));
		vertex->node_indices[0] = 0;
		vertex->node_weights[0] = 1.0f;

		if (!removed_influence)
		{
			(*out_worldspace_attached_count)++;
		}
	}
}

void intermediate_geometry::fix_triangles()
{
	array_template<unsigned long> discarded_triangle_flags;
	long invalid_material_count = 0;
	long invalid_triangle_count = 0;
	long triangle_index;

	discarded_triangle_flags.resize_fill(BIT_VECTOR_SIZE_IN_LONGS(triangles.count), 0);

	for (triangle_index = 0; triangle_index < triangles.count; triangle_index++)
	{
		intermediate_triangle *triangle = triangles.get_element(triangle_index);
		long vertex_num;
		bool discarded = false; // never used, also in the original; the name is a guess

		if (!materials.is_valid_index(triangle->material_index))
		{
			match_assert(THIS_FILE, 830, materials.count>0);

			triangle->material_index = 0;
			invalid_material_count++;
		}

		for (vertex_num = 0; vertex_num < NUMBER_OF_VERTICES_PER_INTERMEDIATE_TRIANGLE; vertex_num++)
		{
			if (!vertices.is_valid_index(triangle->vertex_indices[vertex_num]))
			{
				discarded_triangle_flags.bit_vector_set_flag(triangle_index, true);
				invalid_triangle_count++;
				break;
			}
		}
	}

	if (invalid_material_count > 0)
	{
		match_report_warning(THIS_FILE, 849)(error_state, "*JMS had triangles with invalid material indices",
			"JMS '%s' had %d triangles with invalid material indices", name, invalid_material_count);
	}
	if (invalid_triangle_count > 0)
	{
		match_report_warning(THIS_FILE, 859)(error_state, "*JMS discarded triangles because of invalid vertex indices",
			"JMS '%s' discarded %d triangles because of invalid vertex indices", name, invalid_triangle_count);

		for (triangle_index = triangles.count - 1; triangle_index >= 0; triangle_index--)
		{
			if (discarded_triangle_flags.bit_vector_test_flag(triangle_index))
			{
				triangles.delete_element(triangle_index);
			}
		}
	}
}

/* the greatest weights first */
bool intermediate_geometry::compare_node_influences_by_weight(intermediate_node_influence const *a, intermediate_node_influence const *b, void const *data)
{
	if (a->node_weight < b->node_weight)
	{
		return true;
	}
	if (a->node_weight > b->node_weight)
	{
		return false;
	}
	if (a->node_index > b->node_index)
	{
		return true;
	}
	if (a->node_index < b->node_index)
	{
		return false;
	}

	match_vassert(THIS_FILE, 892, false, "node indices must not be equal");

	return false;
}

void intermediate_geometry::assert_is_valid() const
{
	long index;

	for (index = 0; index < markers.count; index++)
	{
		intermediate_marker const *marker = markers.get_element(index);

		match_assert(THIS_FILE, 906, marker->node_index==NONE || nodes.is_valid_index(marker->node_index));
		match_assert_valid_real_orientation(THIS_FILE, 907, &marker->orientation);
		match_assert(THIS_FILE, 908, marker->orientation.scale>=0.0f);
	}

	for (index = 0; index < vertices.count; index++)
	{
		intermediate_vertex const *vertex = vertices.get_element(index);
		bool found_invalid_node = false; // never set, also in the original
		real node_weight_sum = 0.0f;
		long node_num;
		long texcoord_index;

		for (node_num = 0; node_num < MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX; node_num++)
		{
			if (vertex->node_indices[node_num] != NONE)
			{
				match_assert(THIS_FILE, 925, !found_invalid_node);

				match_assert(THIS_FILE, 927, nodes.is_valid_index(vertex->node_indices[node_num]));
				match_assert(THIS_FILE, 928, vertex->node_weights[node_num]>0.0f);
				match_assert(THIS_FILE, 929, vertex->node_weights[node_num]<=1.0f);

				node_weight_sum += vertex->node_weights[node_num];

				if (node_num > 0)
				{
					match_assert(THIS_FILE, 935, vertex->node_weights[node_num]<=vertex->node_weights[node_num - 1]);
					match_assert(THIS_FILE, 936, vertex->node_indices[node_num - 1]!=NONE);
				}
			}
			else
			{
				match_assert(THIS_FILE, 941, vertex->node_weights[node_num]==0.0f);

				if (node_num == 0)
				{
					match_assert(THIS_FILE, 947, nodes.count==0);
				}
			}
		}
		match_assert(THIS_FILE, 952, realcmp(node_weight_sum, 1.0f));

		for (texcoord_index = 0; texcoord_index < MAXIMUM_TEXCOORDS_PER_INTERMEDIATE_VERTEX; texcoord_index++)
		{
			match_assert_valid_real_point2d(THIS_FILE, 956, &vertex->texcoords[texcoord_index]);
		}
		match_assert_valid_real_point3d(THIS_FILE, 959, &vertex->position);
		match_assert_valid_real_normal3d(THIS_FILE, 960, &vertex->normal);
	}

	for (index = 0; index < triangles.count; index++)
	{
		intermediate_triangle const *triangle = triangles.get_element(index);
		long vertex_num;

		match_assert(THIS_FILE, 969, materials.is_valid_index(triangle->material_index));
		for (vertex_num = 0; vertex_num < NUMBER_OF_VERTICES_PER_INTERMEDIATE_TRIANGLE; vertex_num++)
		{
			match_assert(THIS_FILE, 973, vertices.is_valid_index(triangle->vertex_indices[vertex_num]));
		}
	}
}

static bool intermediate_geometry_import_jms(s_file_reference *file, void *user_data)
{
	bool success = true;
	intermediate_geometry_import_data *data = (intermediate_geometry_import_data *)user_data;
	intermediate_geometry geometry(data->geometry->error_state, 0);
	char filename[k_maximum_filename_length];

	match_assert(THIS_FILE, 992, data->geometry);

	file_reference_get_filename(file, filename);

	success = success && geometry.parse_jms(file);
	if (success && data->verbose)
	{
		wprintf(c_string_resource(3432).c_str(), c_string_converter(filename).get_wide());
		wprintf(c_string_resource(3433).c_str(), geometry.triangles.count, geometry.vertices.count);
	}

	if (data->import_info)
	{
		success = success && tag_import_add_file(data->import_info, file);
	}
	success = success && data->geometry->add_intermediate_geometry(&geometry, &data->parameters);

	if (success)
	{
		data->geometry->intermediate_geometry_count++;
	}
	else
	{
		data->geometry->intermediate_geometry_failed_count++;
		error(_error_silent, c_string_resource(3664).c_str(), c_string_converter(filename).get_wide());
	}

	return true;
}

long intermediate_geometry_load_directory(s_file_reference const *directory, connected_geometry *geometry, bool verbose, connected_geometry_load_parameters const *parameters, tag_block *import_info)
{
	intermediate_geometry_import_data data;

	csmemset(&data, 0, sizeof(data));
	data.verbose = verbose;
	data.geometry = geometry;
	data.import_info = import_info;
	csmemcpy(&data.parameters, parameters, sizeof(data.parameters));

	use_import_definitions(intermediate_geometry_import_definitions, k_intermediate_geometry_import_definition_count, directory, &data, TEST_FLAG(parameters->flags, _connected_geometry_load_only_last_file_bit));

	return data.geometry->intermediate_geometry_failed_count == 0;
}

static bool intermediate_geometry_enumerate_jms(s_file_reference *file, void *user_data)
{
	intermediate_geometry_enumerate_data *data = (intermediate_geometry_enumerate_data *)user_data;
	bool success = true;
	intermediate_geometry geometry(data->error_state, 0);

	success = success && geometry.parse_jms(file);
	if (success)
	{
		success = data->callback(&geometry, data->user_data);
	}

	if (success && data->verbose)
	{
		char filename[k_maximum_filename_length];

		file_reference_get_filename(file, filename);
		wprintf(c_string_resource(3665).c_str(), c_string_converter(filename).get_wide());
	}

	return success;
}

bool intermediate_geometry_enumerate_directory(s_file_reference const *data_directory, intermediate_geometry_callback callback, void *user_data, error_report_state *error_state, bool verbose)
{
	match_assert(THIS_FILE, 1091, data_directory);
	match_assert(THIS_FILE, 1092, callback);
	match_assert(THIS_FILE, 1093, error_state);

	bool success = true;
	intermediate_geometry_enumerate_data enum_data;

	enum_data.error_state = error_state;
	enum_data.verbose = verbose;
	enum_data.callback = callback;
	enum_data.user_data = user_data;

	success = use_import_definitions(intermediate_geometry_enumerate_definitions, NUMBEROF(intermediate_geometry_enumerate_definitions), data_directory, &enum_data, false);

	return success;
}
