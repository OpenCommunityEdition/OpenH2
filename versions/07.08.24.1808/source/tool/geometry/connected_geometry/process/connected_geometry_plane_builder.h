#ifndef __CONNECTED_GEOMETRY_PLANE_BUILDER_H__
#define __CONNECTED_GEOMETRY_PLANE_BUILDER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/array.h"

/* ---------- constants */

enum
{
	_connected_plane_builder_keep_points_without_triangles_bit = 0,
	_connected_plane_builder_merge_planes_bit,
	NUMBER_OF_CONNECTED_PLANE_BUILDER_FLAGS
};

enum
{
	_plane_builder_merge_phase_initial = 0,
	_plane_builder_merge_phase_post_split,
	_plane_builder_merge_phase_final,
	NUMBER_OF_PLANE_BUILDER_MERGE_PHASES
};

enum
{
	_plane_builder_grid_normal = 0,
	_plane_builder_grid_portal,
	NUMBER_OF_PLANE_BUILDER_GRIDS
};

enum
{
	_plane_builder_status_moved_points_bit = 0,
	_plane_builder_status_merged_post_split_bit,
	_plane_builder_status_detached_triangles_bit,
	NUMBER_OF_PLANE_BUILDER_STATUS_FLAGS
};

enum
{
	/* a point can lie on no plane, on one, two or three planes, or on more */
	NUMBER_OF_MOVED_POINT_TYPES = 5,

	k_plane_builder_node_influence_count = 4
};

/* ---------- types */

class connected_geometry;
class error_report_state;
union real_argb_color;

/* what is needed to fit a plane through points */
struct plane_fit_info
{
	array_template<long> point_indices;
	array_template<real_point3d> real_points;
	array_template<double_point3d> double_points;
	double_vector3d sum;
	double sum_xx;
	double sum_yy;
	double sum_zz;
	double sum_xy;
	double sum_yz;
	double sum_xz;
};

struct planar_geometry
{
	long starting_triangle_index;
	bool degenerate;
	bool enforced;
	bool precise;
	bool debug;
	bool contains_portal;
	bool contains_nonportal;
	bool rigid;
	long node_indices[k_plane_builder_node_influence_count];
	real node_weights[k_plane_builder_node_influence_count];
	real_plane3d original_plane;
	real_plane3d plane;
	plane_fit_info allpoint_plane_fit;
	plane_fit_info original_plane_fit;
	plane_fit_info plane_fit;
	array_template<long> point_designators;
	array_template<long> triangle_indices;
	bool originally_correct;
	bool moved_correct;
	bool rebuilt_incorrect;
	real maximum_error;
	real error_term;
	long point_count;
	real total_point_error;
	real maximum_point_error;
	array_template<long> incorrect_point_indices;
};

struct point_plane_set
{
	long total_plane_count;
	array_template<long> enforced_plane_indices;
	array_template<long> triangle_plane_indices;
};

struct moved_point
{
	real_point3d position;
	real error;
	bool on_planes;
	bool portal;
	real distance_tolerance;
	long plane_count;
	real_point3d original_position;
	real_point3d solution_position;
	real original_error;
	real solution_error;
	bool moved;
	real distance;
	bool unmoved[NUMBER_OF_MOVED_POINT_TYPES];
	bool projected[NUMBER_OF_MOVED_POINT_TYPES];
	bool degenerate[NUMBER_OF_MOVED_POINT_TYPES];
};

struct plane_merge_info
{
	real_plane3d plane;
	real_point3d centroid;
	bool debug;
};

struct plane_bucket_entry
{
	long plane_index;
	plane_merge_info merge_info;
};

struct plane_bucket
{
	array_template<plane_bucket_entry> entries;
};

/* planes by their normals: a cube of buckets */
struct plane_grid
{
	real cell_size;
	long radius;
	long width;
	array_template<plane_bucket> buckets;
};

struct grid_diagnostics
{
	long buckets_filled_count;
	long buckets_count;
	long plane_count;
	long maximum_count;
	real mean_count;
	real median_count;
	long mode_count;
};

struct plane_builder_diagnostics
{
	long point_count;
	long portal_point_count;
	long precise_point_count;
	long tiny_point_count;
	long medium_point_count;
	long large_point_count;
	long triangle_count;
	long initial_plane_count;
	long degenerate_plane_count;
	long rigid_plane_count;
	long enforced_plane_count;
	long merged_plane_count[NUMBER_OF_PLANE_BUILDER_MERGE_PHASES];
	grid_diagnostics grids[NUMBER_OF_PLANE_BUILDER_MERGE_PHASES][NUMBER_OF_PLANE_BUILDER_GRIDS];
	long original_point_plane_count;
	real original_average_point_error;
	real original_average_plane_error;
	real original_maximum_point_error;
	real original_maximum_plane_error;
	long iteration_count;
	long split_plane_count;
	long maximum_split_count;
	long detached_triangle_count;
	long projected_point_count[NUMBER_OF_MOVED_POINT_TYPES];
	long unmoved_point_count[NUMBER_OF_MOVED_POINT_TYPES];
	long degenerate_point_count[NUMBER_OF_MOVED_POINT_TYPES];
	long moved_point_count;
	long moved_point_beyond_bsp_epsilon_count;
	long moved_point_beyond_tolerance_count;
	real maximum_move_distance;
	real average_error_before_detach;
	real maximum_error_before_detach;
	real average_error_after_detach;
	real maximum_error_after_detach;
	long final_plane_count;
	long final_portal_plane_count;
	long single_triangle_plane_count;
	long multitri_plane_count;
	long multitri_triangle_count;
	real multitri_average;
	real multitri_lower_quartile;
	real multitri_median;
	real multitri_upper_quartile;
	long multitri_maximum;
};

/* finds the planes of a connected geometry, and moves its points so that they lie on them */
class connected_plane_builder
{
public:
	connected_plane_builder(connected_geometry *geometry, error_report_state *error_state);
	~connected_plane_builder();

	bool build(long flags, real tiny_geometry_size, real tiny_add_point_distance_tolerance, real tiny_move_point_distance_tolerance, real large_geometry_size, real large_add_point_distance_tolerance, real large_move_point_distance_tolerance, real add_triangle_normal_angle_tolerance, real merge_plane_normal_angle_tolerance, real merge_plane_tolerance_scale, real node_weight_epsilon);

private:
	void build_planes();
	void begin();
	void end();
	void print_merge_diagnostics(long merge_phase) const;
	void print_diagnostics() const;
	void debug_moved_points() const;
	void update_diagnostics();
	void update_diagnostics_for_point(long point_index);
	void debug_diagnostics() const;
	void debug_point(long point_index, bool report) const;
	void debug_planes(char const *description, bool use_original_plane) const;

	void analyze_initial_points();
	long generate_starting_plane(long triangle_index);
	bool add_triangle_to_plane(long plane_index, long triangle_index);
	bool should_add_point_to_plane(long plane_index, long point_index);
	bool add_point_to_plane(long plane_index, long point_index);
	void create_initial_planes();
	void remove_point_from_plane(long point_designator, long plane_index);
	void remove_triangle_from_plane(long triangle_index);

	void debug_plane_triangles(long plane_index, char const *name, real_argb_color const *color, bool use_moved_points) const;
	bool merge_planes(long plane_index, long other_plane_index, long merge_phase);
	void add_plane_to_grid(long plane_index, plane_merge_info const *merge_info, plane_grid *grid) const;
	long merge_plane_in_bucket(long plane_index, plane_merge_info const *merge_info, bool portal, long merge_phase, plane_bucket *bucket);
	long merge_plane_in_grid(long plane_index, plane_merge_info const *merge_info, bool portal, long merge_phase, plane_grid *grid);
	void calculate_bucket_grid_diagnostics(plane_grid const *grid, grid_diagnostics *diagnostics) const;
	long globally_merge_planes(long merge_phase);

	void debug_initial_planes() const;
	void find_correct_planes();
	void reset_movement_pass();
	void begin_move_pass(long pass_index);
	long accept_points();
	void update_finished_points();
	void find_incorrect_planes();

	bool should_move_point(real_point3d const *original_position, real_point3d const *solution_position, long plane_count, real original_error, real solution_error, real distance, real distance_tolerance) const;
	void move_point_0plane(moved_point *point) const;
	void move_point_1plane(moved_point *point, long plane_index) const;
	void move_point_2plane(moved_point *point, long plane_index0, long plane_index1) const;
	void move_point_3plane(moved_point *point, long plane_index0, long plane_index1, long plane_index2) const;
	bool least_squares_solve_point_on_plane_equations(double sum_ii, double sum_jj, double sum_kk, double sum_ij, double sum_jk, double sum_ik, double sum_id, double sum_jd, double sum_kd, double_point3d *solution) const;
	bool least_squares_find_point_on_planes(array_template<real_plane3d> *plane_equations, real_point3d const *starting_point, real_point3d *position) const;
	void move_point_multiplane(moved_point *point, array_template<long> const *plane_indices) const;
	void move_point_to_planes(real_point3d const *position, bool portal, real distance_tolerance, array_template<long> const *plane_indices, moved_point *point) const;
	void move_points(long pass_index);

	void clear_plane_fit_information(plane_fit_info *fit_info) const;
	void copy_plane_fit_information(plane_fit_info *dest_fit, plane_fit_info const *src_fit) const;
	void add_point_to_plane_fit_information(plane_fit_info *fit_info, long point_index, real_point3d const *point) const;
	void remove_point_from_plane_fit_information(plane_fit_info *fit_info, long point_index, real_point3d const *point) const;
	bool find_plane_normal_by_least_squares(double sum_x, double sum_y, double sum_z, double sum_xx, double sum_yy, double sum_zz, double sum_xy, double sum_yz, double sum_xz, double_point3d const *centroid, double_vector3d *out_normal) const;
	bool find_plane_normal_by_singular_value_decomposition(array_template<double_point3d> const *points, double_point3d const *centroid, bool force_plane_generation, double_vector3d *out_normal) const;
	bool least_squares_fit_plane_through_points(plane_fit_info const *fit_info, real_plane3d const *original_plane, bool force_plane_generation, real_plane3d *out_plane) const;
	bool rebuild_plane_equation(long plane_index);
	void rebuild_plane_equations(long pass_index);

	void split_find_plane_segment_recursive(long plane_index, long triangle_index, real_plane3d const *original_plane, real *maximum_original_error, real_plane3d const *plane, real *maximum_error, array_template<unsigned long> *triangle_touched_bitvector) const;
	bool split_plane(long plane_index, bool unused, bool keep_portals_together, array_template<unsigned long> *planes_bitvector);
	static bool sort_incorrect_planes(long index0, long index1, void const *data);
	long split_incorrect_planes();
	void detach_incorrect_triangles();

	void compact_final_planes();
	void copy_planes_and_positions() const;

	real plane_point_tolerance(real_plane3d const *plane) const;
	void build_triangle_plane(long triangle_index, bool use_moved_points, real_plane3d *plane);
	bool plane3d_from_points_precise(real_plane3d *plane, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2);
	void plane3d_from_points_robust(real_plane3d *plane, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_vector3d const *normal0, real_vector3d const *normal1, real_vector3d const *normal2);

	static void plane_builder_progress_new(wchar_t const *description, void *data);
	static void plane_builder_progress_done(wchar_t const *description, void *data);

	plane_builder_diagnostics diagnostics;

	/* parameters; the ones for portals are twice as large */
	long flags;
	real node_weight_epsilon;
	real tiny_geometry_size;
	real large_geometry_size;
	real merge_plane_tolerance_scale;
	real merge_plane_distance_tolerance;
	real add_triangle_normal_cosine_tolerance[NUMBER_OF_PLANE_BUILDER_GRIDS];
	real merge_plane_normal_angle_tolerance[NUMBER_OF_PLANE_BUILDER_GRIDS];
	real tiny_add_point_distance_tolerance[NUMBER_OF_PLANE_BUILDER_GRIDS];
	real tiny_move_point_distance_tolerance[NUMBER_OF_PLANE_BUILDER_GRIDS];
	real large_add_point_distance_tolerance[NUMBER_OF_PLANE_BUILDER_GRIDS];
	real large_move_point_distance_tolerance[NUMBER_OF_PLANE_BUILDER_GRIDS];

	connected_geometry *geometry;
	error_report_state *error_state;
	unsigned long status_flags;
	bool verbose;

	array_template<planar_geometry> planes;
	array_template<point_plane_set> point_plane_sets;
	array_template<unsigned long> portal_point_bitvector;
	array_template<real> point_shortest_edge_lengths;
	array_template<real> point_move_distance_tolerances;
	array_template<real> point_add_distance_tolerances;

	long current_plane_index;
	array_template<unsigned long> current_point_bitvector;
	array_template<unsigned long> current_point_on_triangle_bitvector;
	array_template<unsigned long> current_triangle_bitvector;

	/* points that need no further movement, and planes whose points have moved */
	array_template<unsigned long> finished_point_bitvector;
	array_template<unsigned long> changed_plane_bitvector;

	/* the state of the current pass */
	long incorrect_plane_count;
	array_template<unsigned long> triangle_planes_only_point_bitvector;
	array_template<unsigned long> accepted_point_bitvector;
	array_template<unsigned long> point_on_planes_bitvector;
	array_template<moved_point> moved_points;
};

#endif // __CONNECTED_GEOMETRY_PLANE_BUILDER_H__
