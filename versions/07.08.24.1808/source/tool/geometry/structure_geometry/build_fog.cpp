/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"
#include "tool/geometry/collision_geometry/bsp_chopper.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/collision_geometry/real_polygon.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/geometry/structure_geometry/build_fog.h"
#include "tool/geometry/structure_geometry/structure_builder.h"
#include "tool/tool.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\build_fog.cpp"

enum
{
	k_long_bits = LONG_BITS
};

/* where a cluster is, or the part of a portal in it, seen from a fog zone */
enum
{
	_fog_immersion_outside = 0,
	_fog_immersion_intersected,
	_fog_immersion_inside
};

/* the code of the lines of a portal: the immersion if it is the same on both sides, else one of these */
enum
{
	_fog_portal_code_different_fog_planes = 3,
	_fog_portal_code_outside_intersected,
	_fog_portal_code_outside_inside,
	_fog_portal_code_intersected_inside
};

/* ---------- structures */

struct s_fog_triangle
{
	real_point3d points[3];
	long code;
};

/* ---------- prototypes */

static void render_line_block_add_cube(tag_block *block, short type, long code, real_point3d const *center, real radius, bool x, bool y, bool z);

/* ---------- classes */

/* Finds the clusters that a polygon in a fog plane goes through. */
class c_structure_build_fog_triangle_thrower : public bsp_polygon_chopper
{
public:
	c_structure_build_fog_triangle_thrower(structure_builder const *builder, s_structure_fog_plane_debug_info *debug_info, array_template<s_fog_triangle> *triangles, unsigned long *hit_cluster_bitvector, bool render_points);

	bool chop_points(long point_count, real_point3d const *points, real_plane3d const *plane);

protected:
	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
	{
		match_assert(THIS_FILE, 1491, builder);
		match_assert(THIS_FILE, 1492, hit_cluster_bitvector);

		if (leaf_index != NONE)
		{
			structure_builder_leaf const &leaf = *builder->leaves.get_element(leaf_index);
			long cluster_index = leaf.cluster_index;

			if (cluster_index != NONE)
			{
				match_assert(THIS_FILE, 1501, cluster_index>=0 && cluster_index<builder->clusters.count);

				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1502, hit_cluster_bitvector), cluster_index, true);

				if (triangles)
				{
					for (long point_index = 1; point_index < polygon.count - 1; point_index++)
					{
						s_fog_triangle &triangle = triangles->new_element();

						triangle.points[0] = polygon.element(0);
						triangle.points[1] = polygon.element(point_index);
						triangle.points[2] = polygon.element(point_index + 1);
						triangle.code = cluster_index;
					}
				}

				if (render_points && debug_info)
				{
					for (long point_index = 0; point_index < polygon.count; point_index++)
					{
						render_line_block_add_cube(&debug_info->render_lines, _structure_debug_info_render_line_type_fog_plane_boundary_edge, NONE, polygon.get_element(point_index), 0.0625f, true, true, true);
					}
				}
			}
		}
	}

private:
	structure_builder const *builder;
	s_structure_fog_plane_debug_info *debug_info;
	array_template<s_fog_triangle> *triangles;
	unsigned long *hit_cluster_bitvector;
	bool render_points;
};

/* ---------- prototypes */

static void build_fog_planes(structure_bsp *structure, scenario const *scenario, structure_builder const *builder, connected_geometry const *connected, error_report_state *errors);
static void build_fog_zones(structure_bsp *structure, connected_geometry const *connected, error_report_state *errors);
static void build_fog_zone_immersion(structure_bsp *structure, connected_geometry const *connected, error_report_state *errors);
static long find_highest_priority_fog_plane(structure_bsp const *structure, tag_block const *fog_plane_index_block, bool invert_priorities);
static long find_highest_priority_fog_zone(structure_bsp const *structure, tag_block const *fog_zone_index_block);
static void build_cluster_fog_designators(structure_bsp *structure, scenario const *scenario, error_report_state *errors);
static void report_cluster_fog_errors(structure_bsp *structure, error_report_state *errors);
static bool compare_render_lines(void const *a, void const *b, void const *data);
static bool compare_indices(void const *a, void const *b, void const *data);
static void sort_index_block(tag_block *block);
static void sort_fog_debug_info(structure_bsp *structure);
static void triangle_find_clusters(structure_builder const *builder, s_structure_debug_info *debug_info, long fog_plane_index, long triangle_index, real_plane3d const *plane, unsigned long *hit_cluster_bitvector);
static void project_bounds_onto_plane(real_plane3d const *plane, real_rectangle3d const *bounds, real_point3d *points);
static void fog_plane_find_clusters(structure_builder const *builder, s_structure_debug_info *debug_info, long fog_plane_index, real_plane3d const *plane, unsigned long *hit_cluster_bitvector);
static void add_triangle_edge_lines(real_plane3d const *plane, array_template<s_fog_triangle> const *triangles, short boundary_type, short internal_type, tag_block *result);

/* ---------- public code */

bool build_fog(structure_bsp *structure, scenario const *scenario, structure_builder const *builder, connected_geometry const *connected, error_report_state *errors)
{
	s_structure_debug_info *debug_info;

	match_assert(THIS_FILE, 69, structure);
	match_assert(THIS_FILE, 70, builder);
	match_assert(THIS_FILE, 71, connected);
	match_assert(THIS_FILE, 75, structure->debug_info.count==0);

	tool_tag_block_resize(THIS_FILE, 76, &structure->debug_info, 1);
	debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 81, structure)->debug_info, 0, s_structure_debug_info);
	tool_tag_block_resize(THIS_FILE, 83, &debug_info->clusters, structure->clusters.count);

	build_fog_planes(structure, scenario, builder, connected, errors);
	build_fog_zones(structure, connected, errors);
	build_fog_zone_immersion(structure, connected, errors);

	return true;
}

bool build_fog_for_clusters(structure_bsp *structure, scenario const *scenario, error_report_state *errors)
{
	match_assert(THIS_FILE, 99, structure);

	build_cluster_fog_designators(structure, scenario, errors);
	report_cluster_fog_errors(structure, errors);
	sort_fog_debug_info(structure);

	return true;
}

/* ---------- private code */

static void build_fog_planes(structure_bsp *structure, scenario const *scenario, structure_builder const *builder, connected_geometry const *connected, error_report_state *errors)
{
	match_assert(THIS_FILE, 118, structure);
	match_assert(THIS_FILE, 119, builder);

	s_structure_debug_info *debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 126, structure)->debug_info, 0, s_structure_debug_info);
	array_template<unsigned long> visited_triangle_bit_vector;

	visited_triangle_bit_vector.bit_vector_resize(connected->triangles.count);

	for (long base_triangle_index = 0; base_triangle_index < connected->triangles.count; base_triangle_index++)
	{
		connected_triangle const *base_triangle = connected->triangles.get_element(base_triangle_index);
		connected_material const *material = connected->materials.get_element(base_triangle->material_index);

		if (material->type == _connected_material_type_media && !visited_triangle_bit_vector.bit_vector_test_flag(base_triangle_index))
		{
			long plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(base_triangle->plane_designator);
			bool plane_reversed = TRIANGLE_PLANE_DESIGNATOR_REVERSED(base_triangle->plane_designator);
			connected_plane const *plane = connected->planes.get_element(plane_index);
			long new_fog_plane_index = tool_tag_block_add_element(THIS_FILE, 143, &structure->fog_planes);
			long new_fog_plane_debug_info_index = tool_tag_block_add_element(THIS_FILE, 144, &debug_info->fog_planes);
			s_structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 145, structure)->fog_planes, new_fog_plane_index, s_structure_fog_plane);
			s_structure_fog_plane_debug_info *new_fog_plane_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 146, debug_info)->fog_planes, new_fog_plane_debug_info_index, s_structure_fog_plane_debug_info);
			array_template<long> triangle_queue;
			long queue_index = 0;

			match_assert(THIS_FILE, 150, new_fog_plane_index==new_fog_plane_debug_info_index);

			new_fog_plane_debug_info->fog_zone_index = NONE;
			new_fog_plane_debug_info->connected_plane_designator = base_triangle->plane_designator;
			fog_plane->scenario_planar_fog_index = (short)material->material_permutation_index;
			fog_plane->plane = plane->plane;

			if (scenario && scenario->planar_fog_palette.count > material->material_permutation_index)
			{
				s_scenario_planar_fog_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 161, scenario)->planar_fog_palette, material->material_permutation_index, s_scenario_planar_fog_palette_entry);
				long planar_fog_definition_index = tag_load(PLANAR_FOG_DEFINITION_TAG, palette_entry->planar_fog.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

				if (planar_fog_definition_index != NONE)
				{
					s_planar_fog_definition *definition = planar_fog_definition_get(planar_fog_definition_index);

					SET_FLAG(fog_plane->flags, _structure_fog_plane_extend_infinitely_while_visible_bit, TEST_FLAG(definition->flags, _planar_fog_extend_infinitely_while_visible_bit));
					SET_FLAG(fog_plane->flags, _structure_fog_plane_do_not_floodfill_bit, TEST_FLAG(definition->flags, _planar_fog_do_not_floodfill_bit));
					SET_FLAG(fog_plane->flags, _structure_fog_plane_aggressive_floodfill_bit, TEST_FLAG(definition->flags, _planar_fog_aggressive_floodfill_bit));
					fog_plane->priority = definition->priority;
				}
			}

			if (plane_reversed)
			{
				plane3d_negate(&fog_plane->plane, &fog_plane->plane);
			}

			{
				array_template<unsigned long> visited_edge_bit_vector;

				visited_edge_bit_vector.bit_vector_resize(connected->edges.count);

				triangle_queue.new_element() = base_triangle_index;
				visited_triangle_bit_vector.bit_vector_set_flag(base_triangle_index, true);

				while (queue_index < triangle_queue.count)
				{
					long triangle_index = triangle_queue.element(queue_index++);
					connected_triangle const *triangle = connected->triangles.get_element(triangle_index);

					match_assert(THIS_FILE, 200, triangle->material_index==base_triangle->material_index);
					match_assert(THIS_FILE, 201, triangle->plane_designator==base_triangle->plane_designator);

					for (long triangle_edge_index = 0; triangle_edge_index < k_edges_per_triangle_count; triangle_edge_index++)
					{
						long edge_designator = triangle->edge_designators[triangle_edge_index];
						long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
						connected_edge const *edge = connected->edges.get_element(edge_index);
						long fog_triangle_count = 0;

						for (long index = 0; index < edge->adjacent_triangle_designators.count; index++)
						{
							long adjacent_triangle_designator = edge->adjacent_triangle_designators.element(index);
							long adjacent_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(adjacent_triangle_designator);
							connected_triangle const *adjacent_triangle = connected->triangles.get_element(adjacent_triangle_index);

							if (adjacent_triangle->material_index == base_triangle->material_index && adjacent_triangle->plane_designator == base_triangle->plane_designator)
							{
								if (!visited_triangle_bit_vector.bit_vector_test_flag(adjacent_triangle_index))
								{
									visited_triangle_bit_vector.bit_vector_set_flag(adjacent_triangle_index, true);
									triangle_queue.new_element() = adjacent_triangle_index;
								}

								fog_triangle_count++;
							}
						}

						if (!visited_edge_bit_vector.bit_vector_test_flag(edge_index))
						{
							connected_point const *point0 = connected->points.get_element(edge->point_indices[0]);
							connected_point const *point1 = connected->points.get_element(edge->point_indices[1]);
							long render_line_index = tool_tag_block_add_element(THIS_FILE, 234, &new_fog_plane_debug_info->render_lines);
							s_structure_debug_info_render_line *render_line = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 235, new_fog_plane_debug_info)->render_lines, render_line_index, s_structure_debug_info_render_line);

							visited_edge_bit_vector.bit_vector_set_flag(edge_index, true);

							render_line->points[0] = point0->position;
							render_line->points[1] = point1->position;
							if (fog_triangle_count == 1)
							{
								render_line->type = _structure_debug_info_render_line_type_fog_plane_boundary_edge;
							}
							else
							{
								render_line->type = _structure_debug_info_render_line_type_fog_plane_internal_edge;
							}
							render_line->code = NONE;
							render_line->pad_thai = 0;
						}
					}
				}
			}

			{
				array_template<unsigned long> hit_cluster_bit_vector;

				hit_cluster_bit_vector.bit_vector_resize(structure->clusters.count);

				for (queue_index = 0; queue_index < triangle_queue.count; queue_index++)
				{
					long triangle_index = triangle_queue.element(queue_index);

					triangle_find_clusters(builder, debug_info, new_fog_plane_index, triangle_index, &fog_plane->plane, hit_cluster_bit_vector.get_elements());
				}

				for (long index = 0; index < structure->clusters.count; index++)
				{
					if (hit_cluster_bit_vector.bit_vector_test_flag(index))
					{
						s_structure_cluster_debug_info *cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 287, debug_info)->clusters, index, s_structure_cluster_debug_info);

						*TAG_BLOCK_GET_ELEMENT(&cluster_debug_info->fog_plane_indices, tool_tag_block_add_element(THIS_FILE, 289, &cluster_debug_info->fog_plane_indices), long) = new_fog_plane_index;
						*TAG_BLOCK_GET_ELEMENT(&new_fog_plane_debug_info->intersected_cluster_indices, tool_tag_block_add_element(THIS_FILE, 290, &new_fog_plane_debug_info->intersected_cluster_indices), long) = index;

						if (cluster_debug_info->fog_plane_indices.count > 1)
						{
							SET_FLAG(cluster_debug_info->error_flags, _structure_cluster_debug_info_error_multiple_fog_plane_bit, true);
						}
					}
				}

				{
					array_template<unsigned long> infinite_extent_hit_cluster_bit_vector;

					infinite_extent_hit_cluster_bit_vector.bit_vector_resize(structure->clusters.count);
					fog_plane_find_clusters(builder, debug_info, new_fog_plane_index, &fog_plane->plane, infinite_extent_hit_cluster_bit_vector.get_elements());

					for (long index = 0; index < structure->clusters.count; index++)
					{
						if (infinite_extent_hit_cluster_bit_vector.bit_vector_test_flag(index))
						{
							if (!hit_cluster_bit_vector.bit_vector_test_flag(index))
							{
								*TAG_BLOCK_GET_ELEMENT(&new_fog_plane_debug_info->infinite_extent_intersected_cluster_indices, tool_tag_block_add_element(THIS_FILE, 321, &new_fog_plane_debug_info->infinite_extent_intersected_cluster_indices), long) = index;
							}
						}
						else if (hit_cluster_bit_vector.bit_vector_test_flag(index))
						{
							s_structure_cluster_debug_info *cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 330, debug_info)->clusters, index, s_structure_cluster_debug_info);

							error(_error_silent, c_string_resource(3745).c_str(), new_fog_plane_index, fog_plane->scenario_planar_fog_index, index);
							SET_FLAG(cluster_debug_info->warning_flags, _structure_cluster_debug_info_warning_fog_plane_missed_bit, true);
						}
					}
				}
			}
		}
	}
}

static void build_fog_zones(structure_bsp *structure, connected_geometry const *connected, error_report_state *errors)
{
	match_assert(THIS_FILE, 355, structure);
	match_assert(THIS_FILE, 356, connected);

	s_structure_debug_info *debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 362, structure)->debug_info, 0, s_structure_debug_info);
	array_template<unsigned long> visited_fog_plane_bit_vector;

	visited_fog_plane_bit_vector.bit_vector_resize(structure->fog_planes.count);

	for (long base_fog_plane_index = 0; base_fog_plane_index < structure->fog_planes.count; base_fog_plane_index++)
	{
		if (!visited_fog_plane_bit_vector.bit_vector_test_flag(base_fog_plane_index))
		{
			s_structure_fog_plane_debug_info *base_fog_plane_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 372, debug_info)->fog_planes, base_fog_plane_index, s_structure_fog_plane_debug_info);
			s_structure_fog_plane *base_fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 373, structure)->fog_planes, base_fog_plane_index, s_structure_fog_plane);
			long fog_zone_index = tool_tag_block_add_element(THIS_FILE, 374, &debug_info->fog_zones);
			s_structure_fog_zone_debug_info *fog_zone = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 375, debug_info)->fog_zones, fog_zone_index, s_structure_fog_zone_debug_info);
			array_template<unsigned long> visited_cluster_bit_vector;
			array_template<unsigned long> visited_collision_fog_plane_bitvector;
			array_template<long> cluster_queue;
			long queue_index = 0;

			fog_zone->media_index = base_fog_plane->scenario_planar_fog_index;
			fog_zone->base_fog_plane_index = base_fog_plane_index;

			visited_cluster_bit_vector.bit_vector_resize(structure->clusters.count);
			visited_collision_fog_plane_bitvector.bit_vector_resize(structure->fog_planes.count);

			for (long index = 0; index < base_fog_plane_debug_info->intersected_cluster_indices.count; index++)
			{
				long cluster_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 393, base_fog_plane_debug_info)->intersected_cluster_indices, index, long);

				visited_cluster_bit_vector.bit_vector_set_flag(cluster_index, true);
				cluster_queue.new_element() = cluster_index;
			}

			while (queue_index < cluster_queue.count)
			{
				long cluster_index = cluster_queue.element(queue_index++);
				structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 403, structure)->clusters, cluster_index, structure_cluster);
				s_structure_cluster_debug_info *cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 404, debug_info)->clusters, cluster_index, s_structure_cluster_debug_info);
				array_template<long> fog_plane_indices;
				array_template<long> collision_fog_plane_indices;

				for (long index = 0; index < cluster_debug_info->fog_plane_indices.count; index++)
				{
					long fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 414, cluster_debug_info)->fog_plane_indices, index, long);
					s_structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 415, structure)->fog_planes, fog_plane_index, s_structure_fog_plane);

					if (fog_plane->scenario_planar_fog_index == base_fog_plane->scenario_planar_fog_index)
					{
						fog_plane_indices.new_element() = fog_plane_index;
					}
					else
					{
						collision_fog_plane_indices.new_element() = fog_plane_index;
					}
				}

				if (!TEST_FLAG(base_fog_plane->flags, _structure_fog_plane_do_not_floodfill_bit))
				{
					for (long index = 0; index < cluster->portal_indices.count; index++)
					{
						long portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 435, cluster)->portal_indices, index, short);
						cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 436, structure)->cluster_portals, portal_index, cluster_portal);
						bool portal_below_fog_plane = false;
						bool portal_not_above_fog_plane = true;

						for (long zone_index = 0; zone_index < fog_plane_indices.count; zone_index++)
						{
							long fog_plane_index = fog_plane_indices.element(zone_index);
							s_structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 445, structure)->fog_planes, fog_plane_index, s_structure_fog_plane);

							for (long vertex_index = 0; vertex_index < portal->vertices.count; vertex_index++)
							{
								real_point3d const *vertex = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 450, portal)->vertices, vertex_index, real_point3d);
								real distance = plane3d_distance_to_point(&fog_plane->plane, vertex);

								if (distance < -_real_epsilon)
								{
									portal_below_fog_plane = true;
								}
								else if (distance > _real_epsilon)
								{
									portal_not_above_fog_plane = false;
								}
							}
						}

						if (fog_plane_indices.count == 0)
						{
							portal_below_fog_plane = true;
						}

						if ((portal_below_fog_plane && TEST_FLAG(base_fog_plane->flags, _structure_fog_plane_aggressive_floodfill_bit)) || portal_not_above_fog_plane)
						{
							long adjacent_cluster_index = NONE;

							if (portal->cluster_indices[0] != cluster_index)
							{
								adjacent_cluster_index = portal->cluster_indices[0];
							}
							else
							{
								match_assert(THIS_FILE, 481, portal->cluster_indices[1]!=cluster_index);
								adjacent_cluster_index = portal->cluster_indices[1];
							}

							if (!visited_cluster_bit_vector.bit_vector_test_flag(adjacent_cluster_index))
							{
								visited_cluster_bit_vector.bit_vector_set_flag(adjacent_cluster_index, true);
								cluster_queue.new_element() = adjacent_cluster_index;
							}
						}
					}
				}

				if (fog_plane_indices.count > 0)
				{
					for (long index = 0; index < fog_plane_indices.count; index++)
					{
						long fog_plane_index = fog_plane_indices.element(index);

						if (!visited_fog_plane_bit_vector.bit_vector_test_flag(fog_plane_index))
						{
							s_structure_fog_plane_debug_info *fog_plane_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 505, debug_info)->fog_planes, fog_plane_index, s_structure_fog_plane_debug_info);

							visited_fog_plane_bit_vector.bit_vector_set_flag(fog_plane_index, true);
							*TAG_BLOCK_GET_ELEMENT(&fog_zone->bounding_fog_plane_indices, tool_tag_block_add_element(THIS_FILE, 508, &fog_zone->bounding_fog_plane_indices), long) = fog_plane_index;
							fog_plane_debug_info->fog_zone_index = fog_zone_index;
						}
					}
				}
				else
				{
					*TAG_BLOCK_GET_ELEMENT(&fog_zone->immersed_cluster_indices, tool_tag_block_add_element(THIS_FILE, 516, &fog_zone->immersed_cluster_indices), long) = cluster_index;
					*TAG_BLOCK_GET_ELEMENT(&cluster_debug_info->containing_fog_zone_indices, tool_tag_block_add_element(THIS_FILE, 517, &cluster_debug_info->containing_fog_zone_indices), long) = fog_zone_index;

					if (cluster_debug_info->containing_fog_zone_indices.count > 1)
					{
						SET_FLAG(cluster_debug_info->error_flags, _structure_cluster_debug_info_error_fog_zone_immersion_bit, true);
					}
				}

				if (collision_fog_plane_indices.count > 0)
				{
					for (long index = 0; index < collision_fog_plane_indices.count; index++)
					{
						long fog_plane_index = collision_fog_plane_indices.element(index);

						if (!visited_collision_fog_plane_bitvector.bit_vector_test_flag(fog_plane_index))
						{
							visited_collision_fog_plane_bitvector.bit_vector_set_flag(fog_plane_index, true);
							*TAG_BLOCK_GET_ELEMENT(&fog_zone->collision_fog_plane_indices, tool_tag_block_add_element(THIS_FILE, 536, &fog_zone->collision_fog_plane_indices), long) = fog_plane_index;
						}

						SET_FLAG(cluster_debug_info->error_flags, _structure_cluster_debug_info_error_fog_zone_collision_bit, true);
					}
				}
			}
		}
	}
}

static void build_fog_zone_immersion(structure_bsp *structure, connected_geometry const *connected, error_report_state *errors)
{
	match_assert(THIS_FILE, 562, structure);
	match_assert(THIS_FILE, 563, connected);

	s_structure_debug_info *debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 570, structure)->debug_info, 0, s_structure_debug_info);
	array_template<unsigned long> visited_bad_portal_bit_vector;

	visited_bad_portal_bit_vector.bit_vector_resize(structure->cluster_portals.count);

	for (long fog_zone_index = 0; fog_zone_index < debug_info->fog_zones.count; fog_zone_index++)
	{
		s_structure_fog_zone_debug_info *fog_zone_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 578, debug_info)->fog_zones, fog_zone_index, s_structure_fog_zone_debug_info);
		s_structure_fog_plane *base_fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 579, structure)->fog_planes, fog_zone_debug_info->base_fog_plane_index, s_structure_fog_plane);
		array_template<unsigned long> visited_portal_bit_vector;
		array_template<long> cluster_indices;
		array_template<char> cluster_immersion_codes;

		visited_portal_bit_vector.bit_vector_resize(structure->cluster_portals.count);
		cluster_immersion_codes.resize_fill(structure->clusters.count, _fog_immersion_outside);

		for (long index = 0; index < fog_zone_debug_info->immersed_cluster_indices.count; index++)
		{
			long cluster_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 592, fog_zone_debug_info)->immersed_cluster_indices, index, long);
			long immersion = cluster_immersion_codes.element(cluster_index);

			if (immersion == _fog_immersion_outside)
			{
				cluster_indices.new_element() = cluster_index;
				cluster_immersion_codes.element(cluster_index) = _fog_immersion_inside;
			}
			else
			{
				error(_error_silent, c_string_resource(3746).c_str(), immersion);
			}
		}

		for (long index = 0; index < fog_zone_debug_info->bounding_fog_plane_indices.count; index++)
		{
			long fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 614, fog_zone_debug_info)->bounding_fog_plane_indices, index, long);
			s_structure_fog_plane_debug_info const *fog_plane_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 615, debug_info)->fog_planes, fog_plane_index, s_structure_fog_plane_debug_info);

			for (long intersected_index = 0; intersected_index < fog_plane_debug_info->intersected_cluster_indices.count; intersected_index++)
			{
				long cluster_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 620, fog_plane_debug_info)->intersected_cluster_indices, intersected_index, long);
				long immersion = cluster_immersion_codes.element(cluster_index);

				if (immersion == _fog_immersion_outside)
				{
					cluster_indices.new_element() = cluster_index;
					cluster_immersion_codes.element(cluster_index) = _fog_immersion_intersected;
				}
				else if (immersion != _fog_immersion_intersected)
				{
					error(_error_silent, c_string_resource(3746).c_str(), immersion);
				}
			}
		}

		for (long index = 0; index < cluster_indices.count; index++)
		{
			long cluster_index = cluster_indices.element(index);
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 644, structure)->clusters, cluster_index, structure_cluster);
			s_structure_cluster_debug_info const *cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 645, debug_info)->clusters, cluster_index, s_structure_cluster_debug_info);
			long immersion = cluster_immersion_codes.element(cluster_index);
			real_point3d cluster_centroid;

			cluster_centroid.x = (cluster->bounds.x0 + cluster->bounds.x1) * 0.5f;
			cluster_centroid.y = (cluster->bounds.y0 + cluster->bounds.y1) * 0.5f;
			cluster_centroid.z = (cluster->bounds.z0 + cluster->bounds.z1) * 0.5f;
			render_line_block_add_cube(&fog_zone_debug_info->render_lines, _structure_debug_info_render_line_type_fog_zone_cluster_centroid, immersion, &cluster_centroid, 0.125f, true, true, true);

			for (long cluster_portal_index = 0; cluster_portal_index < cluster->portal_indices.count; cluster_portal_index++)
			{
				long portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 668, cluster)->portal_indices, cluster_portal_index, short);
				cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 669, structure)->cluster_portals, portal_index, cluster_portal);
				long adjacent_immersion = _fog_immersion_outside;
				long adjacent_cluster_index = NONE;

				if (portal->cluster_indices[0] != cluster_index)
				{
					adjacent_cluster_index = portal->cluster_indices[0];
				}
				else
				{
					match_assert(THIS_FILE, 679, portal->cluster_indices[1]!=cluster_index);
					adjacent_cluster_index = portal->cluster_indices[1];
				}

				adjacent_immersion = cluster_immersion_codes.element(adjacent_cluster_index);

				long render_line_index = tool_tag_block_add_element(THIS_FILE, 687, &fog_zone_debug_info->render_lines);
				s_structure_debug_info_render_line *render_line = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 688, fog_zone_debug_info)->render_lines, render_line_index, s_structure_debug_info_render_line);

				render_line->type = _structure_debug_info_render_line_type_fog_zone_floodfill;
				render_line->code = (short)immersion;
				render_line->pad_thai = 0;
				render_line->points[0] = cluster_centroid;
				render_line->points[1] = portal->centroid;

				if (!visited_portal_bit_vector.bit_vector_test_flag(portal_index))
				{
					s_structure_cluster_debug_info const *adjacent_cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 699, debug_info)->clusters, adjacent_cluster_index, s_structure_cluster_debug_info);
					bool uneven = false;
					long code = NONE;

					visited_portal_bit_vector.bit_vector_set_flag(portal_index, true);

					s_structure_fog_plane *fog_plane = NULL;
					s_structure_fog_plane *adjacent_fog_plane = NULL;
					long fog_plane_index = NONE;
					long adjacent_fog_plane_index = NONE;
					long portal_immersion = immersion;
					long adjacent_portal_immersion = adjacent_immersion;
					bool below_fog_plane = false;
					bool above_fog_plane = false;
					bool below_adjacent_fog_plane = false;
					bool above_adjacent_fog_plane = false;

					if (immersion == _fog_immersion_intersected)
					{
						fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 721, cluster_debug_info)->fog_plane_indices, 0, long);
						fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 722, structure)->fog_planes, fog_plane_index, s_structure_fog_plane);
					}

					if (adjacent_immersion == _fog_immersion_intersected)
					{
						adjacent_fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 727, adjacent_cluster_debug_info)->fog_plane_indices, 0, long);
						adjacent_fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 728, structure)->fog_planes, adjacent_fog_plane_index, s_structure_fog_plane);
					}

					for (long vertex_index = 0; vertex_index < portal->vertices.count; vertex_index++)
					{
						real_point3d const *vertex = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 733, portal)->vertices, vertex_index, real_point3d);

						if (fog_plane && portal_immersion == _fog_immersion_intersected)
						{
							real distance = plane3d_distance_to_point(&fog_plane->plane, vertex);

							if (distance < -_real_epsilon)
							{
								below_fog_plane = true;
							}

							if (distance > _real_epsilon)
							{
								above_fog_plane = true;
							}
						}

						if (adjacent_fog_plane && adjacent_portal_immersion == _fog_immersion_intersected)
						{
							real distance = plane3d_distance_to_point(&adjacent_fog_plane->plane, vertex);

							if (distance < -_real_epsilon)
							{
								below_adjacent_fog_plane = true;
							}

							if (distance > _real_epsilon)
							{
								above_adjacent_fog_plane = true;
							}
						}
					}

					if (portal_immersion == _fog_immersion_intersected)
					{
						if (above_fog_plane && !below_fog_plane)
						{
							portal_immersion = _fog_immersion_outside;
						}
						else if (below_fog_plane && !above_fog_plane)
						{
							portal_immersion = _fog_immersion_inside;
						}
					}

					if (adjacent_portal_immersion == _fog_immersion_intersected)
					{
						if (above_adjacent_fog_plane && !below_adjacent_fog_plane)
						{
							adjacent_portal_immersion = _fog_immersion_outside;
						}
						else if (below_adjacent_fog_plane && !above_adjacent_fog_plane)
						{
							adjacent_portal_immersion = _fog_immersion_inside;
						}
					}

					if (portal_immersion == adjacent_portal_immersion)
					{
						code = portal_immersion;

						if (code == _fog_immersion_intersected)
						{
							match_assert(THIS_FILE, 807, fog_plane);
							match_assert(THIS_FILE, 808, adjacent_fog_plane);

							if (fog_plane != adjacent_fog_plane)
							{
								code = _fog_portal_code_different_fog_planes;
								uneven = true;
							}
						}
					}
					else
					{
						long minimum_immersion = MIN(portal_immersion, adjacent_portal_immersion);
						long maximum_immersion = MAX(portal_immersion, adjacent_portal_immersion);

						if (minimum_immersion == _fog_immersion_outside && maximum_immersion == _fog_immersion_intersected)
						{
							code = _fog_portal_code_outside_intersected;
						}
						else if (minimum_immersion == _fog_immersion_outside && maximum_immersion == _fog_immersion_inside)
						{
							code = _fog_portal_code_outside_inside;
						}
						else if (minimum_immersion == _fog_immersion_intersected && maximum_immersion == _fog_immersion_inside)
						{
							code = _fog_portal_code_intersected_inside;
						}

						uneven = true;
					}

					if (uneven &&
						!TEST_FLAG(base_fog_plane->flags, _structure_fog_plane_do_not_floodfill_bit) &&
						!TEST_FLAG(base_fog_plane->flags, _structure_fog_plane_aggressive_floodfill_bit) &&
						!visited_bad_portal_bit_vector.bit_vector_test_flag(portal_index))
					{
						visited_bad_portal_bit_vector.bit_vector_set_flag(portal_index, true);

						if (errors)
						{
							long report_index;
							char error_string[256];

							csnzprintf(error_string, sizeof(error_string), "portal cuts media unevenly (code= %d)", code);
							report_index = match_report_warning(THIS_FILE, 859)(errors, error_string, "portal #%d cuts fog zone #%d (media #%d)", portal_index, fog_zone_index, fog_zone_debug_info->media_index);
							errors->add_polygon_outline(report_index, TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 868, portal)->vertices, 0, real_point3d), portal->vertices.count, global_real_argb_red);
						}
					}

					render_line_block_add_cube(&fog_zone_debug_info->render_lines, _structure_debug_info_render_line_type_fog_zone_portal_centroid, code, &portal->centroid, 0.0625f, true, false, false);

					for (long vertex_index = 0; vertex_index < portal->vertices.count; vertex_index++)
					{
						long next_vertex_index = (vertex_index + 1) % portal->vertices.count;
						real_point3d const *point0 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 891, portal)->vertices, vertex_index, real_point3d);
						real_point3d const *point1 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 892, portal)->vertices, next_vertex_index, real_point3d);
						long render_line_index = tool_tag_block_add_element(THIS_FILE, 896, &fog_zone_debug_info->render_lines);
						s_structure_debug_info_render_line *render_line = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 897, fog_zone_debug_info)->render_lines, render_line_index, s_structure_debug_info_render_line);

						render_line->type = _structure_debug_info_render_line_type_fog_zone_portal_geometry;
						render_line->code = (short)code;
						render_line->pad_thai = 0;
						render_line->points[0] = *point0;
						render_line->points[1] = *point1;
					}
				}
			}
		}
	}
}

static long find_highest_priority_fog_plane(structure_bsp const *structure, tag_block const *fog_plane_index_block, bool invert_priorities)
{
	long best_priority = NONE;
	bool found = false;
	long best_fog_plane_index = NONE;

	match_assert(THIS_FILE, 927, structure);
	match_assert(THIS_FILE, 928, fog_plane_index_block);

	for (long index = 0; index < fog_plane_index_block->count; index++)
	{
		long fog_plane_index = *TAG_BLOCK_GET_ELEMENT(fog_plane_index_block, index, long);
		s_structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 933, structure)->fog_planes, fog_plane_index, s_structure_fog_plane);

		if (!found || best_priority < fog_plane->priority)
		{
			found = true;
			best_priority = fog_plane->priority;
			best_fog_plane_index = fog_plane_index;

			if (invert_priorities)
			{
				best_priority = -best_priority;
			}
		}
	}

	return best_fog_plane_index;
}

static long find_highest_priority_fog_zone(structure_bsp const *structure, tag_block const *fog_zone_index_block)
{
	s_structure_debug_info const *debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 956, structure)->debug_info, 0, s_structure_debug_info);
	long best_priority = NONE;
	bool found = false;
	long best_fog_zone_index = NONE;

	match_assert(THIS_FILE, 962, structure);
	match_assert(THIS_FILE, 963, fog_zone_index_block);

	for (long index = 0; index < fog_zone_index_block->count; index++)
	{
		long fog_zone_index = *TAG_BLOCK_GET_ELEMENT(fog_zone_index_block, index, long);
		s_structure_fog_zone_debug_info const *test_fog_zone = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 968, debug_info)->fog_zones, fog_zone_index, s_structure_fog_zone_debug_info);

		if (test_fog_zone->bounding_fog_plane_indices.count > 0)
		{
			long fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 972, test_fog_zone)->bounding_fog_plane_indices, 0, long);
			s_structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 973, structure)->fog_planes, fog_plane_index, s_structure_fog_plane);

			if (!found || best_priority < fog_plane->priority)
			{
				found = true;
				best_priority = fog_plane->priority;
				best_fog_zone_index = fog_zone_index;
			}
		}
	}

	return best_fog_zone_index;
}

static void build_cluster_fog_designators(structure_bsp *structure, scenario const *scenario, error_report_state *errors)
{
	match_assert(THIS_FILE, 997, structure);

	s_structure_debug_info *debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1003, structure)->debug_info, 0, s_structure_debug_info);

	for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1008, structure)->clusters, cluster_index, structure_cluster);
		s_structure_cluster_debug_info *cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1009, debug_info)->clusters, cluster_index, s_structure_cluster_debug_info);
		unsigned long const *pvs = structure_bsp_get_cluster_pvs(structure, (short)cluster_index);
		array_template<unsigned long> visited_fog_plane_bit_vector;

		visited_fog_plane_bit_vector.bit_vector_resize(structure->fog_planes.count);

		for (long visible_cluster_index = 0; visible_cluster_index < structure->clusters.count; visible_cluster_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1019, pvs), visible_cluster_index))
			{
				structure_cluster *visible_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1021, structure)->clusters, visible_cluster_index, structure_cluster);
				s_structure_cluster_debug_info const *visible_cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1022, debug_info)->clusters, visible_cluster_index, s_structure_cluster_debug_info);

				for (long index = 0; index < visible_cluster_debug_info->fog_plane_indices.count; index++)
				{
					/* always the first one, not the one at index */
					long fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1027, visible_cluster_debug_info)->fog_plane_indices, 0, long);

					if (!visited_fog_plane_bit_vector.bit_vector_test_flag(fog_plane_index))
					{
						visited_fog_plane_bit_vector.bit_vector_set_flag(fog_plane_index, true);
						*TAG_BLOCK_GET_ELEMENT(&cluster_debug_info->visible_fog_plane_indices, tool_tag_block_add_element(THIS_FILE, 1032, &cluster_debug_info->visible_fog_plane_indices), long) = fog_plane_index;

						if (cluster_debug_info->visible_fog_plane_indices.count > 1)
						{
							SET_FLAG(cluster_debug_info->warning_flags, _structure_cluster_debug_info_warning_multiple_visible_fog_plane_bit, true);
						}
					}
				}
			}
		}

		if (cluster_debug_info->visible_fog_plane_indices.count == 1)
		{
			long fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1046, cluster_debug_info)->visible_fog_plane_indices, 0, long);
			s_structure_fog_plane_debug_info const *visible_fog_plane_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1047, debug_info)->fog_planes, fog_plane_index, s_structure_fog_plane_debug_info);
			s_structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1048, structure)->fog_planes, fog_plane_index, s_structure_fog_plane);

			for (long index = 0; index < visible_fog_plane_debug_info->infinite_extent_intersected_cluster_indices.count; index++)
			{
				long intersected_cluster_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1053, visible_fog_plane_debug_info)->infinite_extent_intersected_cluster_indices, index, long);

				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1055, pvs), intersected_cluster_index))
				{
					s_structure_cluster_debug_info *infinite_extent_intersected_cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1057, debug_info)->clusters, intersected_cluster_index, s_structure_cluster_debug_info);
					bool found = false;

					for (long intersected_index = 0; intersected_index < infinite_extent_intersected_cluster_debug_info->fog_plane_indices.count; intersected_index++)
					{
						long intersected_fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1063, infinite_extent_intersected_cluster_debug_info)->fog_plane_indices, intersected_index, long);
						s_structure_fog_plane_debug_info *intersected_fog_plane_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1064, debug_info)->fog_planes, intersected_fog_plane_index, s_structure_fog_plane_debug_info);
						s_structure_fog_plane *intersected_fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1065, structure)->fog_planes, intersected_fog_plane_index, s_structure_fog_plane);

						if (intersected_fog_plane_debug_info->fog_zone_index == visible_fog_plane_debug_info->fog_zone_index &&
							intersected_fog_plane_debug_info->connected_plane_designator == visible_fog_plane_debug_info->connected_plane_designator)
						{
							found = true;
							break;
						}
					}

					if (!found && TEST_FLAG(fog_plane->flags, _structure_fog_plane_extend_infinitely_while_visible_bit))
					{
						SET_FLAG(infinite_extent_intersected_cluster_debug_info->warning_flags, _structure_cluster_debug_info_warning_visible_fog_plane_omission_bit, true);
						*TAG_BLOCK_GET_ELEMENT(&cluster_debug_info->visible_fog_plane_omission_cluster_indices, tool_tag_block_add_element(THIS_FILE, 1082, &cluster_debug_info->visible_fog_plane_omission_cluster_indices), long) = intersected_cluster_index;
					}
				}
			}
		}

		{
			long fog_plane_index = NONE;
			long visible_fog_plane_index = NONE;
			long media_index = NONE;
			bool invert_priorities = false;

			if (scenario && VALID_INDEX(cluster->scenario_atmospheric_fog_index, scenario->atmospheric_fog_palette.count))
			{
				s_scenario_atmospheric_fog_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1104, scenario)->atmospheric_fog_palette, cluster->scenario_atmospheric_fog_index, s_scenario_atmospheric_fog_palette_entry);

				if (TEST_FLAG(palette_entry->camera_immersion_flags, _scenario_atmospheric_fog_camera_immersion_invert_planar_fog_priorities_bit))
				{
					invert_priorities = true;
				}
			}

			if (cluster_debug_info->fog_plane_indices.count > 0)
			{
				fog_plane_index = find_highest_priority_fog_plane(structure, &cluster_debug_info->visible_fog_plane_indices, invert_priorities);
				visible_fog_plane_index = fog_plane_index;

				s_structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1120, structure)->fog_planes, fog_plane_index, s_structure_fog_plane);

				media_index = fog_plane->scenario_planar_fog_index;
			}
			else if (cluster_debug_info->containing_fog_zone_indices.count > 0)
			{
				long fog_zone_index = find_highest_priority_fog_zone(structure, &cluster_debug_info->containing_fog_zone_indices);

				s_structure_fog_zone_debug_info *fog_zone = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1129, debug_info)->fog_zones, fog_zone_index, s_structure_fog_zone_debug_info);

				media_index = fog_zone->media_index;
			}

			if (visible_fog_plane_index == NONE)
			{
				if (media_index != NONE)
				{
					for (long index = 0; index < cluster_debug_info->visible_fog_plane_indices.count; index++)
					{
						long candidate_fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1143, cluster_debug_info)->visible_fog_plane_indices, index, long);
						s_structure_fog_plane_debug_info *visible_fog_plane_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1144, debug_info)->fog_planes, candidate_fog_plane_index, s_structure_fog_plane_debug_info);
						s_structure_fog_zone_debug_info *fog_zone = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1145, debug_info)->fog_zones, visible_fog_plane_debug_info->fog_zone_index, s_structure_fog_zone_debug_info);

						if (fog_zone->media_index == media_index)
						{
							visible_fog_plane_index = candidate_fog_plane_index;
							break;
						}
					}
				}
				else if (cluster_debug_info->visible_fog_plane_indices.count > 0)
				{
					visible_fog_plane_index = find_highest_priority_fog_plane(structure, &cluster_debug_info->visible_fog_plane_indices, invert_priorities);
				}
			}

			cluster->visible_fog_plane_index = (char)visible_fog_plane_index;

			if (fog_plane_index != NONE)
			{
				cluster->planar_fog_designator = (char)((fog_plane_index & k_planar_fog_designator_index_mask) | k_planar_fog_designator_fog_plane_flag);
			}
			else if (media_index != NONE)
			{
				cluster->planar_fog_designator = (char)(media_index & k_planar_fog_designator_index_mask);
			}
			else
			{
				cluster->planar_fog_designator = NONE;
			}
		}
	}
}

static void report_cluster_fog_errors(structure_bsp *structure, error_report_state *errors)
{
	match_assert(THIS_FILE, 1192, structure);

	if (errors)
	{
		s_structure_debug_info *debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1198, structure)->debug_info, 0, s_structure_debug_info);

		for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
		{
			s_structure_cluster_debug_info *cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1203, debug_info)->clusters, cluster_index, s_structure_cluster_debug_info);

			if (cluster_debug_info->error_flags)
			{
				long k_cluster_error_table[] =
				{
					_structure_cluster_debug_info_error_multiple_fog_plane_bit,
					_structure_cluster_debug_info_error_fog_zone_collision_bit,
					_structure_cluster_debug_info_error_fog_zone_immersion_bit
				};
				long k_cluster_warning_table[] =
				{
					_structure_cluster_debug_info_warning_multiple_visible_fog_plane_bit,
					_structure_cluster_debug_info_warning_visible_fog_plane_omission_bit,
					_structure_cluster_debug_info_warning_fog_plane_missed_bit
				};
				real_argb_color const *color = NULL;
				char const *name = NULL;
				unsigned long index;

				for (index = 0; !name && index < NUMBEROF(k_cluster_error_table); index++)
				{
					long error_bit = k_cluster_error_table[index];

					if (TEST_FLAG(cluster_debug_info->error_flags, error_bit))
					{
						color = global_real_argb_red;
						name = structure_bsp_cluster_debug_info_get_error_string_const(error_bit);
						break;
					}
				}

				for (index = 0; !name && index < NUMBEROF(k_cluster_warning_table); index++)
				{
					long warning_bit = k_cluster_warning_table[index];

					if (TEST_FLAG(cluster_debug_info->warning_flags, warning_bit))
					{
						color = global_real_argb_yellow;
						name = structure_bsp_cluster_debug_info_get_warning_string_const(warning_bit);
						break;
					}
				}

				if (name)
				{
					structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1252, structure)->clusters, cluster_index, structure_cluster);
					long report_index = match_report_warning(THIS_FILE, 1255)(errors, name, "cluster #%d", cluster_index);

					errors->add_bounds(report_index, &cluster->bounds, color);
				}
			}
		}
	}
}

static void sort_fog_debug_info(structure_bsp *structure)
{
	match_assert(THIS_FILE, 1315, structure);

	s_structure_debug_info *debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1320, structure)->debug_info, 0, s_structure_debug_info);

	for (long index = 0; index < debug_info->clusters.count; index++)
	{
		s_structure_cluster_debug_info *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1328, debug_info)->clusters, index, s_structure_cluster_debug_info);

		if (cluster->render_lines.count != 0)
		{
			qsort_elements(tag_block_get_address(&cluster->render_lines), cluster->render_lines.count, sizeof(s_structure_debug_info_render_line), compare_render_lines, NULL);
		}

		sort_index_block(&cluster->fog_plane_indices);
		sort_index_block(&cluster->visible_fog_plane_indices);
		sort_index_block(&cluster->visible_fog_plane_omission_cluster_indices);
		sort_index_block(&cluster->containing_fog_zone_indices);
	}

	for (long index = 0; index < debug_info->fog_planes.count; index++)
	{
		s_structure_fog_plane_debug_info *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1353, debug_info)->fog_planes, index, s_structure_fog_plane_debug_info);

		qsort_elements(tag_block_get_address(&fog_plane->render_lines), fog_plane->render_lines.count, sizeof(s_structure_debug_info_render_line), compare_render_lines, NULL);
		sort_index_block(&fog_plane->intersected_cluster_indices);
		sort_index_block(&fog_plane->infinite_extent_intersected_cluster_indices);
	}

	for (long index = 0; index < debug_info->fog_zones.count; index++)
	{
		s_structure_fog_zone_debug_info *fog_zone = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1372, debug_info)->fog_zones, index, s_structure_fog_zone_debug_info);

		qsort_elements(tag_block_get_address(&fog_zone->render_lines), fog_zone->render_lines.count, sizeof(s_structure_debug_info_render_line), compare_render_lines, NULL);
		sort_index_block(&fog_zone->immersed_cluster_indices);
		sort_index_block(&fog_zone->bounding_fog_plane_indices);
		sort_index_block(&fog_zone->collision_fog_plane_indices);
	}
}

static bool compare_render_lines(void const *a, void const *b, void const *data)
{
	s_structure_debug_info_render_line const *render_line0 = (s_structure_debug_info_render_line const *)a;
	s_structure_debug_info_render_line const *render_line1 = (s_structure_debug_info_render_line const *)b;

	return render_line0->type > render_line1->type;
}

static void sort_index_block(tag_block *block)
{
	match_assert(THIS_FILE, 1297, block);

	if (block->count > 1)
	{
		qsort_elements(tag_block_get_address(block), block->count, sizeof(long), compare_indices, NULL);
	}
}

/* This compares the addresses, not the indices. */
static bool compare_indices(void const *a, void const *b, void const *data)
{
	long const *index0 = (long const *)a;
	long const *index1 = (long const *)b;

	return index0 > index1;
}

static void render_line_block_add_cube(tag_block *block, short type, long code, real_point3d const *center, real radius, bool x, bool y, bool z)
{
	match_assert(THIS_FILE, 1400, block);
	match_assert(THIS_FILE, 1401, center);

	if (x || y || z)
	{
		long render_line_index = tool_tag_block_add_element(THIS_FILE, 1451, block);
		s_structure_debug_info_render_line *render_line = TAG_BLOCK_GET_ELEMENT(block, render_line_index, s_structure_debug_info_render_line);

		render_line->type = type;
		render_line->code = (char)code;
		render_line->points[0].x = (real)(center->x - radius);
		render_line->points[0].y = (real)(center->y - radius);
		render_line->points[0].z = (real)(center->z - radius);
		render_line->points[1].x = (real)(center->x + radius);
		render_line->points[1].y = (real)(center->y + radius);
		render_line->points[1].z = (real)(center->z + radius);
		render_line->pad_thai = 0;
		SET_FLAG(render_line->pad_thai, 0, x);
		SET_FLAG(render_line->pad_thai, 1, y);
		SET_FLAG(render_line->pad_thai, 2, z);
	}
}

/* ---------- code/c_structure_build_fog_triangle_thrower */

c_structure_build_fog_triangle_thrower::c_structure_build_fog_triangle_thrower(structure_builder const *builder, s_structure_fog_plane_debug_info *debug_info, array_template<s_fog_triangle> *triangles, unsigned long *hit_cluster_bitvector, bool render_points) :
	bsp_polygon_chopper(builder->collision->bsp3d_nodes.count, builder->collision->bsp3d_nodes.get_elements(), builder->collision->planes.count, builder->collision->planes.get_elements(), 1.0f / 4096.0f, true, false),
	builder(builder),
	debug_info(debug_info),
	triangles(triangles),
	hit_cluster_bitvector(hit_cluster_bitvector),
	render_points(render_points)
{
}

bool c_structure_build_fog_triangle_thrower::chop_points(long point_count, real_point3d const *points, real_plane3d const *plane)
{
	real_polygon3d polygon;

	match_assert(THIS_FILE, 1575, point_count>=k_vertices_per_triangle_count);
	match_assert(THIS_FILE, 1576, points);
	match_assert(THIS_FILE, 1577, plane);

	polygon_plane_designator = NONE;
	polygon_plane = *plane;

	polygon.resize(point_count);

	for (long point_index = 0; point_index < point_count; point_index++)
	{
		polygon.element(point_index) = points[point_index];
	}

	current_depth = 0;
	chop(polygon, NONE);

	if (triangles && debug_info)
	{
		add_triangle_edge_lines(plane, triangles, _structure_debug_info_render_line_type_fog_plane_boundary_edge, _structure_debug_info_render_line_type_fog_plane_internal_edge, &debug_info->render_lines);
	}

	return true;
}

/* ---------- private code */

static void triangle_find_clusters(structure_builder const *builder, s_structure_debug_info *debug_info, long fog_plane_index, long triangle_index, real_plane3d const *plane, unsigned long *hit_cluster_bitvector)
{
	s_structure_fog_plane_debug_info *fog_plane_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1649, debug_info)->fog_planes, fog_plane_index, s_structure_fog_plane_debug_info);
	c_structure_build_fog_triangle_thrower thrower(builder, fog_plane_debug_info, NULL, hit_cluster_bitvector, true);
	real_point3d points[k_vertices_per_triangle_count];
	connected_triangle const *triangle = builder->connected->triangles.get_element(triangle_index);

	for (long vertex_index = 0; vertex_index < k_vertices_per_triangle_count; vertex_index++)
	{
		long connected_vertex_index = triangle->vertex_indices[vertex_index];
		connected_vertex const *vertex = builder->connected->vertices.get_element(connected_vertex_index);
		connected_point const *point = builder->connected->points.get_element(vertex->point_index);

		points[vertex_index] = point->position;
	}

	thrower.chop_points(k_vertices_per_triangle_count, points, plane);
}

/* The corners of the bounds, moved onto the plane along the axis that it faces most. */
static void project_bounds_onto_plane(real_plane3d const *plane, real_rectangle3d const *bounds, real_point3d *points)
{
	long projection = projection_from_vector3d(&plane->n);
	bool sign = projection_sign_from_vector3d(&plane->n, (short)projection);
	real minimum_a = bounds->m[global_projection3d_mappings[projection][sign][0]][0];
	real maximum_a = bounds->m[global_projection3d_mappings[projection][sign][0]][1];
	real minimum_b = bounds->m[global_projection3d_mappings[projection][sign][1]][0];
	real maximum_b = bounds->m[global_projection3d_mappings[projection][sign][1]][1];
	real_point2d p[4];

	set_real_point2d(&p[0], minimum_a, minimum_b);
	set_real_point2d(&p[1], maximum_a, minimum_b);
	set_real_point2d(&p[2], maximum_a, maximum_b);
	set_real_point2d(&p[3], minimum_a, maximum_b);

	for (long point_index = 0; point_index < 4; point_index++)
	{
		project_point2d(&p[point_index], plane, (short)projection, sign, &points[point_index]);
	}
}

static void fog_plane_find_clusters(structure_builder const *builder, s_structure_debug_info *debug_info, long fog_plane_index, real_plane3d const *plane, unsigned long *hit_cluster_bitvector)
{
	array_template<s_fog_triangle> triangles;
	s_structure_fog_plane_debug_info *fog_plane_debug_info = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1689, debug_info)->fog_planes, fog_plane_index, s_structure_fog_plane_debug_info);
	c_structure_build_fog_triangle_thrower thrower(builder, fog_plane_debug_info, &triangles, hit_cluster_bitvector, false);
	real_point3d points[4];

	project_bounds_onto_plane(plane, &builder->world_bounds, points);
	thrower.chop_points(NUMBEROF(points), points, plane);
}

/* Adds the edges of the areas of triangles that have the same code. */
static void add_triangle_edge_lines(real_plane3d const *plane, array_template<s_fog_triangle> const *triangles, short boundary_type, short internal_type, tag_block *result)
{
	bool success = true;

	match_assert(THIS_FILE, 1739, plane);
	match_assert(THIS_FILE, 1740, triangles);
	match_assert(THIS_FILE, 1741, result);

	if (triangles->count > 0)
	{
		error_report_state afterhours_error_state(false);
		intermediate_geometry afterhours_intermediate_geometry(&afterhours_error_state, 0);
		connected_geometry afterhours_connected_geometry;
		long material_count = 0;

		if (success)
		{
			for (long index = 0; index < triangles->count; index++)
			{
				s_fog_triangle const *triangle = triangles->get_element(index);
				intermediate_triangle *new_triangle = afterhours_intermediate_geometry.triangles.get_new_element();

				csmemset(new_triangle, 0, sizeof(*new_triangle));

				match_assert(THIS_FILE, 1762, triangle->code>=0);

				new_triangle->material_index = triangle->code;

				material_count = MAX(triangle->code + 1, material_count);

				for (long vertex_index = 0; vertex_index < NUMBER_OF_VERTICES_PER_INTERMEDIATE_TRIANGLE; vertex_index++)
				{
					long new_vertex_index = afterhours_intermediate_geometry.vertices.new_element_index();
					intermediate_vertex *new_vertex = afterhours_intermediate_geometry.vertices.get_element(new_vertex_index);

					csmemset(new_vertex, 0, sizeof(*new_vertex));
					csmemset(new_vertex->node_indices, NONE, sizeof(new_vertex->node_indices));
					new_vertex->position = triangle->points[vertex_index];
					new_vertex->normal = plane->n;
					new_triangle->vertex_indices[vertex_index] = new_vertex_index;
				}
			}
		}

		if (success)
		{
			for (long index = 0; index < material_count; index++)
			{
				intermediate_material *new_material = afterhours_intermediate_geometry.materials.get_new_element();

				csnzprintf(new_material->name, NUMBEROF(new_material->name), L"x%04dx", index);
				csnzprintf(new_material->shader_name, NUMBEROF(new_material->shader_name), L"x%04dx", index);
			}
		}

		if (success)
		{
			afterhours_connected_geometry.setup(L"afterhours", L"afterhours", global_identity_orientation, &afterhours_error_state, FLAG(_connected_geometry_parameter_ignore_LODs_bit));
		}

		if (success)
		{
			connected_geometry_load_parameters afterhours_parameters;

			csmemset(&afterhours_parameters, 0, sizeof(afterhours_parameters));
			success = success && afterhours_connected_geometry.add_intermediate_geometry(&afterhours_intermediate_geometry, &afterhours_parameters);
		}

		if (success)
		{
			success = success && afterhours_connected_geometry.build();
		}

		if (success)
		{
			connected_geometry_process_parameters afterhours_parameters;

			csmemset(&afterhours_parameters, 0, sizeof(afterhours_parameters));
			afterhours_parameters.flags =
				FLAG(_connected_geometry_process_weld_points_bit) |
				FLAG(_connected_geometry_process_weld_vertices_bit) |
				FLAG(_connected_geometry_process_build_edges_bit) |
				FLAG(_connected_geometry_process_check_edges_bit) |
				FLAG(_connected_geometry_process_compute_world_bounds_bit);
			afterhours_parameters.point_precise_position_tolerance = 1.0f / 2048.0f;
			afterhours_parameters.point_coarse_position_tolerance = 1.0f / 256.0f;

			success = success && afterhours_connected_geometry.process(&afterhours_parameters);
		}

		if (success)
		{
			for (long index = 0; index < afterhours_connected_geometry.edges.count; index++)
			{
				connected_edge const *edge = afterhours_connected_geometry.edges.get_element(index);
				unsigned long visited_triangle_flags = 0;

				match_assert(THIS_FILE, 1946, edge->adjacent_triangle_designators.count<k_long_bits);

				for (long base_index = 0; base_index < edge->adjacent_triangle_designators.count; base_index++)
				{
					if (!TEST_FLAG(visited_triangle_flags, base_index))
					{
						long base_triangle_designator = edge->adjacent_triangle_designators.element(base_index);
						long base_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(base_triangle_designator);
						connected_triangle const *base_triangle = afterhours_connected_geometry.triangles.get_element(base_triangle_index);
						long triangle_count = 0;

						for (long test_index = base_index; test_index < edge->adjacent_triangle_designators.count; test_index++)
						{
							long triangle_designator = edge->adjacent_triangle_designators.element(test_index);
							long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
							connected_triangle const *triangle = afterhours_connected_geometry.triangles.get_element(triangle_index);

							if (triangle->material_index == base_triangle->material_index)
							{
								triangle_count++;
								SET_FLAG(visited_triangle_flags, test_index, true);
							}
						}

						if (triangle_count == 1 || triangle_count == 2)
						{
							connected_point const *point0 = afterhours_connected_geometry.points.get_element(edge->point_indices[0]);
							connected_point const *point1 = afterhours_connected_geometry.points.get_element(edge->point_indices[1]);
							long render_line_index = tool_tag_block_add_element(THIS_FILE, 1977, result);
							s_structure_debug_info_render_line *render_line = TAG_BLOCK_GET_ELEMENT(result, render_line_index, s_structure_debug_info_render_line);

							render_line->points[0] = point0->position;
							render_line->points[1] = point1->position;

							if (triangle_count == 1)
							{
								render_line->type = boundary_type;
							}
							else
							{
								render_line->type = internal_type;
							}

							render_line->code = (short)base_triangle->material_index;
							render_line->pad_thai = 0;
						}
					}
				}
			}
		}
	}
}
