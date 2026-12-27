/* ---------- headers */

#include "tool/lightmaps/photon_map.h"

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\photon_map.cpp"

/* The photons that count for a point lie in a flattened sphere, on surfaces that face the same way. */
#define PHOTON_SEARCH_FLATTENING 1.0f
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
	long *light_bitvector;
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
	match_assert(THIS_FILE, 65, photon->axis >= 0 && photon->axis < 3);

	real distance = point->n[photon->axis] - photon->point.n[photon->axis];

	return distance;
}

/* ---------- public code */

void c_photon_map::add_photon(real_point3d const *position, real_euler_angles2d const *direction, real_euler_angles2d const *normal, real_rgb_radiance const *power, short light_index)
{
	s_photon photon;

	photon.point = *position;
	photon.direction.set(direction);
	photon.normal.set(normal);
	photon.power.set(power);
	photon.axis = _photon_axis_invalid;
	photon.light_index = light_index;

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

	void push(T const &element)
	{
		if (m_count == m_size)
		{
			m_size <<= 1;
			m_elements.resize(m_size);
		}
		m_elements[m_count++] = element;
	}

	T const &top() const
	{
		match_assert(THIS_FILE, 302, !empty());
		return m_elements[m_count - 1];
	}

	void pop()
	{
		match_assert(THIS_FILE, 310, !empty());
		m_count--;
	}

private:
	long m_count;
	long m_size;
	std::vector<T, c_lightmap_allocator<T> > m_elements;
};

/* A photon beside the surface counts as farther away. */
static real get_flattened_distance_squared(real_point3d const *point, real_vector3d const *normal, real_point3d const *position, real flattening, real distance_squared)
{
	real_vector3d a_to_b;
	real distance_to_surface;
	real scale;
	real result;

	vector_from_points3d(point, position, &a_to_b);
	distance_to_surface = dot_product3d(&a_to_b, normal);
	scale = (flattening + 1.0f) * (flattening + 1.0f) - 1.0f;
	result = scale * distance_to_surface * distance_to_surface + distance_squared;

	return result;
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

			if (find_photons_globals.minimum_radius_squared > squared_distance && find_photons_globals.minimum_radius_squared > get_flattened_distance_squared(find_photons_globals.point, find_photons_globals.normal, &photon->point, PHOTON_SEARCH_FLATTENING, squared_distance))
			{
			}
			else if (find_photons_globals.radius_squared > squared_distance && find_photons_globals.radius_squared > get_flattened_distance_squared(find_photons_globals.point, find_photons_globals.normal, &photon->point, PHOTON_SEARCH_FLATTENING, squared_distance))
			{
				real_vector3d photon_normal;

				photon->normal.get_vector(&photon_normal);
				if (dot_product3d(&photon_normal, find_photons_globals.normal) > PHOTON_NORMAL_MINIMUM_DOT_PRODUCT)
				{
					s_nu_grid_ray ray_info;
					s_nu_grid_hit hit_info;
					real_vector3d point_to_photon;
					real_linear_rgb_color tint_color_ignored;
					real minimum_distance = PHOTON_RAYTEST_MINIMUM_DISTANCE;

					vector_from_points3d(find_photons_globals.point, &photon->point, &point_to_photon);
					lightmap_ray_new(find_photons_globals.point, &point_to_photon, false, true, &ray_info);
					ray_info.any_hit = true;
					global_lightmap_statistics.find_photons_raytest_count += 1.0;

					if (global_lightmap_control.show_photons || ray_info.maximum_distance < minimum_distance || !lightmap_test_ray_with_transmission(&find_photons_globals.ray_origin, &ray_info, &hit_info, &tint_color_ignored))
					{
						if (*found_count + 1 < find_photons_globals.maximum_count)
						{
							find_photons_globals.found_photons[*found_count] = s_found_photon(photon, squared_distance);
							(*found_count)++;
						}
						else
						{
							c_compare_photons_by_distance less_than(find_photons_globals.point);
							s_found_photon found_photon(photon, squared_distance);

							if (*found_count + 1 == find_photons_globals.maximum_count)
							{
								find_photons_globals.found_photons[*found_count] = found_photon;
								(*found_count)++;
								std::make_heap(find_photons_globals.found_photons, find_photons_globals.found_photons + find_photons_globals.maximum_count, less_than);
							}
							else if (less_than(found_photon, find_photons_globals.found_photons[0]))
							{
								std::pop_heap(find_photons_globals.found_photons, find_photons_globals.found_photons + find_photons_globals.maximum_count, less_than);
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
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 544, find_lights_globals.light_bitvector), light_index, true);
					(*found_count)++;
				}
			}
		}
	}
}

/* Looks whether the photons below another one lie on their side of it, and counts them. */
void c_photon_map::validate_segment(long index, long *photon_count)
{
	long size = m_photon_map.size();
	long lower_child = 2 * index;
	long upper_child = 2 * index + 1;
	long axis = m_photon_map[index].axis;

	(*photon_count)++;

	if (lower_child < size && m_photon_map[lower_child].axis != _photon_axis_invalid)
	{
		match_assert(THIS_FILE, 783, m_photon_map[index].point.n[axis] >= m_photon_map[lower_child].point.n[axis]);
		validate_segment(lower_child, photon_count);
	}

	if (upper_child < size && m_photon_map[upper_child].axis != _photon_axis_invalid)
	{
		match_assert(THIS_FILE, 790, m_photon_map[index].point.n[axis] <= m_photon_map[upper_child].point.n[axis]);
		validate_segment(upper_child, photon_count);
	}
}

static short get_largest_axis(real_rectangle3d const *bounds)
{
	short axis = _photon_axis_z;
	real_vector3d distances;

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
			match_unreachable(THIS_FILE, 665);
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

		for (;;)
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

			std::swap(photons[i], photons[j]);
		}

		std::swap(photons[i], photons[right_index]);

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
		median_index += median_index;
		median_index = median_index + start_index - 1;
	}
	else
	{
		median_index = end_index - median_index + 1;
	}

	axis = get_largest_axis(bounds);
	median_split(photons, start_index, end_index, median_index, axis, photon_array);
	balanced_photons[index] = photons[median_index];
	(*photon_array)[balanced_photons[index]].axis = axis;
	split_bounds_by_position_and_axis(bounds, &(*photon_array)[photons[median_index]].point, axis, &lower_bounds, &upper_bounds);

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
	long unused = 0; // the original has a variable here that is not used
	long photon_count;
	long index;

	lightmap_progress_new(c_string_resource(0x136e).c_str());
	photon_count = m_photon_map.size() - 1;

	if (photon_count > 0)
	{
		std::vector<long, c_lightmap_allocator<long> > original_photons(photon_count + 1);
		std::vector<long, c_lightmap_allocator<long> > balanced_photons(photon_count + 1);
		real minimum_brightness = 100000.0f;
		real maximum_brightness = 0.0f;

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
		long source_index;
		long hole_index = 1;
		long first_index = 1;
		long photon_index;
		s_photon temp_photon = m_photon_map[first_index];

		for (photon_index = 1; photon_index <= photon_count; photon_index++)
		{
			source_index = balanced_photons[hole_index];
			balanced_photons[hole_index] = NONE;
			if (source_index != first_index)
			{
				m_photon_map[hole_index] = m_photon_map[source_index];
				hole_index = source_index;
			}
			else
			{
				m_photon_map[hole_index] = temp_photon;
				if (photon_index < photon_count)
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

	lightmap_progress_done();
}

/* The search starts with a small radius and grows until there are enough photons. Every search adds only what lies outside of the one before. */
long c_photon_map::collect_photons(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal)
{
	long found_count = 0;
	long remaining_search_count = maximum_search_count;
	real search_radius = radius / (1 << (remaining_search_count - 1));
	real minimum_radius = 0.0f;

	if (photon_map_globals.found_photons.size() < maximum_photon_count)
	{
		photon_map_globals.found_photons.resize(maximum_photon_count);
	}

	bool has_origin = lightmap_ray_origin_from_point(position, &find_photons_globals.ray_origin);

	if (has_origin)
	{
		while (remaining_search_count != 0)
		{
			bool restart = false;
			long local_found_count = 0;

			/* never; what it does is all that the code shows */
			if (false)
			{
				found_count = 0;
				minimum_radius = 0.0f;
			}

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
			else if (4 * found_count < maximum_photon_count && remaining_search_count > 1)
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
		error(_error_silent, c_string_resource(3870).c_str());
	}

	return found_count;
}

static real estimate_area(long photon_count, real_point3d const *point, real_vector3d const *normal, s_found_photon const *found_photons, long unused_side_count);

long c_photon_map::count_photons_near_point(real radius, real_point3d const *point, long *light_bitvector)
{
	long found_count = 0;
	real search_radius = radius;

	find_lights_globals.point = point;
	find_lights_globals.light_bitvector = light_bitvector;
	find_lights_globals.radius = search_radius;
	find_lights_globals.radius_squared = search_radius * search_radius;

	find_lights_non_recursive(1, &found_count);

	return found_count;
}

long c_photon_map::report_memory_usage(long depth) const
{
	long photons_size = m_photon_map.size() * sizeof(s_photon);
	long total_size = photons_size + sizeof(*this);

	lightmap_report_memory_usage("c_photon_map (TOTAL)", total_size, depth);

	return total_size;
}

void c_photon_map::radiance_estimate(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal, real_rgb_radiance *radiance, real power_per_photon)
{
	long found_count = collect_photons(radius, maximum_search_count, maximum_photon_count, cluster_index, position, normal);

	radiance->red = radiance->green = radiance->blue = 0.0f;
	match_assert(THIS_FILE, 1170, found_count>=0 && found_count<=photon_map_globals.found_photons.size());

	if (found_count > k_minimum_photons_per_radiance_estimate)
	{
		long photon_index;
		real area;
		real inverse_area;
		real minimum_area = MINIMUM_PHOTON_AREA;

		area = estimate_area(found_count, position, normal, &photon_map_globals.found_photons[0], k_photon_hull_point_count);
		area = MAX(area, minimum_area);
		inverse_area = 1.0f / area;

		for (photon_index = 0; photon_index < found_count; photon_index++)
		{
			real_rgb_radiance photon_color;
			s_photon *photon = photon_map_globals.found_photons[photon_index].photon;

			photon->power.get(&photon_color);
			radiance->red += photon_color.red;
			radiance->green += photon_color.green;
			radiance->blue += photon_color.blue;
		}

		radiance->red *= inverse_area;
		radiance->green *= inverse_area;
		radiance->blue *= inverse_area;
	}

	real scale = power_per_photon;

	radiance->red *= scale;
	radiance->green *= scale;
	radiance->blue *= scale;
}

/* Where the lines meet that go through the points in the directions. */
static void intersect_hull_edges(real_point2d const *point0, real_vector2d const *direction0, real_point2d const *point1, real_vector2d const *direction1, real_point2d *intersection)
{
	real numerator = (point0->y - point1->y) * direction1->i - (point0->x - point1->x) * direction1->j;
	real denominator = direction1->j * direction0->i - direction0->j * direction1->i;
	real t = numerator / denominator;

	set_real_point2d(intersection, direction0->i * t + point0->x, direction0->j * t + point0->y);
}

/* The area of the octagon around the photons on the plane of the point. */
static real estimate_area(long photon_count, real_point3d const *point, real_vector3d const *normal, s_found_photon const *found_photons, long unused_side_count)
{
	long const side_count = k_photon_hull_point_count;
	long const axis_count = k_photon_hull_axis_count;
	real const root_half = SQRT_HALF;
	real_vector2d k_side_vectors[k_photon_hull_axis_count] =
	{
		{ 1.0f, 0.0f },
		{ root_half, root_half },
		{ 0.0f, 1.0f },
		{ -root_half, root_half }
	};
	union
	{
		struct
		{
			real maximum[k_photon_hull_axis_count];
			real minimum[k_photon_hull_axis_count];
		};
		real extents[k_photon_hull_point_count];
	} side_extents;
	long axis;
	long photon_index;
	real_matrix3x3 normal_basis;
	real_point2d corners[k_photon_hull_point_count];
	real area = 0.0f;

	compute_basis_from_normal(normal, &normal_basis);

	for (axis = 0; axis < axis_count; axis++)
	{
		side_extents.maximum[axis] = -REAL_MAX;
		side_extents.minimum[axis] = REAL_MAX;
	}

	for (photon_index = 0; photon_index < photon_count; photon_index++)
	{
		s_photon const *photon = found_photons[photon_index].photon;
		real_vector3d basis_relative_point;
		real_vector3d point_to_photon;

		vector_from_points3d(point, &photon->point, &point_to_photon);
		matrix3x3_inverse_transform_vector(&normal_basis, &point_to_photon, &basis_relative_point);

		for (axis = 0; axis < axis_count; axis++)
		{
			real distance = dot_product2d(&k_side_vectors[axis], (real_vector2d const *)&basis_relative_point);

			side_extents.maximum[axis] = MAX(side_extents.maximum[axis], distance);
			side_extents.minimum[axis] = MIN(side_extents.minimum[axis], distance);
		}
	}

	for (axis = 0; axis < axis_count; axis++)
	{
		real minimum_extent = MINIMUM_PHOTON_EXTENT;
		real extent = side_extents.maximum[axis] - side_extents.minimum[axis];

		if (extent < minimum_extent)
		{
			real growth = (minimum_extent - extent) * 0.5f;

			side_extents.maximum[axis] += growth;
			side_extents.minimum[axis] -= growth;
		}
	}

	real_point2d last_origin;
	real_vector2d last_vector;

	scale_vector2d(&k_side_vectors[axis_count - 1], side_extents.extents[side_count - 1], (real_vector2d *)&last_origin);
	set_real_vector2d(&last_vector, -k_side_vectors[axis_count - 1].j, k_side_vectors[axis_count - 1].i);
	for (axis = 0; axis < side_count; axis++)
	{
		real_point2d origin;
		real_vector2d vector;

		scale_vector2d(&k_side_vectors[axis & (axis_count - 1)], side_extents.extents[axis], (real_vector2d *)&origin);
		set_real_vector2d(&vector, -k_side_vectors[axis & (axis_count - 1)].j, k_side_vectors[axis & (axis_count - 1)].i);
		intersect_hull_edges(&last_origin, &last_vector, &origin, &vector, &corners[axis]);
		last_origin = origin;
		last_vector = vector;
	}

	for (axis = 2; axis < side_count; axis++)
	{
		real_vector2d a;
		real_vector2d b;
		real triangle_area;

		vector_from_points2d(&corners[0], &corners[axis - 1], &a);
		vector_from_points2d(&corners[0], &corners[axis], &b);
		triangle_area = cross_product2d(&a, &b);
		area += MAX(triangle_area, 0.0f);
	}

	area *= 0.5f;

	return area;
}

/* The nearer a photon, the more it counts. */
void c_photon_map::nearby_radiance_estimate(real_point3d const *position, real_vector3d const *normal, real radius, real_rgb_radiance *radiance, real power_per_photon)
{
	long found_count = collect_photons(radius, 1, 100, NONE, position, normal);

	radiance->red = radiance->green = radiance->blue = 0.0f;

	for (long photon_index = 0; photon_index < found_count; photon_index++)
	{
		real_rgb_radiance photon_color;
		s_photon *photon = photon_map_globals.found_photons[photon_index].photon;

		photon->power.get(&photon_color);

		real distance = distance3d(&photon->point, position);
		real weight = 1.0f - distance / radius;

		weight = PIN(weight, 0.0f, 1.0f);
		radiance->red += weight * photon_color.red;
		radiance->green += weight * photon_color.green;
		radiance->blue += weight * photon_color.blue;
	}
}

void c_photon_map::find_lights_near_point(real radius, real_point3d const *point, long *light_bitvector)
{
	long found_count = count_photons_near_point(radius, point, light_bitvector);
}

/* The light of every photon as a vector in the direction from which it came. */
void c_photon_map::incident_radiosity_estimate(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal, real power_per_photon, std::vector<real_vector3d, c_lightmap_allocator<real_vector3d > > *incident_radiosities)
{
	long found_count = collect_photons(radius, maximum_search_count, maximum_photon_count, cluster_index, position, normal);

	if (found_count > 2)
	{
		for (long photon_index = 0; photon_index < found_count; photon_index++)
		{
			s_photon *photon = photon_map_globals.found_photons[photon_index].photon;
			real_vector3d direction;
			real_rgb_radiance photon_color;
			real_xyz_radiance yiq_photon_color;

			photon->power.get(&photon_color);
			rgb_radiance_to_xyz(&photon_color, &yiq_photon_color);
			photon->direction.get_vector(&direction);
			normalize3d(&direction);
			scale_vector3d(&direction, yiq_photon_color.y * power_per_photon * global_lightmap_control.photon_count, &direction);
			incident_radiosities->push_back(direction);
		}
	}
}

void c_compressed_euler_angles2d::build_table()
{
	vector_table = (real_vector3d *)match_malloc(THIS_FILE, 1366, (UNSIGNED_CHAR_MAX + 1) * (UNSIGNED_CHAR_MAX + 1) * sizeof(real_vector3d));
	if (vector_table)
	{
		lightmap_progress_new(c_string_resource(0x136f).c_str());

		for (short pitch = -127; pitch <= 127; pitch++)
		{
			byte pitch_index = pitch + 127;

			lightmap_progress_update(pitch, UNSIGNED_CHAR_MAX);

			for (short yaw = -127; yaw <= 127; yaw++)
			{
				byte yaw_index = yaw + 127;
				c_compressed_euler_angles2d temp;
				real_euler_angles2d angles;

				temp.m_yaw = (char)yaw;
				temp.m_pitch = (char)pitch;
				temp.get(&angles);
				vector3d_from_euler_angles2d(&vector_table[(yaw_index << 8) + pitch_index], &angles);
			}
		}

		progress_done();
	}
}
