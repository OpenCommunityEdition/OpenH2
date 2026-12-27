/* ---------- headers */

#include "tool/lightmaps/photon_map.h"

#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "scenario/scenario.h"
#include "structures/structures.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "lightmaps\\photon_map.cpp"

/* The photons that count for a point lie in a flattened sphere, on surfaces that face the same way. */
#define PHOTON_SEARCH_FLATTENING 3.0f
#define PHOTON_NORMAL_MINIMUM_DOT_PRODUCT 0.2f

#define INCIDENT_PHOTON_FRACTION 0.7f

enum
{
	k_minimum_photons_per_radiance_estimate = 8,
	k_minimum_photons_per_incident_vector = 2,
	k_maximum_clusters_per_photon_search = 512,
	k_incident_angle_histogram_size = 256,
	k_simple_stack_initial_size = 1024,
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
	real_rectangle3d bounds;
	long photon_count;
} photon_map_globals;

struct
{
	s_found_photon *found_photons;
	long maximum_count;
	real_point3d const *point;
	real_vector3d const *normal;
	real radius;
	real radius_squared;
	long minimum_bounce_count;
} find_photons_globals;

/* ---------- private code */

static real get_distance_to_photon_plane(real_point3d const *point, s_photon const *photon)
{
	match_assert(THIS_FILE, 64, photon->axis != _photon_axis_invalid);
	return point->n[photon->axis] - photon->point.n[photon->axis];
}

/* ---------- public code */

void c_photon_map::add_photon(real_point3d const *position, real_euler_angles2d const *direction, real_euler_angles2d const *normal, real_rgb_color const *power, byte bounce_count)
{
	s_photon photon;

	photon.point = *position;
	photon.direction.set(direction);
	photon.normal.set(normal);
	photon.power.set(power);
	photon.bounce_count = bounce_count;
	photon.axis = _photon_axis_invalid;

	if (m_photon_map.size() + 1 >= m_photon_map.max_size())
	{
		error(_error_immediate, "maximum photon map size was blown; cast fewer photons");
	}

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
		match_assert(THIS_FILE, 293, !empty());
		return m_elements[m_count - 1];
	}

	void pop()
	{
		match_assert(THIS_FILE, 299, !empty());
		m_count--;
	}

private:
	long m_count;
	long m_size;
	std::vector<T> m_elements;
};

void c_photon_map::find_photons_non_recursive(long photon_index, long *found_count)
{
	static c_simple_stack<long> stack;

	stack.clear();
	stack.push(photon_index);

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

			if (find_photons_globals.minimum_bounce_count <= photon->bounce_count && find_photons_globals.radius_squared > squared_distance)
			{
				real_vector3d point_to_photon;
				real distance_to_surface;

				vector_from_points3d(find_photons_globals.point, &photon->point, &point_to_photon);
				distance_to_surface = dot_product3d(&point_to_photon, find_photons_globals.normal);

				if (find_photons_globals.radius_squared > distance_to_surface * distance_to_surface * PHOTON_SEARCH_FLATTENING + squared_distance)
				{
					real_vector3d photon_normal;

					photon->normal.get_vector(&photon_normal);
					if (dot_product3d(&photon_normal, find_photons_globals.normal) > PHOTON_NORMAL_MINIMUM_DOT_PRODUCT)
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

		if (photon_index == 1 && *found_count > 1 && *found_count != find_photons_globals.maximum_count)
		{
			std::make_heap(find_photons_globals.found_photons, find_photons_globals.found_photons + *found_count, c_compare_photons_by_distance(find_photons_globals.point));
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
			match_unreachable(THIS_FILE, 564);
			break;
	}
}

/* Orders the photons so that those before the median lie below it on the axis, and those after it above. */
static void median_split(s_photon **photons, long start_index, long end_index, long median_index, long axis)
{
	long left_index = start_index;
	long right_index = end_index;

	while (right_index > left_index)
	{
		real position = photons[right_index]->point.n[axis];
		long i = left_index - 1;
		long j = right_index;
		s_photon *photon;

		while (true)
		{
			while (photons[++i]->point.n[axis] < position)
			{
			}
			while (photons[--j]->point.n[axis] > position && j > left_index)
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

static void balance_segment(s_photon **balanced_photons, s_photon **photons, long index, long start_index, long end_index, real_rectangle3d *bounds)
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
	median_split(photons, start_index, end_index, median_index, axis);
	balanced_photons[index] = photons[median_index];
	balanced_photons[index]->axis = (byte)axis;
	split_bounds_by_position_and_axis(bounds, &photons[median_index]->point, axis, &lower_bounds, &upper_bounds);

	if (start_index < median_index)
	{
		if (start_index < median_index - 1)
		{
			balance_segment(balanced_photons, photons, 2 * index, start_index, median_index - 1, &lower_bounds);
		}
		else
		{
			balanced_photons[2 * index] = photons[start_index];
			balanced_photons[2 * index]->axis = _photon_axis_invalid;
		}
	}

	if (median_index < end_index)
	{
		if (median_index + 1 < end_index)
		{
			balance_segment(balanced_photons, photons, 2 * index + 1, median_index + 1, end_index, &upper_bounds);
		}
		else
		{
			balanced_photons[2 * index + 1] = photons[end_index];
			balanced_photons[2 * index + 1]->axis = _photon_axis_invalid;
		}
	}
}

inline void enclose_photons(real_rectangle3d *bounds, s_photon **photons, long photon_count)
{
	long index = 0;

	while (index < photon_count)
	{
		real_rectangle3d_enclose_point(bounds, &photons[index]->point);
		index++;
	}
}

void c_photon_map::balance()
{
	long photon_count = m_photon_map.size() - 1;

	if (photon_count > 1)
	{
		std::vector<s_photon *> original_photons(photon_count + 1);
		std::vector<s_photon *> balanced_photons(photon_count + 1);
		real minimum_brightness = 100000.0f;
		real maximum_brightness = 0.0f;
		long index;

		for (index = 0; index <= photon_count; index++)
		{
			original_photons[index] = &m_photon_map[index];
			if (index != 0)
			{
				real_rgb_color temp;
				real brightness;

				original_photons[index]->power.get(&temp);
				brightness = real_rgb_color_brightness(&temp);
				minimum_brightness = MIN(minimum_brightness, brightness);
				maximum_brightness = MAX(maximum_brightness, brightness);
			}
		}

		m_bounds = *global_null_rectangle3d;
		enclose_photons(&m_bounds, &original_photons[1], photon_count);

		balance_segment(&balanced_photons[0], &original_photons[0], 1, 1, photon_count, &m_bounds);

		/* move the photons to the places of the balanced tree, one cycle after the other */
		{
			long hole_index = 1;
			long first_index = 1;
			s_photon temp_photon = m_photon_map[1];

			for (index = 1; index <= photon_count; index++)
			{
				long source_index = balanced_photons[hole_index] - &m_photon_map[0];

				balanced_photons[hole_index] = NULL;
				if (source_index != first_index)
				{
					m_photon_map[hole_index] = m_photon_map[source_index];
					hole_index = source_index;
				}
				else
				{
					m_photon_map[hole_index] = temp_photon;
					if (index < photon_count)
					{
						while (first_index <= photon_count && balanced_photons[first_index] == NULL)
						{
							first_index++;
						}

						temp_photon = m_photon_map[first_index];
						hole_index = first_index;
					}
				}
			}
		}
	}
}

void c_photon_map_group::add_photon(real_point3d const *position, real_euler_angles2d const *direction, real_euler_angles2d const *normal, real_rgb_color const *power, byte bounce_count, long cluster_index)
{
	if (m_maximum_photon_count <= m_photon_count + 1)
	{
		error(_error_immediate, "tried to cast more than 900MB of photons... you sick bastard\ntry lowering the number of photons");
	}
	m_photon_count++;

	if (cluster_index == NONE)
	{
		m_extra_photon_map.add_photon(position, direction, normal, power, bounce_count);
	}
	else
	{
		if (m_photon_maps.size() <= cluster_index)
		{
			m_photon_maps.resize(cluster_index + 1);
		}
		if (m_photon_maps[cluster_index] == NULL)
		{
			m_photon_maps[cluster_index] = new c_photon_map(k_photon_map_initial_photon_count);
		}
		m_photon_maps[cluster_index]->add_photon(position, direction, normal, power, bounce_count);
	}
}

void c_photon_map_group::balance()
{
	long photon_map_count = m_photon_maps.size();

	progress_new("building photon maps");

	m_extra_photon_map.balance();
	match_report_silent(THIS_FILE, 866)(global_lightmap_control.error_report, "photon map generation", "extra photon map: %d photons\n", m_extra_photon_map.get_photon_count());

	for (long cluster_index = 0; cluster_index < photon_map_count; cluster_index++)
	{
		progress_update(cluster_index, photon_map_count);
		if (m_photon_maps[cluster_index])
		{
			m_photon_maps[cluster_index]->balance();
			match_report_silent(THIS_FILE, 874)(global_lightmap_control.error_report, "photon map generation", "cluster %d photon map: %d photons\n", cluster_index, m_photon_maps[cluster_index]->get_photon_count());
		}
	}

	progress_done();
}

/* The search starts with a small radius and doubles it until there are enough photons. */
long c_photon_map_group::collect_photons(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal)
{
	long found_count = 0;
	real search_radius = radius / (1 << (maximum_search_count - 1));
	long remaining_search_count = maximum_search_count;
	long center_cluster_index = cluster_index;

	if (m_found_photons.size() < maximum_photon_count)
	{
		m_found_photons.resize(maximum_photon_count);
	}

	if (center_cluster_index == NONE)
	{
		center_cluster_index = robust_cluster_index_at_point(position);
		if (center_cluster_index == NONE)
		{
			return found_count;
		}
	}

	while (remaining_search_count-- != 0)
	{
		short cluster_indices[k_maximum_clusters_per_photon_search];
		long cluster_count;
		long index;

		found_count = 0;
		cluster_count = structure_clusters_in_sphere(center_cluster_index, position, search_radius, k_maximum_clusters_per_photon_search, cluster_indices);

		find_photons_globals.found_photons = &m_found_photons[0];
		find_photons_globals.maximum_count = maximum_photon_count;
		find_photons_globals.point = position;
		find_photons_globals.normal = normal;
		find_photons_globals.radius = search_radius;
		find_photons_globals.radius_squared = search_radius * search_radius;
		find_photons_globals.minimum_bounce_count = 0;

		m_extra_photon_map.find_photons_non_recursive(1, &found_count);
		if (center_cluster_index == NONE)
		{
			long photon_map_count = m_photon_maps.size();

			for (index = 0; index < photon_map_count; index++)
			{
				if (m_photon_maps.size() > index && m_photon_maps[index])
				{
					m_photon_maps[index]->find_photons_non_recursive(1, &found_count);
				}
			}
		}
		else
		{
			for (index = 0; index < cluster_count; index++)
			{
				long photon_map_index = cluster_indices[index];

				if (m_photon_maps.size() > photon_map_index && m_photon_maps[photon_map_index])
				{
					m_photon_maps[photon_map_index]->find_photons_non_recursive(1, &found_count);
				}
			}
		}

		if (found_count == maximum_photon_count)
		{
			return found_count;
		}
		search_radius *= 2.0f;
	}

	return found_count;
}

/* The area of the circle around the point that holds all photons. */
static real estimate_area(long photon_count, real_point3d const *point, s_found_photon const *found_photons, long minimum_photon_count)
{
	real maximum_distance_squared = 0.0f;

	for (long photon_index = 0; photon_index < photon_count; photon_index++)
	{
		real_point3d const *position = &found_photons[photon_index].photon->point;

		maximum_distance_squared = MAX(maximum_distance_squared, distance_squared3d(position, point));
	}

	return maximum_distance_squared * _pi;
}

void c_photon_map_group::radiance_estimate(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal, real_rgb_color *radiance)
{
	long found_count = collect_photons(radius, maximum_search_count, maximum_photon_count, cluster_index, position, normal);
	real power_per_photon;

	*radiance = *global_real_rgb_black;
	match_assert(THIS_FILE, 986, found_count>=0 && found_count<=m_found_photons.size());

	if (found_count > k_minimum_photons_per_radiance_estimate)
	{
		real area;
		real inverse_area;

		if (found_count == maximum_photon_count)
		{
			area = estimate_area(found_count, position, &m_found_photons[0], k_minimum_photons_per_radiance_estimate);
		}
		else
		{
			area = radius * radius * _pi;
		}
		inverse_area = 1.0f / area;

		for (long photon_index = 0; photon_index < found_count; photon_index++)
		{
			real_rgb_color power;

			m_found_photons[photon_index].photon->power.get(&power);
			radiance->red += power.red;
			radiance->green += power.green;
			radiance->blue += power.blue;
		}

		radiance->red *= inverse_area;
		radiance->green *= inverse_area;
		radiance->blue *= inverse_area;
	}

	power_per_photon = global_lightmap_control.power_per_photon;
	radiance->red *= power_per_photon;
	radiance->green *= power_per_photon;
	radiance->blue *= power_per_photon;
}

/* The mean direction that light comes from, and how much of it comes from about there: 1 if 70% of the photons come from the same direction, 0 if they come from all sides. */
void c_photon_map_group::incident_radiosity_vector(real radius, long maximum_search_count, long maximum_photon_count, long cluster_index, real_point3d const *position, real_vector3d const *normal, real_vector3d *incident_vector, real *intensity)
{
	long found_count = collect_photons(radius, maximum_search_count, maximum_photon_count, cluster_index, position, normal);

	*incident_vector = *global_zero_vector3d;
	*intensity = 0.0f;

	if (found_count > k_minimum_photons_per_incident_vector)
	{
		long histogram[k_incident_angle_histogram_size];
		long histogram_threshold = (long)(found_count * INCIDENT_PHOTON_FRACTION);
		long histogram_total = 0;
		long photon_index;
		long histogram_index;
		real focus;

		csmemset(histogram, 0, sizeof(histogram));

		for (photon_index = 0; photon_index < found_count; photon_index++)
		{
			real_vector3d direction;

			m_found_photons[photon_index].photon->direction.get_vector(&direction);
			add_vectors3d(incident_vector, &direction, incident_vector);
		}
		normalize3d(incident_vector);

		for (photon_index = 0; photon_index < found_count; photon_index++)
		{
			real_vector3d direction;
			real cosine;
			real angle;

			m_found_photons[photon_index].photon->direction.get_vector(&direction);
			cosine = dot_product3d(incident_vector, &direction);
			cosine = PIN(cosine, -1.0f, 1.0f);
			angle = arccosine(cosine);
			angle = PIN(angle, 0.0f, 0.5f * _pi);

			angle /= 0.5f * _pi;

			histogram_index = real_to_long_chop(angle * k_incident_angle_histogram_size);
			histogram[PIN(histogram_index, 0, k_incident_angle_histogram_size - 1)]++;
		}

		for (histogram_index = 0; histogram_index < k_incident_angle_histogram_size; histogram_index++)
		{
			histogram_total += histogram[histogram_index];
			if (histogram_total > histogram_threshold)
			{
				break;
			}
		}

		focus = (k_incident_angle_histogram_size - histogram_index) * (1.0f / k_incident_angle_histogram_size);
		*intensity = PIN(focus, 0.0f, 1.0f);
	}
}

void c_compressed_euler_angles2d::build_table()
{
	vector_table = (real_vector3d *)match_malloc(THIS_FILE, 1119, (UNSIGNED_CHAR_MAX + 1) * (UNSIGNED_CHAR_MAX + 1) * sizeof(real_vector3d));
	if (vector_table)
	{
		progress_new("building table");

		for (short pitch = -127; pitch <= 127; pitch++)
		{
			byte pitch_index = pitch + 127;

			progress_update(pitch, UNSIGNED_CHAR_MAX);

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
