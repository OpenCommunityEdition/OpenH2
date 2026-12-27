/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "structures/leaf_map.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/tool.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\collision_geometry\\collision_geometry.cpp"

#define MINIMUM_COLLISION_EDGE_LENGTH 0.001f

/* ---------- code */

collision_geometry::collision_geometry()
{
	csstrnzcpy(name, L"", NUMBEROF(name));
	geometry = NULL;
	error_state = NULL;
	status_flags = 0;
	parameter_flags = 0;
}

collision_geometry::~collision_geometry()
{
}

void collision_geometry::setup(connected_geometry *geometry, long geometry_section_index, error_report_state *error_state, unsigned long parameter_flags)
{
	match_assert(THIS_FILE, 53, geometry);
	match_assert(THIS_FILE, 54, error_state);
	match_assert(THIS_FILE, 55, (geometry_section_index == NONE) || geometry->sections.is_valid_index(geometry_section_index));
	match_assert(THIS_FILE, 56, VALID_BITS(parameter_flags, NUMBER_OF_COLLISION_GEOMETRY_PARAMETER_FLAGS));
	match_assert(THIS_FILE, 59, !this->geometry);

	this->geometry = geometry;
	this->geometry_section_index = geometry_section_index;
	this->error_state = error_state;
	this->parameter_flags = parameter_flags;

	if (geometry_section_index == NONE)
	{
		csstrnzcpy(name, geometry->name, NUMBEROF(name));
	}
	else
	{
		connected_section const *section = geometry->sections.get_element(geometry_section_index);

		csstrnzcpy(name, section->name, NUMBEROF(name));
	}
}

void collision_geometry::build_leaf_map_parameters(leaf_map_input_data *input)
{
	csmemset(input, 0, sizeof(*input));
	input->bsp3d_node_count = bsp3d_nodes.count;
	input->bsp3d_nodes = bsp3d_nodes.elements;
	input->bsp3d_plane_count = planes.count;
	input->bsp3d_planes = planes.elements;
	input->leaf_count = leaf_count;
	input->world_bounds = world_bounds;
}

/* The name is a guess. */
bool collision_geometry::read_bsp3d_from_tag(collision_bsp const *bsp)
{
	bool success = true;

	bsp3d_nodes.resize(bsp->bsp3d.nodes.count);
	if (bsp3d_nodes.count > 0)
	{
		match_assert(THIS_FILE, 106, bsp3d_nodes.element_size == bsp->bsp3d.nodes.definition->current_field_set->element_size);

		csmemcpy(bsp3d_nodes.elements, tag_block_get_address(&bsp->bsp3d.nodes), bsp3d_nodes.count * bsp3d_nodes.element_size);
	}

	planes.resize(bsp->bsp3d.planes.count);
	if (planes.count > 0)
	{
		match_assert(THIS_FILE, 113, planes.element_size == bsp->bsp3d.planes.definition->current_field_set->element_size);

		csmemcpy(planes.elements, tag_block_get_address(&bsp->bsp3d.planes), planes.count * planes.element_size);
	}

	leaf_count = bsp->leaves.count;
	SET_FLAG(status_flags, _collision_geometry_status_built_bsp3d_bit, true);

	return success;
}

void collision_geometry::report_summary(collision_geometry_summary *summary) const
{
	csmemset(summary, 0, sizeof(*summary));
	summary->plane_count = planes.count;
	summary->bsp3d_node_count = bsp3d_nodes.count;
	summary->leaf_count = leaf_count;
	summary->surface_count = surfaces.count;
	summary->edge_count = edges.count;
	summary->vertex_count = vertices.count;
	summary->bsp2d_reference_count = bsp2d_references.count;
	summary->bsp2d_node_count = bsp2d_nodes.count;
}

/* The structures of a tag have smaller indices than those of the import. */
bool collision_geometry::valid_for_tag() const
{
	bool valid = true;

	assert_bsp_valid();
	assert_geometry_valid();

	if (!shrinkable_bsp3d(bsp3d_nodes.count, planes.count, leaf_count))
	{
		char errorbuf[256];

		csnzprintf(errorbuf, sizeof(errorbuf), "collision bsp3d is too large (%d/%d nodes, %d/%d planes, %d/%d leaves)", bsp3d_nodes.count, SHORT_MAX, planes.count, UNSIGNED_SHORT_MAX, leaf_count, SHORT_MAX);
		match_report_error(THIS_FILE, 158)(error_state, errorbuf, "you must reduce the amount of geometry in order to import successfully");
		valid = false;
	}

	if (!shrinkable_bsp2d(bsp2d_references.count, bsp2d_nodes.count, false))
	{
		char errorbuf[256];

		csnzprintf(errorbuf, sizeof(errorbuf), "collision bsp2d is too large (%d/%d 2d-references, %d/%d 2d-nodes)", bsp2d_references.count, UNSIGNED_SHORT_MAX, bsp2d_nodes.count, SHORT_MAX);
		match_report_error(THIS_FILE, 168)(error_state, errorbuf, "you must reduce the amount of geometry in order to import successfully");
		valid = false;
	}

	if (!shrinkable_geometry(surfaces.count, edges.count, vertices.count))
	{
		char errorbuf[256];

		csnzprintf(errorbuf, sizeof(errorbuf), "collision geometry is too large (%d/%d surfaces, %d/%d edges, %d/%d vertices)", surfaces.count, SHORT_MAX, edges.count, UNSIGNED_SHORT_MAX, vertices.count, UNSIGNED_SHORT_MAX);
		match_report_error(THIS_FILE, 178)(error_state, errorbuf, "you must reduce the amount of geometry in order to import successfully");
		valid = false;
	}

	return valid;
}

void collision_geometry::write_to_tag(collision_bsp *bsp, array_template<long> const *material_remap_table) const
{
	match_assert(THIS_FILE, 190, valid_for_tag());

	write_bsp3d_to_tag(bsp);
	write_collision_geometry_to_tag(bsp, material_remap_table);
	write_collision_bsp_to_tag(bsp);
}

void collision_geometry::write_bsp3d_to_tag(collision_bsp *bsp) const
{
	tool_tag_block_resize(THIS_FILE, 203, &bsp->bsp3d.nodes, bsp3d_nodes.count);
	tool_tag_block_resize(THIS_FILE, 204, &bsp->bsp3d.planes, planes.count);

	if (bsp->bsp3d.nodes.count > 0)
	{
		match_assert(THIS_FILE, 208, bsp->bsp3d.nodes.definition->current_field_set->element_size == sizeof(struct bsp3d_node));

		if (!shrink_bsp3d_nodes(bsp3d_nodes.count, static_cast<bsp3d_node *>(tag_block_get_address(&bsp->bsp3d.nodes)), bsp3d_nodes.get_elements()))
		{
			match_vassert(THIS_FILE, 211, false, "e3 crunch has caused this geometry to fail to import because there are too many bsp3d nodes.  you'll have to split your structure bsp if you want to play.");
		}
	}

	if (bsp->bsp3d.planes.count > 0)
	{
		match_assert(THIS_FILE, 217, bsp->bsp3d.planes.definition->current_field_set->element_size == planes.element_size);

		csmemcpy(tag_block_get_address(&bsp->bsp3d.planes), planes.get_elements(), bsp->bsp3d.planes.count * planes.element_size);
	}
}

void collision_geometry::write_collision_geometry_to_tag(collision_bsp *bsp, array_template<long> const *material_remap_table) const
{
	tool_tag_block_resize(THIS_FILE, 229, &bsp->vertices, vertices.count);
	tool_tag_block_resize(THIS_FILE, 230, &bsp->edges, edges.count);
	tool_tag_block_resize(THIS_FILE, 231, &bsp->surfaces, surfaces.count);

	if (bsp->vertices.count > 0)
	{
		match_assert(THIS_FILE, 235, bsp->vertices.definition->current_field_set->element_size == sizeof(struct collision_vertex));

		if (!shrink_collision_vertices(vertices.count, static_cast<collision_vertex *>(tag_block_get_address(&bsp->vertices)), vertices.get_elements()))
		{
			match_vassert(THIS_FILE, 238, false, "e3 crunch has caused this geometry to fail to import because there are too many vertices.  you'll have to split your structure bsp if you want to play.");
		}
	}

	if (bsp->edges.count > 0)
	{
		match_assert(THIS_FILE, 244, bsp->edges.definition->current_field_set->element_size == sizeof(struct collision_edge));

		if (!shrink_collision_edges(edges.count, static_cast<collision_edge *>(tag_block_get_address(&bsp->edges)), edges.get_elements()))
		{
			match_vassert(THIS_FILE, 247, false, "e3 crunch has caused this geometry to fail to import because there are too many edges.  you'll have to split your structure bsp if you want to play.");
		}
	}

	if (bsp->surfaces.count > 0)
	{
		match_assert(THIS_FILE, 253, bsp->surfaces.definition->current_field_set->element_size == sizeof(struct collision_surface));

		if (!shrink_collision_surfaces(surfaces.count, static_cast<collision_surface *>(tag_block_get_address(&bsp->surfaces)), surfaces.get_elements()))
		{
			match_vassert(THIS_FILE, 256, false, "e3 crunch has caused this geometry to fail to import because there are too many surfaces.  you'll have to split your structure bsp if you want to play.");
		}
	}

	if (material_remap_table)
	{
		long surface_index;

		for (surface_index = 0; surface_index < bsp->surfaces.count; surface_index++)
		{
			collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
			long new_material_index = material_remap_table->element(surface->material_index);

			if (geometry->materials.element(surface->material_index).type == _connected_material_type_normal)
			{
				match_assert(THIS_FILE, 273, new_material_index!=NONE);
			}
			else
			{
				/* only normal materials have a collision material */
				match_assert(THIS_FILE, 278, new_material_index==NONE);
			}

			surface->material_index = static_cast<short>(new_material_index);
		}
	}
}

void collision_geometry::write_collision_bsp_to_tag(collision_bsp *bsp) const
{
	tool_tag_block_resize(THIS_FILE, 291, &bsp->leaves, leaves.count);
	tool_tag_block_resize(THIS_FILE, 292, &bsp->bsp2d.nodes, bsp2d_nodes.count);
	tool_tag_block_resize(THIS_FILE, 293, &bsp->bsp2d_references, bsp2d_references.count);

	if (bsp->leaves.count > 0)
	{
		match_assert(THIS_FILE, 297, bsp->leaves.definition->current_field_set->element_size == sizeof(struct collision_leaf));

		if (!shrink_collision_leaves(leaves.count, static_cast<collision_leaf *>(tag_block_get_address(&bsp->leaves)), leaves.get_elements()))
		{
			match_vassert(THIS_FILE, 300, false, "e3 crunch has caused this geometry to fail to import because there are too many leaves.  you'll have to split your structure bsp if you want to play.");
		}
	}

	if (bsp->bsp2d.nodes.count > 0)
	{
		match_assert(THIS_FILE, 306, bsp->bsp2d.nodes.definition->current_field_set->element_size == sizeof(struct bsp2d_node));

		if (!shrink_bsp2d_nodes_absolute(bsp2d_nodes.count, static_cast<bsp2d_node *>(tag_block_get_address(&bsp->bsp2d.nodes)), bsp2d_nodes.get_elements()))
		{
			match_vassert(THIS_FILE, 309, false, "e3 crunch has caused this geometry to fail to import because there are too many bsp2d nodes.  you'll have to split your structure bsp if you want to play.");
		}
	}

	if (bsp->bsp2d_references.count > 0)
	{
		match_assert(THIS_FILE, 315, bsp->bsp2d_references.definition->current_field_set->element_size == sizeof(struct bsp2d_reference));

		if (!shrink_bsp2d_references(bsp2d_references.count, static_cast<bsp2d_reference *>(tag_block_get_address(&bsp->bsp2d_references)), bsp2d_references.get_elements()))
		{
			match_vassert(THIS_FILE, 318, false, "e3 crunch has caused this geometry to fail to import because there are too many bsp2d references.  you'll have to split your structure bsp if you want to play.");
		}
	}
}

void collision_geometry::error_add_collision_vertex(long report_index, long vertex_index, real size, real_argb_color const *color) const
{
	large_collision_vertex const *vertex = vertices.get_element(vertex_index);

	error_state->add_vertex(report_index, &vertex->point, size, color);
}

void collision_geometry::error_add_collision_edge(long report_index, long edge_index, real_argb_color const *color) const
{
	large_collision_edge const *edge = edges.get_element(edge_index);
	large_collision_vertex const *vertex0 = vertices.get_element(edge->vertex_indices[0]);
	large_collision_vertex const *vertex1 = vertices.get_element(edge->vertex_indices[1]);

	error_state->add_line(report_index, &vertex0->point, &vertex1->point, color);
}

void collision_geometry::error_add_collision_surface(long report_index, long surface_index, real_argb_color const *color) const
{
	large_collision_surface const *surface = surfaces.get_element(surface_index);
	array_template<real_point3d> vertex_positions;
	long pass;

	/* count the points, then copy them */
	for (pass = 0; pass < 2; pass++)
	{
		long edge_index = surface->first_edge_index;
		long point_count = 0;

		do
		{
			large_collision_edge const *edge = edges.get_element(edge_index);
			bool edge_reversed = edge->surface_indices[1] == surface_index;
			long next_edge_index = edge->edge_indices[edge_reversed];

			if (pass == 1)
			{
				large_collision_vertex const *vertex = vertices.get_element(edge->vertex_indices[edge_reversed]);

				vertex_positions.element(point_count) = vertex->point;
			}
			point_count++;
			edge_index = next_edge_index;
		}
		while (edge_index != surface->first_edge_index);

		if (pass == 0)
		{
			vertex_positions.resize(point_count);
		}
	}

	error_state->add_polygon(report_index, vertex_positions.elements, vertex_positions.count, color);
}

void collision_geometry::assert_bsp_valid() const
{
}

void collision_geometry::assert_plane_mappings_valid() const
{
}

void collision_geometry::assert_geometry_valid() const
{
}

bool collision_geometry::has_collision_triangles() const
{
	bool found_collision_material = false;
	bool found = false;

	for (long material_index = 0; material_index < geometry->materials.count; material_index++)
	{
		connected_material const *material = geometry->materials.get_element(material_index);

		if (TEST_FLAG(material->flags, _connected_material_collision_bit))
		{
			found_collision_material = true;
			break;
		}
	}

	if (found_collision_material)
	{
		for (long triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
		{
			connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
			connected_material const *material = geometry->materials.get_element(triangle->material_index);

			if (TEST_FLAG(material->flags, _connected_material_collision_bit))
			{
				found = true;
				break;
			}
		}
	}

	return found;
}

bool collision_geometry::check_bsp() const
{
	bool success = true;

	if (bsp3d_nodes.count > 0)
	{
		long node_depth = bsp3d_find_maximum_depth(0);

		match_assert(THIS_FILE, 718, node_depth>=1);
		if (node_depth > MAXIMUM_BSP3D_DEPTH)
		{
			error(_error_silent, c_string_resource(3461).c_str());
			success = false;
		}
	}
	else
	{
		error(_error_silent, c_string_resource(3462).c_str());
		success = false;
	}

	return success;
}

long collision_geometry::bsp3d_find_maximum_depth(long node_index) const
{
	if (!LARGE_BSP3D_CHILD_INDEX_IS_LEAF(node_index))
	{
		large_bsp3d_node const *node = bsp3d_nodes.get_element(node_index);
		long back_depth = bsp3d_find_maximum_depth(node->child_indices[0]);
		long front_depth = bsp3d_find_maximum_depth(node->child_indices[1]);

		return MAX(back_depth, front_depth) + 1;
	}
	else
	{
		return 0;
	}
}

bool collision_geometry::check_geometry() const
{
	bool success = true;

	for (long edge_index = 0; edge_index < edges.count; edge_index++)
	{
		large_collision_edge const *edge = edges.get_element(edge_index);
		large_collision_vertex const *vertex0 = vertices.get_element(edge->vertex_indices[0]);
		large_collision_vertex const *vertex1 = vertices.get_element(edge->vertex_indices[1]);
		real length = distance3d(&vertex0->point, &vertex1->point);

		if (length < MINIMUM_COLLISION_EDGE_LENGTH)
		{
			long report_index = match_report_warning(THIS_FILE, 773)(error_state, "collision edge too short", "edge #%d has length %.6f < minimum allowed length %.6f", edge_index, length, MINIMUM_COLLISION_EDGE_LENGTH);

			error_add_collision_vertex(report_index, edge->vertex_indices[0], 0.05f, global_real_argb_red);
			error_add_collision_vertex(report_index, edge->vertex_indices[1], 0.05f, global_real_argb_red);
			error_add_collision_edge(report_index, edge_index, global_real_argb_red);
		}
	}

	return success;
}

long collision_geometry::collision_surface_polygon(long surface_index, real_point3d *const points) const
{
	long point_count = 0;
	long first_edge_index = surfaces.get_element(surface_index)->first_edge_index;
	long edge_index = first_edge_index;

	do
	{
		large_collision_edge const *edge = edges.get_element(edge_index);
		bool edge_reversed = edge->surface_indices[1] == surface_index;
		large_collision_vertex const *vertex = vertices.get_element(edge->vertex_indices[edge_reversed]);

		match_assert(THIS_FILE, 806, point_count<MAXIMUM_VERTICES_PER_COLLISION_SURFACE);

		points[point_count] = vertex->point;
		point_count++;
		edge_index = edge->edge_indices[edge_reversed];
	}
	while (edge_index != first_edge_index);

	return point_count;
}

real collision_geometry::collision_surface_area(long surface_index) const
{
	real area = 0.0f;
	large_collision_surface const *surface = surfaces.get_element(surface_index);
	real_plane3d const *plane = planes.get_element(LARGE_BSP3D_DESIGNATOR_INDEX(surface->plane_designator));
	large_collision_edge const *edge = edges.get_element(surface->first_edge_index);
	bool edge_reversed = edge->surface_indices[1] == surface_index;
	real_point3d const *point0 = &vertices.get_element(edge->vertex_indices[edge_reversed])->point;

	edge = edges.get_element(edge->edge_indices[edge_reversed]);
	edge_reversed = edge->surface_indices[1] == surface_index;

	while (edge->edge_indices[edge_reversed] != surface->first_edge_index)
	{
		real_point3d const *point1 = &vertices.get_element(edge->vertex_indices[edge_reversed])->point;
		real_point3d const *point2 = &vertices.get_element(edge->vertex_indices[!edge_reversed])->point;
		real_vector3d v0;
		real_vector3d v1;

		vector_from_points3d(point0, point1, &v0);
		vector_from_points3d(point0, point2, &v1);

		area += triple_product3d(&v0, &v1, &plane->n);

		edge = edges.get_element(edge->edge_indices[edge_reversed]);
		edge_reversed = edge->surface_indices[1] == surface_index;
	}

	if (LARGE_BSP3D_DESIGNATOR_FLAG(surface->plane_designator))
	{
		area = -area;
	}

	return MAX(area, 0.0f);
}

bool collision_geometry::surface_is_valid(long surface_index) const
{
	large_collision_surface const *surface = surfaces.get_element(surface_index);

	return !TEST_FLAG(surface->flags, _collision_surface_invalid_bit);
}
