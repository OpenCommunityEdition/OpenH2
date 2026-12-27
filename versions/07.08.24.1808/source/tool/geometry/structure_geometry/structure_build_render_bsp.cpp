/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "tool/geometry/collision_geometry/bsp_chopper.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/collision_geometry/real_polygon.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/structure_geometry/structure_builder.h"
#include "tool/geometry/render_geometry/render_geometry.h"

#include <stdio.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\structure_build_render_bsp.cpp"

enum
{
	MAXIMUM_SKIES_PER_SCENARIO = 32,
	MAXIMUM_PLANAR_FOG_PALETTE_ENTRIES_PER_SCENARIO = 127
};

enum
{
	_triangle_thrower_pass_exact = 0,
	_triangle_thrower_pass_normal,
	_triangle_thrower_pass_sloppy,
	NUMBER_OF_TRIANGLE_THROWER_PASSES
};

/* ---------- types */

/* Throws the triangles of the connected geometry into the bsp, where they stay in the leaves they touch. */
class triangle_thrower : public bsp_polygon_chopper
{
public:
	triangle_thrower(structure_builder &builder) :
		bsp_polygon_chopper(builder.collision->bsp3d_nodes.count, builder.collision->bsp3d_nodes.get_elements(), builder.collision->planes.count, builder.collision->planes.get_elements(), _bsp3d_epsilon, true, false),
		builder(builder),
		verbose(TEST_FLAG(builder.parameter_flags, _structure_builder_parameter_verbose_bit)),
		debug(false)
	{
	}

	long throw_triangle(long triangle_index);

private:
	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index);

	structure_builder &builder;
	bool verbose;
	bool debug;
	long triangle_index;
	long bsp_plane_designator;
	long hit_leaf_count;
	long wrong_cluster_count;
	long not_on_plane_count;
	long alternate_cluster_index;
	bool ignore_plane;                            /* the triangle does not have to be on the plane of a node */
	real_plane3d plane;
};

/* ---------- code */

inline real_rectangle3d *dequantize_byte_to_real_rectangle3d(real_rectangle3d const *parent, byte_rectangle3d const *rectangle, real_rectangle3d *result)
{
	result->x0 = dequantize_byte_to_real(parent->x0, parent->x1, rectangle->x0);
	result->x1 = dequantize_byte_to_real(parent->x0, parent->x1, rectangle->x1);
	result->y0 = dequantize_byte_to_real(parent->y0, parent->y1, rectangle->y0);
	result->y1 = dequantize_byte_to_real(parent->y0, parent->y1, rectangle->y1);
	result->z0 = dequantize_byte_to_real(parent->z0, parent->z1, rectangle->z0);
	result->z1 = dequantize_byte_to_real(parent->z0, parent->z1, rectangle->z1);

	return result;
}

bool structure_builder::build_render_bsp()
{
	bool success = true;

	if (TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
	{
		wprintf(c_string_resource(3772).c_str());
	}

	match_assert(THIS_FILE, 31, !TEST_BIT(status_flags, _structure_builder_status_built_render_bsp_bit));

	success = success && build_render_leaves();
	success = success && build_render_nodes();

	assert_render_bsp_valid(true);

	if (TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
	{
		print_render_bsp_diagnostics();
	}

	SET_FLAG(status_flags, _structure_builder_status_built_render_bsp_bit, true);

	return success;
}

bool structure_builder::build_render_leaves()
{
	triangle_thrower thrower(*this);
	long triangle_index;
	bool success = true;

	progress_new(c_string_resource(0x1364).c_str());
	for (triangle_index = 0; triangle_index < connected->triangles.count; triangle_index++)
	{
		progress_update(triangle_index, connected->triangles.count);
		thrower.throw_triangle(triangle_index);
	}
	progress_done();

	return success;
}

void triangle_thrower::leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
{
	if (leaf_index != NONE)
	{
		connected_triangle const *triangle = builder.connected->triangles.get_element(triangle_index);
		structure_builder_leaf *leaf = builder.leaves.get_element(leaf_index);
		bool wrong_cluster = false;
		bool not_on_plane = false;

		if (triangle->section_index != leaf->cluster_index)
		{
			if (alternate_cluster_index == NONE)
			{
				alternate_cluster_index = leaf->cluster_index;
			}
			wrong_cluster_count++;
			wrong_cluster = true;
		}
		else if (!ignore_plane && bsp_plane_designator != NONE && on_node_index == NONE)
		{
			not_on_plane_count++;
			not_on_plane = true;
		}
		else
		{
			connected_material const *material = builder.connected->materials.get_element(triangle->material_index);

			if (TEST_FLAG(material->flags, _connected_material_render_bit))
			{
				leaf_surface_reference *surface_reference = leaf->surface_references.get_new_element();
				long point_index;

				surface_reference->connected_triangle_index = triangle_index;
				if (on_node_index == NONE)
				{
					surface_reference->bsp3d_node_index = NONE;
				}
				else
				{
					surface_reference->bsp3d_node_index = on_node_index;
					match_assert(THIS_FILE, 120, builder.collision->bsp3d_nodes.is_valid_index(surface_reference->bsp3d_node_index));
				}

				for (point_index = 0; point_index < polygon.count; point_index++)
				{
					real_point3d vertex = polygon.element(point_index);

					if (vertex.x < leaf->bounds.x0)
					{
						leaf->bounds.x0 = vertex.x;
					}
					if (vertex.x > leaf->bounds.x1)
					{
						leaf->bounds.x1 = vertex.x;
					}
					if (vertex.y < leaf->bounds.y0)
					{
						leaf->bounds.y0 = vertex.y;
					}
					if (vertex.y > leaf->bounds.y1)
					{
						leaf->bounds.y1 = vertex.y;
					}
					if (vertex.z < leaf->bounds.z0)
					{
						leaf->bounds.z0 = vertex.z;
					}
					if (vertex.z > leaf->bounds.z1)
					{
						leaf->bounds.z1 = vertex.z;
					}
				}
			}

			if (material->type == _connected_material_type_sky)
			{
				if (leaf->sky_index == NONE)
				{
					if (material->material_permutation_index >= 0 && material->material_permutation_index < MAXIMUM_SKIES_PER_SCENARIO)
					{
						leaf->sky_index = material->material_permutation_index;
					}
					else
					{
						match_report_error(THIS_FILE, 148)(builder.error_state, "sky index is invalid", "material %s has an invalid sky permutation %d (MAXIMUM_SKIES_PER_SCENARIO is %d)", material->name, material->material_permutation_index, MAXIMUM_SKIES_PER_SCENARIO);
					}
				}
				else if (leaf->sky_index != material->material_permutation_index)
				{
					long report_index = match_report_error(THIS_FILE, 159)(builder.error_state, "two different skies touching", "leaf #%d contains both skies #%d and #%d", leaf_index, leaf->sky_index, material->material_permutation_index);

					builder.error_state->add_polygon(report_index, polygon.get_elements(), polygon.count, global_real_argb_blue);
				}
			}

			if (material->type == _connected_material_type_media)
			{
				if (leaf->media_index == NONE)
				{
					if (material->material_permutation_index >= 0 && material->material_permutation_index < MAXIMUM_PLANAR_FOG_PALETTE_ENTRIES_PER_SCENARIO)
					{
						leaf->media_index = material->material_permutation_index;
						leaf->media_plane_designator = triangle->plane_designator;
					}
					else
					{
						match_report_error(THIS_FILE, 183)(builder.error_state, "media index is invalid", "material %s has an invalid media permutation %d (MAXIMUM_PLANAR_FOG_PALETTE_ENTRIES_PER_SCENARIO is %d)", material->name, material->material_permutation_index, MAXIMUM_PLANAR_FOG_PALETTE_ENTRIES_PER_SCENARIO);
					}
				}
				else if (leaf->media_index != material->material_permutation_index)
				{
					long report_index = match_report_error(THIS_FILE, 194)(builder.error_state, "two different media touching", "leaf #%d contains both media #%d and #%d", leaf_index, leaf->media_index, material->material_permutation_index);

					builder.error_state->add_polygon(report_index, polygon.get_elements(), polygon.count, global_real_argb_blue);
				}
				else if (leaf->media_plane_designator != triangle->plane_designator)
				{
					long report_index = match_report_error(THIS_FILE, 206)(builder.error_state, "two different media planes touching", "leaf #%d contains media #%d on planes #%d%s and #%d%s",
						leaf_index,
						leaf->media_index,
						TRIANGLE_PLANE_DESIGNATOR_INDEX(leaf->media_plane_designator),
						TRIANGLE_PLANE_DESIGNATOR_REVERSED(leaf->media_plane_designator) ? "(flipped)" : "",
						TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator),
						TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator) ? "(flipped)" : "");

					builder.error_state->add_polygon(report_index, polygon.get_elements(), polygon.count, global_real_argb_blue);
				}
			}

			hit_leaf_count++;
		}

		if (debug)
		{
			error(_error_silent, c_string_resource(3773).c_str(),
				triangle_index,
				leaf_index,
				builder.original_leaf_indices.element(leaf_index),
				on_node_index == NONE ? L"" : c_string_resource(0x1395).c_str(),
				leaf->cluster_index,
				polygon.area(plane),
				wrong_cluster ? c_string_resource(3774) : (not_on_plane ? c_string_resource(3775) : c_string_resource(3776)));
		}
	}
}

long triangle_thrower::throw_triangle(long triangle_index)
{
	connected_triangle *triangle = builder.connected->triangles.get_element(triangle_index);
	connected_material const *material = builder.connected->materials.get_element(triangle->material_index);
	long original_section_index = triangle->section_index;

	this->triangle_index = triangle_index;
	hit_leaf_count = 0;
	wrong_cluster_count = 0;
	not_on_plane_count = 0;
	alternate_cluster_index = NONE;

	if (TEST_FLAG(material->flags, _connected_material_render_bit) || material->type == _connected_material_type_sky || material->type == _connected_material_type_media)
	{
		long triangle_vertex_index;
		long pass_index;
		real_polygon3d polygon;
		long pass0_rejected_leaf_count_wrongcluster;
		long pass0_rejected_leaf_count_notonplane;

		polygon.resize(k_vertices_per_triangle_count);
		for (triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
		{
			long point_index = builder.connected->vertices.get_element(triangle->vertex_indices[triangle_vertex_index])->point_index;

			polygon.element(triangle_vertex_index) = builder.connected->points.get_element(point_index)->position;
		}

		if (TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator))
		{
			plane3d_negate(&builder.connected->planes.element(TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator)).plane, &plane);
		}
		else
		{
			plane = builder.connected->planes.element(TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator)).plane;
		}

		bsp_plane_designator = builder.collision->get_bsp_plane(triangle->plane_designator);
		ignore_plane = false;
		if (!TEST_FLAG(material->flags, _connected_material_collision_bsp_bit))
		{
			ignore_plane = true;
		}

		for (pass_index = 0; pass_index < NUMBER_OF_TRIANGLE_THROWER_PASSES; pass_index++)
		{
			bool try_alternate_cluster;

			if (pass_index == _triangle_thrower_pass_exact)
			{
				set_epsilon(_bsp3d_epsilon, true);
				try_alternate_cluster = false;
			}
			else if (pass_index == _triangle_thrower_pass_normal)
			{
				set_epsilon(-_bsp3d_epsilon, false);
				try_alternate_cluster = true;
			}
			else
			{
				set_epsilon(-1.0f / 256.0f, false);
				try_alternate_cluster = true;
				ignore_plane = true;
			}

			hit_leaf_count = 0;
			wrong_cluster_count = 0;
			not_on_plane_count = 0;
			alternate_cluster_index = NONE;
			chop(polygon, bsp_plane_designator);

			if (pass_index == _triangle_thrower_pass_exact)
			{
				pass0_rejected_leaf_count_wrongcluster = wrong_cluster_count;
				pass0_rejected_leaf_count_notonplane = not_on_plane_count;
			}

			if (try_alternate_cluster && hit_leaf_count == 0 && alternate_cluster_index != NONE)
			{
				triangle->section_index = alternate_cluster_index;
				hit_leaf_count = 0;
				wrong_cluster_count = 0;
				not_on_plane_count = 0;
				alternate_cluster_index = NONE;
				chop(polygon, bsp_plane_designator);

				if (verbose)
				{
					if (hit_leaf_count > 0 && original_section_index != builder.not_in_world_section_index)
					{
						long report_index = match_report_warning(THIS_FILE, 362)(builder.error_state, "triangle outside its cluster", "triangle #%d (chopped to section #%d) doesn't touch that cluster - reassigned (%s pass) into cluster #%d", this->triangle_index, original_section_index, pass_index > _triangle_thrower_pass_normal ? "sloppy" : "normal", triangle->section_index);

						builder.error_state->add_polygon(report_index, polygon.get_elements(), polygon.count, global_real_argb_pink);
					}
					else if (hit_leaf_count == 0)
					{
						long report_index = match_report_error(THIS_FILE, 376)(builder.error_state, "triangle missed alternate cluster", "triangle #%d (chopped to section #%d) missed (%s pass) primary cluster #%d AND the alternate cluster #%d", this->triangle_index, original_section_index, pass_index > _triangle_thrower_pass_normal ? "sloppy" : "normal", triangle->section_index);

						builder.error_state->add_polygon(report_index, polygon.get_elements(), polygon.count, global_real_argb_yellow);
					}
				}
			}

			if (hit_leaf_count > 0)
			{
				if (verbose && pass_index > 0)
				{
					long report_index = match_report_warning(THIS_FILE, 396)(builder.error_state, "triangle missed leaves", "triangle #%d didn't hit any render leaves on pass 0 (%d rejected wrongcluster, %d rejected notonplane) but successfully hit %d on pass %d", this->triangle_index, pass0_rejected_leaf_count_wrongcluster, pass0_rejected_leaf_count_notonplane, hit_leaf_count, pass_index);

					builder.error_state->add_polygon(report_index, polygon.get_elements(), polygon.count, global_real_argb_magenta);
				}
				break;
			}
		}

		if (hit_leaf_count == 0)
		{
			long report_index = match_report_warning(THIS_FILE, 415)(builder.error_state, "triangle thrown outside bsp", "triangle #%d didn't land in any render leaves", this->triangle_index);

			builder.error_state->set_report_flags(report_index, FLAG(_error_report_non_critical_bit));
			builder.error_state->add_polygon(report_index, polygon.get_elements(), polygon.count, global_real_argb_cyan);
		}
		else if (debug)
		{
			long report_index = match_report_warning(THIS_FILE, 426)(builder.error_state, "triangle hit leaves", "triangle #%d hit %d render leaves in cluster #%d (original #%d) on pass #%d (%d rejected wrongcluster, %d rejected notonplane)", this->triangle_index, hit_leaf_count, triangle->section_index, original_section_index, pass_index, wrong_cluster_count, not_on_plane_count);

			builder.error_state->add_polygon(report_index, polygon.get_elements(), polygon.count, global_real_argb_white);
		}
	}

	match_assert(THIS_FILE, 442, builder.connected->sections.is_valid_index(triangle->section_index));
	if (triangle->section_index != original_section_index)
	{
		builder.connected->update_triangle_associated_section_indices(triangle_index);
	}

	return hit_leaf_count;
}

void structure_builder::compress_node_bounds(long node_index, real_rectangle3d const *parent_bounds)
{
	large_bsp3d_node const *collision_node = collision->bsp3d_nodes.get_element(node_index);
	structure_builder_node *node = nodes.get_element(node_index);
	real_rectangle3d approximate_world_bounds;
	short child;

	quantize_real_to_byte_rectangle3d(parent_bounds, &node->bounds, &node->compressed_bounds);
	dequantize_byte_to_real_rectangle3d(parent_bounds, &node->compressed_bounds, &approximate_world_bounds);

	for (child = 0; child < 2; child++)
	{
		if (LARGE_BSP3D_CHILD_INDEX_IS_LEAF(collision_node->child_indices[child]))
		{
			if (collision_node->child_indices[child] != NONE)
			{
				structure_builder_leaf *leaf = leaves.get_element(LARGE_BSP3D_DESIGNATOR_INDEX(collision_node->child_indices[child]));

				quantize_real_to_byte_rectangle3d(&approximate_world_bounds, &leaf->bounds, &leaf->compressed_bounds);
			}
		}
		else
		{
			compress_node_bounds(collision_node->child_indices[child], &approximate_world_bounds);
		}
	}
}

/* sets the bounds to what the game will get out of the compressed ones; nobody calls it */
void structure_builder::decompress_node_bounds(long node_index, real_rectangle3d const *parent_bounds)
{
	large_bsp3d_node const *collision_node = collision->bsp3d_nodes.get_element(node_index);
	structure_builder_node *node = nodes.get_element(node_index);
	short child;

	dequantize_byte_to_real_rectangle3d(parent_bounds, &node->compressed_bounds, &node->bounds);

	for (child = 0; child < 2; child++)
	{
		if (LARGE_BSP3D_CHILD_INDEX_IS_LEAF(collision_node->child_indices[child]))
		{
			if (collision_node->child_indices[child] != NONE)
			{
				structure_builder_leaf *leaf = leaves.get_element(LARGE_BSP3D_DESIGNATOR_INDEX(collision_node->child_indices[child]));

				dequantize_byte_to_real_rectangle3d(&node->bounds, &leaf->compressed_bounds, &leaf->bounds);
			}
		}
		else
		{
			decompress_node_bounds(collision_node->child_indices[child], &node->bounds);
		}
	}
}

bool structure_builder::build_render_nodes()
{
	bool success = true;

	nodes.resize(collision->bsp3d_nodes.count);

	world_bounds = *global_null_rectangle3d;
	expand_node_bounds_recursive(0, &world_bounds);
	if (world_bounds.x0 > world_bounds.x1 || world_bounds.y0 > world_bounds.y1 || world_bounds.z0 > world_bounds.z1)
	{
		world_bounds = *global_zero_rectangle3d;
	}
	compress_node_bounds(0, &world_bounds);

	return success;
}

void structure_builder::expand_node_bounds_recursive(long node_index, real_rectangle3d *parent_bounds)
{
	real_rectangle3d *bounds = NULL;

	if (!LARGE_BSP3D_CHILD_INDEX_IS_LEAF(node_index))
	{
		long bsp3d_node_index = node_index;
		large_bsp3d_node const *collision_node = collision->bsp3d_nodes.get_element(bsp3d_node_index);
		structure_builder_node *node = nodes.get_element(bsp3d_node_index);

		node->bounds = *global_null_rectangle3d;
		expand_node_bounds_recursive(collision_node->child_indices[0], &node->bounds);
		expand_node_bounds_recursive(collision_node->child_indices[1], &node->bounds);
		bounds = &node->bounds;
	}
	else if (node_index != NONE)
	{
		long leaf_index = LARGE_BSP3D_DESIGNATOR_INDEX(node_index);
		structure_builder_leaf *leaf = leaves.get_element(leaf_index);

		bounds = &leaf->bounds;
	}

	if (bounds)
	{
		parent_bounds->x0 = MIN(parent_bounds->x0, bounds->x0);
		parent_bounds->x1 = MAX(parent_bounds->x1, bounds->x1);
		parent_bounds->y0 = MIN(parent_bounds->y0, bounds->y0);
		parent_bounds->y1 = MAX(parent_bounds->y1, bounds->y1);
		parent_bounds->z0 = MIN(parent_bounds->z0, bounds->z0);
		parent_bounds->z1 = MAX(parent_bounds->z1, bounds->z1);
	}
}
