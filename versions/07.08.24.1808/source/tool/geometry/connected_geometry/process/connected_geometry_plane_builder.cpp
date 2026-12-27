/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "render/render_debug.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/process/connected_geometry_plane_builder.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\process\\connected_geometry_plane_builder.cpp"

enum
{
	MAXIMUM_PLANE_BUILDER_ITERATIONS = 1000,
	NUMBER_OF_SPLIT_PASSES = 4
};

static real const _plane_normal_precise_epsilon = 1e-12f;
static real const _plane_normal_robust_epsilon = 1e-6f;
static real const _plane_point_tolerance = 1.0f / 4096.0f;
static real const _move_point_error_scale = 5.0f;
static real const _move_point_tolerance_scale = 2.0f;
static real const _add_point_distance_scale = 5.0f;
static real const _least_squares_damping = 0.005f;
static real const _portal_tolerance_scale = 2.0f;
static double const _plane_minimum_flatness = 10.0;
static double const _plane_maximum_thinness = 0.1;
static real const _merge_plane_error_scale = 1.25f;
static real_plane3d const _debug_plane = {{0.0f, 1.0f, 0.0f}, 326.23f};

static real const _plane_point_converged_tolerance = 0.1f * _plane_point_tolerance;
static real const _precise_point_distance_tolerance = _plane_point_tolerance / _move_point_tolerance_scale;

/* ---------- macros */

#define DEGREES_TO_RADIANS(degrees) (k_degrees_to_radians * (degrees))

#define BSP3D_EPSILON (1.0f / 4096.0f)
#define REAL_PRECISION FLT_EPSILON

#define realpoint3dcmp(a, b) (realcmp((a)->x, (b)->x) && realcmp((a)->y, (b)->y) && realcmp((a)->z, (b)->z))

#define PLANE_GRID_BUCKET_INDEX(grid, coordinates) \
	(((coordinates)[_z] + (grid)->radius) * ((grid)->width * (grid)->width) + ((coordinates)[_y] + (grid)->radius) * (grid)->width + ((coordinates)[_x] + (grid)->radius))

#define PLANE_POINT_DESIGNATOR(point_index, on_triangle) (((point_index) & LONG_MAX) | ((on_triangle) ? LONG_MIN : 0))
#define PLANE_POINT_DESIGNATOR_INDEX(designator) ((designator) & LONG_MAX)
#define PLANE_POINT_DESIGNATOR_ONTRIANGLE(designator) (((designator) & LONG_MIN) != 0)

/* ---------- code */

connected_plane_builder::connected_plane_builder(connected_geometry *geometry, error_report_state *error_state)
{
	match_assert(THIS_FILE, 143, geometry);

	this->geometry = geometry;
	this->error_state = error_state;
	this->verbose = TEST_FLAG(geometry->parameter_flags, _connected_geometry_parameter_verbose_bit);
	this->status_flags = 0;
}

connected_plane_builder::~connected_plane_builder()
{
}

bool connected_plane_builder::build(long flags, real tiny_geometry_size, real tiny_add_point_distance_tolerance, real tiny_move_point_distance_tolerance, real large_geometry_size, real large_add_point_distance_tolerance, real large_move_point_distance_tolerance, real add_triangle_normal_angle_tolerance, real merge_plane_normal_angle_tolerance, real merge_plane_tolerance_scale, real node_weight_epsilon)
{
	bool success = true;

	match_assert(THIS_FILE, 177, VALID_BITS(flags, NUMBER_OF_CONNECTED_PLANE_BUILDER_FLAGS));
	match_assert(THIS_FILE, 178, tiny_add_point_distance_tolerance > 0.0f);
	match_assert(THIS_FILE, 179, tiny_move_point_distance_tolerance > 0.0f);
	match_assert(THIS_FILE, 180, large_geometry_size > tiny_geometry_size);
	match_assert(THIS_FILE, 181, large_add_point_distance_tolerance > tiny_move_point_distance_tolerance);
	match_assert(THIS_FILE, 182, large_move_point_distance_tolerance > tiny_move_point_distance_tolerance);
	match_assert(THIS_FILE, 183, add_triangle_normal_angle_tolerance > 0.0f);

	this->flags = flags;
	this->tiny_geometry_size = tiny_geometry_size;
	this->large_geometry_size = large_geometry_size;
	this->merge_plane_tolerance_scale = merge_plane_tolerance_scale;
	this->merge_plane_distance_tolerance = merge_plane_tolerance_scale * large_move_point_distance_tolerance;
	this->node_weight_epsilon = node_weight_epsilon;

	this->tiny_add_point_distance_tolerance[_plane_builder_grid_normal] = tiny_add_point_distance_tolerance;
	this->tiny_move_point_distance_tolerance[_plane_builder_grid_normal] = tiny_move_point_distance_tolerance;
	this->large_add_point_distance_tolerance[_plane_builder_grid_normal] = large_add_point_distance_tolerance;
	this->large_move_point_distance_tolerance[_plane_builder_grid_normal] = large_move_point_distance_tolerance;
	this->add_triangle_normal_cosine_tolerance[_plane_builder_grid_normal] = cos(DEGREES_TO_RADIANS(add_triangle_normal_angle_tolerance));
	this->merge_plane_normal_angle_tolerance[_plane_builder_grid_normal] = DEGREES_TO_RADIANS(merge_plane_normal_angle_tolerance);

	this->tiny_add_point_distance_tolerance[_plane_builder_grid_portal] = tiny_add_point_distance_tolerance * _portal_tolerance_scale;
	this->tiny_move_point_distance_tolerance[_plane_builder_grid_portal] = tiny_move_point_distance_tolerance * _portal_tolerance_scale;
	this->large_add_point_distance_tolerance[_plane_builder_grid_portal] = large_add_point_distance_tolerance * _portal_tolerance_scale;
	this->large_move_point_distance_tolerance[_plane_builder_grid_portal] = large_move_point_distance_tolerance * _portal_tolerance_scale;
	this->add_triangle_normal_cosine_tolerance[_plane_builder_grid_portal] = cos(DEGREES_TO_RADIANS(add_triangle_normal_angle_tolerance) * _portal_tolerance_scale);
	this->merge_plane_normal_angle_tolerance[_plane_builder_grid_portal] = DEGREES_TO_RADIANS(merge_plane_normal_angle_tolerance) * _portal_tolerance_scale;

	begin();

	if (geometry->triangles.count > 0)
	{
		build_planes();
	}

	end();

	return success;
}

void connected_plane_builder::plane_builder_progress_new(wchar_t const *description, void *data)
{
}

void connected_plane_builder::plane_builder_progress_done(wchar_t const *description, void *data)
{
}

void connected_plane_builder::build_planes()
{
	long previous_split_count = 0;
	bool failed = false;

	analyze_initial_points();
	create_initial_planes();
	globally_merge_planes(_plane_builder_merge_phase_initial);
	debug_initial_planes();
	reset_movement_pass();
	debug_planes("original", true);

	progress_callbacks callbacks;

	csmemset(&callbacks, 0, sizeof(callbacks));
	callbacks.new_proc = plane_builder_progress_new;
	callbacks.done_proc = plane_builder_progress_done;
	progress_set_custom_callbacks(&callbacks);

	while (true)
	{
		long pass_index = 0;
		long split_count;

		begin_move_pass(diagnostics.iteration_count);

		while (true)
		{
			move_points(pass_index);
			rebuild_plane_equations(pass_index);

			if (!accept_points())
			{
				break;
			}

			pass_index++;
		}

		find_correct_planes();
		find_incorrect_planes();
		split_count = split_incorrect_planes();
		update_finished_points();

		if (split_count == 0 && previous_split_count == 0)
		{
			if (TEST_FLAG(status_flags, _plane_builder_status_merged_post_split_bit))
			{
				break;
			}
			else
			{
				globally_merge_planes(_plane_builder_merge_phase_post_split);
				SET_FLAG(status_flags, _plane_builder_status_merged_post_split_bit, true);
				reset_movement_pass();
			}
		}
		else if (split_count == 0)
		{
			reset_movement_pass();
		}

		previous_split_count = split_count;
		diagnostics.iteration_count++;

		if (diagnostics.iteration_count >= MAXIMUM_PLANE_BUILDER_ITERATIONS)
		{
			match_report_error(THIS_FILE, 354)(error_state, "plane builder unable to converge", "aborting after MAXIMUM_PLANE_BUILDER_ITERATIONS (%d)", diagnostics.iteration_count, incorrect_plane_count);
			failed = true;
			break;
		}
	}

	debug_planes("split", false);
	progress_set_custom_callbacks(NULL);

	if (!failed)
	{
		update_diagnostics();
		debug_diagnostics();
		globally_merge_planes(_plane_builder_merge_phase_final);
	}

	detach_incorrect_triangles();
	compact_final_planes();
	debug_planes("final", true);
	copy_planes_and_positions();
}

void connected_plane_builder::begin()
{
	match_assert(THIS_FILE, 401, geometry);
	match_assert(THIS_FILE, 403, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_geometry_bit));
	match_assert(THIS_FILE, 405, !TEST_BIT(geometry->status_flags, _connected_geometry_status_built_planes_bit));

	csmemset(&diagnostics, 0, sizeof(diagnostics));
}

void connected_plane_builder::end()
{
	match_assert(THIS_FILE, 415, geometry);

	SET_FLAG(geometry->status_flags, _connected_geometry_status_built_planes_bit, true);

	if (verbose)
	{
		print_diagnostics();
	}
}

void connected_plane_builder::print_merge_diagnostics(long merge_phase) const
{
	match_assert(THIS_FILE, 431, (merge_phase >= 0) && (merge_phase < NUMBER_OF_PLANE_BUILDER_MERGE_PHASES));

	wprintf(c_string_resource(3514).c_str(),
		merge_phase == _plane_builder_merge_phase_initial ? c_string_resource(3515) : merge_phase == _plane_builder_merge_phase_post_split ? c_string_resource(3516) : c_string_resource(3517),
		diagnostics.merged_plane_count[merge_phase]);

	for (long grid_index = 0; grid_index < NUMBER_OF_PLANE_BUILDER_GRIDS; grid_index++)
	{
		wprintf(c_string_resource(3518).c_str(),
			grid_index == _plane_builder_grid_normal ? c_string_resource(3519) : c_string_resource(3520),
			diagnostics.grids[merge_phase][grid_index].plane_count,
			diagnostics.grids[merge_phase][grid_index].buckets_filled_count,
			diagnostics.grids[merge_phase][grid_index].buckets_count);
		wprintf(c_string_resource(3521).c_str(),
			diagnostics.grids[merge_phase][grid_index].maximum_count,
			diagnostics.grids[merge_phase][grid_index].mean_count,
			diagnostics.grids[merge_phase][grid_index].median_count,
			diagnostics.grids[merge_phase][grid_index].mode_count);
	}
}

void connected_plane_builder::print_diagnostics() const
{
	match_assert(THIS_FILE, 453, geometry);
	match_assert(THIS_FILE, 454, TEST_BIT(geometry->status_flags, _connected_geometry_status_built_planes_bit));

	wprintf(c_string_resource(3522).c_str(),
		diagnostics.point_count,
		diagnostics.portal_point_count,
		diagnostics.precise_point_count,
		diagnostics.tiny_point_count,
		diagnostics.medium_point_count,
		diagnostics.large_point_count);
	wprintf(c_string_resource(3523).c_str(),
		diagnostics.initial_plane_count,
		diagnostics.triangle_count,
		diagnostics.degenerate_plane_count,
		diagnostics.rigid_plane_count,
		diagnostics.enforced_plane_count);
	wprintf(c_string_resource(3524).c_str(),
		diagnostics.original_average_point_error,
		diagnostics.original_maximum_point_error,
		diagnostics.original_point_plane_count);
	wprintf(c_string_resource(3525).c_str(),
		diagnostics.original_average_plane_error,
		diagnostics.original_maximum_plane_error);
	print_merge_diagnostics(_plane_builder_merge_phase_initial);
	wprintf(c_string_resource(3526).c_str(),
		diagnostics.iteration_count,
		diagnostics.split_plane_count,
		diagnostics.maximum_split_count,
		diagnostics.detached_triangle_count);
	wprintf(c_string_resource(3527).c_str(),
		diagnostics.moved_point_count,
		diagnostics.moved_point_beyond_bsp_epsilon_count,
		diagnostics.moved_point_beyond_tolerance_count,
		diagnostics.maximum_move_distance);
	wprintf(c_string_resource(3528).c_str(),
		diagnostics.projected_point_count[0],
		diagnostics.projected_point_count[1],
		diagnostics.projected_point_count[2],
		diagnostics.projected_point_count[3],
		diagnostics.projected_point_count[4]);
	wprintf(c_string_resource(3529).c_str(),
		diagnostics.unmoved_point_count[0],
		diagnostics.unmoved_point_count[1],
		diagnostics.unmoved_point_count[2],
		diagnostics.unmoved_point_count[3],
		diagnostics.unmoved_point_count[4]);
	wprintf(c_string_resource(3530).c_str(),
		diagnostics.degenerate_point_count[0],
		diagnostics.degenerate_point_count[1],
		diagnostics.degenerate_point_count[2],
		diagnostics.degenerate_point_count[3],
		diagnostics.degenerate_point_count[4]);
	print_merge_diagnostics(_plane_builder_merge_phase_post_split);
	print_merge_diagnostics(_plane_builder_merge_phase_final);
	wprintf(c_string_resource(3531).c_str(),
		diagnostics.average_error_before_detach,
		diagnostics.maximum_error_before_detach,
		_plane_point_tolerance);
	wprintf(c_string_resource(3532).c_str(),
		diagnostics.average_error_after_detach,
		diagnostics.maximum_error_after_detach);
	wprintf(c_string_resource(3533).c_str(),
		diagnostics.final_plane_count,
		diagnostics.final_portal_plane_count);
	wprintf(c_string_resource(3534).c_str(),
		diagnostics.single_triangle_plane_count,
		diagnostics.multitri_plane_count,
		diagnostics.multitri_triangle_count,
		diagnostics.multitri_average);
	wprintf(c_string_resource(3535).c_str(),
		diagnostics.multitri_lower_quartile,
		diagnostics.multitri_median,
		diagnostics.multitri_upper_quartile,
		diagnostics.multitri_maximum);
}

void connected_plane_builder::analyze_initial_points()
{
	diagnostics.point_count = geometry->points.count;

	portal_point_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(geometry->points.count));
	point_shortest_edge_lengths.resize(geometry->points.count);
	point_move_distance_tolerances.resize(geometry->points.count);
	point_add_distance_tolerances.resize(geometry->points.count);

	for (long point_index = 0; point_index < geometry->points.count; point_index++)
	{
		point_shortest_edge_lengths.element(point_index) = REAL_MAX;
	}

	progress_new(c_string_resource(5090).c_str());

	for (long triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
	{
		connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
		connected_material const *material = geometry->materials.get_element(triangle->material_index);

		progress_update(triangle_index, geometry->triangles.count);

		if (material->type == _connected_material_type_portal)
		{
			for (long i = 0; i < k_vertices_per_triangle_count; i++)
			{
				connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[i]);

				if (!portal_point_bitvector.bit_vector_test_flag(vertex->point_index))
				{
					diagnostics.portal_point_count++;
					portal_point_bitvector.bit_vector_set_flag(vertex->point_index, true);
				}
			}
		}
	}

	progress_done();

	progress_new(c_string_resource(5091).c_str());

	for (long edge_index = 0; edge_index < geometry->edges.count; edge_index++)
	{
		connected_edge const *edge = geometry->edges.get_element(edge_index);
		connected_point const *point0 = geometry->points.get_element(edge->point_indices[0]);
		connected_point const *point1 = geometry->points.get_element(edge->point_indices[1]);
		real edge_length = distance3d(&point0->position, &point1->position);

		progress_update(edge_index, geometry->edges.count);

		if (edge_length < point_shortest_edge_lengths.element(edge->point_indices[0]))
		{
			point_shortest_edge_lengths.element(edge->point_indices[0]) = edge_length;
		}

		if (edge_length < point_shortest_edge_lengths.element(edge->point_indices[1]))
		{
			point_shortest_edge_lengths.element(edge->point_indices[1]) = edge_length;
		}
	}

	real tiny_move_ratio[NUMBER_OF_PLANE_BUILDER_GRIDS];
	real tiny_add_ratio[NUMBER_OF_PLANE_BUILDER_GRIDS];
	real large_move_ratio[NUMBER_OF_PLANE_BUILDER_GRIDS];
	real large_add_ratio[NUMBER_OF_PLANE_BUILDER_GRIDS];

	tiny_add_ratio[_plane_builder_grid_normal] = tiny_add_point_distance_tolerance[_plane_builder_grid_normal] / tiny_geometry_size;
	tiny_add_ratio[_plane_builder_grid_portal] = tiny_add_point_distance_tolerance[_plane_builder_grid_portal] / tiny_geometry_size;

	tiny_move_ratio[_plane_builder_grid_normal] = tiny_move_point_distance_tolerance[_plane_builder_grid_normal] / tiny_geometry_size;
	tiny_move_ratio[_plane_builder_grid_portal] = tiny_move_point_distance_tolerance[_plane_builder_grid_portal] / tiny_geometry_size;

	large_add_ratio[_plane_builder_grid_normal] = large_add_point_distance_tolerance[_plane_builder_grid_normal] / large_geometry_size;
	large_add_ratio[_plane_builder_grid_portal] = large_add_point_distance_tolerance[_plane_builder_grid_portal] / large_geometry_size;

	large_move_ratio[_plane_builder_grid_normal] = large_move_point_distance_tolerance[_plane_builder_grid_normal] / large_geometry_size;
	large_move_ratio[_plane_builder_grid_portal] = large_move_point_distance_tolerance[_plane_builder_grid_portal] / large_geometry_size;

	progress_new(c_string_resource(5092).c_str());

	for (long point_index = 0; point_index < geometry->points.count; point_index++)
	{
		connected_point const *point = geometry->points.get_element(point_index);
		real shortest_edge_length = point_shortest_edge_lengths.element(point_index);
		bool portal = portal_point_bitvector.bit_vector_test_flag(point_index);
		real add_distance_tolerance;
		real move_distance_tolerance;

		progress_update(point_index, geometry->points.count);

		if (point->precise)
		{
			add_distance_tolerance = _precise_point_distance_tolerance;
			move_distance_tolerance = _precise_point_distance_tolerance;
			diagnostics.precise_point_count++;
		}
		else if (shortest_edge_length <= tiny_geometry_size)
		{
			add_distance_tolerance = tiny_add_ratio[portal] * shortest_edge_length;
			move_distance_tolerance = tiny_move_ratio[portal] * shortest_edge_length;
			diagnostics.tiny_point_count++;
		}
		else if (shortest_edge_length >= large_geometry_size)
		{
			add_distance_tolerance = large_add_point_distance_tolerance[portal];
			move_distance_tolerance = large_move_point_distance_tolerance[portal];
			diagnostics.large_point_count++;
		}
		else
		{
			real t = (shortest_edge_length - tiny_geometry_size) / (large_geometry_size - tiny_geometry_size);
			real add_ratio;
			real move_ratio;

			scalars_interpolate(tiny_add_ratio[portal], large_add_ratio[portal], t, &add_ratio);
			scalars_interpolate(tiny_move_ratio[portal], large_move_ratio[portal], t, &move_ratio);

			add_distance_tolerance = add_ratio * shortest_edge_length;
			move_distance_tolerance = move_ratio * shortest_edge_length;
			diagnostics.medium_point_count++;
		}

		point_add_distance_tolerances.element(point_index) = add_distance_tolerance;
		point_move_distance_tolerances.element(point_index) = move_distance_tolerance;
	}

	point_plane_sets.resize(geometry->points.count);
	moved_points.resize(geometry->points.count);
}

long connected_plane_builder::generate_starting_plane(long triangle_index)
{
	long plane_index = planes.new_element_index();
	planar_geometry *plane = planes.get_element(plane_index);
	connected_triangle *triangle = geometry->triangles.get_element(triangle_index);
	connected_material const *material = geometry->materials.get_element(triangle->material_index);
	long point_indices[k_vertices_per_triangle_count];
	connected_point const *points[k_vertices_per_triangle_count];
	real_vector3d const *vertex_normals[k_vertices_per_triangle_count];

	for (long vertex_index_index = 0; vertex_index_index < k_vertices_per_triangle_count; vertex_index_index++)
	{
		connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[vertex_index_index]);

		vertex_normals[vertex_index_index] = &vertex->normal;
		point_indices[vertex_index_index] = vertex->point_index;
		points[vertex_index_index] = geometry->points.get_element(vertex->point_index);
	}

	match_assert(THIS_FILE, 861, point_indices[0]!=point_indices[1]);
	match_assert(THIS_FILE, 862, point_indices[1]!=point_indices[2]);
	match_assert(THIS_FILE, 863, point_indices[2]!=point_indices[0]);

	diagnostics.initial_plane_count++;

	plane->starting_triangle_index = triangle_index;
	plane->contains_portal = material->type == _connected_material_type_portal;
	plane->contains_nonportal = !plane->contains_portal;
	plane->precise = TEST_FLAG(material->flags, _connected_material_precise_bit);

	if (!plane3d_from_points_precise(&plane->original_plane, &points[0]->position, &points[1]->position, &points[2]->position))
	{
		match_report_warning(THIS_FILE, 879)(error_state, "triangle has degenerate plane", "couldn't build precise plane for triangle #%d, might be collinear or degenerate", triangle_index);

		plane3d_from_points_robust(&plane->original_plane, &points[0]->position, &points[1]->position, &points[2]->position, vertex_normals[0], vertex_normals[1], vertex_normals[2]);
		plane->degenerate = true;
		diagnostics.degenerate_plane_count++;
	}

	plane->plane = plane->original_plane;
	plane->rigid = true;
	csmemcpy(plane->node_indices, points[0]->node_indices, sizeof(plane->node_indices));
	csmemcpy(plane->node_weights, points[0]->node_weights, sizeof(plane->node_weights));

	for (long vertex_index_index = 1; vertex_index_index < k_vertices_per_triangle_count; vertex_index_index++)
	{
		if (!geometry->compare_node_weighting(plane->node_indices, plane->node_weights, points[vertex_index_index]->node_indices, points[vertex_index_index]->node_weights, node_weight_epsilon))
		{
			plane->rigid = false;
			break;
		}
	}

	if (plane->rigid)
	{
		diagnostics.rigid_plane_count++;
	}

	match_assert_valid_real_plane3d(THIS_FILE, 914, &plane->original_plane);
	match_assert(THIS_FILE, 915, plane3d_passes_through_point(&plane->original_plane, &points[0]->position, _plane_point_tolerance));
	match_assert(THIS_FILE, 916, plane3d_passes_through_point(&plane->original_plane, &points[1]->position, _plane_point_tolerance));
	match_assert(THIS_FILE, 917, plane3d_passes_through_point(&plane->original_plane, &points[2]->position, _plane_point_tolerance));

	if (plane->rigid)
	{
		for (long vertex_index_index = 0; vertex_index_index < k_vertices_per_triangle_count; vertex_index_index++)
		{
			match_assert(THIS_FILE, 926, geometry->compare_node_weighting(plane->node_indices, plane->node_weights, points[vertex_index_index]->node_indices, points[vertex_index_index]->node_weights, node_weight_epsilon));
		}
	}

	plane->enforced = !plane->degenerate;
	plane->point_designators.resize(k_vertices_per_triangle_count);

	for (long vertex_index_index = 0; vertex_index_index < k_vertices_per_triangle_count; vertex_index_index++)
	{
		long point_index = point_indices[vertex_index_index];
		point_plane_set *plane_set = point_plane_sets.get_element(point_index);

		plane->point_designators.element(vertex_index_index) = PLANE_POINT_DESIGNATOR(point_index, true);
		current_point_bitvector.bit_vector_set_flag(point_index, true);
		current_point_on_triangle_bitvector.bit_vector_set_flag(point_index, true);

		plane_set->total_plane_count++;
		plane_set->enforced_plane_indices.new_element() = plane_index;
		plane_set->triangle_plane_indices.new_element() = plane_index;

		add_point_to_plane_fit_information(&plane->allpoint_plane_fit, point_index, &points[vertex_index_index]->position);
		add_point_to_plane_fit_information(&plane->original_plane_fit, point_index, &points[vertex_index_index]->position);
	}

	match_assert(THIS_FILE, 959, triangle->plane_designator == NONE);

	triangle->plane_designator = TRIANGLE_PLANE_DESIGNATOR(plane_index, false);
	plane->triangle_indices.new_element() = triangle_index;
	diagnostics.triangle_count++;

	if (plane_index == NONE)
	{
		error(_error_silent, c_string_resource(3536).c_str(),
			plane_index,
			triangle_index,
			plane->original_plane.n.i,
			plane->original_plane.n.j,
			plane->original_plane.n.k,
			plane->original_plane.d,
			plane->rigid ? c_string_resource(3537) : c_string_resource(3538),
			plane->enforced ? c_string_resource(3539) : c_string_resource(3540));
		plane->debug = true;
	}

	return plane_index;
}

bool connected_plane_builder::add_triangle_to_plane(long plane_index, long triangle_index)
{
	planar_geometry *plane = planes.get_element(plane_index);
	connected_triangle *triangle = geometry->triangles.get_element(triangle_index);
	connected_material const *material = geometry->materials.get_element(triangle->material_index);
	long point_indices[k_vertices_per_triangle_count];
	real_point3d const *points[k_vertices_per_triangle_count];
	real_plane3d triangle_plane;
	bool success = false;
	bool portal = material->type == _connected_material_type_portal;
	bool triangle_is_precise = TEST_FLAG(material->flags, _connected_material_precise_bit);

	for (long vertex_index_index = 0; vertex_index_index < k_vertices_per_triangle_count; vertex_index_index++)
	{
		connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[vertex_index_index]);
		connected_point const *point = geometry->points.get_element(vertex->point_index);

		point_indices[vertex_index_index] = vertex->point_index;
		points[vertex_index_index] = &point->position;

		match_assert(THIS_FILE, 1004, current_point_bitvector.bit_vector_test_flag(point_indices[vertex_index_index]));
	}

	if (plane3d_from_points_precise(&triangle_plane, points[0], points[1], points[2]) && triangle_is_precise == plane->precise)
	{
		real normal_cosine = dot_product3d(&plane->original_plane.n, &triangle_plane.n);

		if (fabs(normal_cosine) >= add_triangle_normal_cosine_tolerance[portal])
		{
			real tolerance = plane_point_tolerance(&plane->original_plane);
			real maximum_error = 0.0f;

			for (long j = 0; j < k_vertices_per_triangle_count; j++)
			{
				real error = plane3d_distance_to_point(&plane->original_plane, points[j]);

				maximum_error = MAX(maximum_error, error);
			}

			if (plane->precise && maximum_error > tolerance)
			{
				/* too far away for a precise plane */
			}
			else
			{
				if (triangle->plane_designator != NONE && TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator) != plane_index)
				{
					long other_plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator);

					if (merge_planes(plane_index, other_plane_index, _plane_builder_merge_phase_initial))
					{
						/* the triangle came with the other plane */
					}
					else
					{
						planar_geometry const *other_plane = planes.get_element(other_plane_index);
						real maximum_other_error = 0.0f;

						for (long j = 0; j < k_vertices_per_triangle_count; j++)
						{
							real other_error = plane3d_distance_to_point(&other_plane->original_plane, points[j]);

							maximum_other_error = MAX(maximum_other_error, other_error);
						}

						if (maximum_error < maximum_other_error)
						{
							remove_triangle_from_plane(triangle_index);
						}
					}
				}

				if (triangle->plane_designator == NONE)
				{
					bool reversed = normal_cosine < 0.0f;

					triangle->plane_designator = TRIANGLE_PLANE_DESIGNATOR(plane_index, reversed);
					plane->triangle_indices.new_element() = triangle_index;
					diagnostics.triangle_count++;
					success = true;
				}
			}
		}
	}

	if (success)
	{
		long i;
		bool found_points[k_vertices_per_triangle_count];
		bool added_points = false;

		match_assert(THIS_FILE, 1104, triangle_is_precise==plane->precise);

		if (portal)
		{
			plane->contains_portal = true;
		}
		else
		{
			plane->contains_nonportal = true;
		}

		found_points[0] = found_points[1] = found_points[2] = false;

		for (i = 0; i < plane->point_designators.count; i++)
		{
			long point_designator = plane->point_designators.element(i);
			long point_index = PLANE_POINT_DESIGNATOR_INDEX(point_designator);
			bool point_on_triangle = PLANE_POINT_DESIGNATOR_ONTRIANGLE(point_designator);

			for (long vertex_num = 0; vertex_num < k_vertices_per_triangle_count; vertex_num++)
			{
				if (point_index == point_indices[vertex_num])
				{
					if (!point_on_triangle)
					{
						point_plane_set *plane_set = point_plane_sets.get_element(point_index);

						plane_set->triangle_plane_indices.new_element() = plane_index;
						plane->point_designators.element(i) = PLANE_POINT_DESIGNATOR(point_index, true);

						match_assert(THIS_FILE, 1140, !current_point_on_triangle_bitvector.bit_vector_test_flag(point_index));

						current_point_on_triangle_bitvector.bit_vector_set_flag(point_index, true);
						add_point_to_plane_fit_information(&plane->original_plane_fit, point_indices[vertex_num], points[vertex_num]);
						added_points = true;
					}

					match_assert(THIS_FILE, 1148, !found_points[vertex_num]);

					found_points[vertex_num] = true;
				}
			}
		}

		match_assert(THIS_FILE, 1154, found_points[0] && found_points[1] && found_points[2]);

		if (added_points)
		{
			real_plane3d new_plane;

			if (least_squares_fit_plane_through_points(&plane->original_plane_fit, &plane->original_plane, false, &new_plane))
			{
				match_assert(THIS_FILE, 1164, dot_product3d(&new_plane.n, &plane->original_plane.n) > 0.0f);

				plane->original_plane = new_plane;
			}
		}
	}

	return success;
}

bool connected_plane_builder::should_add_point_to_plane(long plane_index, long point_index)
{
	planar_geometry *plane = planes.get_element(plane_index);
	connected_point const *point = geometry->points.get_element(point_index);
	bool result = false;

	if (current_plane_index == plane_index)
	{
		match_assert(THIS_FILE, 1185, !current_point_bitvector.bit_vector_test_flag(point_index));
		match_assert(THIS_FILE, 1186, !current_point_on_triangle_bitvector.bit_vector_test_flag(point_index));
	}

	if (plane->degenerate)
	{
		/* only its own triangle lies on it */
	}
	else if (!plane->rigid)
	{
		/* its points move differently */
	}
	else if (!geometry->compare_node_weighting(plane->node_indices, plane->node_weights, point->node_indices, point->node_weights, node_weight_epsilon))
	{
		/* the point moves differently */
	}
	else
	{
		real distance = fabs(plane3d_distance_to_point(&plane->original_plane, &point->position));
		real distance_tolerance = point_add_distance_tolerances.element(point_index);
		bool too_far = false;

		result = distance < distance_tolerance;
		too_far = distance > distance_tolerance * _add_point_distance_scale;

		if (!result && !too_far)
		{
			real_plane3d allpoint_plane;

			add_point_to_plane_fit_information(&plane->allpoint_plane_fit, point_index, &point->position);

			if (least_squares_fit_plane_through_points(&plane->allpoint_plane_fit, &plane->original_plane, false, &allpoint_plane))
			{
				long i;
				real allpoint_distance = fabs(plane3d_distance_to_point(&allpoint_plane, &point->position));

				result = allpoint_distance < distance_tolerance;

				for (i = 0; result && i < plane->point_designators.count; i++)
				{
					long other_point_index = PLANE_POINT_DESIGNATOR_INDEX(plane->point_designators.element(i));
					connected_point const *other_point = geometry->points.get_element(other_point_index);
					real other_distance_tolerance = point_add_distance_tolerances.element(other_point_index);
					real other_distance = fabs(plane3d_distance_to_point(&allpoint_plane, &other_point->position));

					result = other_distance < other_distance_tolerance;
				}
			}

			remove_point_from_plane_fit_information(&plane->allpoint_plane_fit, point_index, &point->position);
		}
	}

	return result;
}

bool connected_plane_builder::add_point_to_plane(long plane_index, long point_index)
{
	planar_geometry *plane = planes.get_element(plane_index);
	connected_point const *point = geometry->points.get_element(point_index);
	bool success = true;
	bool added_triangle = false;

	match_assert(THIS_FILE, 1303, !current_point_bitvector.bit_vector_test_flag(point_index));
	match_assert(THIS_FILE, 1304, !current_point_on_triangle_bitvector.bit_vector_test_flag(point_index));

	match_assert(THIS_FILE, 1307, plane->triangle_indices.count > 0);
	match_assert(THIS_FILE, 1308, plane->point_designators.count >= 3);
	match_assert(THIS_FILE, 1309, plane->allpoint_plane_fit.real_points.count >= 3);

	point_plane_set *plane_set = point_plane_sets.get_element(point_index);
	current_point_bitvector.bit_vector_set_flag(point_index, true);
	plane->point_designators.new_element() = PLANE_POINT_DESIGNATOR(point_index, false);
	plane_set->total_plane_count++;
	plane_set->enforced_plane_indices.new_element() = plane_index;
	add_point_to_plane_fit_information(&plane->allpoint_plane_fit, point_index, &point->position);

	for (long i = 0; i < point->associated_vertex_indices.count; i++)
	{
		long vertex_index = point->associated_vertex_indices.element(i);
		connected_vertex const *vertex = geometry->vertices.get_element(vertex_index);

		for (long j = 0; j < vertex->associated_triangle_designators.count; j++)
		{
			long triangle_designator = vertex->associated_triangle_designators.element(j);
			long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
			long triangle_vertex_num = VERTEX_TRIANGLE_DESIGNATOR_VERTEX(triangle_designator);
			connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
			bool all_points_on_plane = true;

			match_assert(THIS_FILE, 1343, (triangle_vertex_num >= 0) && (triangle_vertex_num < k_vertices_per_triangle_count));
			match_assert(THIS_FILE, 1344, triangle->vertex_indices[triangle_vertex_num] == vertex_index);

			for (long k = 0; k < k_vertices_per_triangle_count; k++)
			{
				if (k != triangle_vertex_num)
				{
					connected_vertex const *other_vertex = geometry->vertices.get_element(triangle->vertex_indices[k]);
					long other_point_index = other_vertex->point_index;

					if (!current_point_bitvector.bit_vector_test_flag(other_point_index))
					{
						all_points_on_plane = false;
						break;
					}
				}
			}

			if (all_points_on_plane)
			{
				add_triangle_to_plane(plane_index, triangle_index);
				added_triangle = true;
			}
		}
	}

	if (!added_triangle && !TEST_FLAG(flags, _connected_plane_builder_keep_points_without_triangles_bit))
	{
		point_plane_set *plane_set = point_plane_sets.get_element(point_index);
		current_point_bitvector.bit_vector_set_flag(point_index, false);

		match_assert(THIS_FILE, 1384, plane->point_designators.element(plane->point_designators.count - 1) == PLANE_POINT_DESIGNATOR(point_index, false));
		plane->point_designators.delete_element(plane->point_designators.count - 1);

		match_assert(THIS_FILE, 1387, plane_set->total_plane_count > 0);
		plane_set->total_plane_count--;

		match_assert(THIS_FILE, 1390, plane_set->enforced_plane_indices.element(plane_set->enforced_plane_indices.count - 1) == plane_index);
		plane_set->enforced_plane_indices.delete_element(plane_set->enforced_plane_indices.count - 1);

		remove_point_from_plane_fit_information(&plane->allpoint_plane_fit, point_index, &point->position);
		success = false;
	}

	return success;
}

void connected_plane_builder::create_initial_planes()
{
	current_point_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(geometry->points.count));
	current_point_on_triangle_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(geometry->points.count));

	progress_new(c_string_resource(5093).c_str());

	for (long triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
	{
		connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);

		progress_update(triangle_index, geometry->triangles.count);

		if (triangle->plane_designator == NONE)
		{
			current_plane_index = generate_starting_plane(triangle_index);

			planar_geometry *plane = planes.get_element(current_plane_index);

			if (!plane->degenerate)
			{
				long i = 0;

				while (i < plane->point_designators.count)
				{
					long point_designator = plane->point_designators.element(i++);
					long point_index = PLANE_POINT_DESIGNATOR_INDEX(point_designator);
					connected_point const *point = geometry->points.get_element(point_index);

					match_assert(THIS_FILE, 1437, current_point_bitvector.bit_vector_test_flag(point_index));

					for (long j = 0; j < point->adjacent_edge_designators.count; j++)
					{
						long edge_designator = point->adjacent_edge_designators.element(j);
						long edge_index = POINT_EDGE_DESIGNATOR_INDEX(edge_designator);
						long edge_endpoint = POINT_EDGE_DESIGNATOR_ENDPOINT(edge_designator);
						long other_point_index;
						connected_edge const *edge = geometry->edges.get_element(edge_index);

						match_assert(THIS_FILE, 1448, edge->point_indices[edge_endpoint] == point_index);

						other_point_index = edge->point_indices[!edge_endpoint];

						if (!current_point_bitvector.bit_vector_test_flag(other_point_index) && should_add_point_to_plane(current_plane_index, other_point_index))
						{
							add_point_to_plane(current_plane_index, other_point_index);
						}
					}
				}
			}

			plane->enforced = plane->rigid && !plane->degenerate && plane->triangle_indices.count > 1;

			if (plane->enforced)
			{
				diagnostics.enforced_plane_count++;
			}

			for (long point_designator_index = 0; point_designator_index < plane->point_designators.count; point_designator_index++)
			{
				long point_designator = plane->point_designators.element(point_designator_index);
				long point_index = PLANE_POINT_DESIGNATOR_INDEX(point_designator);
				bool point_on_triangle = PLANE_POINT_DESIGNATOR_ONTRIANGLE(point_designator);

				match_assert(THIS_FILE, 1479, current_point_bitvector.bit_vector_test_flag(point_index));
				match_assert(THIS_FILE, 1480, current_point_on_triangle_bitvector.bit_vector_test_flag(point_index) == point_on_triangle);

				current_point_bitvector.bit_vector_set_flag(point_index, false);
				current_point_on_triangle_bitvector.bit_vector_set_flag(point_index, false);

				if (!plane->enforced)
				{
					point_plane_set *plane_set = point_plane_sets.get_element(point_index);

					match_assert(THIS_FILE, 1491, plane_set->enforced_plane_indices.element(plane_set->enforced_plane_indices.count - 1) == current_plane_index);
					plane_set->enforced_plane_indices.delete_element(plane_set->enforced_plane_indices.count - 1);

					if (point_on_triangle)
					{
						match_assert(THIS_FILE, 1496, plane_set->triangle_plane_indices.element(plane_set->triangle_plane_indices.count - 1) == current_plane_index);
						plane_set->triangle_plane_indices.delete_element(plane_set->triangle_plane_indices.count - 1);
					}
				}
			}

			if (plane->debug)
			{
				error(_error_silent, c_string_resource(3543).c_str(),
					current_plane_index,
					plane->triangle_indices.count,
					plane->point_designators.count,
					plane->original_plane.n.i,
					plane->original_plane.n.j,
					plane->original_plane.n.k,
					plane->original_plane.d,
					plane->rigid ? c_string_resource(3537) : c_string_resource(3538),
					plane->enforced ? c_string_resource(3539) : c_string_resource(3540),
					plane->contains_portal ? c_string_resource(3544).c_str() : L"",
					plane->contains_nonportal ? c_string_resource(3931).c_str() : L"");
			}

			current_plane_index = NONE;
			plane = NULL;
		}
	}

	progress_done();
	debug_moved_points();

	current_point_bitvector.clear();
	current_point_on_triangle_bitvector.clear();
}

/* The debug functions and the names of the empty ones are guesses: the original has their code but not their names. */
void connected_plane_builder::debug_initial_planes() const
{
}

real connected_plane_builder::plane_point_tolerance(real_plane3d const *plane) const
{
	real tolerance = fabs(plane->d) * REAL_PRECISION;

	return MAX(_plane_point_tolerance, tolerance);
}

void connected_plane_builder::find_correct_planes()
{
	progress_new(c_string_resource(5094).c_str());

	for (long plane_index = 0; plane_index < planes.count; plane_index++)
	{
		planar_geometry *plane = planes.get_element(plane_index);
		long index;
		real tolerance = plane_point_tolerance(&plane->original_plane);
		real maximum_original_error = 0.0f;
		real maximum_moved_error = 0.0f;
		long incorrect_original_point_count = 0;
		long incorrect_moved_point_count = 0;

		progress_update(plane_index, planes.count);

		for (index = 0; index < plane->point_designators.count; index++)
		{
			long point_designator = plane->point_designators.element(index);

			if (PLANE_POINT_DESIGNATOR_ONTRIANGLE(point_designator))
			{
				long point_index = PLANE_POINT_DESIGNATOR_INDEX(point_designator);
				connected_point const *point = geometry->points.get_element(point_index);
				moved_point const *moved = moved_points.get_element(point_index);
				real original_error = fabs(plane3d_distance_to_point(&plane->original_plane, &point->position));
				real moved_error = fabs(plane3d_distance_to_point(&plane->plane, &moved->position));

				if (original_error > tolerance)
				{
					incorrect_original_point_count++;
				}

				if (moved_error > tolerance)
				{
					incorrect_moved_point_count++;
				}

				maximum_original_error = MAX(maximum_original_error, original_error);
				maximum_moved_error = MAX(maximum_moved_error, moved_error);
			}
		}

		plane->originally_correct = incorrect_original_point_count == 0;
		plane->moved_correct = incorrect_moved_point_count == 0;

		if (plane->debug)
		{
			error(_error_silent, c_string_resource(3545).c_str(),
				plane_index,
				plane->triangle_indices.count,
				plane->point_designators.count,
				incorrect_original_point_count,
				maximum_original_error,
				incorrect_moved_point_count,
				maximum_moved_error,
				tolerance,
				plane->originally_correct ? c_string_resource(3546) : c_string_resource(3547),
				plane->moved_correct ? c_string_resource(3548) : c_string_resource(3549));
		}
	}

	progress_done();
}

void connected_plane_builder::reset_movement_pass()
{
	finished_point_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(geometry->points.count));
	changed_plane_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(planes.count));
	finished_point_bitvector.bit_vector_clear();
	changed_plane_bitvector.bit_vector_set();
}

void connected_plane_builder::remove_point_from_plane(long point_designator, long plane_index)
{
	long point_index = PLANE_POINT_DESIGNATOR_INDEX(point_designator);
	point_plane_set *plane_set = point_plane_sets.get_element(point_index);
	long index;
	bool found = false;

	for (index = 0; index < plane_set->enforced_plane_indices.count; index++)
	{
		if (plane_set->enforced_plane_indices.element(index) == plane_index)
		{
			plane_set->enforced_plane_indices.delete_element(index);
			found = true;
			break;
		}
	}

	match_assert(THIS_FILE, 1661, found);

	if (PLANE_POINT_DESIGNATOR_ONTRIANGLE(point_designator))
	{
		long index;
		bool found = false;

		for (index = 0; index < plane_set->triangle_plane_indices.count; index++)
		{
			if (plane_set->triangle_plane_indices.element(index) == plane_index)
			{
				plane_set->triangle_plane_indices.delete_element(index);
				found = true;
				break;
			}
		}

		match_assert(THIS_FILE, 1679, found);
	}
}

void connected_plane_builder::remove_triangle_from_plane(long triangle_index)
{
	connected_triangle *triangle = geometry->triangles.get_element(triangle_index);
	long plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator);
	planar_geometry *plane = planes.get_element(plane_index);
	long point_indices[k_vertices_per_triangle_count];
	real_point3d const *points[k_vertices_per_triangle_count];
	bool point_remains_on_triangle[k_vertices_per_triangle_count];

	for (long vertex_num = 0; vertex_num < k_vertices_per_triangle_count; vertex_num++)
	{
		connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[vertex_num]);
		connected_point const *point = geometry->points.get_element(vertex->point_index);

		point_indices[vertex_num] = vertex->point_index;
		points[vertex_num] = &point->position;
		point_remains_on_triangle[vertex_num] = false;

		for (long vertex_index_index = 0; vertex_index_index < point->associated_vertex_indices.count; vertex_index_index++)
		{
			long vertex_index = point->associated_vertex_indices.element(vertex_index_index);
			connected_vertex const *other_vertex = geometry->vertices.get_element(vertex_index);

			for (long designator_index = 0; designator_index < other_vertex->associated_triangle_designators.count; designator_index++)
			{
				long other_triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(other_vertex->associated_triangle_designators.element(designator_index));
				connected_triangle const *other_triangle = geometry->triangles.get_element(other_triangle_index);

				if (other_triangle_index != triangle_index
					&& other_triangle->plane_designator != NONE
					&& TRIANGLE_PLANE_DESIGNATOR_INDEX(other_triangle->plane_designator) == plane_index)
				{
					point_remains_on_triangle[vertex_num] = true;
					break;
				}
			}
		}
	}

	long point_designator_index;
	bool found_points[k_vertices_per_triangle_count];

	found_points[0] = found_points[1] = found_points[2] = false;

	for (point_designator_index = 0; point_designator_index < plane->point_designators.count; point_designator_index++)
	{
		long point_designator = plane->point_designators.element(point_designator_index);
		long point_index = PLANE_POINT_DESIGNATOR_INDEX(point_designator);

		for (long vertex_num = 0; vertex_num < k_vertices_per_triangle_count; vertex_num++)
		{
			if (point_index == point_indices[vertex_num])
			{
				match_assert(THIS_FILE, 1757, PLANE_POINT_DESIGNATOR_ONTRIANGLE(point_designator));

				if (!point_remains_on_triangle[vertex_num])
				{
					point_plane_set *plane_set = point_plane_sets.get_element(point_index);

					plane->point_designators.element(point_designator_index) = PLANE_POINT_DESIGNATOR(point_index, false);
					remove_point_from_plane_fit_information(&plane->allpoint_plane_fit, point_indices[vertex_num], points[vertex_num]);
					remove_point_from_plane_fit_information(&plane->original_plane_fit, point_indices[vertex_num], points[vertex_num]);

					if (plane->enforced)
					{
						long plane_index_index;
						bool found = false;

						for (plane_index_index = 0; plane_index_index < plane_set->triangle_plane_indices.count; plane_index_index++)
						{
							if (plane_set->triangle_plane_indices.element(plane_index_index) == plane_index)
							{
								plane_set->triangle_plane_indices.delete_element(plane_index_index);
								found = true;
								break;
							}
						}

						match_assert(THIS_FILE, 1786, found);
					}
				}

				match_assert(THIS_FILE, 1790, !found_points[vertex_num]);
				found_points[vertex_num] = true;
				break;
			}
		}
	}

	{
		long index;
		bool found = false;

		for (index = 0; index < plane->triangle_indices.count; index++)
		{
			if (plane->triangle_indices.element(index) == triangle_index)
			{
				plane->triangle_indices.delete_element(index);
				found = true;
				break;
			}
		}

		match_assert(THIS_FILE, 1812, found);
	}

	triangle->plane_designator = NONE;

	if (plane->enforced && plane_index != current_plane_index && plane->triangle_indices.count <= 1)
	{
		plane->enforced = false;
		diagnostics.enforced_plane_count--;

		for (long index = 0; index < plane->point_designators.count; index++)
		{
			remove_point_from_plane(plane->point_designators.element(index), plane_index);
		}
	}

	{
		long index;
		bool contains_portal = false;
		bool contains_nonportal = false;

		for (index = 0; index < plane->triangle_indices.count; index++)
		{
			long local_triangle_index = plane->triangle_indices.element(index);
			connected_triangle const *local_triangle = geometry->triangles.get_element(local_triangle_index);
			connected_material const *material = geometry->materials.get_element(local_triangle->material_index);

			match_assert(THIS_FILE, 1846, TRIANGLE_PLANE_DESIGNATOR_INDEX(local_triangle->plane_designator) == plane_index);

			if (material->type == _connected_material_type_portal)
			{
				contains_portal = true;
			}
			else
			{
				contains_nonportal = true;
			}
		}

		plane->contains_portal = contains_portal;
		plane->contains_nonportal = contains_nonportal;
	}
}

bool connected_plane_builder::merge_planes(long plane_index, long other_plane_index, long merge_phase)
{
	planar_geometry *plane = planes.get_element(plane_index);
	planar_geometry *other_plane = planes.get_element(other_plane_index);
	bool debug = false;
	bool success = false;

	if (plane->debug || other_plane->debug)
	{
		error(_error_silent, c_string_resource(3550).c_str(),
			plane_index,
			other_plane_index,
			merge_phase == _plane_builder_merge_phase_initial ? c_string_resource(3515) : merge_phase == _plane_builder_merge_phase_post_split ? c_string_resource(3551) : c_string_resource(3517));
		debug = true;
	}

	if (plane->precise == other_plane->precise &&
		!plane->degenerate && !other_plane->degenerate &&
		plane->rigid && other_plane->rigid &&
		plane->triangle_indices.count > 0 && other_plane->triangle_indices.count > 0 &&
		geometry->compare_node_weighting(plane->node_indices, plane->node_weights, other_plane->node_indices, other_plane->node_weights, node_weight_epsilon))
	{
		array_template<long> merged_point_designators;
		plane_fit_info const *original_plane_fit;
		plane_fit_info merged_allpoint_plane_fit;
		plane_fit_info merged_plane_fit;
		real_plane3d original_plane;
		real_plane3d merged_plane;

		switch (merge_phase)
		{
			case _plane_builder_merge_phase_initial:
				original_plane = plane->original_plane;
				original_plane_fit = &plane->original_plane_fit;
				break;
			case _plane_builder_merge_phase_post_split:
			case _plane_builder_merge_phase_final:
				original_plane = plane->plane;
				original_plane_fit = &plane->plane_fit;
				break;
			default:
				match_unreachable(THIS_FILE, 1922);
				break;
		}

		merged_point_designators.copy_from(&plane->point_designators);
		copy_plane_fit_information(&merged_plane_fit, original_plane_fit);
		copy_plane_fit_information(&merged_allpoint_plane_fit, &plane->allpoint_plane_fit);

		match_assert(THIS_FILE, 1930, plane->triangle_indices.count > 0);
		match_assert(THIS_FILE, 1931, merged_point_designators.count >= 3);
		match_assert(THIS_FILE, 1932, merged_plane_fit.real_points.count >= 3);
		match_assert(THIS_FILE, 1933, merged_allpoint_plane_fit.real_points.count >= 3);

		for (long i = 0; i < other_plane->point_designators.count; i++)
		{
			long point_designator = other_plane->point_designators.element(i);
			long point_index = PLANE_POINT_DESIGNATOR_INDEX(point_designator);
			bool point_on_triangle = PLANE_POINT_DESIGNATOR_ONTRIANGLE(point_designator);
			long j;
			real_point3d const *position;

			switch (merge_phase)
			{
				case _plane_builder_merge_phase_initial:
					position = &geometry->points.element(point_index).position;
					break;
				case _plane_builder_merge_phase_post_split:
				case _plane_builder_merge_phase_final:
					position = &moved_points.element(point_index).position;
					break;
				default:
					match_unreachable(THIS_FILE, 1957);
					break;
			}

			for (j = 0; j < merged_point_designators.count; j++)
			{
				long merged_point_designator = merged_point_designators.element(j);

				if (PLANE_POINT_DESIGNATOR_INDEX(merged_point_designator) == point_index)
				{
					if (point_on_triangle && !PLANE_POINT_DESIGNATOR_ONTRIANGLE(merged_point_designator))
					{
						merged_point_designators.element(j) = PLANE_POINT_DESIGNATOR(point_index, true);
						add_point_to_plane_fit_information(&merged_plane_fit, point_index, position);
					}

					break;
				}
			}

			if (j >= merged_point_designators.count)
			{
				connected_point const *point = geometry->points.get_element(point_index);

				merged_point_designators.new_element() = PLANE_POINT_DESIGNATOR(point_index, point_on_triangle);
				add_point_to_plane_fit_information(&merged_allpoint_plane_fit, point_index, position);

				if (point_on_triangle)
				{
					add_point_to_plane_fit_information(&merged_plane_fit, point_index, position);
				}
			}
		}

		if (least_squares_fit_plane_through_points(&merged_plane_fit, &plane->original_plane, false, &merged_plane))
		{
			bool merge = false;
			char const *error_type = "";
			real merged_error;
			real error_threshold;

			match_assert(THIS_FILE, 2004, dot_product3d(&plane->original_plane.n, &merged_plane.n) > 0.0f);

			if (plane->precise || merge_phase == _plane_builder_merge_phase_final)
			{
				real maximum_merged_error = 0.0f;

				for (long i = 0; i < merged_plane_fit.real_points.count; i++)
				{
					long point_index = merged_plane_fit.point_indices.element(i);
					real error = fabs(plane3d_distance_to_point(&merged_plane, merged_plane_fit.real_points.get_element(i)));

					maximum_merged_error = MAX(maximum_merged_error, error);
				}

				merge = maximum_merged_error < plane_point_tolerance(&merged_plane);
				error_type = "absolute";
				merged_error = maximum_merged_error;
				error_threshold = plane_point_tolerance(&merged_plane);
			}
			else
			{
				real maximum_existing_error = 0.0f;
				real maximum_merged_error = 0.0f;
				long i;

				for (i = 0; i < original_plane_fit->real_points.count; i++)
				{
					long point_index = original_plane_fit->point_indices.element(i);
					real distance = fabs(plane3d_distance_to_point(&original_plane, original_plane_fit->real_points.get_element(i)));
					real distance_tolerance = point_move_distance_tolerances.element(point_index);
					real error = distance / distance_tolerance;

					maximum_existing_error = MAX(maximum_existing_error, error);
				}

				for (i = 0; i < merged_plane_fit.real_points.count; i++)
				{
					long point_index = merged_plane_fit.point_indices.element(i);
					real distance = fabs(plane3d_distance_to_point(&merged_plane, merged_plane_fit.real_points.get_element(i)));
					real distance_tolerance = point_move_distance_tolerances.element(point_index);
					real error = distance / distance_tolerance;

					maximum_merged_error = MAX(maximum_merged_error, error);
				}

				if (maximum_merged_error < merge_plane_tolerance_scale)
				{
					merge = true;
					error_type = "relative";
					merged_error = maximum_merged_error;
					error_threshold = merge_plane_tolerance_scale;
				}
				else
				{
					merge = maximum_merged_error < _merge_plane_error_scale * maximum_existing_error;
					error_type = "increased";
					merged_error = maximum_merged_error;
					error_threshold = _merge_plane_error_scale * maximum_existing_error;
				}
			}

			if (merge)
			{
				bool enforced = plane_index == current_plane_index || plane->triangle_indices.count + other_plane->triangle_indices.count > 1;

				if (debug)
				{
					error(_error_silent, c_string_resource(3552).c_str(),
						plane_index,
						plane->original_plane.n.i,
						plane->original_plane.n.j,
						plane->original_plane.n.k,
						plane->original_plane.d,
						other_plane_index,
						other_plane->original_plane.n.i,
						other_plane->original_plane.n.j,
						other_plane->original_plane.n.k,
						other_plane->original_plane.d,
						merged_plane.n.i,
						merged_plane.n.j,
						merged_plane.n.k,
						merged_plane.d,
						c_string_converter(error_type).get_wide(),
						merged_error,
						error_threshold);
				}

				long triangle_index_index;
				bool flipped = dot_product3d(&plane->original_plane.n, &other_plane->original_plane.n) < 0.0f;

				for (triangle_index_index = 0; triangle_index_index < other_plane->triangle_indices.count; triangle_index_index++)
				{
					long triangle_index = other_plane->triangle_indices.element(triangle_index_index);
					connected_triangle *triangle = geometry->triangles.get_element(triangle_index);
					bool reversed = TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator);

					match_assert(THIS_FILE, 2103, TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator) == other_plane_index);

					if (flipped)
					{
						reversed = !reversed;
					}

					triangle->plane_designator = TRIANGLE_PLANE_DESIGNATOR(plane_index, reversed);
				}

				if (other_plane->enforced)
				{
					for (long i = 0; i < other_plane->point_designators.count; i++)
					{
						remove_point_from_plane(other_plane->point_designators.element(i), other_plane_index);
					}
				}

				for (long i = 0; i < merged_point_designators.count; i++)
				{
					long point_designator = merged_point_designators.element(i);
					long point_index = PLANE_POINT_DESIGNATOR_INDEX(point_designator);
					point_plane_set *plane_set = point_plane_sets.get_element(point_index);

					if (enforced)
					{
						long j;
						bool found = false;

						for (j = 0; j < plane_set->enforced_plane_indices.count; j++)
						{
							if (plane_set->enforced_plane_indices.element(j) == plane_index)
							{
								found = true;
								break;
							}
						}

						if (!found)
						{
							plane_set->enforced_plane_indices.new_element() = plane_index;
						}
					}

					if (PLANE_POINT_DESIGNATOR_ONTRIANGLE(point_designator))
					{
						long j;
						bool found = false;

						for (j = 0; j < plane_set->triangle_plane_indices.count; j++)
						{
							if (plane_set->triangle_plane_indices.element(j) == plane_index)
							{
								found = true;
								break;
							}
						}

						if (!found)
						{
							plane_set->triangle_plane_indices.new_element() = plane_index;
						}
					}

					if (plane_index == current_plane_index)
					{
						match_assert(THIS_FILE, 2180, current_point_bitvector.count > 0);
						match_assert(THIS_FILE, 2181, current_point_on_triangle_bitvector.count > 0);

						current_point_bitvector.bit_vector_set_flag(point_index, true);
						current_point_on_triangle_bitvector.bit_vector_set_flag(point_index, PLANE_POINT_DESIGNATOR_ONTRIANGLE(point_designator));
					}

					match_assert(THIS_FILE, 2188, other_plane_index != current_plane_index);
				}

				plane->triangle_indices.append(&other_plane->triangle_indices);
				plane->point_designators.swap(&merged_point_designators);
				plane->enforced = plane->triangle_indices.count > 1;
				plane->contains_portal |= other_plane->contains_portal;
				plane->contains_nonportal |= other_plane->contains_nonportal;
				plane->debug |= other_plane->debug;
				copy_plane_fit_information(&plane->allpoint_plane_fit, &merged_allpoint_plane_fit);

				switch (merge_phase)
				{
					case _plane_builder_merge_phase_initial:
						plane->original_plane = merged_plane;
						copy_plane_fit_information(&plane->original_plane_fit, &merged_plane_fit);
						break;
					case _plane_builder_merge_phase_post_split:
					case _plane_builder_merge_phase_final:
						plane->plane = merged_plane;
						copy_plane_fit_information(&plane->plane_fit, &merged_plane_fit);
						break;
					default:
						match_unreachable(THIS_FILE, 2216);
						break;
				}

				other_plane->point_designators.clear();
				other_plane->triangle_indices.clear();
				other_plane->enforced = false;
				other_plane->contains_portal = false;
				other_plane->contains_nonportal = false;

				success = true;
			}
			else if (debug)
			{
				error(_error_silent, c_string_resource(3553).c_str(),
					plane_index,
					plane->original_plane.n.i,
					plane->original_plane.n.j,
					plane->original_plane.n.k,
					plane->original_plane.d,
					other_plane_index,
					other_plane->original_plane.n.i,
					other_plane->original_plane.n.j,
					other_plane->original_plane.n.k,
					other_plane->original_plane.d,
					merged_plane.n.i,
					merged_plane.n.j,
					merged_plane.n.k,
					merged_plane.d,
					c_string_converter(error_type).get_wide(),
					merged_error,
					error_threshold);
			}
		}
		else if (debug)
		{
			error(_error_silent, c_string_resource(3554).c_str(),
				plane_index,
				plane->original_plane.n.i,
				plane->original_plane.n.j,
				plane->original_plane.n.k,
				plane->original_plane.d,
				other_plane_index,
				other_plane->original_plane.n.i,
				other_plane->original_plane.n.j,
				other_plane->original_plane.n.k,
				other_plane->original_plane.d);
		}
	}

	return success;
}

void connected_plane_builder::add_plane_to_grid(long plane_index, plane_merge_info const *merge_info, plane_grid *grid) const
{
	match_assert(THIS_FILE, 2262, planes.is_valid_index(plane_index));
	match_assert(THIS_FILE, 2263, merge_info);
	match_assert(THIS_FILE, 2264, grid);

	for (long side = 0; side < 2; side++)
	{
		long grid_coordinates[3];

		grid_coordinates[_x] = real_to_long_floor((side == 0 ? 1 : -1) * merge_info->plane.n.i / grid->cell_size + 0.5f);
		grid_coordinates[_y] = real_to_long_floor((side == 0 ? 1 : -1) * merge_info->plane.n.j / grid->cell_size + 0.5f);
		grid_coordinates[_z] = real_to_long_floor((side == 0 ? 1 : -1) * merge_info->plane.n.k / grid->cell_size + 0.5f);

		match_assert(THIS_FILE, 2274, (grid_coordinates[_x] >= -grid->radius) && (grid_coordinates[_x] <= +grid->radius));
		match_assert(THIS_FILE, 2275, (grid_coordinates[_y] >= -grid->radius) && (grid_coordinates[_y] <= +grid->radius));
		match_assert(THIS_FILE, 2276, (grid_coordinates[_z] >= -grid->radius) && (grid_coordinates[_z] <= +grid->radius));

		long bucket_index = PLANE_GRID_BUCKET_INDEX(grid, grid_coordinates);
		plane_bucket *bucket = grid->buckets.get_element(bucket_index);
		plane_bucket_entry *entry = bucket->entries.get_new_element();

		entry->plane_index = plane_index;
		entry->merge_info = *merge_info;
	}
}

long connected_plane_builder::merge_plane_in_bucket(long plane_index, plane_merge_info const *merge_info, bool portal, long merge_phase, plane_bucket *bucket)
{
	long merged_plane_count = 0;

	for (long i = 0; i < bucket->entries.count; i++)
	{
		plane_bucket_entry *entry = bucket->entries.get_element(i);

		match_assert_valid_real_normal3d(THIS_FILE, 2311, &entry->merge_info.plane.n);
		match_assert_valid_real_normal3d(THIS_FILE, 2312, &merge_info->plane.n);

		if (entry->plane_index != plane_index && entry->plane_index != NONE)
		{
			real normal_cosine = dot_product3d(&entry->merge_info.plane.n, &merge_info->plane.n);

			if (normal_cosine > cos(merge_plane_normal_angle_tolerance[portal]) || normal_cosine < -cos(merge_plane_normal_angle_tolerance[portal]))
			{
				real centroid0_on_plane1 = dot_product3d(&entry->merge_info.plane.n, (real_vector3d const *)&merge_info->centroid);
				real centroid1_on_plane1 = dot_product3d(&entry->merge_info.plane.n, (real_vector3d const *)&entry->merge_info.centroid);
				real centroid0_on_plane0 = dot_product3d(&merge_info->plane.n, (real_vector3d const *)&merge_info->centroid);
				real centroid1_on_plane0 = dot_product3d(&merge_info->plane.n, (real_vector3d const *)&entry->merge_info.centroid);
				real distance0 = fabs(centroid0_on_plane1 - centroid1_on_plane1);
				real distance1 = fabs(centroid0_on_plane0 - centroid1_on_plane0);

				if ((merge_info->debug || entry->merge_info.debug) &&
					(distance0 < merge_plane_distance_tolerance * 10.0f || distance1 < merge_plane_distance_tolerance * 10.0f))
				{
					planar_geometry const *plane = planes.get_element(plane_index);
					planar_geometry const *other_plane = planes.get_element(entry->plane_index);

					error(_error_silent, c_string_resource(3555).c_str(),
						plane_index,
						entry->plane_index,
						plane_index,
						plane->triangle_indices.count,
						merge_info->plane.n.i,
						merge_info->plane.n.j,
						merge_info->plane.n.k,
						merge_info->plane.d,
						merge_info->centroid.x,
						merge_info->centroid.y,
						merge_info->centroid.z,
						entry->plane_index,
						other_plane->triangle_indices.count,
						entry->merge_info.plane.n.i,
						entry->merge_info.plane.n.j,
						entry->merge_info.plane.n.k,
						entry->merge_info.plane.d,
						entry->merge_info.centroid.x,
						entry->merge_info.centroid.y,
						entry->merge_info.centroid.z,
						distance0,
						distance1,
						merge_plane_distance_tolerance);
				}

				if (distance0 < merge_plane_distance_tolerance || distance1 < merge_plane_distance_tolerance)
				{
					if (merge_planes(plane_index, entry->plane_index, merge_phase))
					{
						entry->plane_index = NONE;
						merged_plane_count++;
					}
				}
			}
		}
	}

	return merged_plane_count;
}

long connected_plane_builder::merge_plane_in_grid(long plane_index, plane_merge_info const *merge_info, bool portal, long merge_phase, plane_grid *grid)
{
	long merged_plane_count = 0;

	for (long side = 0; side < 2; side++)
	{
		long offset_grid_coordinates[3];
		long grid_coordinates[3];
		long loop_index[3];
		long const offsets[3] = {0, -1, 1};

		grid_coordinates[_x] = real_to_long_floor((side == 0 ? 1 : -1) * merge_info->plane.n.i / grid->cell_size + 0.5f);
		grid_coordinates[_y] = real_to_long_floor((side == 0 ? 1 : -1) * merge_info->plane.n.j / grid->cell_size + 0.5f);
		grid_coordinates[_z] = real_to_long_floor((side == 0 ? 1 : -1) * merge_info->plane.n.k / grid->cell_size + 0.5f);

		match_assert(THIS_FILE, 2388, (grid_coordinates[_x] >= -grid->radius) && (grid_coordinates[_x] <= +grid->radius));
		match_assert(THIS_FILE, 2389, (grid_coordinates[_y] >= -grid->radius) && (grid_coordinates[_y] <= +grid->radius));
		match_assert(THIS_FILE, 2390, (grid_coordinates[_z] >= -grid->radius) && (grid_coordinates[_z] <= +grid->radius));

		for (loop_index[_x] = 0; loop_index[_x] < 3; loop_index[_x]++)
		{
			offset_grid_coordinates[_x] = grid_coordinates[_x] + offsets[loop_index[_x]];

			if (offset_grid_coordinates[_x] >= -grid->radius && offset_grid_coordinates[_x] <= grid->radius)
			{
				for (loop_index[_y] = 0; loop_index[_y] < 3; loop_index[_y]++)
				{
					offset_grid_coordinates[_y] = grid_coordinates[_y] + offsets[loop_index[_y]];

					if (offset_grid_coordinates[_y] >= -grid->radius && offset_grid_coordinates[_y] <= grid->radius)
					{
						for (loop_index[_z] = 0; loop_index[_z] < 3; loop_index[_z]++)
						{
							offset_grid_coordinates[_z] = grid_coordinates[_z] + offsets[loop_index[_z]];

							if (offset_grid_coordinates[_z] >= -grid->radius && offset_grid_coordinates[_z] <= grid->radius)
							{
								long bucket_index = PLANE_GRID_BUCKET_INDEX(grid, offset_grid_coordinates);
								plane_bucket *bucket = grid->buckets.get_element(bucket_index);

								merged_plane_count += merge_plane_in_bucket(plane_index, merge_info, portal, merge_phase, bucket);
							}
						}
					}
				}
			}
		}
	}

	return merged_plane_count;
}

void connected_plane_builder::calculate_bucket_grid_diagnostics(plane_grid const *grid, grid_diagnostics *diagnostics) const
{
	long bucket_index;
	array_template<long> bucket_count_with_planes;

	for (bucket_index = 0; bucket_index < grid->buckets.count; bucket_index++)
	{
		plane_bucket const *bucket = grid->buckets.get_element(bucket_index);

		diagnostics->buckets_count++;
		diagnostics->plane_count += bucket->entries.count;
		diagnostics->maximum_count = MAX(diagnostics->maximum_count, bucket->entries.count);

		if (bucket->entries.count > 0)
		{
			diagnostics->buckets_filled_count++;
		}
	}

	bucket_count_with_planes.resize(diagnostics->maximum_count + 1);

	for (bucket_index = 0; bucket_index < grid->buckets.count; bucket_index++)
	{
		plane_bucket const *bucket = grid->buckets.get_element(bucket_index);

		if (bucket->entries.count > 0)
		{
			bucket_count_with_planes.element(bucket->entries.count)++;
		}
	}

	if (diagnostics->buckets_count > 0)
	{
		long median_bucket_count;
		long cumulative_bucket_count = 0;
		long mode_bucket_count = 0;

		diagnostics->mean_count = diagnostics->buckets_filled_count == 0 ? 0.0f : (real)diagnostics->plane_count / diagnostics->buckets_filled_count;
		median_bucket_count = diagnostics->buckets_filled_count / 2;

		for (long count = 1; count <= diagnostics->maximum_count; count++)
		{
			long bucket_count = bucket_count_with_planes.element(count);

			if (bucket_count > mode_bucket_count)
			{
				diagnostics->mode_count = count;
				mode_bucket_count = bucket_count;
			}

			long new_cumulative_bucket_count = cumulative_bucket_count + bucket_count;

			if (cumulative_bucket_count <= median_bucket_count && new_cumulative_bucket_count > median_bucket_count)
			{
				diagnostics->median_count = count + (real)(median_bucket_count - cumulative_bucket_count) / (new_cumulative_bucket_count - cumulative_bucket_count);
			}

			cumulative_bucket_count = new_cumulative_bucket_count;
		}

		match_assert(THIS_FILE, 2497, cumulative_bucket_count == diagnostics->buckets_filled_count);
	}
}

long connected_plane_builder::globally_merge_planes(long merge_phase)
{
	long merged_plane_count = 0;

	if (TEST_FLAG(flags, _connected_plane_builder_merge_planes_bit))
	{
		array_template<plane_merge_info> merge_info_array;
		plane_grid grids[NUMBER_OF_PLANE_BUILDER_GRIDS];
		long grid_index;
		long plane_index;

		for (grid_index = 0; grid_index < NUMBER_OF_PLANE_BUILDER_GRIDS; grid_index++)
		{
			plane_grid *grid = &grids[grid_index];

			grid->cell_size = 2.0f * sin(merge_plane_normal_angle_tolerance[grid_index] / 2.0f);
			grid->radius = real_to_long_floor(1.0f / grid->cell_size) + 1;
			grid->width = 2 * grid->radius + 1;
			grid->buckets.resize(grid->width * grid->width * grid->width);
		}

		merge_info_array.resize(planes.count);

		progress_new(c_string_resource(5095).c_str());

		for (plane_index = 0; plane_index < planes.count; plane_index++)
		{
			planar_geometry const *plane = planes.get_element(plane_index);
			plane_fit_info const *fit_info;
			plane_merge_info *merge_info = merge_info_array.get_element(plane_index);

			progress_update(plane_index, planes.count);

			switch (merge_phase)
			{
				case _plane_builder_merge_phase_initial:
					merge_info->plane = plane->original_plane;
					fit_info = &plane->original_plane_fit;
					break;
				case _plane_builder_merge_phase_post_split:
				case _plane_builder_merge_phase_final:
					merge_info->plane = plane->plane;
					fit_info = &plane->plane_fit;
					break;
				default:
					match_unreachable(THIS_FILE, 2564);
					break;
			}

			if (fit_info->double_points.count == 0)
			{
				point_from_line3d(global_origin3d, &merge_info->plane.n, (merge_info->plane.d), &merge_info->centroid);
			}
			else
			{
				merge_info->centroid.x = (real)(fit_info->sum.i / fit_info->double_points.count);
				merge_info->centroid.y = (real)(fit_info->sum.j / fit_info->double_points.count);
				merge_info->centroid.z = (real)(fit_info->sum.k / fit_info->double_points.count);
			}

			merge_info->debug = plane->debug;
		}

		progress_done();

		progress_new(c_string_resource(5096).c_str());

		for (plane_index = 0; plane_index < planes.count; plane_index++)
		{
			planar_geometry const *plane = planes.get_element(plane_index);
			plane_merge_info const *merge_info = merge_info_array.get_element(plane_index);

			progress_update(plane_index, planes.count);

			if (plane->triangle_indices.count > 0)
			{
				add_plane_to_grid(plane_index, merge_info, &grids[_plane_builder_grid_normal]);

				if (plane->contains_portal)
				{
					add_plane_to_grid(plane_index, merge_info, &grids[_plane_builder_grid_portal]);
				}
			}
		}

		progress_done();

		for (grid_index = 0; grid_index < NUMBER_OF_PLANE_BUILDER_GRIDS; grid_index++)
		{
			calculate_bucket_grid_diagnostics(&grids[grid_index], &diagnostics.grids[merge_phase][grid_index]);
		}

		progress_new(c_string_resource(5097).c_str());

		for (plane_index = 0; plane_index < planes.count; plane_index++)
		{
			planar_geometry const *plane = planes.get_element(plane_index);
			plane_merge_info const *merge_info = merge_info_array.get_element(plane_index);

			progress_update(plane_index, planes.count);

			if (plane->triangle_indices.count > 0)
			{
				merged_plane_count += merge_plane_in_grid(plane_index, merge_info, false, merge_phase, &grids[_plane_builder_grid_normal]);

				if (plane->contains_portal)
				{
					merged_plane_count += merge_plane_in_grid(plane_index, merge_info, true, merge_phase, &grids[_plane_builder_grid_portal]);
				}
			}
		}

		diagnostics.merged_plane_count[merge_phase] += merged_plane_count;

		progress_done();
		debug_moved_points();
	}

	return merged_plane_count;
}

void connected_plane_builder::debug_plane_triangles(long plane_index, char const *name, real_argb_color const *color, bool use_moved_points) const
{
	planar_geometry const *plane = planes.get_element(plane_index);
	long index;
	long report_index = match_report_silent(THIS_FILE, 2646)(error_state, name, plane_index, "plane #%d triangles #%d", plane_index, plane->triangle_indices.count);

	for (index = 0; index < plane->triangle_indices.count; index++)
	{
		long triangle_index = plane->triangle_indices.element(index);
		connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
		real_point3d const *points[k_vertices_per_triangle_count];
		real_point3d midpoints[k_vertices_per_triangle_count];

		for (long i = 0; i < k_vertices_per_triangle_count; i++)
		{
			connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[i]);

			if (use_moved_points)
			{
				moved_point const *point = moved_points.get_element(vertex->point_index);

				points[i] = &point->position;
			}
			else
			{
				connected_point const *point = geometry->points.get_element(vertex->point_index);

				points[i] = &point->position;
			}
		}

		midpoint3d(points[0], points[1], &midpoints[0]);
		midpoint3d(points[1], points[2], &midpoints[1]);
		midpoint3d(points[2], points[0], &midpoints[2]);
		error_state->add_line(report_index, points[2], &midpoints[0], color);
		error_state->add_line(report_index, points[0], &midpoints[1], color);
		error_state->add_line(report_index, points[1], &midpoints[2], color);
	}
}

void connected_plane_builder::debug_moved_points() const
{
}

void connected_plane_builder::update_diagnostics()
{
	for (long point_index = 0; point_index < geometry->points.count; point_index++)
	{
		update_diagnostics_for_point(point_index);
	}
}

void connected_plane_builder::update_diagnostics_for_point(long point_index)
{
	moved_point const *point = moved_points.get_element(point_index);

	if (point->moved)
	{
		diagnostics.moved_point_count++;
		diagnostics.maximum_move_distance = MAX(diagnostics.maximum_move_distance, point->distance);

		if (point->distance > point_move_distance_tolerances.element(point_index))
		{
			diagnostics.moved_point_beyond_tolerance_count++;
		}

		if (point->distance > BSP3D_EPSILON)
		{
			diagnostics.moved_point_beyond_bsp_epsilon_count++;
		}
	}

	for (long type = 0; type < NUMBER_OF_MOVED_POINT_TYPES; type++)
	{
		diagnostics.projected_point_count[type] += point->projected[type];
		diagnostics.unmoved_point_count[type] += point->unmoved[type];
		diagnostics.degenerate_point_count[type] += point->degenerate[type];
	}
}

void connected_plane_builder::debug_diagnostics() const
{
}

void connected_plane_builder::debug_point(long point_index, bool report) const
{
	point_plane_set const *plane_set = point_plane_sets.get_element(point_index);
	moved_point const *point = moved_points.get_element(point_index);

	if (report || (verbose && !point->on_planes))
	{
		long report_index;
		real_argb_color color;

		if (point->on_planes)
		{
			if (point->moved)
			{
				report_index = match_report_comment(THIS_FILE, 3114)(error_state, "point moved", "point %d (%d/%d/%d planes) error %f and solution (%f > %f, move %f) is good",
					point_index, point->plane_count, plane_set->enforced_plane_indices.count, plane_set->total_plane_count, point->original_error, point->solution_error, _plane_point_tolerance, point->distance);
			}
			else
			{
				report_index = match_report_comment(THIS_FILE, 3119)(error_state, "point acceptable unmoved", "point %d (%d/%d/%d planes) error %f < %f and solution (%f, move %f) isn't necessary",
					point_index, point->plane_count, plane_set->enforced_plane_indices.count, plane_set->total_plane_count, point->original_error, _plane_point_tolerance, point->solution_error, point->distance);
			}
		}
		else
		{
			if (point->moved)
			{
				report_index = match_report_comment(THIS_FILE, 3127)(error_state, "point moved badly", "point %d (%d/%d/%d planes) error %f and solution (%f > %f, move %f) isn't good enough",
					point_index, point->plane_count, plane_set->enforced_plane_indices.count, plane_set->total_plane_count, point->original_error, point->solution_error, _plane_point_tolerance, point->distance);
			}
			else
			{
				report_index = match_report_comment(THIS_FILE, 3132)(error_state, "point bad but unmoved", "point %d (%d/%d/%d planes) error %f > %f but solution (%f, move %f) isn't acceptable",
					point_index, point->plane_count, plane_set->enforced_plane_indices.count, plane_set->total_plane_count, point->original_error, _plane_point_tolerance, point->solution_error, point->distance);
			}
		}

		error_state->add_line(report_index, &point->original_position, &point->solution_position, render_debug_unique_color(point->plane_count, &color));
	}

	if (verbose && point->portal && !point->on_planes)
	{
		error(_error_silent, c_string_resource(3556).c_str(), point_index, point->error, _plane_point_tolerance);

		for (long index = 0; index < plane_set->triangle_plane_indices.count; index++)
		{
			long plane_index = plane_set->triangle_plane_indices.element(index);
			planar_geometry const *plane = planes.get_element(plane_index);

			error(_error_silent, c_string_resource(3557).c_str(),
				plane_index,
				plane->point_designators.count,
				plane->triangle_indices.count,
				plane->contains_portal ? c_string_resource(3558).c_str() : L"",
				plane->original_plane.n.i,
				plane->original_plane.n.j,
				plane->original_plane.n.k,
				plane->original_plane.d,
				plane3d_distance_to_point(&plane->original_plane, &point->position));
		}
	}

	if (verbose && point->moved && point->distance > point_move_distance_tolerances.element(point_index))
	{
		long report_index = match_report_warning(THIS_FILE, 3161)(geometry->error_state, "point moved a long way", "point #%d (%d/%d/%d planes) error %f and solution %f required move of %f (tolerance %f)",
			point_index, point->plane_count, plane_set->enforced_plane_indices.count, plane_set->total_plane_count, point->original_error, point->solution_error, point->distance, point_move_distance_tolerances.element(point_index));

		geometry->error_state->add_line(report_index, &point->original_position, &point->position, global_real_argb_magenta);

		for (long index = 0; index < plane_set->enforced_plane_indices.count; index++)
		{
			planar_geometry const *plane = planes.get_element(plane_set->enforced_plane_indices.element(index));

			geometry->error_add_triangle(report_index, error_state, plane->starting_triangle_index, global_real_argb_red, true);
		}
	}
}

void connected_plane_builder::debug_planes(char const *description, bool use_original_plane) const
{
	/* switched off: looks for one certain plane */
	if (false)
	{
		for (long plane_index = 0; plane_index < planes.count; plane_index++)
		{
			planar_geometry const *plane = planes.get_element(plane_index);

			if (plane->triangle_indices.count > 0)
			{
				real_plane3d const *plane_equation = use_original_plane ? &plane->original_plane : &plane->plane;

				match_assert_valid_real_normal3d(THIS_FILE, 3196, &plane_equation->n);

				if (dot_product3d(&plane_equation->n, &_debug_plane.n) > 0.9f && fabs(plane_equation->d - _debug_plane.d) < 0.1f)
				{
					error(_error_silent, c_string_resource(3559).c_str(),
						description,
						plane_index,
						plane->point_designators.count,
						plane->triangle_indices.count,
						plane->plane.n.i,
						plane->plane.n.j,
						plane->plane.n.k,
						plane->plane.d);
				}
			}
		}
	}
}

void connected_plane_builder::begin_move_pass(long pass_index)
{
	incorrect_plane_count = 0;

	for (long plane_index = 0; plane_index < planes.count; plane_index++)
	{
		planar_geometry *plane = planes.get_element(plane_index);

		plane->rebuilt_incorrect = false;
		plane->maximum_error = 0.0f;
	}

	triangle_planes_only_point_bitvector.resize(geometry->points.count);
	accepted_point_bitvector.resize(geometry->points.count);
	point_on_planes_bitvector.resize(geometry->points.count);
	triangle_planes_only_point_bitvector.bit_vector_clear();
	accepted_point_bitvector.bit_vector_clear();
	point_on_planes_bitvector.bit_vector_set();
}

long connected_plane_builder::accept_points()
{
	long accepted_point_count = 0;

	for (long point_index = 0; point_index < geometry->points.count; point_index++)
	{
		if (!accepted_point_bitvector.bit_vector_test_flag(point_index) && point_on_planes_bitvector.bit_vector_test_flag(point_index))
		{
			accepted_point_bitvector.bit_vector_set_flag(point_index, true);
			accepted_point_count++;
		}
	}

	return accepted_point_count;
}

void connected_plane_builder::update_finished_points()
{
	unsigned long const *accepted_points = accepted_point_bitvector.get_elements();
	unsigned long *finished_points = finished_point_bitvector.get_elements();

	bit_vector_or(geometry->points.count, accepted_points, finished_points, finished_points);
}

bool connected_plane_builder::should_move_point(real_point3d const *original_position, real_point3d const *solution_position, long plane_count, real original_error, real solution_error, real distance, real distance_tolerance) const
{
	bool result;

	if (original_error > _plane_point_tolerance && solution_error < _plane_point_tolerance && distance < distance_tolerance)
	{
		result = true;
	}
	else
	{
		result = distance < _move_point_tolerance_scale * distance_tolerance && distance < _move_point_error_scale * (original_error - solution_error);
	}

	return result;
}

void connected_plane_builder::move_point_0plane(moved_point *point) const
{
	point->solution_position = point->original_position;
	point->original_error = point->solution_error = 0.0f;
	point->distance = 0.0f;
	point->unmoved[0] = true;
	point->moved = false;
}

void connected_plane_builder::move_point_1plane(moved_point *point, long plane_index) const
{
	planar_geometry const *plane = planes.get_element(plane_index);
	real d;

	find_closest_point_on_1plane(&point->original_position, &plane->original_plane, &d, &point->solution_position);

	point->original_error = fabs(d);
	point->solution_error = 0.0f;
	point->distance = fabs(d);

	if (should_move_point(&point->original_position, &point->solution_position, 1, point->original_error, point->solution_error, point->distance, point->distance_tolerance))
	{
		point->projected[1] = true;
		point->moved = true;
	}
	else
	{
		point->unmoved[1] = true;
		point->moved = false;
	}
}

void connected_plane_builder::move_point_2plane(moved_point *point, long plane_index0, long plane_index1) const
{
	planar_geometry const *plane0 = planes.get_element(plane_index0);
	planar_geometry const *plane1 = planes.get_element(plane_index1);
	real d0;
	real d1;

	if (!find_closest_point_on_2planes(&point->original_position, &plane0->original_plane, &plane1->original_plane, &d0, &d1, &point->solution_position))
	{
		point->degenerate[2] = true;
		move_point_1plane(point, plane_index0);
	}
	else
	{
		point->distance = distance3d(&point->original_position, &point->solution_position);
		point->original_error = MAX(fabs(d0), fabs(d1));
		point->solution_error = 0.0f;

		if (should_move_point(&point->original_position, &point->solution_position, 2, point->original_error, point->solution_error, point->distance, point->distance_tolerance))
		{
			point->projected[2] = true;
			point->moved = true;
		}
		else
		{
			point->unmoved[2] = true;
			point->moved = false;
		}
	}
}

void connected_plane_builder::move_point_3plane(moved_point *point, long plane_index0, long plane_index1, long plane_index2) const
{
	planar_geometry const *plane0 = planes.get_element(plane_index0);
	planar_geometry const *plane1 = planes.get_element(plane_index1);
	planar_geometry const *plane2 = planes.get_element(plane_index2);
	long plane_to_discard;
	real d0;
	real d1;
	real d2;

	if (!find_closest_point_on_3planes(&point->original_position, &plane0->original_plane, &plane1->original_plane, &plane2->original_plane, &d0, &d1, &d2, &point->solution_position, &plane_to_discard))
	{
		point->degenerate[3] = true;

		switch (plane_to_discard)
		{
		case 0:
			move_point_2plane(point, plane_index1, plane_index2);
			break;

		case 1:
			move_point_2plane(point, plane_index0, plane_index2);
			break;

		case 2:
			move_point_2plane(point, plane_index0, plane_index1);
			break;

		default:
			match_unreachable(THIS_FILE, 3462);
			break;
		}
	}
	else
	{
		point->distance = distance3d(&point->original_position, &point->solution_position);
		point->original_error = MAX(fabs(d0), MAX(fabs(d1), fabs(d2)));
		point->solution_error = 0.0f;

		if (should_move_point(&point->original_position, &point->solution_position, 3, point->original_error, point->solution_error, point->distance, point->distance_tolerance))
		{
			point->projected[3] = true;
			point->moved = true;
		}
		else
		{
			point->unmoved[3] = true;
			point->moved = false;
		}
	}
}

bool connected_plane_builder::least_squares_solve_point_on_plane_equations(double sum_ii, double sum_jj, double sum_kk, double sum_ij, double sum_jk, double sum_ik, double sum_id, double sum_jd, double sum_kd, double_point3d *solution) const
{
	bool success = false;
	double a[3][3];
	double b[3];

	match_assert(THIS_FILE, 3523, solution);

	a[0][0] = sum_ii;
	a[0][1] = sum_ij;
	a[0][2] = sum_ik;
	b[0] = sum_id;

	a[1][0] = sum_ij;
	a[1][1] = sum_jj;
	a[1][2] = sum_jk;
	b[1] = sum_jd;

	a[2][0] = sum_ik;
	a[2][1] = sum_jk;
	a[2][2] = sum_kk;
	b[2] = sum_kd;

	if (linear_equation_solve_3x3(a, b, solution->n))
	{
		success = true;
	}

	return success;
}

/* damped, so that the point stays near where it is where the planes do not determine it */
bool connected_plane_builder::least_squares_find_point_on_planes(array_template<real_plane3d> *plane_equations, real_point3d const *starting_point, real_point3d *position) const
{
	double sum_ii = 0.0;
	double sum_jj = 0.0;
	double sum_kk = 0.0;
	double sum_ij = 0.0;
	double sum_jk = 0.0;
	double sum_ik = 0.0;
	double sum_id = 0.0;
	double sum_jd = 0.0;
	double sum_kd = 0.0;
	double_point3d solution_position;
	real maximum_error = 0.0f;
	long index;
	bool success = false;

	match_assert(THIS_FILE, 3554, plane_equations);
	match_assert(THIS_FILE, 3555, starting_point);
	match_assert(THIS_FILE, 3556, position);

	for (index = 0; index < plane_equations->count; index++)
	{
		real_plane3d const *plane = plane_equations->get_element(index);
		double_vector3d plane_normal;
		double d;
		real error = fabs(plane3d_distance_to_point(plane, starting_point));

		maximum_error = MAX(maximum_error, error);

		plane_normal.i = plane->n.i;
		plane_normal.j = plane->n.j;
		plane_normal.k = plane->n.k;
		d = plane->d;
		d -= (plane_normal.i * starting_point->x + plane_normal.j * starting_point->y + plane_normal.k * starting_point->z);

		sum_ii += plane_normal.i * plane_normal.i;
		sum_jj += plane_normal.j * plane_normal.j;
		sum_kk += plane_normal.k * plane_normal.k;
		sum_ij += plane_normal.i * plane_normal.j;
		sum_jk += plane_normal.j * plane_normal.k;
		sum_ik += plane_normal.i * plane_normal.k;
		sum_id += plane_normal.i * d;
		sum_jd += plane_normal.j * d;
		sum_kd += plane_normal.k * d;
	}

	sum_ii += _least_squares_damping;
	sum_jj += _least_squares_damping;
	sum_kk += _least_squares_damping;

	if (least_squares_solve_point_on_plane_equations(sum_ii, sum_jj, sum_kk, sum_ij, sum_jk, sum_ik, sum_id, sum_jd, sum_kd, &solution_position))
	{
		position->x = (real)(starting_point->x + solution_position.x);
		position->y = (real)(starting_point->y + solution_position.y);
		position->z = (real)(starting_point->z + solution_position.z);

		success = true;
	}

	return success;
}

void connected_plane_builder::move_point_multiplane(moved_point *point, array_template<long> const *plane_indices) const
{
	array_template<real_plane3d> plane_equations;
	long index;

	match_assert(THIS_FILE, 3668, plane_indices->count >= 2);

	plane_equations.resize(plane_indices->count);
	point->original_error = 0.0f;

	for (index = 0; index < plane_indices->count; index++)
	{
		long plane_index = plane_indices->element(index);
		planar_geometry const *plane = planes.get_element(plane_index);

		plane_equations.element(index) = plane->original_plane;

		real error = fabs(plane3d_distance_to_point(&plane->original_plane, &point->original_position));
		point->original_error = MAX(point->original_error, error);
	}

	if (least_squares_find_point_on_planes(&plane_equations, &point->original_position, &point->solution_position))
	{
		point->solution_error = 0.0f;

		for (index = 0; index < plane_indices->count; index++)
		{
			long plane_index = plane_indices->element(index);
			planar_geometry const *plane = planes.get_element(plane_index);
			real error = fabs(plane3d_distance_to_point(&plane->original_plane, &point->solution_position));

			point->solution_error = MAX(point->solution_error, error);
		}

		match_assert(THIS_FILE, 3702, point->solution_error <= 10.0f * point->original_error);

		point->distance = distance3d(&point->original_position, &point->solution_position);

		if (should_move_point(&point->original_position, &point->solution_position, plane_indices->count, point->original_error, point->solution_error, point->distance, point->distance_tolerance))
		{
			point->projected[4] = true;
			point->moved = true;
		}
		else
		{
			point->unmoved[4] = true;
			point->moved = false;
		}
	}
	else
	{
		if (plane_indices->count >= 3)
		{
			move_point_3plane(point, plane_indices->element(0), plane_indices->element(1), plane_indices->element(2));
		}
		else
		{
			move_point_2plane(point, plane_indices->element(0), plane_indices->element(1));
		}

		point->degenerate[4] = true;
	}
}

void connected_plane_builder::move_point_to_planes(real_point3d const *position, bool portal, real distance_tolerance, array_template<long> const *plane_indices, moved_point *point) const
{
	match_assert(THIS_FILE, 3757, position);
	match_assert(THIS_FILE, 3758, plane_indices);
	match_assert(THIS_FILE, 3759, point);

	csmemset(point, 0, sizeof(moved_point));
	point->original_position = *position;
	point->portal = portal;
	point->plane_count = plane_indices->count;
	point->distance_tolerance = distance_tolerance;

	if (plane_indices->count == 0)
	{
		move_point_0plane(point);
	}
	else if (plane_indices->count == 1)
	{
		move_point_1plane(point, plane_indices->element(0));
	}
	else if (plane_indices->count == 2)
	{
		move_point_2plane(point, plane_indices->element(0), plane_indices->element(1));
	}
	else if (plane_indices->count == 3)
	{
		move_point_3plane(point, plane_indices->element(0), plane_indices->element(1), plane_indices->element(2));
	}
	else
	{
		move_point_multiplane(point, plane_indices);
	}

	if (plane_indices->count >= 2 && plane_indices->count <= 3)
	{
		bool use_least_squares;

		if (point->moved)
		{
			use_least_squares = point->distance >= point->distance_tolerance;
		}
		else
		{
			use_least_squares = point->error >= _plane_point_converged_tolerance;
		}

		if (use_least_squares)
		{
			move_point_multiplane(point, plane_indices);
		}
	}

	if (point->moved)
	{
		point->position = point->solution_position;
		point->error = point->solution_error;
	}
	else
	{
		point->position = point->original_position;
		point->error = point->original_error;
	}

	point->on_planes = point->error < _plane_point_tolerance;
}

void connected_plane_builder::move_points(long pass_index)
{
	long point_index;
	wchar_t description[256];

	csnzprintf(description, NUMBEROF(description), c_string_resource(5134).c_str(), diagnostics.iteration_count, pass_index);
	progress_new(description);

	for (point_index = 0; point_index < geometry->points.count; point_index++)
	{
		point_plane_set const *plane_set = point_plane_sets.get_element(point_index);
		real_point3d const *position = &geometry->points.get_element(point_index)->position;
		moved_point *moved = moved_points.get_element(point_index);
		bool portal = portal_point_bitvector.bit_vector_test_flag(point_index);
		real distance_tolerance = point_move_distance_tolerances.element(point_index);
		bool moved_to_planes = false;
		bool debug = false;

		progress_update(point_index, geometry->points.count);

		if (finished_point_bitvector.bit_vector_test_flag(point_index))
		{
			continue;
		}

		if (triangle_planes_only_point_bitvector.bit_vector_test_flag(point_index))
		{
			/* the enforced planes did not work for this point */
		}
		else
		{
			move_point_to_planes(position, portal, distance_tolerance, &plane_set->enforced_plane_indices, moved);
			moved_to_planes = true;

			if (!moved->on_planes && plane_set->triangle_plane_indices.count < moved->plane_count)
			{
				moved_to_planes = false;
			}
		}

		if (!moved_to_planes)
		{
			move_point_to_planes(position, portal, distance_tolerance, &plane_set->triangle_plane_indices, moved);
			moved_to_planes = true;
		}

		point_on_planes_bitvector.bit_vector_set_flag(point_index, moved->on_planes);

		for (long index = 0; index < plane_set->triangle_plane_indices.count; index++)
		{
			changed_plane_bitvector.bit_vector_set_flag(plane_set->triangle_plane_indices.element(index), true);
		}

		if (debug)
		{
			debug_point(point_index, true);
		}
	}

	progress_done();

	SET_FLAG(status_flags, _plane_builder_status_moved_points_bit, true);
	debug_moved_points();
}

void connected_plane_builder::clear_plane_fit_information(plane_fit_info *fit_info) const
{
	match_assert(THIS_FILE, 3936, fit_info);

	fit_info->point_indices.clear();
	fit_info->real_points.clear();
	fit_info->double_points.clear();
	fit_info->sum.i = fit_info->sum.j = fit_info->sum.k = 0.0;
	fit_info->sum_xx = fit_info->sum_yy = fit_info->sum_zz = 0.0;
	fit_info->sum_xy = fit_info->sum_yz = fit_info->sum_xz = 0.0;
}

void connected_plane_builder::copy_plane_fit_information(plane_fit_info *dest_fit, plane_fit_info const *src_fit) const
{
	match_assert(THIS_FILE, 3953, dest_fit && src_fit);

	dest_fit->point_indices.copy_from(&src_fit->point_indices);
	dest_fit->real_points.copy_from(&src_fit->real_points);
	dest_fit->double_points.copy_from(&src_fit->double_points);
	dest_fit->sum = src_fit->sum;
	dest_fit->sum_xx = src_fit->sum_xx;
	dest_fit->sum_yy = src_fit->sum_yy;
	dest_fit->sum_zz = src_fit->sum_zz;
	dest_fit->sum_xy = src_fit->sum_xy;
	dest_fit->sum_yz = src_fit->sum_yz;
	dest_fit->sum_xz = src_fit->sum_xz;
}

void connected_plane_builder::add_point_to_plane_fit_information(plane_fit_info *fit_info, long point_index, real_point3d const *point) const
{
	double_point3d double_point;

	match_assert(THIS_FILE, 3977, fit_info);
	match_assert(THIS_FILE, 3978, point);

	double_point.x = point->x;
	double_point.y = point->y;
	double_point.z = point->z;

	fit_info->point_indices.new_element() = point_index;
	fit_info->real_points.new_element() = *point;
	fit_info->double_points.new_element() = double_point;

	fit_info->sum.i += double_point.x;
	fit_info->sum.j += double_point.y;
	fit_info->sum.k += double_point.z;
	fit_info->sum_xx += double_point.x * double_point.x;
	fit_info->sum_yy += double_point.y * double_point.y;
	fit_info->sum_zz += double_point.z * double_point.z;
	fit_info->sum_xy += double_point.x * double_point.y;
	fit_info->sum_yz += double_point.y * double_point.z;
	fit_info->sum_xz += double_point.x * double_point.z;
}

void connected_plane_builder::remove_point_from_plane_fit_information(plane_fit_info *fit_info, long point_index, real_point3d const *point) const
{
	double_point3d double_point;

	match_assert(THIS_FILE, 4012, fit_info);
	match_assert(THIS_FILE, 4013, point);

	double_point.x = point->x;
	double_point.y = point->y;
	double_point.z = point->z;

	long point_index_index;
	bool found = true;

	match_assert(THIS_FILE, 4025, fit_info->real_points.count==fit_info->double_points.count);

	for (point_index_index = 0; point_index_index < fit_info->real_points.count; point_index_index++)
	{
		if (fit_info->point_indices.element(point_index_index) == point_index)
		{
			match_assert(THIS_FILE, 4032, realpoint3dcmp(point, fit_info->real_points.get_element(point_index_index)));

			fit_info->point_indices.delete_element(point_index_index);
			fit_info->real_points.delete_element(point_index_index);
			fit_info->double_points.delete_element(point_index_index);
			found = true;
			break;
		}
	}

	/* found is never false, the original starts with true */
	match_assert(THIS_FILE, 4041, found);

	fit_info->sum.i -= double_point.x;
	fit_info->sum.j -= double_point.y;
	fit_info->sum.k -= double_point.z;
	fit_info->sum_xx -= double_point.x * double_point.x;
	fit_info->sum_yy -= double_point.y * double_point.y;
	fit_info->sum_zz -= double_point.z * double_point.z;
	fit_info->sum_xy -= double_point.x * double_point.y;
	fit_info->sum_yz -= double_point.y * double_point.z;
	fit_info->sum_xz -= double_point.x * double_point.z;
}

/* Nobody calls it, and all it does is to return false. The original has 80 bytes of parameters here: the sums and two pointers is a guess, as is the name. */
bool connected_plane_builder::find_plane_normal_by_least_squares(double sum_x, double sum_y, double sum_z, double sum_xx, double sum_yy, double sum_zz, double sum_xy, double sum_yz, double sum_xz, double_point3d const *centroid, double_vector3d *out_normal) const
{
	bool success = false;

	return success;
}

bool connected_plane_builder::find_plane_normal_by_singular_value_decomposition(array_template<double_point3d> const *points, double_point3d const *centroid, bool force_plane_generation, double_vector3d *out_normal) const
{
	array_template<double_vector3d> relative_vectors;
	array_template<double> range_basis_matrix;
	array_template<double> nullspace_basis_matrix;
	double singular_values[3];
	long point_index;
	bool success = false;

	relative_vectors.resize(points->count);

	for (point_index = 0; point_index < points->count; point_index++)
	{
		double_point3d const *point = points->get_element(point_index);
		double_vector3d *relative_point = relative_vectors.get_element(point_index);

		relative_point->i = point->x - centroid->x;
		relative_point->j = point->y - centroid->y;
		relative_point->k = point->z - centroid->z;
	}

	range_basis_matrix.resize(3 * points->count);
	nullspace_basis_matrix.resize(3 * 3);

	if (singular_value_decomposition((double const *)relative_vectors.get_elements(), points->count, 3, singular_values, range_basis_matrix.get_elements(), nullspace_basis_matrix.get_elements()))
	{
		long smallest;
		long middle;
		long largest;

		if (abs(singular_values[1]) > abs(singular_values[2]))
		{
			if (abs(singular_values[0]) > abs(singular_values[1]))
			{
				largest = 0;
				middle = 1;
				smallest = 2;
			}
			else if (abs(singular_values[0]) > abs(singular_values[2]))
			{
				largest = 1;
				middle = 0;
				smallest = 2;
			}
			else
			{
				largest = 1;
				middle = 2;
				smallest = 0;
			}
		}
		else
		{
			if (abs(singular_values[0]) > abs(singular_values[2]))
			{
				largest = 0;
				middle = 2;
				smallest = 1;
			}
			else if (abs(singular_values[0]) > abs(singular_values[1]))
			{
				largest = 2;
				middle = 0;
				smallest = 1;
			}
			else
			{
				largest = 2;
				middle = 1;
				smallest = 0;
			}
		}

		real flatness = abs(singular_values[smallest]) < _real_epsilon ? REAL_MAX : (abs(singular_values[largest]) / abs(singular_values[smallest]));

		real thinness = abs(singular_values[middle]) < _real_epsilon ? 1.0 : (abs(singular_values[smallest]) / abs(singular_values[middle]));

		bool planar = flatness > _plane_minimum_flatness && thinness < _plane_maximum_thinness;

		if (!planar && force_plane_generation)
		{
			planar = true;
		}

		if (planar)
		{
			out_normal->i = *nullspace_basis_matrix.get_element(smallest);
			out_normal->j = *nullspace_basis_matrix.get_element(3 + smallest);
			out_normal->k = *nullspace_basis_matrix.get_element(6 + smallest);

			double magnitude = sqrt((out_normal->i) * (out_normal->i) + (out_normal->j) * (out_normal->j) + (out_normal->k) * (out_normal->k));
			match_assert(THIS_FILE, 4262, abs(magnitude - 1.0)<_real_epsilon);

			success = true;
		}
	}

	return success;
}

bool connected_plane_builder::least_squares_fit_plane_through_points(plane_fit_info const *fit_info, real_plane3d const *original_plane, bool force_plane_generation, real_plane3d *out_plane) const
{
	bool success = false;
	double_vector3d plane_normal;
	double_point3d centroid;

	match_assert(THIS_FILE, 4289, fit_info);
	match_assert(THIS_FILE, 4290, fit_info->real_points.count >= 3);
	match_assert(THIS_FILE, 4291, fit_info->real_points.count==fit_info->double_points.count);
	match_assert(THIS_FILE, 4292, out_plane);

	centroid.x = fit_info->sum.i / fit_info->double_points.count;
	centroid.y = fit_info->sum.j / fit_info->double_points.count;
	centroid.z = fit_info->sum.k / fit_info->double_points.count;

	if (find_plane_normal_by_singular_value_decomposition(&fit_info->double_points, &centroid, force_plane_generation, &plane_normal))
	{
		out_plane->n.i = (real)plane_normal.i;
		out_plane->n.j = (real)plane_normal.j;
		out_plane->n.k = (real)plane_normal.k;
		out_plane->d = (real)(plane_normal.i * centroid.x + plane_normal.j * centroid.y + plane_normal.k * centroid.z);
		success = true;
	}

	if (success && original_plane && dot_product3d(&original_plane->n, &out_plane->n) < 0.0f)
	{
		plane3d_negate(out_plane, out_plane);
	}

	match_assert(THIS_FILE, 4414, success || !force_plane_generation);

	return success;
}

void connected_plane_builder::build_triangle_plane(long triangle_index, bool use_moved_points, real_plane3d *plane)
{
	connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
	real_point3d const *points[k_vertices_per_triangle_count];
	real_vector3d const *vertex_normals[k_vertices_per_triangle_count];

	for (long vertex_index_index = 0; vertex_index_index < k_vertices_per_triangle_count; vertex_index_index++)
	{
		connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[vertex_index_index]);

		vertex_normals[vertex_index_index] = &vertex->normal;

		if (use_moved_points)
		{
			moved_point const *point = moved_points.get_element(vertex->point_index);

			points[vertex_index_index] = &point->position;
		}
		else
		{
			connected_point const *point = geometry->points.get_element(vertex->point_index);

			points[vertex_index_index] = &point->position;
		}
	}

	if (!plane3d_from_points_precise(plane, points[0], points[1], points[2]))
	{
		plane3d_from_points_robust(plane, points[0], points[1], points[2], vertex_normals[0], vertex_normals[1], vertex_normals[2]);
	}
}

bool connected_plane_builder::rebuild_plane_equation(long plane_index)
{
	planar_geometry *plane = planes.get_element(plane_index);
	bool incorrect;
	bool debug = false;

	if (plane->debug)
	{
		debug = true;
	}

	long designator_index;
	bool success = false;

	clear_plane_fit_information(&plane->plane_fit);

	for (designator_index = 0; designator_index < plane->point_designators.count; designator_index++)
	{
		long point_designator = plane->point_designators.element(designator_index);
		bool point_on_triangle = PLANE_POINT_DESIGNATOR_ONTRIANGLE(point_designator);

		if (point_on_triangle)
		{
			long point_index = PLANE_POINT_DESIGNATOR_INDEX(point_designator);
			moved_point const *point = moved_points.get_element(point_index);

			add_point_to_plane_fit_information(&plane->plane_fit, point_index, &point->position);
		}
	}

	if (plane->precise)
	{
		plane->plane = plane->original_plane;
	}
	else if (plane->plane_fit.real_points.count > 3)
	{
		success = least_squares_fit_plane_through_points(&plane->plane_fit, &plane->original_plane, false, &plane->plane);
	}

	if (!success)
	{
		if (plane->triangle_indices.count == 0)
		{
			build_triangle_plane(plane->starting_triangle_index, true, &plane->plane);

			if (dot_product3d(&plane->plane.n, &plane->original_plane.n) < 0.0f)
			{
				plane3d_negate(&plane->plane, &plane->plane);
			}
		}
		else
		{
			/* the plane of the triangle that is closest to the original plane */
			long triangle_index_index;
			real best_dot_product = REAL_MIN;

			for (triangle_index_index = 0; triangle_index_index < plane->triangle_indices.count; triangle_index_index++)
			{
				long triangle_index = plane->triangle_indices.element(triangle_index_index);
				connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
				real_plane3d triangle_plane;

				match_assert(THIS_FILE, 4536, TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator) == plane_index);

				build_triangle_plane(triangle_index, true, &triangle_plane);

				if (TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator))
				{
					plane3d_negate(&triangle_plane, &triangle_plane);
				}

				real dot_product = dot_product3d(&triangle_plane.n, &plane->original_plane.n);

				if (dot_product > best_dot_product)
				{
					best_dot_product = dot_product;
					plane->plane = triangle_plane;
				}
			}
		}
	}

	long other_triangle_index_index;
	real tolerance = plane_point_tolerance(&plane->plane);
	real maximum_original_error = 0.0f;
	real maximum_error = 0.0f;

	for (other_triangle_index_index = 0; other_triangle_index_index < plane->triangle_indices.count; other_triangle_index_index++)
	{
		long triangle_index = plane->triangle_indices.element(other_triangle_index_index);
		connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
		real original_triangle_error = 0.0f;
		real triangle_error = 0.0f;

		for (long vertex_index_index = 0; vertex_index_index < k_vertices_per_triangle_count; vertex_index_index++)
		{
			connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[vertex_index_index]);
			moved_point const *point = moved_points.get_element(vertex->point_index);
			real original_error = fabs(plane3d_distance_to_point(&plane->original_plane, &point->position));
			real error = fabs(plane3d_distance_to_point(&plane->plane, &point->position));

			original_triangle_error = MAX(original_triangle_error, original_error);
			triangle_error = MAX(triangle_error, error);
		}

		maximum_original_error = MAX(maximum_original_error, original_triangle_error);
		maximum_error = MAX(maximum_error, triangle_error);
	}

	incorrect = maximum_error > tolerance;
	incorrect_plane_count += incorrect;
	plane->rebuilt_incorrect = incorrect;
	plane->maximum_error = maximum_error;

	if (debug)
	{
		error(_error_silent, c_string_resource(3570).c_str(),
			plane_index,
			plane->triangle_indices.count,
			plane->original_plane.n.i,
			plane->original_plane.n.j,
			plane->original_plane.n.k,
			plane->original_plane.d,
			maximum_original_error,
			plane->plane.n.i,
			plane->plane.n.j,
			plane->plane.n.k,
			plane->plane.d,
			maximum_error,
			tolerance,
			incorrect ? c_string_resource(3571) : c_string_resource(3572));
	}

	return incorrect;
}

void connected_plane_builder::rebuild_plane_equations(long pass_index)
{
	long plane_index;
	wchar_t description[256];

	csnzprintf(description, NUMBEROF(description), c_string_resource(5135).c_str(), diagnostics.iteration_count, pass_index);
	progress_new(description);

	incorrect_plane_count = 0;

	for (plane_index = 0; plane_index < planes.count; plane_index++)
	{
		planar_geometry *plane = planes.get_element(plane_index);

		bool debug = false;

		progress_update(plane_index, planes.count);

		if (plane->debug)
		{
			debug = true;
		}

		if (!changed_plane_bitvector.bit_vector_test_flag(plane_index))
		{
			continue;
		}

		bool rebuilt = rebuild_plane_equation(plane_index);

		if (rebuilt)
		{
			for (long index = 0; index < plane->point_designators.count; index++)
			{
				long point_index = PLANE_POINT_DESIGNATOR_INDEX(plane->point_designators.element(index));

				triangle_planes_only_point_bitvector.bit_vector_set_flag(point_index, true);
				finished_point_bitvector.bit_vector_set_flag(point_index, false);
			}
		}
	}

	progress_done();
}

void connected_plane_builder::find_incorrect_planes()
{
	for (long plane_index = 0; plane_index < planes.count; plane_index++)
	{
		planar_geometry *plane = planes.get_element(plane_index);

		plane->point_count = 0;
		plane->total_point_error = 0.0f;
		plane->maximum_point_error = 0.0f;
		plane->incorrect_point_indices.clear();
	}

	for (long point_index = 0; point_index < geometry->points.count; point_index++)
	{
		moved_point const *point = moved_points.get_element(point_index);

		if (!point->on_planes)
		{
			point_plane_set const *plane_set = point_plane_sets.get_element(point_index);
			long index;
			long worst_plane_index = NONE;
			real worst_error = _plane_point_tolerance;

			for (index = 0; index < plane_set->triangle_plane_indices.count; index++)
			{
				long plane_index = plane_set->triangle_plane_indices.element(index);
				planar_geometry *plane = planes.get_element(plane_index);
				real error = fabs(plane3d_distance_to_point(&plane->original_plane, &point->original_position));

				plane->point_count++;
				plane->total_point_error += point->error;
				plane->maximum_point_error = MAX(plane->maximum_point_error, point->error);

				if (plane->enforced && error > worst_error)
				{
					worst_plane_index = plane_index;
					worst_error = error;
				}
			}

			if (worst_plane_index != NONE)
			{
				planar_geometry *worst_plane = planes.get_element(worst_plane_index);

				worst_plane->incorrect_point_indices.new_element() = point_index;
			}
		}
	}
}

void connected_plane_builder::split_find_plane_segment_recursive(long plane_index, long triangle_index, real_plane3d const *original_plane, real *maximum_original_error, real_plane3d const *plane, real *maximum_error, array_template<unsigned long> *triangle_touched_bitvector) const
{
	connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
	connected_material const *material = geometry->materials.get_element(triangle->material_index);
	bool portal = material->type == _connected_material_type_portal;
	long edge_index_index;

	match_assert(THIS_FILE, 4760, TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator) == plane_index);
	match_assert(THIS_FILE, 4761, !triangle_touched_bitvector->bit_vector_test_flag(triangle_index));

	triangle_touched_bitvector->bit_vector_set_flag(triangle_index, true);

	real triangle_error = 0.0f;
	real original_triangle_error = 0.0f;

	for (long vertex_index_index = 0; vertex_index_index < k_vertices_per_triangle_count; vertex_index_index++)
	{
		connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[vertex_index_index]);
		connected_point const *point = geometry->points.get_element(vertex->point_index);
		real original_error = fabs(plane3d_distance_to_point(original_plane, &point->position));
		real error = fabs(plane3d_distance_to_point(plane, &point->position));

		triangle_error = MAX(triangle_error, error);
		original_triangle_error = MAX(original_triangle_error, original_error);
	}

	*maximum_original_error = MAX(*maximum_original_error, original_triangle_error);
	*maximum_error = MAX(*maximum_error, triangle_error);

	for (edge_index_index = 0; edge_index_index < k_edges_per_triangle_count; edge_index_index++)
	{
		long edge_designator = triangle->edge_designators[edge_index_index];
		connected_edge const *edge = geometry->edges.get_element(TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator));

		for (long designator_index = 0; designator_index < edge->adjacent_triangle_designators.count; designator_index++)
		{
			long neighbor_designator = edge->adjacent_triangle_designators.element(designator_index);
			long neighbor_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(neighbor_designator);
			connected_triangle const *neighbor_triangle = geometry->triangles.get_element(neighbor_triangle_index);
			connected_material const *neighbor_material = geometry->materials.get_element(neighbor_triangle->material_index);
			bool neighbor_portal = neighbor_material->type == _connected_material_type_portal;

			if (TRIANGLE_PLANE_DESIGNATOR_INDEX(neighbor_triangle->plane_designator) == plane_index
				&& neighbor_portal == portal
				&& !triangle_touched_bitvector->bit_vector_test_flag(neighbor_triangle_index))
			{
				split_find_plane_segment_recursive(plane_index, neighbor_triangle_index, original_plane, maximum_original_error, plane, maximum_error, triangle_touched_bitvector);
			}
		}
	}
}

/* the ones with the largest error first; planes that only portals use come last */
bool connected_plane_builder::sort_incorrect_planes(long index0, long index1, void const *data)
{
	array_template<planar_geometry> const *planes = (array_template<planar_geometry> const *)data;
	planar_geometry const *plane0 = planes->get_element(index0);
	planar_geometry const *plane1 = planes->get_element(index1);
	bool only_portal0 = plane0->contains_portal && !plane0->contains_nonportal;
	bool only_portal1 = plane1->contains_portal && !plane1->contains_nonportal;

	if (only_portal0 && !only_portal1)
	{
		return true;
	}
	else if (!only_portal0 && only_portal1)
	{
		return false;
	}

	return plane0->error_term < plane1->error_term;
}

/* moves the triangles for which the plane is wrong to a new plane; returns false if the plane cannot be split.
planes_bitvector gets all planes that have to be checked again */
bool connected_plane_builder::split_plane(long plane_index, bool unused, bool keep_portals_together, array_template<unsigned long> *planes_bitvector)
{
	planar_geometry *plane = planes.get_element(plane_index);
	array_template<unsigned long> triangle_used_for_new_plane_bitvector;
	array_template<unsigned long> triangle_on_plane_bitvector;
	array_template<unsigned long> triangle_caused_error_bitvector;
	long on_plane_triangle_count = 0;
	long off_plane_triangle_count = 0;
	long incorrect_triangle_count = 0;
	long correct_triangle_count = 0;
	long worst_triangle_index_index = NONE;
	real_plane3d original_plane_original_equation;
	real_plane3d original_plane_moved_equation;
	real_plane3d existing_plane_equation;
	real_plane3d new_plane_equation;
	bool split = false;
	bool debug = false;
	bool debug_triangles = false;

	if (plane->debug)
	{
		debug = true;
		debug_triangles = true;
	}

	/* divide the triangles, and fit a plane through each half */
	{
		plane_fit_info existing_plane_fit;
		plane_fit_info new_plane_fit;
		array_template<unsigned long> existing_plane_fit_point_bitvector;
		array_template<unsigned long> new_plane_fit_point_bitvector;
		real tolerance = plane_point_tolerance(&plane->original_plane);
		long best_triangle_index = NONE;
		long worst_triangle_index = NONE;
		real best_error = REAL_MAX;
		real worst_error = REAL_MIN;
		long triangle_index_index;
		bool any_incorrect_points = false;

		clear_plane_fit_information(&new_plane_fit);
		clear_plane_fit_information(&existing_plane_fit);
		new_plane_fit_point_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(geometry->points.count));
		existing_plane_fit_point_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(geometry->points.count));
		triangle_on_plane_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(plane->triangle_indices.count));
		triangle_caused_error_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(plane->triangle_indices.count));
		triangle_used_for_new_plane_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(plane->triangle_indices.count));

		original_plane_original_equation = plane->original_plane;
		original_plane_moved_equation = plane->plane;

		for (triangle_index_index = 0; triangle_index_index < plane->triangle_indices.count; triangle_index_index++)
		{
			long triangle_index = plane->triangle_indices.element(triangle_index_index);
			connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
			real triangle_error = 0.0f;
			long vertex_index_index;
			bool correct;
			bool incorrect_points = false;

			for (vertex_index_index = 0; vertex_index_index < k_vertices_per_triangle_count; vertex_index_index++)
			{
				connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[vertex_index_index]);
				moved_point const *point = moved_points.get_element(vertex->point_index);
				real error = fabs(plane3d_distance_to_point(&original_plane_moved_equation, &point->position));

				triangle_error = MAX(triangle_error, error);

				if (!point->on_planes)
				{
					for (long index = 0; index < plane->incorrect_point_indices.count; index++)
					{
						if (plane->incorrect_point_indices.element(index) == vertex->point_index)
						{
							incorrect_points = true;
							any_incorrect_points = true;
							break;
						}
					}
				}
			}

			if (triangle_error < best_error)
			{
				best_triangle_index = triangle_index;
				best_error = triangle_error;
			}

			if (triangle_error > worst_error)
			{
				worst_triangle_index_index = triangle_index_index;
				worst_triangle_index = triangle_index;
				worst_error = triangle_error;
			}

			correct = triangle_error < tolerance;
			triangle_on_plane_bitvector.bit_vector_set_flag(triangle_index_index, correct);

			if (correct)
			{
				on_plane_triangle_count++;
			}
			else
			{
				off_plane_triangle_count++;
			}

			triangle_caused_error_bitvector.bit_vector_set_flag(triangle_index_index, incorrect_points);

			if (debug && debug_triangles)
			{
				error(_error_silent, c_string_resource(3573).c_str(),
					triangle_index,
					correct ? c_string_resource(3574) : c_string_resource(3575),
					incorrect_points ? c_string_resource(3576) : c_string_resource(3577));
			}
		}

		if (any_incorrect_points)
		{
			/* start at the triangles with incorrect points, and add each triangle whose flattest neighbor is among them */
			bool changed = true;
			array_template<long> nearest_neighbor_array;

			nearest_neighbor_array.resize(plane->triangle_indices.count);

			for (triangle_index_index = 0; triangle_index_index < plane->triangle_indices.count; triangle_index_index++)
			{
				long triangle_index = plane->triangle_indices.element(triangle_index_index);
				connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
				long flattest_triangle_index = NONE;
				real flattest_error = REAL_MAX;
				real_plane3d triangle_plane;

				build_triangle_plane(triangle_index, false, &triangle_plane);

				for (long edge_index_index = 0; edge_index_index < k_edges_per_triangle_count; edge_index_index++)
				{
					long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(triangle->edge_designators[edge_index_index]);
					connected_edge const *edge = geometry->edges.get_element(edge_index);

					for (long designator_index = 0; designator_index < edge->adjacent_triangle_designators.count; designator_index++)
					{
						long neighbor_designator = edge->adjacent_triangle_designators.element(designator_index);
						long neighbor_triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(neighbor_designator);
						connected_triangle const *neighbor_triangle = geometry->triangles.get_element(neighbor_triangle_index);

						if (neighbor_triangle_index != triangle_index && TRIANGLE_PLANE_DESIGNATOR_INDEX(neighbor_triangle->plane_designator) == plane_index)
						{
							long neighbor_edge = EDGE_TRIANGLE_DESIGNATOR_EDGE(neighbor_designator);
							long other_vertex_index = neighbor_triangle->vertex_indices[(neighbor_edge + 2) % k_vertices_per_triangle_count];
							connected_vertex const *other_vertex = geometry->vertices.get_element(other_vertex_index);
							connected_point const *other_point = geometry->points.get_element(other_vertex->point_index);

							match_assert(THIS_FILE, 4991, (other_vertex->point_index != edge->point_indices[0]) && (other_vertex->point_index != edge->point_indices[1]));

							real error = fabs(plane3d_distance_to_point(&triangle_plane, &other_point->position));

							if (error < flattest_error)
							{
								flattest_triangle_index = neighbor_triangle_index;
								flattest_error = error;
							}
						}
					}
				}

				if (flattest_triangle_index != NONE)
				{
					long neighbor_triangle_index_index;

					for (neighbor_triangle_index_index = 0; neighbor_triangle_index_index < plane->triangle_indices.count; neighbor_triangle_index_index++)
					{
						if (plane->triangle_indices.element(neighbor_triangle_index_index) == flattest_triangle_index)
						{
							nearest_neighbor_array.element(triangle_index_index) = neighbor_triangle_index_index;
							break;
						}
					}

					match_assert(THIS_FILE, 5019, neighbor_triangle_index_index < plane->triangle_indices.count);
				}
				else
				{
					nearest_neighbor_array.element(triangle_index_index) = NONE;
				}
			}

			while (changed)
			{
				changed = false;

				for (triangle_index_index = 0; triangle_index_index < plane->triangle_indices.count; triangle_index_index++)
				{
					long triangle_index = plane->triangle_indices.element(triangle_index_index);
					connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
					bool incorrect;

					if (triangle_caused_error_bitvector.bit_vector_test_flag(triangle_index_index))
					{
						incorrect = true;
					}
					else
					{
						long neighbor_index = nearest_neighbor_array.element(triangle_index_index);

						if (neighbor_index == NONE)
						{
							incorrect = false;
						}
						else
						{
							incorrect = triangle_used_for_new_plane_bitvector.bit_vector_test_flag(neighbor_index);
						}
					}

					if (incorrect != triangle_used_for_new_plane_bitvector.bit_vector_test_flag(triangle_index_index))
					{
						triangle_used_for_new_plane_bitvector.bit_vector_set_flag(triangle_index_index, incorrect);
						changed = true;
					}
				}
			}
		}
		else
		{
			bit_vector_not(plane->triangle_indices.count, triangle_on_plane_bitvector.get_elements(), triangle_used_for_new_plane_bitvector.get_elements());
		}

		for (triangle_index_index = 0; triangle_index_index < plane->triangle_indices.count; triangle_index_index++)
		{
			long triangle_index = plane->triangle_indices.element(triangle_index_index);
			connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
			plane_fit_info *fit_info;
			array_template<unsigned long> *point_bitvector;

			if (triangle_used_for_new_plane_bitvector.bit_vector_test_flag(triangle_index_index))
			{
				incorrect_triangle_count++;
				fit_info = &new_plane_fit;
				point_bitvector = &new_plane_fit_point_bitvector;
			}
			else
			{
				correct_triangle_count++;
				fit_info = &existing_plane_fit;
				point_bitvector = &existing_plane_fit_point_bitvector;
			}

			for (long vertex_index_index = 0; vertex_index_index < k_vertices_per_triangle_count; vertex_index_index++)
			{
				connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[vertex_index_index]);

				if (!point_bitvector->bit_vector_test_flag(vertex->point_index))
				{
					connected_point const *point = geometry->points.get_element(vertex->point_index);

					add_point_to_plane_fit_information(fit_info, vertex->point_index, &point->position);
					point_bitvector->bit_vector_set_flag(vertex->point_index, true);
				}
			}
		}

		if (debug && debug_triangles)
		{
			error(_error_silent, c_string_resource(3578).c_str(),
				correct_triangle_count,
				existing_plane_fit.real_points.count,
				incorrect_triangle_count,
				new_plane_fit.real_points.count);
		}

		bool unchanged_plane_degenerate = false;
		bool changed_plane_degenerate = false;

		if (correct_triangle_count > 0 && least_squares_fit_plane_through_points(&existing_plane_fit, &original_plane_original_equation, false, &existing_plane_equation))
		{
			/* a plane fits these triangles */
		}
		else
		{
			connected_triangle const *triangle = geometry->triangles.get_element(best_triangle_index);

			build_triangle_plane(best_triangle_index, false, &existing_plane_equation);
			unchanged_plane_degenerate = true;

			if (TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator))
			{
				plane3d_negate(&existing_plane_equation, &existing_plane_equation);
			}
		}

		if (incorrect_triangle_count > 0 && least_squares_fit_plane_through_points(&new_plane_fit, &original_plane_original_equation, false, &new_plane_equation))
		{
			/* a plane fits these triangles */
		}
		else
		{
			connected_triangle const *triangle = geometry->triangles.get_element(worst_triangle_index);

			build_triangle_plane(worst_triangle_index, false, &new_plane_equation);
			changed_plane_degenerate = true;

			if (TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator))
			{
				plane3d_negate(&new_plane_equation, &new_plane_equation);
			}
		}

		if (debug && debug_triangles)
		{
			error(_error_silent, c_string_resource(3579).c_str(),
				original_plane_original_equation.n.i,
				original_plane_original_equation.n.j,
				original_plane_original_equation.n.k,
				original_plane_original_equation.d,
				existing_plane_equation.n.i,
				existing_plane_equation.n.j,
				existing_plane_equation.n.k,
				existing_plane_equation.d,
				unchanged_plane_degenerate ? c_string_resource(3580).c_str() : L"",
				new_plane_equation.n.i,
				new_plane_equation.n.j,
				new_plane_equation.n.k,
				new_plane_equation.d,
				changed_plane_degenerate ? c_string_resource(3580).c_str() : L"");
		}
	}

	/* choose the triangles for the new plane: the first way of choosing that leaves triangles on both sides */
	{
		real maximum_unchanged_error;
		real maximum_changed_error;
		array_template<unsigned long> change_triangle_bitvector;
		array_template<unsigned long> portal_triangle_bitvector;
		array_template<unsigned long> closer_to_new_plane_bitvector;
		array_template<unsigned long> connected_to_new_plane_bitvector;
		array_template<real> new_plane_error;
		array_template<real> existing_plane_error;
		long segment_count = 0;
		long changed_segment_count = 0;
		long portal_triangle_count = 0;
		real maximum_changed_portal_error = 0.0f;
		real maximum_unchanged_portal_error = 0.0f;
		bool portals_changed;
		long changed_triangle_count;
		long unchanged_triangle_count;
		long pass_index;
		long triangle_index_index;

		closer_to_new_plane_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(plane->triangle_indices.count));
		portal_triangle_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(plane->triangle_indices.count));
		connected_to_new_plane_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(plane->triangle_indices.count));
		new_plane_error.resize(plane->triangle_indices.count);
		existing_plane_error.resize(plane->triangle_indices.count);

		for (triangle_index_index = 0; triangle_index_index < plane->triangle_indices.count; triangle_index_index++)
		{
			long triangle_index = plane->triangle_indices.element(triangle_index_index);
			connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
			connected_material const *material = geometry->materials.get_element(triangle->material_index);
			real unchanged_error = 0.0f;
			real changed_error = 0.0f;

			for (long vertex_index_index = 0; vertex_index_index < k_vertices_per_triangle_count; vertex_index_index++)
			{
				connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[vertex_index_index]);
				connected_point const *point = geometry->points.get_element(vertex->point_index);
				real unchanged_point_error = fabs(plane3d_distance_to_point(&existing_plane_equation, &point->position));
				real changed_point_error = fabs(plane3d_distance_to_point(&new_plane_equation, &point->position));

				unchanged_error = MAX(unchanged_error, unchanged_point_error);
				changed_error = MAX(changed_error, changed_point_error);
			}

			if (material->type == _connected_material_type_portal)
			{
				portal_triangle_count++;
				portal_triangle_bitvector.bit_vector_set_flag(triangle_index_index, true);
				maximum_unchanged_portal_error = MAX(maximum_unchanged_portal_error, unchanged_error);
				maximum_changed_portal_error = MAX(maximum_changed_portal_error, changed_error);
			}

			new_plane_error.element(triangle_index_index) = changed_error;
			existing_plane_error.element(triangle_index_index) = unchanged_error;
			closer_to_new_plane_bitvector.bit_vector_set_flag(triangle_index_index, changed_error < unchanged_error);
		}

		{
			array_template<unsigned long> connected_assigned_triangle_bitvector;
			array_template<unsigned long> connected_touched_triangle_bitvector;

			connected_assigned_triangle_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(plane->triangle_indices.count));
			connected_touched_triangle_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(geometry->triangles.count));

			for (long triangle_index_index = 0; triangle_index_index < plane->triangle_indices.count; triangle_index_index++)
			{
				if (!connected_assigned_triangle_bitvector.bit_vector_test_flag(triangle_index_index))
				{
					real max_existing_plane_error = 0.0f;
					real max_new_plane_error = 0.0f;

					split_find_plane_segment_recursive(plane_index, plane->triangle_indices.element(triangle_index_index), &existing_plane_equation, &max_existing_plane_error, &new_plane_equation, &max_new_plane_error, &connected_touched_triangle_bitvector);
					segment_count++;

					long index;
					bool closer = max_new_plane_error < max_existing_plane_error;

					changed_segment_count += closer;

					for (index = 0; index < plane->triangle_indices.count; index++)
					{
						long triangle_index = plane->triangle_indices.element(index);

						if (connected_touched_triangle_bitvector.bit_vector_test_flag(triangle_index))
						{
							connected_to_new_plane_bitvector.bit_vector_set_flag(index, closer);
							connected_assigned_triangle_bitvector.bit_vector_set_flag(index, true);
							connected_touched_triangle_bitvector.bit_vector_set_flag(triangle_index, false);
						}
					}
				}
			}

			if (debug && debug_triangles)
			{
				error(_error_silent, c_string_resource(3581).c_str(),
					plane_index,
					segment_count,
					changed_segment_count);
			}
		}

		portals_changed = maximum_changed_portal_error < maximum_unchanged_portal_error;
		change_triangle_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(plane->triangle_indices.count));

		for (pass_index = 0; pass_index < 6; pass_index++)
		{
			unchanged_triangle_count = changed_triangle_count = 0;
			maximum_unchanged_error = maximum_changed_error = 0.0f;

			if (debug && debug_triangles)
			{
				error(_error_silent, c_string_resource(3582).c_str(),
					plane_index,
					pass_index,
					plane->triangle_indices.count);
			}

			for (triangle_index_index = 0; triangle_index_index < plane->triangle_indices.count; triangle_index_index++)
			{
				bool changed;

				if (keep_portals_together && portal_triangle_bitvector.bit_vector_test_flag(triangle_index_index))
				{
					changed = portals_changed;
				}
				else
				{
					if (pass_index == 0)
					{
						changed = connected_to_new_plane_bitvector.bit_vector_test_flag(triangle_index_index);
					}
					else if (pass_index == 1)
					{
						changed = closer_to_new_plane_bitvector.bit_vector_test_flag(triangle_index_index);
					}
					else if (pass_index == 2)
					{
						changed = triangle_used_for_new_plane_bitvector.bit_vector_test_flag(triangle_index_index);
					}
					else if (pass_index == 3)
					{
						changed = triangle_caused_error_bitvector.bit_vector_test_flag(triangle_index_index);
					}
					else if (pass_index == 4)
					{
						changed = !triangle_on_plane_bitvector.bit_vector_test_flag(triangle_index_index);
					}
					else if (plane->contains_portal && plane->contains_nonportal)
					{
						changed = portal_triangle_bitvector.bit_vector_test_flag(triangle_index_index) ? portals_changed : !portals_changed;
					}
					else
					{
						changed = triangle_index_index == worst_triangle_index_index;
					}
				}

				if (debug && debug_triangles)
				{
					error(_error_silent, c_string_resource(3583).c_str(),
						triangle_index_index,
						plane->triangle_indices.element(triangle_index_index),
						triangle_on_plane_bitvector.bit_vector_test_flag(triangle_index_index) ? c_string_resource(3574) : c_string_resource(3575),
						existing_plane_error.element(triangle_index_index),
						new_plane_error.element(triangle_index_index),
						changed ? c_string_resource(3584) : c_string_resource(3585));
				}

				change_triangle_bitvector.bit_vector_set_flag(triangle_index_index, changed);

				if (changed)
				{
					changed_triangle_count++;
					maximum_changed_error = MAX(maximum_changed_error, new_plane_error.element(triangle_index_index));
				}
				else
				{
					unchanged_triangle_count++;
					maximum_unchanged_error = MAX(maximum_unchanged_error, existing_plane_error.element(triangle_index_index));
				}
			}

			if (debug)
			{
				error(_error_silent, c_string_resource(3586).c_str(),
					plane_index,
					unused ? 'C' : ' ',
					keep_portals_together ? 'P' : ' ',
					pass_index,
					on_plane_triangle_count,
					off_plane_triangle_count,
					correct_triangle_count,
					incorrect_triangle_count,
					segment_count - changed_segment_count,
					changed_segment_count,
					original_plane_original_equation.n.i,
					original_plane_original_equation.n.j,
					original_plane_original_equation.n.k,
					original_plane_original_equation.d,
					original_plane_moved_equation.n.i,
					original_plane_moved_equation.n.j,
					original_plane_moved_equation.n.k,
					original_plane_moved_equation.d,
					unchanged_triangle_count,
					maximum_unchanged_error,
					existing_plane_equation.n.i,
					existing_plane_equation.n.j,
					existing_plane_equation.n.k,
					existing_plane_equation.d,
					changed_triangle_count,
					maximum_changed_error,
					new_plane_equation.n.i,
					new_plane_equation.n.j,
					new_plane_equation.n.k,
					new_plane_equation.d);
			}

			if (changed_triangle_count > 0 && unchanged_triangle_count > 0)
			{
				if (debug)
				{
					error(_error_silent, c_string_resource(3587).c_str(),
						plane_index,
						unchanged_triangle_count,
						maximum_unchanged_error,
						existing_plane_equation.n.i,
						existing_plane_equation.n.j,
						existing_plane_equation.n.k,
						existing_plane_equation.d,
						changed_triangle_count,
						maximum_changed_error,
						new_plane_equation.n.i,
						new_plane_equation.n.j,
						new_plane_equation.n.k,
						new_plane_equation.d);
				}

				split = true;
				break;
			}
		}

		match_assert(THIS_FILE, 5418, pass_index < 6);
		match_assert(THIS_FILE, 5419, !split || ((changed_triangle_count > 0) && (unchanged_triangle_count > 0)));

		if (split)
		{
			long existing_plane_index = plane_index;
			long new_plane_index = planes.new_element_index();
			planar_geometry *existing_plane = planes.get_element(existing_plane_index);
			planar_geometry *new_plane = planes.get_element(new_plane_index);
			array_template<long> original_plane_triangle_indices;
			array_template<long> original_plane_point_designators;
			long starting_triangle_index;

			/* adding a plane can move them all */
			plane = NULL;

			bool enforced = existing_plane->enforced;
			bool contains_portal = existing_plane->contains_portal;
			bool contains_nonportal = existing_plane->contains_nonportal;

			starting_triangle_index = existing_plane->starting_triangle_index;
			original_plane_triangle_indices.swap(&existing_plane->triangle_indices);
			original_plane_point_designators.swap(&existing_plane->point_designators);

			new_plane->enforced = existing_plane->enforced && changed_triangle_count > 1;
			existing_plane->enforced = existing_plane->enforced && unchanged_triangle_count > 1;
			new_plane->contains_portal = false;
			existing_plane->contains_portal = false;
			new_plane->contains_nonportal = false;
			existing_plane->contains_nonportal = false;
			new_plane->rigid = existing_plane->rigid;
			new_plane->debug = existing_plane->debug;
			csmemcpy(new_plane->node_indices, existing_plane->node_indices, sizeof(new_plane->node_indices));
			csmemcpy(new_plane->node_weights, existing_plane->node_weights, sizeof(new_plane->node_weights));

			{
				array_template<unsigned long> existing_plane_triangle_point_bitvector;
				array_template<unsigned long> new_plane_triangle_point_bitvector;
				long triangle_index_index;
				long designator_index;

				new_plane_triangle_point_bitvector.resize(geometry->points.count);
				existing_plane_triangle_point_bitvector.resize(geometry->points.count);

				match_assert(THIS_FILE, 5532, new_plane->triangle_indices.count == 0);
				match_assert(THIS_FILE, 5533, existing_plane->triangle_indices.count == 0);

				clear_plane_fit_information(&new_plane->original_plane_fit);
				clear_plane_fit_information(&new_plane->allpoint_plane_fit);
				clear_plane_fit_information(&existing_plane->original_plane_fit);
				clear_plane_fit_information(&existing_plane->allpoint_plane_fit);
				clear_plane_fit_information(&new_plane->plane_fit);
				clear_plane_fit_information(&existing_plane->plane_fit);

				/* everything that touches the plane has to be checked again */
				planes_bitvector->resize(BIT_VECTOR_SIZE_IN_LONGS(planes.count));
				planes_bitvector->bit_vector_set_flag(existing_plane_index, true);
				planes_bitvector->bit_vector_set_flag(new_plane_index, true);

				for (designator_index = 0; designator_index < original_plane_point_designators.count; designator_index++)
				{
					long point_designator = original_plane_point_designators.element(designator_index);
					long point_index = PLANE_POINT_DESIGNATOR_INDEX(point_designator);
					connected_point const *point = geometry->points.get_element(point_index);
					point_plane_set const *plane_set = point_plane_sets.get_element(point_index);
					long vertex_index_index;
					long plane_index_index;

					for (vertex_index_index = 0; vertex_index_index < point->associated_vertex_indices.count; vertex_index_index++)
					{
						long vertex_index = point->associated_vertex_indices.element(vertex_index_index);
						connected_vertex const *vertex = geometry->vertices.get_element(vertex_index);

						for (long triangle_designator_index = 0; triangle_designator_index < vertex->associated_triangle_designators.count; triangle_designator_index++)
						{
							long triangle_designator = vertex->associated_triangle_designators.element(triangle_designator_index);
							long triangle_index = VERTEX_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
							connected_triangle const *triangle = geometry->triangles.get_element(triangle_index);
							long triangle_plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator);

							planes_bitvector->bit_vector_set_flag(triangle_plane_index, true);
						}
					}

					for (plane_index_index = 0; plane_index_index < plane_set->enforced_plane_indices.count; plane_index_index++)
					{
						long enforced_plane_index = plane_set->enforced_plane_indices.element(plane_index_index);

						planes_bitvector->bit_vector_set_flag(enforced_plane_index, true);
					}
				}

				for (triangle_index_index = 0; triangle_index_index < original_plane_triangle_indices.count; triangle_index_index++)
				{
					long triangle_index = original_plane_triangle_indices.element(triangle_index_index);
					connected_triangle *triangle = geometry->triangles.get_element(triangle_index);
					connected_material const *material = geometry->materials.get_element(triangle->material_index);
					long destination_plane_index;
					planar_geometry *destination_plane;
					array_template<unsigned long> *destination_point_bitvector;

					if (change_triangle_bitvector.bit_vector_test_flag(triangle_index_index))
					{
						destination_plane_index = new_plane_index;
						destination_plane = new_plane;
						destination_point_bitvector = &new_plane_triangle_point_bitvector;
					}
					else
					{
						destination_plane_index = existing_plane_index;
						destination_plane = existing_plane;
						destination_point_bitvector = &existing_plane_triangle_point_bitvector;
					}

					long vertex_index_index;
					bool reversed = TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator);
					triangle->plane_designator = TRIANGLE_PLANE_DESIGNATOR(destination_plane_index, reversed);
					destination_plane->triangle_indices.new_element() = triangle_index;

					if (material->type == _connected_material_type_portal)
					{
						destination_plane->contains_portal = true;
					}
					else
					{
						destination_plane->contains_nonportal = true;
					}

					for (vertex_index_index = 0; vertex_index_index < k_vertices_per_triangle_count; vertex_index_index++)
					{
						connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[vertex_index_index]);
						connected_point const *point = geometry->points.get_element(vertex->point_index);

						if (!destination_point_bitvector->bit_vector_test_flag(vertex->point_index))
						{
							add_point_to_plane_fit_information(&destination_plane->allpoint_plane_fit, vertex->point_index, &point->position);
							add_point_to_plane_fit_information(&destination_plane->original_plane_fit, vertex->point_index, &point->position);
							destination_point_bitvector->bit_vector_set_flag(vertex->point_index, true);
						}
					}
				}

				match_assert(THIS_FILE, 5641, new_plane->triangle_indices.count == changed_triangle_count);
				match_assert(THIS_FILE, 5642, existing_plane->triangle_indices.count == unchanged_triangle_count);

				connected_triangle const *starting_triangle = geometry->triangles.get_element(starting_triangle_index);
				long starting_plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(starting_triangle->plane_designator);

				if (starting_plane_index != new_plane_index)
				{
					new_plane->starting_triangle_index = new_plane->triangle_indices.element(0);
				}

				if (starting_plane_index != existing_plane_index)
				{
					existing_plane->starting_triangle_index = existing_plane->triangle_indices.element(0);
				}

				if (least_squares_fit_plane_through_points(&new_plane->original_plane_fit, &original_plane_original_equation, false, &new_plane->original_plane))
				{
					/* it has its new equation */
				}
				else
				{
					if (debug)
					{
						error(_error_silent, c_string_resource(3588).c_str(),
							plane_index,
							new_plane_index,
							new_plane->triangle_indices.count,
							new_plane->point_designators.count,
							new_plane_equation.n.i,
							new_plane_equation.n.j,
							new_plane_equation.n.k,
							new_plane_equation.d,
							original_plane_original_equation.n.i,
							original_plane_original_equation.n.j,
							original_plane_original_equation.n.k,
							original_plane_original_equation.d);
					}

					new_plane->original_plane = new_plane_equation;
				}

				if (least_squares_fit_plane_through_points(&existing_plane->original_plane_fit, &original_plane_original_equation, false, &existing_plane->original_plane))
				{
					/* it has its new equation */
				}
				else
				{
					if (debug)
					{
						error(_error_silent, c_string_resource(3589).c_str(),
							plane_index,
							existing_plane_index,
							existing_plane->triangle_indices.count,
							existing_plane->point_designators.count,
							existing_plane_equation.n.i,
							existing_plane_equation.n.j,
							existing_plane_equation.n.k,
							existing_plane_equation.d,
							original_plane_original_equation.n.i,
							original_plane_original_equation.n.j,
							original_plane_original_equation.n.k,
							original_plane_original_equation.d);
					}

					existing_plane->original_plane = existing_plane_equation;
				}

				new_plane->plane = new_plane->original_plane;
				existing_plane->plane = existing_plane->original_plane;

				match_assert(THIS_FILE, 5707, new_plane->point_designators.count == 0);
				match_assert(THIS_FILE, 5708, existing_plane->point_designators.count == 0);

				for (designator_index = 0; designator_index < original_plane_point_designators.count; designator_index++)
				{
					long point_designator = original_plane_point_designators.element(designator_index);
					long point_index = PLANE_POINT_DESIGNATOR_INDEX(point_designator);
					connected_point const *point = geometry->points.get_element(point_index);
					point_plane_set *plane_set = point_plane_sets.get_element(point_index);
					bool added = false;

					remove_point_from_plane(point_designator, plane_index);

					if (new_plane_triangle_point_bitvector.bit_vector_test_flag(point_index))
					{
						new_plane->point_designators.new_element() = PLANE_POINT_DESIGNATOR(point_index, true);

						if (new_plane->enforced)
						{
							plane_set->enforced_plane_indices.new_element() = new_plane_index;
							plane_set->triangle_plane_indices.new_element() = new_plane_index;
							added = true;
						}
					}
					else if (should_add_point_to_plane(new_plane_index, point_index))
					{
						new_plane->point_designators.new_element() = PLANE_POINT_DESIGNATOR(point_index, false);

						if (new_plane->enforced)
						{
							plane_set->enforced_plane_indices.new_element() = new_plane_index;
							add_point_to_plane_fit_information(&new_plane->allpoint_plane_fit, point_index, &point->position);
							added = true;
						}
					}

					if (existing_plane_triangle_point_bitvector.bit_vector_test_flag(point_index))
					{
						existing_plane->point_designators.new_element() = PLANE_POINT_DESIGNATOR(point_index, true);

						if (existing_plane->enforced)
						{
							plane_set->enforced_plane_indices.new_element() = existing_plane_index;
							plane_set->triangle_plane_indices.new_element() = existing_plane_index;
							added = true;
						}
					}
					else if (should_add_point_to_plane(existing_plane_index, point_index))
					{
						existing_plane->point_designators.new_element() = PLANE_POINT_DESIGNATOR(point_index, false);

						if (existing_plane->enforced)
						{
							plane_set->enforced_plane_indices.new_element() = existing_plane_index;
							add_point_to_plane_fit_information(&existing_plane->allpoint_plane_fit, point_index, &point->position);
							added = true;
						}
					}
				}

				match_assert(THIS_FILE, 5774, new_plane->triangle_indices.count >= 1);
				match_assert(THIS_FILE, 5775, existing_plane->triangle_indices.count >= 1);
				match_assert(THIS_FILE, 5776, new_plane->point_designators.count >= 3);
				match_assert(THIS_FILE, 5777, existing_plane->point_designators.count >= 3);
			}

			if (debug)
			{
				error(_error_silent, c_string_resource(3590).c_str(),
					plane_index,
					new_plane_index,
					existing_plane->triangle_indices.count,
					existing_plane->original_plane.n.i,
					existing_plane->original_plane.n.j,
					existing_plane->original_plane.n.k,
					existing_plane->original_plane.d,
					new_plane->triangle_indices.count,
					new_plane->original_plane.n.i,
					new_plane->original_plane.n.j,
					new_plane->original_plane.n.k,
					new_plane->original_plane.d);
			}
		}
	}

	return split;
}

long connected_plane_builder::split_incorrect_planes()
{
	array_template<unsigned long> touching_plane_bitvector;
	array_template<long> split_plane_indices;
	long incorrect_plane_index_count = 0;
	long attempted_split_count = 0;
	long split_plane_count = 0;
	long plane_index;
	long pass_index;
	wchar_t description[256];

	csnzprintf(description, NUMBEROF(description), c_string_resource(5136).c_str(), diagnostics.iteration_count);
	progress_new(description);

	touching_plane_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(planes.count));
	split_plane_indices.resize(planes.count);

	for (plane_index = 0; plane_index < planes.count; plane_index++)
	{
		planar_geometry *plane = planes.get_element(plane_index);

		if (plane->triangle_indices.count > 1)
		{
			real average_error = plane->total_point_error / plane->point_designators.count;

			plane->error_term = MAX(average_error, plane->maximum_error);

			if (!plane->moved_correct || plane->incorrect_point_indices.count > 0)
			{
				split_plane_indices.element(incorrect_plane_index_count++) = plane_index;

				if (plane->debug)
				{
					error(_error_silent, c_string_resource(3591).c_str(),
						plane_index,
						plane->triangle_indices.count,
						plane->point_designators.count,
						plane->rebuilt_incorrect ? c_string_resource(3592) : c_string_resource(3572),
						plane->incorrect_point_indices.count,
						plane->error_term);
				}
			}
		}
		else
		{
			plane->error_term = 0.0f;
		}
	}

	split_plane_indices.resize(incorrect_plane_index_count);
	qsort_4byte(split_plane_indices.get_elements(), split_plane_indices.count, sort_incorrect_planes, &planes);

	/* first the planes that moving the points did not mend, and precise planes only when nothing else can be split */
	for (pass_index = 0; pass_index < NUMBER_OF_SPLIT_PASSES; pass_index++)
	{
		for (long i = 0; i < split_plane_indices.count; i++)
		{
			long split_plane_index = split_plane_indices.element(i);
			planar_geometry const *plane = planes.get_element(split_plane_index);

			progress_update(i, split_plane_indices.count);

			if (touching_plane_bitvector.bit_vector_test_flag(split_plane_index))
			{
				continue;
			}

			if (pass_index < 1 && plane->moved_correct)
			{
				continue;
			}

			if (pass_index < 2 && plane->originally_correct)
			{
				continue;
			}

			if (pass_index < 3 && plane->precise)
			{
				continue;
			}

			attempted_split_count++;

			if (split_plane(split_plane_index, false, false, &touching_plane_bitvector))
			{
				split_plane_count++;
			}
		}

		if (split_plane_count > 0)
		{
			break;
		}
	}

	progress_done();

	changed_plane_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(planes.count));
	changed_plane_bitvector.bit_vector_clear();

	for (plane_index = 0; plane_index < planes.count; plane_index++)
	{
		if (touching_plane_bitvector.bit_vector_test_flag(plane_index))
		{
			planar_geometry const *plane = planes.get_element(plane_index);

			changed_plane_bitvector.bit_vector_set_flag(plane_index, true);

			for (long i = 0; i < plane->point_designators.count; i++)
			{
				long point_index = PLANE_POINT_DESIGNATOR_INDEX(plane->point_designators.element(i));

				finished_point_bitvector.bit_vector_set_flag(point_index, false);
			}
		}
	}

	debug_moved_points();

	diagnostics.split_plane_count += split_plane_count;
	diagnostics.maximum_split_count = MAX(diagnostics.maximum_split_count, split_plane_count);

	return split_plane_count;
}

void connected_plane_builder::detach_incorrect_triangles()
{
	long triangle_index;
	real total_error_before_detach = 0.0f;
	real total_error_after_detach = 0.0f;
	real maximum_error_before_detach = 0.0f;
	real maximum_error_after_detach = 0.0f;

	debug_moved_points();

	progress_new(c_string_resource(5098).c_str());

	for (triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
	{
		connected_triangle *triangle = geometry->triangles.get_element(triangle_index);
		long plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator);
		long point_indices[k_vertices_per_triangle_count];
		real_point3d const *points[k_vertices_per_triangle_count];
		real_vector3d const *vertex_normals[k_vertices_per_triangle_count];
		real original_point_errors[k_vertices_per_triangle_count];
		real triangle_error = 0.0f;
		real original_triangle_error = 0.0f;
		real plane_tolerance;
		planar_geometry const *plane = planes.get_element(plane_index);

		plane_tolerance = plane_point_tolerance(&plane->plane);

		for (long i = 0; i < k_vertices_per_triangle_count; i++)
		{
			connected_vertex const *vertex = geometry->vertices.get_element(triangle->vertex_indices[i]);
			moved_point const *point = moved_points.get_element(vertex->point_index);

			point_indices[i] = vertex->point_index;
			points[i] = &point->position;
			vertex_normals[i] = &vertex->normal;

			real distance = plane3d_distance_to_point(&plane->plane, &point->position);

			original_point_errors[i] = fabs(distance);
			triangle_error = MAX(triangle_error, original_point_errors[i]);
		}

		original_triangle_error = triangle_error;

		if (triangle_error >= plane_tolerance)
		{
			long new_plane_index = planes.new_element_index();
			planar_geometry const *old_plane = planes.get_element(plane_index);
			planar_geometry *new_plane = planes.get_element(new_plane_index);

			diagnostics.detached_triangle_count++;

			if (!plane3d_from_points_precise(&new_plane->original_plane, points[0], points[1], points[2]))
			{
				plane3d_from_points_robust(&new_plane->original_plane, points[0], points[1], points[2], vertex_normals[0], vertex_normals[1], vertex_normals[2]);
			}

			new_plane->plane = new_plane->original_plane;
			triangle_error = 0.0f;

			for (long i = 0; i < k_vertices_per_triangle_count; i++)
			{
				real distance = plane3d_distance_to_point(&new_plane->plane, points[i]);

				triangle_error = MAX(triangle_error, fabs(distance));
			}

			match_assert(THIS_FILE, 6083, triangle_error < plane_tolerance);

			remove_triangle_from_plane(triangle_index);

			new_plane->starting_triangle_index = triangle_index;
			triangle->plane_designator = new_plane_index;
			new_plane->triangle_indices.new_element() = triangle_index;
			new_plane->point_designators.new_element() = PLANE_POINT_DESIGNATOR(point_indices[0], true);
			new_plane->point_designators.new_element() = PLANE_POINT_DESIGNATOR(point_indices[1], true);
			new_plane->point_designators.new_element() = PLANE_POINT_DESIGNATOR(point_indices[2], true);

			if (verbose)
			{
				point_plane_set const *plane_set0 = point_plane_sets.get_element(point_indices[0]);
				point_plane_set const *plane_set1 = point_plane_sets.get_element(point_indices[1]);
				point_plane_set const *plane_set2 = point_plane_sets.get_element(point_indices[2]);
				long plane_triangle_index = old_plane->triangle_indices.count > 0 ? old_plane->triangle_indices.element(0) : old_plane->starting_triangle_index;
				long report_index = match_report_warning(THIS_FILE, 6104)(geometry->error_state, "triangle off plane",
					"triangle #%d points %d(%d/%d/%.5f) %d(%d/%d/%.5f) %d(%d/%d/%.5f) [%f %f %f / %f] had to be detached from plane #%d [%f %f %f / %f] due to error of %f (new error %f)",
					triangle_index,
					point_indices[0], plane_set0->enforced_plane_indices.count, plane_set0->total_plane_count, original_point_errors[0],
					point_indices[1], plane_set1->enforced_plane_indices.count, plane_set1->total_plane_count, original_point_errors[1],
					point_indices[2], plane_set2->enforced_plane_indices.count, plane_set2->total_plane_count, original_point_errors[2],
					new_plane->plane.n.i, new_plane->plane.n.j, new_plane->plane.n.k, new_plane->plane.d,
					plane_index,
					old_plane->plane.n.i, old_plane->plane.n.j, old_plane->plane.n.k, old_plane->plane.d,
					original_triangle_error, triangle_error);

				geometry->error_add_triangle(report_index, error_state, triangle_index, global_real_argb_green, false);
				geometry->error_add_triangle(report_index, error_state, plane_triangle_index, global_real_argb_darkgreen, true);
			}
		}

		long final_plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator);
		bool reversed = TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator);
		planar_geometry const *final_plane = planes.get_element(final_plane_index);
		real_vector3d edge0;
		real_vector3d edge1;
		real_vector3d triangle_normal;

		vector_from_points3d(points[0], points[1], &edge0);
		vector_from_points3d(points[0], points[2], &edge1);
		cross_product3d(&edge0, &edge1, &triangle_normal);

		if (reversed)
		{
			negate_vector3d(&triangle_normal, &triangle_normal);
		}

		if (dot_product3d(&triangle_normal, &final_plane->plane.n) < 0.0f)
		{
			triangle->plane_designator = TRIANGLE_PLANE_DESIGNATOR(final_plane_index, !reversed);
		}

		total_error_before_detach += original_triangle_error;
		total_error_after_detach += triangle_error;
		maximum_error_before_detach = MAX(maximum_error_before_detach, original_triangle_error);
		maximum_error_after_detach = MAX(maximum_error_after_detach, triangle_error);
	}

	progress_done();

	if (geometry->triangles.count > 0)
	{
		diagnostics.average_error_before_detach = total_error_before_detach / geometry->triangles.count;
		diagnostics.average_error_after_detach = total_error_after_detach / geometry->triangles.count;
		diagnostics.maximum_error_before_detach = maximum_error_before_detach;
		diagnostics.maximum_error_after_detach = maximum_error_after_detach;
	}

	SET_FLAG(status_flags, _plane_builder_status_detached_triangles_bit, true);
	debug_moved_points();
}

void connected_plane_builder::compact_final_planes()
{
	long final_plane_count = 0;
	long portal_plane_count = 0;
	long maximum_triangle_count = 0;
	long plane_index;

	for (plane_index = 0; plane_index < planes.count; plane_index++)
	{
		planar_geometry *plane = planes.get_element(plane_index);

		if (plane->triangle_indices.count > 0)
		{
			long new_plane_index = final_plane_count++;
			planar_geometry *new_plane = planes.get_element(new_plane_index);

			if (new_plane_index < plane_index)
			{
				new_plane->starting_triangle_index = plane->starting_triangle_index;
				new_plane->degenerate = plane->degenerate;
				new_plane->enforced = plane->enforced;
				new_plane->contains_portal = plane->contains_portal;
				new_plane->contains_nonportal = plane->contains_nonportal;
				new_plane->rigid = plane->rigid;
				csmemcpy(new_plane->node_indices, plane->node_indices, sizeof(new_plane->node_indices));
				csmemcpy(new_plane->node_weights, plane->node_weights, sizeof(new_plane->node_weights));
				new_plane->original_plane = plane->original_plane;
				new_plane->plane = plane->plane;

				clear_plane_fit_information(&new_plane->allpoint_plane_fit);
				clear_plane_fit_information(&new_plane->original_plane_fit);
				clear_plane_fit_information(&new_plane->plane_fit);
				copy_plane_fit_information(&new_plane->allpoint_plane_fit, &plane->allpoint_plane_fit);
				copy_plane_fit_information(&new_plane->original_plane_fit, &plane->original_plane_fit);
				copy_plane_fit_information(&new_plane->plane_fit, &plane->plane_fit);

				new_plane->point_designators.clear();
				new_plane->triangle_indices.clear();
				new_plane->point_designators.swap(&plane->point_designators);
				new_plane->triangle_indices.swap(&plane->triangle_indices);

				for (long i = 0; i < new_plane->triangle_indices.count; i++)
				{
					connected_triangle *triangle = geometry->triangles.get_element(new_plane->triangle_indices.element(i));
					bool reversed = TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle->plane_designator);

					match_assert(THIS_FILE, 6222, TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle->plane_designator) == plane_index);

					triangle->plane_designator = TRIANGLE_PLANE_DESIGNATOR(new_plane_index, reversed);
				}
			}

			if (plane->contains_portal)
			{
				portal_plane_count++;
			}

			maximum_triangle_count = MAX(maximum_triangle_count, new_plane->triangle_indices.count);
		}
	}

	planes.resize(final_plane_count);

	if (final_plane_count > 0)
	{
		array_template<long> triangle_histogram;
		long total_triangle_count = 0;
		long multitri_plane_count = 0;
		long multitri_triangle_count = 0;
		long histogram_index;

		triangle_histogram.resize(maximum_triangle_count + 1);

		for (plane_index = 0; plane_index < planes.count; plane_index++)
		{
			planar_geometry const *plane = planes.get_element(plane_index);
			long triangle_count = plane->triangle_indices.count;

			match_assert(THIS_FILE, 6253, triangle_count > 0);

			triangle_histogram.element(triangle_count)++;
			total_triangle_count += triangle_count;

			if (triangle_count > 1)
			{
				multitri_plane_count++;
				multitri_triangle_count += triangle_count;
			}
		}

		match_assert(THIS_FILE, 6263, total_triangle_count == geometry->triangles.count);

		diagnostics.final_plane_count = planes.count;
		diagnostics.final_portal_plane_count = portal_plane_count;
		diagnostics.single_triangle_plane_count = planes.count - multitri_plane_count;
		diagnostics.multitri_plane_count = multitri_plane_count;
		diagnostics.multitri_triangle_count = multitri_triangle_count;
		diagnostics.multitri_maximum = maximum_triangle_count;

		if (multitri_plane_count > 0)
		{
			long cumulative_count = 0;
			long target_counts[3];

			diagnostics.multitri_average = (real)multitri_triangle_count / multitri_plane_count;

			target_counts[0] = 1 * multitri_plane_count / 4;
			target_counts[1] = 2 * multitri_plane_count / 4;
			target_counts[2] = 3 * multitri_plane_count / 4;

			for (histogram_index = 2; histogram_index <= maximum_triangle_count; histogram_index++)
			{
				long plane_count = triangle_histogram.element(histogram_index);
				long new_cumulative_count = cumulative_count + plane_count;

				if (cumulative_count < target_counts[0] && new_cumulative_count >= target_counts[0])
				{
					diagnostics.multitri_lower_quartile = histogram_index + (real)(target_counts[0] - cumulative_count) / plane_count;
				}

				if (cumulative_count < target_counts[1] && new_cumulative_count >= target_counts[1])
				{
					diagnostics.multitri_median = histogram_index + (real)(target_counts[1] - cumulative_count) / plane_count;
				}

				if (cumulative_count < target_counts[2] && new_cumulative_count >= target_counts[2])
				{
					diagnostics.multitri_upper_quartile = histogram_index + (real)(target_counts[2] - cumulative_count) / plane_count;
				}

				cumulative_count = new_cumulative_count;
			}

			match_assert(THIS_FILE, 6310, cumulative_count == multitri_plane_count);
		}
	}
}

void connected_plane_builder::copy_planes_and_positions() const
{
	debug_moved_points();

	long plane_index;
	long point_index;

	progress_new(c_string_resource(5099).c_str());
	geometry->planes.resize(planes.count);

	for (plane_index = 0; plane_index < planes.count; plane_index++)
	{
		planar_geometry const *plane = planes.get_element(plane_index);
		connected_plane *connected_plane = geometry->planes.get_element(plane_index);

		progress_update(plane_index, planes.count);
		connected_plane->plane = plane->plane;
	}

	progress_done();

	progress_new(c_string_resource(5100).c_str());

	for (point_index = 0; point_index < geometry->points.count; point_index++)
	{
		connected_point *point = geometry->points.get_element(point_index);

		progress_update(point_index, geometry->points.count);
		point->position = moved_points.element(point_index).position;
	}

	progress_done();
}

bool connected_plane_builder::plane3d_from_points_precise(real_plane3d *plane, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2)
{
	bool success = false;
	double ax = (double)point1->x - point0->x;
	double ay = (double)point1->y - point0->y;
	double az = (double)point1->z - point0->z;
	double bx = (double)point2->x - point0->x;
	double by = (double)point2->y - point0->y;
	double bz = (double)point2->z - point0->z;
	double nx = ay * bz - az * by;
	double ny = az * bx - ax * bz;
	double nz = ax * by - ay * bx;
	double magnitude = sqrt(nx * nx + ny * ny + nz * nz);

	if (magnitude > _plane_normal_precise_epsilon)
	{
		double i = nx / magnitude;
		double j = ny / magnitude;
		double k = nz / magnitude;
		double d = i * point0->x + j * point0->y + k * point0->z;

		plane->n.i = i;
		plane->n.j = j;
		plane->n.k = k;
		plane->d = d;

		success = true;
	}

	return success;
}

/* always finds a plane: for points on a line, one that contains the line and looks where the normals do */
void connected_plane_builder::plane3d_from_points_robust(real_plane3d *plane, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_vector3d const *normal0, real_vector3d const *normal1, real_vector3d const *normal2)
{
	bool success = false;
	real_vector3d normal;

	if (!success)
	{
		real_vector3d e0;
		real_vector3d e1;

		vector_from_points3d(point0, point1, &e0);
		vector_from_points3d(point0, point2, &e1);
		cross_product3d(&e0, &e1, &normal);
		success = normalize3d(&normal) > _plane_normal_robust_epsilon;
	}

	if (!success)
	{
		real_vector3d e0;
		real_vector3d e1;

		vector_from_points3d(point1, point2, &e0);
		vector_from_points3d(point1, point0, &e1);
		cross_product3d(&e0, &e1, &normal);
		success = normalize3d(&normal) > _plane_normal_robust_epsilon;
	}

	if (!success)
	{
		real_vector3d e0;
		real_vector3d e1;

		vector_from_points3d(point2, point0, &e0);
		vector_from_points3d(point2, point1, &e1);
		cross_product3d(&e0, &e1, &normal);
		success = normalize3d(&normal) > _plane_normal_robust_epsilon;
	}

	if (!success)
	{
		real_vector3d l;
		real_vector3d e0;
		real_vector3d e1;
		real_vector3d e2;

		vector_from_points3d(point0, point1, &e0);
		vector_from_points3d(point1, point2, &e1);
		vector_from_points3d(point2, point0, &e2);
		real length_squared01 = magnitude_squared3d(&e0);
		real length_squared12 = magnitude_squared3d(&e1);
		real length_squared20 = magnitude_squared3d(&e2);

		if (length_squared12 > length_squared20)
		{
			l = length_squared01 > length_squared12 ? e0 : e1;
		}
		else
		{
			l = length_squared01 > length_squared20 ? e0 : e2;
		}

		if (normalize3d(&l) > _plane_normal_robust_epsilon)
		{
			real_vector3d n_avg;

			add_vectors3d(normal0, normal1, &n_avg);
			add_vectors3d(normal2, &n_avg, &n_avg);

			if (normalize3d(&n_avg) > _plane_normal_robust_epsilon)
			{
				real_vector3d tangent;

				cross_product3d(&l, &n_avg, &tangent);
				cross_product3d(&tangent, &l, &normal);
				success = normalize3d(&normal) > _plane_normal_robust_epsilon;
			}

			if (!success)
			{
				real_vector3d tangent;

				cross_product3d(&l, global_up3d, &tangent);
				cross_product3d(&tangent, global_up3d, &normal);
				success = normalize3d(&normal) > _plane_normal_robust_epsilon;
			}
		}
	}

	if (!success)
	{
		normal = *global_up3d;
		success = true;
	}

	match_assert(THIS_FILE, 6516, success);

	real d0 = dot_product3d((real_vector3d const *)point0, &normal);
	real d1 = dot_product3d((real_vector3d const *)point1, &normal);
	real d2 = dot_product3d((real_vector3d const *)point2, &normal);
	real d = (d0 + d1 + d2) / 3.0f;

	match_assert(THIS_FILE, 6528, fabs(d0 - d) < MAX(_plane_point_tolerance, d * REAL_PRECISION));
	match_assert(THIS_FILE, 6529, fabs(d1 - d) < _plane_point_tolerance);
	match_assert(THIS_FILE, 6530, fabs(d2 - d) < _plane_point_tolerance);

	plane->n = normal;
	plane->d = d;
}
