/* ---------- headers */

#include "tool/lightmaps/photon_map.h"

#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\photon_map.cpp"

/* The photons that count for a point lie in a flattened sphere, on surfaces that face the same way. */
#define PHOTON_SEARCH_FLATTENING 3.0f
#define PHOTON_NORMAL_MINIMUM_DOT_PRODUCT 0.2f

/* nearer than this nothing can lie between a photon and the point */
#define PHOTON_RAYTEST_MINIMUM_DISTANCE 0.025f

/* a radiance estimate does not count on less than this */
#define MINIMUM_PHOTON_EXTENT 0.05f
#define MINIMUM_PHOTON_AREA 0.0001f

#define SQRT_HALF 0.70710678f

enum
{
	k_minimum_photons_per_radiance_estimate = 8,
	k_simple_stack_initial_size = 1024,
	k_photon_hull_axis_count = 4,
	k_photon_hull_point_count = 2 * k_photon_hull_axis_count
};

/* ---------- types */

class c_compare_photons_by_distance
{
public:
	c_compare_photons_by_distance(real_point3d const *point)
	{
		m_point = *point;
	}

	bool operator()(s_found_photon const &a, s_found_photon const &b) const
	{
		return a.distance_squared < b.distance_squared;
	}

private:
	real_point3d m_point;
};

/* ---------- globals */

real_vector3d *c_compressed_euler_angles2d::vector_table;

struct
{
	real_point3d const *point;
	real radius;
	real radius_squared;
	unsigned long *light_bitvector;
} find_lights_globals;

struct
{
	s_found_photon *found_photons;
	long maximum_count;
	real_point3d const *point;
	real_vector3d const *normal;

	/* what is nearer has been found before */
	real minimum_radius;
	real minimum_radius_squared;
	real radius;
	real radius_squared;
	long cluster_index;
	s_nu_grid_ray_origin ray_origin;
} find_photons_globals;

struct
{
	long unknown[7];
	std::vector<s_found_photon, c_lightmap_allocator<s_found_photon> > found_photons;
} photon_map_globals;

/* ---------- private code */

static real get_distance_to_photon_plane(real_point3d const *point, s_photon const *photon)
{
	match_assert(THIS_FILE, 64, photon->axis != _photon_axis_invalid);
	return point->n[photon->axis] - photon->point.n[photon->axis];
}

/* ---------- public code */

void c_photon_map::add_photon(real_point3d const *position, real_euler_angles2d const *direction, real_euler_angles2d const *normal, real_rgb_radiance const *power, short light_index)
{
	s_photon photon;

	photon.point = *position;
	photon.direction.set(direction);
	photon.normal.set(normal);
	photon.power.set(power);
	photon.light_index = light_index;
	photon.axis = _photon_axis_invalid;

	m_photon_map.push_back(photon);
	m_photon_count++;
}

template <class T> class c_simple_stack
{
public:
	c_simple_stack()
	{
		m_size = k_simple_stack_initial_size;
		m_count = 0;
		m_elements.resize(m_size);
	}

	bool empty() const
	{
		return m_count == 0;
	}

	void clear()
	{
		m_count = 0;
	}

	void push(T element)
	{
		if (m_count == m_size)
		{
			m_size <<= 1;
			m_elements.resize(m_size);
		}
		m_elements[m_count++] = element;
	}

	T top() const
	{
		match_assert(THIS_FILE, 301, !empty());
		return m_elements[m_count - 1];
	}

	void pop()
	{
		match_assert(THIS_FILE, 309, !empty());
		m_count--;
	}

private:
	long m_count;
	long m_size;
	std::vector<T, c_lightmap_allocator<T> > m_elements;
};

/* A photon beside the surface counts as farther away. */
inline real get_flattened_distance_squared(real_point3d const *point, real_vector3d const *normal, real_point3d const *position, real distance_squared)
{
	real_vector3d a_to_b;
	real distance_to_surface;

	vector_from_points3d(point, position, &a_to_b);
	distance_to_surface = dot_product3d(&a_to_b, normal);

	return distance_to_surface * distance_to_surface * PHOTON_SEARCH_FLATTENING + distance_squared;
}

void c_photon_map::find_photons_non_recursive(long photon_index, long *found_count)
{
	static c_simple_stack<long> stack;

	stack.clear();
	stack.push(photon_index);
	global_lightmap_statistics.find_photons_count += 1.0;

	if (m_photon_map.size() > 1)
	{
		while (!stack.empty())
		{
			long index = stack.top();
			s_photon *photon = &m_photon_map[index];
			real squared_distance;

			stack.pop();

			if (photon->axis != _photon_axis_invalid)
			{
				real distance = get_distance_to_photon_plane(find_photons_globals.point, photon);

				if (distance > 0.0f)
				{
					if (2 * index + 1 < m_photon_map.size())
					{
						stack.push(2 * index + 1);
					}
					if (distance <= find_photons_globals.radius && 2 * index < m_photon_map.size())
					{
						stack.push(2 * index);
					}
				}
				else
				{
					if (2 * index < m_photon_map.size())
					{
						stack.push(2 * index);
					}
					if (-find_photons_globals.radius < distance && 2 * index + 1 < m_photon_map.size())
					{
						stack.push(2 * index + 1);
					}
				}
			}

			squared_distance = distance_squared3d(find_photons_globals.point, &photon->point);

			if (!(find_photons_globals.minimum_radius_squared > squared_distance && find_photons_globals.minimum_radius_squared > get_flattened_distance_squared(find_photons_globals.point, find_photons_globals.normal, &photon->point, squared_distance)))
			{
				if (find_photons_globals.radius_squared > squared_distance && find_photons_globals.radius_squared > get_flattened_distance_squared(find_photons_globals.point, find_photons_globals.normal, &photon->point, squared_distance))
				{
					real_vector3d photon_normal;

					photon->normal.get_vector(&photon_normal);
					if (dot_product3d(&photon_normal, find_photons_globals.normal) > PHOTON_NORMAL_MINIMUM_DOT_PRODUCT)
					{
						real_vector3d point_to_photon;
						s_nu_grid_ray ray_info;
						s_nu_grid_hit hit_info;
						real_linear_rgb_color tint_color_ignored;

						vector_from_points3d(find_photons_globals.point, &photon->point, &point_to_photon);
						lightmap_ray_new(find_photons_globals.point, &point_to_photon, false, true, &ray_info);
						ray_info.any_hit = true;
						global_lightmap_statistics.find_photons_raytest_count += 1.0;

						if (global_lightmap_control.show_photons || ray_info.maximum_distance < PHOTON_RAYTEST_MINIMUM_DISTANCE || !lightmap_test_ray_with_transmission(&find_photons_globals.ray_origin, &ray_info, &hit_info, &tint_color_ignored))
						{
							if (*found_count + 1 < find_photons_globals.maximum_count)
							{
								s_found_photon found_photon;

								found_photon.photon = photon;
								found_photon.distance_squared = squared_distance;
								find_photons_globals.found_photons[*found_count] = found_photon;
								(*found_count)++;
							}
							else
							{
								c_compare_photons_by_distance less_than(find_photons_globals.point);
								s_found_photon found_photon;

								found_photon.photon = photon;
								found_photon.distance_squared = squared_distance;

								if (*found_count + 1 == find_photons_globals.maximum_count)
								{
									find_photons_globals.found_photons[*found_count] = found_photon;
									(*found_count)++;
									std::make_heap(find_photons_globals.found_photons, find_photons_globals.found_photons + find_photons_globals.maximum_count, less_than);
								}
								else if (squared_distance < find_photons_globals.found_photons[0].distance_squared)
								{
									std::pop_heap(find_photons_globals.found_photons, find_photons_globals.found_photons + find_photons_globals.maximum_count, c_compare_photons_by_distance(find_photons_globals.point));
									find_photons_globals.found_photons[find_photons_globals.maximum_count - 1] = found_photon;
									std::push_heap(find_photons_globals.found_photons, find_photons_globals.found_photons + find_photons_globals.maximum_count, less_than);
								}
							}
						}
					}
				}
			}
		}
	}
}

void c_photon_map::find_lights_non_recursive(long photon_index, long *found_count)
{
	static c_simple_stack<long> stack;

	stack.clear();
	stack.push(photon_index);
	global_lightmap_statistics.find_photons_count += 1.0;

	if (m_photon_map.size() > 1)
	{
		while (!stack.empty())
		{
			long index = stack.top();
			s_photon *photon = &m_photon_map[index];
			real squared_distance;

			stack.pop();

			if (photon->axis != _photon_axis_invalid)
			{
				real distance = get_distance_to_photon_plane(find_lights_globals.point, photon);

				if (distance > 0.0f)
				{
					if (2 * index + 1 < m_photon_map.size())
					{
						stack.push(2 * index + 1);
					}
					if (distance <= find_lights_globals.radius && 2 * index < m_photon_map.size())
					{
						stack.push(2 * index);
					}
				}
				else
				{
					if (2 * index < m_photon_map.size())
					{
						stack.push(2 * index);
					}
					if (-find_lights_globals.radius < distance && 2 * index + 1 < m_photon_map.size())
					{
						stack.push(2 * index + 1);
					}
				}
			}

			squared_distance = distance_squared3d(find_lights_globals.point, &photon->point);

			if (find_lights_globals.radius_squared > squared_distance)
			{
				long light_index = photon->light_index;

				if (light_index != k_photon_no_light_index)
				{
					find_lights_globals.light_bitvector[light_index >> LONG_BITS_BITS] |= 1 << (light_index & (LONG_BITS - 1));
					(*found_count)++;
				}
			}
		}
	}
}

static short get_largest_axis(real_rectangle3d const *bounds)
{
	real_vector3d distances;
	short axis = _photon_axis_z;

	distances.i = bounds->x1 - bounds->x0;
	distances.j = bounds->y1 - bounds->y0;
	distances.k = bounds->z1 - bounds->z0;

	if (distances.i > distances.j && distances.i > distances.k)
	{
		axis = _photon_axis_x;
	}
	else if (distances.j > distances.k)
	{
		axis = _photon_axis_y;
	}

	return axis;
}

static void split_bounds_by_position_and_axis(real_rectangle3d const *bounds, real_point3d const *position, long axis, real_rectangle3d *lower_bounds, real_rectangle3d *upper_bounds)
{
	*lower_bounds = *bounds;
	*upper_bounds = *bounds;

	switch (axis)
	{
		case _photon_axis_x:
			lower_bounds->x1 = position->x;
			upper_bounds->x0 = position->x;
			break;
		case _photon_axis_y:
			lower_bounds->y1 = position->y;
			upper_bounds->y0 = position->y;
			break;
		case _photon_axis_z:
			lower_bounds->z1 = position->z;
			upper_bounds->z0 = position->z;
			break;
		default:
			match_unreachable(THIS_FILE, 664);
			break;
	}
}

/* Orders the photons so that those before the median lie below it on the axis, and those after it above. */
static void median_split(long *photons, long start_index, long end_index, long median_index, long axis, c_photon_array *photon_array)
{
	long left_index = start_index;
	long right_index = end_index;

	while (right_index > left_index)
	{
		real position = (*photon_array)[photons[right_index]].point.n[axis];
		long i = left_index - 1;
		long j = right_index;
		long photon;

		while (true)
		{
			while ((*photon_array)[photons[++i]].point.n[axis] < position)
			{
			}
			while ((*photon_array)[photons[--j]].point.n[axis] > position && j > left_index)
			{
			}
			if (i >= j)
			{
				break;
			}

			photon = photons[i];
			photons[i] = photons[j];
			photons[j] = photon;
		}

		photon = photons[i];
		photons[i] = photons[right_index];
		photons[right_index] = photon;

		if (i >= median_index)
		{
			right_index = i - 1;
		}
		if (i <= median_index)
		{
			left_index = i + 1;
		}
	}
}

static void balance_segment(long *balanced_photons, long *photons, long index, long start_index, long end_index, real_rectangle3d *bounds, c_photon_array *photon_array)
{
	long median_index = 1;
	long axis;
	real_rectangle3d lower_bounds;
	real_rectangle3d upper_bounds;

	while (4 * median_index <= end_index - start_index + 1)
	{
		median_index += median_index;
	}

	if (3 * median_index <= end_index - start_index + 1)
	{
		median_index = start_index + 2 * median_index - 1;
	}
	else
	{
		median_index = end_index - median_index + 1;
	}

	axis = get_largest_axis(bounds);
	median_split(photons, start_index, end_index, median_index, axis, photon_array);
	balanced_photons[index] = photons[median_index];
	(*photon_array)[balanced_photons[index]].axis = axis;
	long photon_index = photons[median_index];
	split_bounds_by_position_and_axis(bounds, &(*photon_array)[photon_index].point, axis, &lower_bounds, &upper_bounds);

	if (start_index < median_index)
	{
		if (start_index < median_index - 1)
		{
			balance_segment(balanced_photons, photons, 2 * index, start_index, median_index - 1, &lower_bounds, photon_array);
		}
		else
		{
			balanced_photons[2 * index] = photons[start_index];
			(*photon_array)[balanced_photons[2 * index]].axis = _photon_axis_invalid;
		}
	}

	if (median_index < end_index)
	{
		if (median_index + 1 < end_index)
		{
			balance_segment(balanced_photons, photons, 2 * index + 1, median_index + 1, end_index, &upper_bounds, photon_array);
		}
		else
		{
			balanced_photons[2 * index + 1] = photons[end_index];
			(*photon_array)[balanced_photons[2 * index + 1]].axis = _photon_axis_invalid;
		}
	}
}

static void compute_photon_bounds(c_photon_array *photon_array, long photon_count, real_rectangle3d *bounds)
{
	*bounds = *global_null_rectangle3d;
	for (long photon_index = 1; photon_index < photon_count + 1; photon_index++)
	{
		real_rectangle3d_enclose_point(bounds, &(*photon_array)[photon_index].point);
	}
}

void c_photon_map::balance()
{
	long photon_count;

	lightmap_progress_new("building photon maps");
	photon_count = m_photon_map.size() - 1;

	if (photon_count > 1)
	{
		std::vector<long, c_lightmap_allocator<long> > original_photons(photon_count + 1, 0);
		std::vector<long, c_lightmap_allocator<long> > balanced_photons(photon_count + 1, 0);
		real minimum_brightness = 100000.0f;
		real maximum_brightness = 0.0f;
		long index;

		for (index = 0; index <= photon_count; index++)
		{
			original_photons[index] = index;
			if (index != 0)
			{
				real_rgb_radiance temp;
				real brightness;

				m_photon_map[index].power.get(&temp);
				brightness = real_rgb_color_brightness((real_rgb_color const *)&temp);
				minimum_brightness = MIN(minimum_brightness, brightness);
				maximum_brightness = MAX(maximum_brightness, brightness);
			}
		}

		compute_photon_bounds(&m_photon_map, photon_count, &m_bounds);
		balance_segment(&balanced_photons[0], &original_photons[0], 1, 1, photon_count, &m_bounds, &m_photon_map);

		/* move the photons to the places of the balanced tree, one cycle after the other */
		{
			long hole_index = 1;
			long first_index = 1;
			s_photon temp_photon = m_photon_map[1];

			for (index = 1; index <= photon_count; index++)
			{
				long source_index = balanced_photons[hole_index];

				balanced_photons[hole_index] = NONE;
				if (source_index != first_index)
				{
					s_photon *hole = &m_photon_map[hole_index];

					*hole = m_photon_map[source_index];
					hole_index = source_index;
				}
				else
				{
					m_photon_map[hole_index] = temp_photon;
					if (index < photon_count)
					{
						for (; first_index <= photon_count; first_index++)
						{
							if (balanced_photons[first_index] != NONE)
							{
								break;
							}
						}

						temp_photon = m_photon_map[first_index];
						hole_index = first_index;
					}
				}
			}
		}
	}

	lightmap_progress_done();
}

/* The search starts with a small radius and grows until there are enough photons. Every search adds only what lies outside of the one before. */
long c_photon_map::collect_photons(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal)
{
	long found_count = 0;
	long remaining_search_count = maximum_search_count;
	real search_radius = radius / (1 << (maximum_search_count - 1));
	real minimum_radius = 0.0f;

	if (photon_map_globals.found_photons.size() < maximum_photon_count)
	{
		photon_map_globals.found_photons.resize(maximum_photon_count);
	}

	if (lightmap_ray_origin_from_point(position, &find_photons_globals.ray_origin))
	{
		while (remaining_search_count != 0)
		{
			long local_found_count = 0;

			find_photons_globals.found_photons = &photon_map_globals.found_photons[found_count];
			find_photons_globals.maximum_count = maximum_photon_count - found_count;
			find_photons_globals.point = position;
			find_photons_globals.normal = normal;
			find_photons_globals.minimum_radius = minimum_radius;
			find_photons_globals.minimum_radius_squared = SQR(minimum_radius);
			find_photons_globals.radius = search_radius;
			find_photons_globals.radius_squared = SQR(search_radius);
			minimum_radius = search_radius;

			find_photons_non_recursive(1, &local_found_count);
			found_count += local_found_count;

			if (found_count == maximum_photon_count)
			{
				break;
			}

			if (4 * found_count < maximum_photon_count && remaining_search_count > 1)
			{
				remaining_search_count -= 2;
				search_radius *= 4.0f;
			}
			else
			{
				remaining_search_count--;
				search_radius *= 2.0f;
			}
		}
	}
	else
	{
		error(_error_silent, "tried to do collect_photons outside the grid!");
	}

	return found_count;
}

/* The point at the distance from the origin in the direction. */
inline void get_hull_edge(real_vector2d const *normal, real distance, real_point2d *point, real_vector2d *direction)
{
	point->x = distance * normal->i;
	point->y = distance * normal->j;
	direction->i = -normal->j;
	direction->j = normal->i;
}

/* Where the lines meet that go through the points in the directions. */
inline void intersect_hull_edges(real_point2d const *point0, real_vector2d const *direction0, real_point2d const *point1, real_vector2d const *direction1, real_point2d *intersection)
{
	real t = ((point0->y - point1->y) * direction1->i - (point0->x - point1->x) * direction1->j) / (direction0->i * direction1->j - direction0->j * direction1->i);

	intersection->x = direction0->i * t + point0->x;
	intersection->y = direction0->j * t + point0->y;
}

inline real hull_triangle_area(real_point2d const *p0, real_point2d const *p1, real_point2d const *p2)
{
	real_vector2d a;
	real_vector2d b;
	real area;

	vector_from_points2d(p0, p1, &a);
	vector_from_points2d(p0, p2, &b);
	area = cross_product2d(&a, &b);

	return MAX(area, 0.0f);
}

/* The area of the octagon around the photons on the plane of the point. */
static real estimate_area(long photon_count, real_point3d const *point, real_vector3d const *normal, s_found_photon const *found_photons)
{
	real_vector2d const k_side_vectors[k_photon_hull_axis_count] =
	{
		{ 1.0f, 0.0f },
		{ SQRT_HALF, SQRT_HALF },
		{ 0.0f, 1.0f },
		{ -SQRT_HALF, SQRT_HALF }
	};
	real_matrix3x3 normal_basis;
	struct
	{
		real maximum[k_photon_hull_axis_count];
		real minimum[k_photon_hull_axis_count];
	} side_extents;
	real_point2d corners[k_photon_hull_point_count];
	real area = 0.0f;
	long axis;

	compute_basis_from_normal(normal, &normal_basis);

	for (axis = 0; axis < k_photon_hull_axis_count; axis++)
	{
		side_extents.maximum[axis] = -REAL_MAX;
		side_extents.minimum[axis] = REAL_MAX;
	}

	for (long photon_index = 0; photon_index < photon_count; photon_index++)
	{
		real_vector3d point_to_photon;
		real_vector3d basis_relative_point;

		vector_from_points3d(point, &found_photons[photon_index].photon->point, &point_to_photon);
		matrix3x3_inverse_transform_vector(&normal_basis, &point_to_photon, &basis_relative_point);

		for (axis = 0; axis < k_photon_hull_axis_count; axis++)
		{
			real distance = basis_relative_point.i * k_side_vectors[axis].i + basis_relative_point.j * k_side_vectors[axis].j;

			side_extents.maximum[axis] = MAX(side_extents.maximum[axis], distance);
			side_extents.minimum[axis] = MIN(side_extents.minimum[axis], distance);
		}
	}

	for (axis = 0; axis < k_photon_hull_axis_count; axis++)
	{
		real extent = side_extents.maximum[axis] - side_extents.minimum[axis];

		if (extent < MINIMUM_PHOTON_EXTENT)
		{
			real growth = (MINIMUM_PHOTON_EXTENT - extent) * 0.5f;

			side_extents.maximum[axis] += growth;
			side_extents.minimum[axis] -= growth;
		}
	}

	real_point2d last_origin;
	real_vector2d last_vector;
	real_point2d origin;
	real_vector2d vector;

	get_hull_edge(&k_side_vectors[3], side_extents.minimum[3], &last_origin, &last_vector);
	for (axis = 0; axis < k_photon_hull_axis_count; axis++)
	{
		get_hull_edge(&k_side_vectors[axis], side_extents.maximum[axis], &origin, &vector);
		intersect_hull_edges(&last_origin, &last_vector, &origin, &vector, &corners[axis]);
		last_origin = origin;
		last_vector = vector;
	}
	for (axis = 0; axis < k_photon_hull_axis_count; axis++)
	{
		get_hull_edge(&k_side_vectors[axis], side_extents.minimum[axis], &origin, &vector);
		intersect_hull_edges(&last_origin, &last_vector, &origin, &vector, &corners[k_photon_hull_axis_count + axis]);
		last_origin = origin;
		last_vector = vector;
	}

	for (long point_index = 1; point_index < k_photon_hull_point_count - 1; point_index++)
	{
		area += hull_triangle_area(&corners[0], &corners[point_index], &corners[point_index + 1]);
	}

	return area * 0.5f;
}

void c_photon_map::radiance_estimate(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal, real_rgb_radiance *radiance, real power_per_photon)
{
	long found_count = collect_photons(radius, maximum_search_count, maximum_photon_count, cluster_index, position, normal);

	radiance->red = radiance->green = radiance->blue = 0.0f;
	match_assert(THIS_FILE, 1168, found_count>=0 && found_count<=photon_map_globals.found_photons.size());

	if (found_count > k_minimum_photons_per_radiance_estimate)
	{
		real area = estimate_area(found_count, position, normal, &photon_map_globals.found_photons[0]);
		real inverse_area = 1.0f / MAX(area, MINIMUM_PHOTON_AREA);

		for (long photon_index = 0; photon_index < found_count; photon_index++)
		{
			real_rgb_radiance photon_color;

			photon_map_globals.found_photons[photon_index].photon->power.get(&photon_color);
			radiance->red += photon_color.red;
			radiance->green += photon_color.green;
			radiance->blue += photon_color.blue;
		}

		radiance->red *= inverse_area;
		radiance->green *= inverse_area;
		radiance->blue *= inverse_area;
	}

	radiance->red *= power_per_photon;
	radiance->green *= power_per_photon;
	radiance->blue *= power_per_photon;
}

void c_photon_map::find_lights_near_point(real radius, real_point3d const *point, unsigned long *light_bitvector)
{
	long found_count = 0;

	find_lights_globals.point = point;
	find_lights_globals.light_bitvector = light_bitvector;
	find_lights_globals.radius = radius;
	find_lights_globals.radius_squared = radius * radius;

	find_lights_non_recursive(1, &found_count);
}

void c_compressed_euler_angles2d::build_table()
{
	vector_table = (real_vector3d *)match_malloc(THIS_FILE, 1364, (UNSIGNED_CHAR_MAX + 1) * (UNSIGNED_CHAR_MAX + 1) * sizeof(real_vector3d));
	if (vector_table)
	{
		lightmap_progress_new("building table");

		for (short pitch = -127; pitch <= 127; pitch++)
		{
			byte pitch_index = pitch + 127;

			lightmap_progress_update(pitch, UNSIGNED_CHAR_MAX);

			for (short yaw = -127; yaw <= 127; yaw++)
			{
				byte yaw_index = yaw + 127;
				c_compressed_euler_angles2d compressed_angles;
				real_euler_angles2d angles;

				compressed_angles.m_pitch = (char)pitch;
				compressed_angles.m_yaw = (char)yaw;
				compressed_angles.get(&angles);
				vector3d_from_euler_angles2d(&vector_table[(yaw_index << 8) + pitch_index], &angles);
			}
		}

		progress_done();
	}
}
