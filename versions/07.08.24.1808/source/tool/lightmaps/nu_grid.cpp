/*
NU_GRID.CPP

A grid of cells of different sizes that finds the first triangle a ray of the lightmapper hits. Grids can lie in other grids.
*/

/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/allocation.h"
#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "cseries/track_memory.h"
#include "math/real_math.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmap_memory.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"
#include "tool/lightmaps/nu_grid.h"

#include <math.h>
#include <stdio.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\nu_grid.cpp"

/* a reference of a cell is a triangle of the grid's own mesh, or one of its elements */
#define NU_GRID_REFERENCE_TRIANGLE_FLAG 0x80000000
#define NU_GRID_REFERENCE_INDEX_MASK 0x7FFFFFFF

/* the bounds of cells and of what is in them grow by this on all sides */
static real const k_nu_grid_bounds_epsilon = 0.001f;

/* ---------- structures */

class c_nug_allocation : public c_allocation_base
{
public:
	virtual void *ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void DEALLOCATE(void *pointer, char const *file, long line);
};

/* A ray as the triangles need it. */
struct s_nu_grid_ray_test
{
	/* so that a triangle that lies in several cells computes its distance only once */
	long identifier;
	s_plucker_coordinates plucker_coordinates;
};

/* The triangles of a geometry that lie in a grid. */
class c_nu_grid_mesh
{
public:
	c_nu_grid_mesh(c_lightmap_geometry *geometry, long section_index, bool only_sky);

	bool test_ray(long triangle_index, s_nu_grid_ray_test const *ray_test, s_nu_grid_ray const *ray, s_nu_grid_hit *hit) const;
	void finish_hit(s_nu_grid_ray const *ray, s_nu_grid_hit *hit) const;
	void get_triangle_bounds(long triangle_index, real_rectangle3d *bounds) const;
	bool triangle_intersects_rectangle(long triangle_index, real_rectangle3d const *bounds) const;

	bool triangle_is_used(long triangle_index) const;

	long get_triangle_count() const
	{
		return m_triangle_count;
	}

	c_lightmap_geometry *m_geometry;
	long m_section_index;
	long m_first_triangle_index;
	long m_triangle_count;
};

/* ---------- prototypes */

static void triangle_get_barycentric_coordinates(real_point3d const *point, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, long projection, real projected_area, real_vector3d *weights);
static real triangle_get_ray_distance(s_nu_grid_ray_test const *ray_test, s_nu_grid_ray const *ray, c_lightmap_mesh_triangle const *triangle);
static bool triangle_intersects_rectangle3d(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_plane3d const *plane, real_rectangle3d const *bounds);
static bool clip_ray_to_rectangle3d(real_point3d const *position, real_vector3d const *direction, real_rectangle3d const *bounds, real *t0, real *t1);
static bool clip_ray_to_box(real_vector3d const *position, real_vector3d const *direction, real width, real depth, real height, real *t0, real *t1);
static bool clip_ray_to_plane(real denominator, real numerator, real *t0, real *t1);
static bool __cdecl rectangle_upper_bound_compare(void const *a, void const *b, void const *data);
static bool __cdecl nu_grid_reference_compare(void const *a, void const *b, void const *data);
static long nug_designator_build(long x, long y, long z, long grid_dim);
static long get_next_ray_identifier(void);

/* ---------- globals */

static c_nug_allocation g_nu_grid_allocation;

/* the bounds of all cells that were built */
static std::vector<real_rectangle3d, c_lightmap_allocator<real_rectangle3d > > g_nu_grid_cell_bounds;

static long g_ray_identifier = 0;

/* ---------- code */

void *c_nug_allocation::ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	void *pointer = NULL;

	{
		static profile_section profile_section_mem_user_interface_allocate = { "mem_user_interface_allocate", NONE, true };

		profile_enter(profile_section_mem_user_interface_allocate);
		pointer = match_malloc(THIS_FILE, 71, size);
		profile_exit(profile_section_mem_user_interface_allocate);
	}

	return pointer;
}

void c_nug_allocation::DEALLOCATE(void *pointer, char const *file, long line)
{
	static profile_section profile_section_mem_user_interface_deallocate = { "mem_user_interface_deallocate", NONE, true };

	profile_enter(profile_section_mem_user_interface_deallocate);
	debug_free(pointer, THIS_FILE, 83);
	profile_exit(profile_section_mem_user_interface_deallocate);
}

/* These two are not used; the table has its own. */
long nug_designator_hash(void const *key)
{
	long hash;
	long const *nug_designator = (long const *)key;

	hash = (*nug_designator & 0xFF) ^ ((*nug_designator >> 7) & 0xFF) ^ ((*nug_designator >> 13) & 0xFF);

	return hash;
}

bool nug_designator_compare(long const *a, long const *b)
{
	return *a > *b;
}

/* ---------- code: c_nug */

c_nug::c_nug(long dimension)
{
	m_dimension_bits = dimension;
	m_maximum_dimension = 1 << dimension;
	m_mesh = NULL;
	m_built = false;
	m_owner = NULL;
	m_active = false;
}

c_nug::~c_nug()
{
	long element_count = m_elements.size();

	for (long element_index = 0; element_index < element_count; element_index++)
	{
		if (m_elements[element_index])
		{
			match_delete(THIS_FILE, 152, m_elements[element_index]);
		}
	}
	m_elements.clear();
	if (m_mesh)
	{
		match_delete(THIS_FILE, 159, m_mesh);
	}
}

i_nug_owner *c_nug::get_owner()
{
	return m_owner;
}

void c_nug::set_active(bool active)
{
	m_active = active;
}

bool c_nug::is_active()
{
	return m_active;
}

/* NONE for a point outside the grid, or the nearest cell if clamp. */
long c_nug::get_nug_designator(real_point3d const *point, bool clamp) const
{
	long nug_designator = NONE;
	long results[3];

	if (clamp
		|| (point->x >= m_bounds.x0 && point->x <= m_bounds.x1
			&& point->y >= m_bounds.y0 && point->y <= m_bounds.y1
			&& point->z >= m_bounds.z0 && point->z <= m_bounds.z1))
	{
		for (long dim_index = 0; dim_index < 3; dim_index++)
		{
			long first_index = 0;
			long last_index = m_grid_dim[dim_index];

			while (first_index != last_index)
			{
				long middle_index = (first_index + last_index) >> 1;

				if (point->n[dim_index] > m_cutoffs[middle_index][dim_index])
				{
					first_index = middle_index + 1;
				}
				else
				{
					last_index = middle_index;
				}
			}
			first_index = PIN(first_index, 0, m_grid_dim[dim_index] - 1);

			/* the choice of the registers shows that the original has a switched off, empty block here */
			if (false)
			{
			}

			results[dim_index] = MIN(first_index, m_grid_dim[dim_index] - 1);
		}
		nug_designator = nug_designator_build(results[0], results[1], results[2], m_maximum_dimension);
	}

	return nug_designator;
}

bool c_nug::get_ray_origin(real_point3d const *point, s_nu_grid_ray_origin *ray_origin, bool clamp) const
{
	ray_origin->initializer = this;
	ray_origin->nug_designator = get_nug_designator(point, clamp);

	return true;
}

/* Goes from cell to cell along the ray; the first cell with a hit in it has the nearest. */
bool c_nug::test_ray_from_origin(s_nu_grid_ray_origin const *ray_origin, s_nu_grid_ray *ray, s_nu_grid_hit *hit)
{
	long nug_designator = ray_origin->nug_designator;
	bool result = false;
	real entry_distance = 0.0f;
	real_point3d start_origin = ray->position;
	real minimum_distance = ray->minimum_distance;
	real maximum_distance = ray->maximum_distance;
	real current_minimum_distance = ray->minimum_distance;
	s_nu_grid_ray_test internal_ray_info;
	real_point3d dest_point;

	point_from_line3d(&ray->position, &ray->direction, maximum_distance, &dest_point);
	plucker_coordinates_from_points(&ray->position, &dest_point, &internal_ray_info.plucker_coordinates);
	internal_ray_info.identifier = get_next_ray_identifier();
	match_assert(THIS_FILE, 258, ray_origin->initializer==this);

	if (nug_designator == NONE)
	{
		real hit_t = 0.0f;
		real garbage = ray->maximum_distance;

		if (clip_ray_to_rectangle3d(&ray->position, &ray->direction, &m_bounds, &hit_t, &garbage))
		{
			entry_distance = hit_t;
			point_from_line3d(&ray->position, &ray->direction, entry_distance, &start_origin);
			nug_designator = get_nug_designator(&start_origin, true);
		}
	}

	if (nug_designator != NONE)
	{
		long cell[3];
		real dir[3];
		long dim_index;
		real t_max[3];
		real oo_ray_direction[3];

		dir[0] = ray->direction.i < 0.0f ? -1.0f : 1.0f;
		dir[1] = ray->direction.j < 0.0f ? -1.0f : 1.0f;
		dir[2] = ray->direction.k < 0.0f ? -1.0f : 1.0f;
		oo_ray_direction[0] = fabs(ray->direction.i - 0.0f) < 0.000001f ? REAL_MAX : 1.0f / ray->direction.i;
		oo_ray_direction[1] = fabs(ray->direction.j - 0.0f) < 0.000001f ? REAL_MAX : 1.0f / ray->direction.j;
		oo_ray_direction[2] = fabs(ray->direction.k - 0.0f) < 0.000001f ? REAL_MAX : 1.0f / ray->direction.k;
		nug_designator_get_coordinates(nug_designator, &cell[0], &cell[1], &cell[2]);

		/* where the ray leaves the cell on each axis */
		for (dim_index = 0; dim_index < 3; dim_index++)
		{
			if (dir[dim_index] >= 0.0f)
			{
				real cell_end = m_cutoffs[cell[dim_index]][dim_index];

				if (fabs(ray->direction.n[dim_index] - 0.0f) < 0.000001f)
				{
					t_max[dim_index] = REAL_MAX;
				}
				else
				{
					t_max[dim_index] = (cell_end - start_origin.n[dim_index]) / ray->direction.n[dim_index] + entry_distance;
				}
				t_max[dim_index] = MAX(t_max[dim_index], entry_distance);
			}
			else
			{
				real cell_begin = cell[dim_index] == 0 ? m_bounds.m[dim_index][0] : m_cutoffs[cell[dim_index] - 1][dim_index];

				if (fabs(ray->direction.n[dim_index] - 0.0f) < 0.000001f)
				{
					t_max[dim_index] = REAL_MAX;
				}
				else
				{
					t_max[dim_index] = (cell_begin - start_origin.n[dim_index]) / ray->direction.n[dim_index] + entry_distance;
				}
				t_max[dim_index] = MAX(t_max[dim_index], entry_distance);
			}
		}

		while (true)
		{
			long current_key = nug_designator_build(cell[0], cell[1], cell[2], m_maximum_dimension);
			long closest_dim_index;

			if (t_max[0] > t_max[1])
			{
				if (t_max[1] > t_max[2])
				{
					closest_dim_index = 2;
				}
				else
				{
					closest_dim_index = 1;
				}
			}
			else if (t_max[0] > t_max[2])
			{
				closest_dim_index = 2;
			}
			else
			{
				closest_dim_index = 0;
			}

			long *data;
			bool occupied = m_cell_hash.find(&current_key, &data);

			if (!occupied)
			{
			}
			else
			{
				long *cell_index = data;
				long first_reference_index = m_cells[*cell_index].first_reference_index;
				long reference_count = m_cells[*cell_index].reference_count;
				long reference_index;
				bool found = false;
				s_nu_grid_hit best_cell_hit_info;

				best_cell_hit_info.distance = MIN(maximum_distance, t_max[closest_dim_index]);
				ray->minimum_distance = current_minimum_distance;
				ray->maximum_distance = best_cell_hit_info.distance;

				for (reference_index = 0; reference_index < reference_count; reference_index++)
				{
					long reference = m_references[reference_index + first_reference_index];
					long index = reference & NU_GRID_REFERENCE_INDEX_MASK;
					bool is_triangle = TEST_MASK(reference, NU_GRID_REFERENCE_TRIANGLE_FLAG);
					s_nu_grid_hit cell_hit_info;
					bool hit_reference = false;

					if (is_triangle)
					{
						if (m_mesh->test_ray(index, &internal_ray_info, ray, &cell_hit_info))
						{
							hit_reference = true;
							cell_hit_info.element = this;
						}
					}
					else if (!m_elements[index]->is_active() && m_elements[index]->test_ray(ray, &cell_hit_info))
					{
						hit_reference = true;
					}

					if (hit_reference && cell_hit_info.distance < best_cell_hit_info.distance)
					{
						best_cell_hit_info = cell_hit_info;
						found = true;
					}
				}

				if (found)
				{
					result = true;
					*hit = best_cell_hit_info;
					break;
				}
			}

			if (maximum_distance < t_max[closest_dim_index])
			{
				break;
			}

			if (dir[closest_dim_index] >= 0.0f)
			{
				cell[closest_dim_index]++;
				if (cell[closest_dim_index] >= m_grid_dim[closest_dim_index])
				{
					break;
				}
			}
			else
			{
				cell[closest_dim_index]--;
				if (cell[closest_dim_index] < 0)
				{
					break;
				}
			}

			match_assert(THIS_FILE, 449, closest_dim_index >= 0 && closest_dim_index < 3);
			match_assert(THIS_FILE, 450, cell[closest_dim_index] >= 0 && cell[closest_dim_index] < 256);

			real cell_end = m_cutoffs[cell[closest_dim_index]][closest_dim_index];
			real cell_begin = cell[closest_dim_index] == 0 ? m_bounds.m[closest_dim_index][0] : m_cutoffs[cell[closest_dim_index] - 1][closest_dim_index];
			real delta_t = (cell_end - cell_begin) * dir[closest_dim_index] * oo_ray_direction[closest_dim_index];

			match_assert(THIS_FILE, 457, delta_t>=0.0f);
			current_minimum_distance = t_max[closest_dim_index];
			t_max[closest_dim_index] += delta_t;
		}

		ray->minimum_distance = minimum_distance;
		ray->maximum_distance = maximum_distance;
	}

	if (result && hit->element == this)
	{
		m_mesh->finish_hit(ray, hit);
	}
	else if (hit->element == this)
	{
		hit->geometric_normal = *global_zero_vector3d;
		hit->normal = *global_zero_vector3d;
		hit->position = *global_origin3d;
	}

	return result;
}

bool c_nug::intersects_cell(real_rectangle3d const *bounds)
{
	bool intersects = false;

	match_assert(THIS_FILE, 486, m_built);
	if (rectangle_intersects_rectangle3d(bounds, &m_bounds))
	{
		long element_count = m_elements.size();

		for (long element_index = 0; element_index < element_count; element_index++)
		{
			c_nug_element *element = m_elements[element_index];

			if (element->intersects_cell(bounds))
			{
				intersects = true;
				break;
			}
		}
		if (m_mesh && !intersects)
		{
			long triangle_count = m_mesh->get_triangle_count();

			for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
			{
				if (m_mesh->triangle_intersects_rectangle(triangle_index, bounds))
				{
					intersects = true;
					break;
				}
			}
		}

		/* the original does not look at what it found: the bounds alone decide */
		intersects = true;
	}

	return intersects;
}

bool c_nug::test_ray(s_nu_grid_ray *ray, s_nu_grid_hit *hit)
{
	bool result = false;
	s_nu_grid_ray_origin ray_origin;

	if (get_ray_origin(&ray->position, &ray_origin, false))
	{
		result = test_ray_from_origin(&ray_origin, ray, hit);
	}

	return result;
}

void c_nug::get_bounds(real_rectangle3d *bounds)
{
	match_assert(THIS_FILE, 545, m_built);
	*bounds = m_bounds;
}

void c_nug::add_geometry(c_lightmap_geometry *geometry, long section_index, bool only_sky)
{
	match_assert(THIS_FILE, 557, !m_built);
	match_assert(THIS_FILE, 558, !m_mesh);
	m_mesh = match_new(THIS_FILE, 560, c_nu_grid_mesh)(geometry, section_index, only_sky);
}

void c_nug::add_element(c_nug_element *element)
{
	match_assert(THIS_FILE, 568, !m_built);
	m_elements.push_back(element);
}

bool c_nug::build(bool print_statistics)
{
	match_assert(THIS_FILE, 576, !m_built);

	std::vector<real_rectangle3d, c_lightmap_allocator<real_rectangle3d > > all_bounds;
	std::vector<long, c_lightmap_allocator<long > > all_designators;
	long duplicated_cell_count = 0;
	bool success = true;
	long occupied_cell_count = 0;
	long occupied_reference_count = 0;

	m_bounds = *global_null_rectangle3d;
	if (m_mesh)
	{
		long triangle_index;
		long triangle_count = m_mesh->get_triangle_count();

		for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			if (m_mesh->triangle_is_used(triangle_index))
			{
				real_rectangle3d bounds;

				m_mesh->get_triangle_bounds(triangle_index, &bounds);
				for (long dim_index = 0; dim_index < 3; dim_index++)
				{
					bounds.m[dim_index][0] -= k_nu_grid_bounds_epsilon;
					bounds.m[dim_index][1] += k_nu_grid_bounds_epsilon;
				}
				all_bounds.push_back(bounds);
				real_rectangle3d_enclose_rectangle(&m_bounds, &bounds);
				all_designators.push_back((triangle_index & NU_GRID_REFERENCE_INDEX_MASK) | NU_GRID_REFERENCE_TRIANGLE_FLAG);
			}
		}
	}

	long element_count = m_elements.size();

	for (long element_index = 0; element_index < element_count; element_index++)
	{
		real_rectangle3d bounds;

		m_elements[element_index]->get_bounds(&bounds);
		for (long dim_index = 0; dim_index < 3; dim_index++)
		{
			bounds.m[dim_index][0] -= k_nu_grid_bounds_epsilon;
			bounds.m[dim_index][1] += k_nu_grid_bounds_epsilon;
		}
		all_bounds.push_back(bounds);
		real_rectangle3d_enclose_rectangle(&m_bounds, &bounds);
		all_designators.push_back(element_index & NU_GRID_REFERENCE_INDEX_MASK);
	}

	if (all_bounds.empty())
	{
		success = false;
	}
	else
	{
		long bounds_count = all_bounds.size();

		/* the cells end where things end, so that about as many end in each */
		for (long dim_index = 0; dim_index < 3; dim_index++)
		{
			std::vector<long, c_lightmap_allocator<long > > valid_cutoffs;
			long plane_index;

			qsort_elements(&all_bounds[0], bounds_count, sizeof(real_rectangle3d), rectangle_upper_bound_compare, (void const *)dim_index);

			real minimum_cell_size = 0.01f;
			real last_cutoff = m_bounds.m[dim_index][0];

			for (long bound_index = 0; bound_index < bounds_count; bound_index++)
			{
				real cell_size = all_bounds[bound_index].m[dim_index][1] - last_cutoff;

				if (cell_size > minimum_cell_size || (valid_cutoffs.size() == 0 && bound_index == bounds_count - 1))
				{
					valid_cutoffs.push_back(bound_index);
					last_cutoff = all_bounds[bound_index].m[dim_index][1];
				}
			}
			valid_cutoffs[valid_cutoffs.size() - 1] = bounds_count - 1;

			long valid_cutoffs_count = valid_cutoffs.size();

			match_assert(THIS_FILE, 697, valid_cutoffs_count>0);
			m_grid_dim[dim_index] = MIN(m_maximum_dimension, valid_cutoffs_count);
			for (plane_index = 0; plane_index < m_grid_dim[dim_index]; plane_index++)
			{
				long divisor = m_grid_dim[dim_index] == 1 ? 1 : m_grid_dim[dim_index] - 1;
				long cutoff_index = plane_index * (valid_cutoffs_count - 1) / divisor;
				long bound_index = valid_cutoffs[cutoff_index];

				m_cutoffs[plane_index][dim_index] = all_bounds[bound_index].m[dim_index][1] + k_nu_grid_bounds_epsilon * 10.0f;
			}
		}

		/* first all cells with one x, then those of them with one y, then the cell itself */
		for (long x_index = 0; x_index < m_grid_dim[0]; x_index++)
		{
			std::vector<long, c_lightmap_allocator<long > > fat_designators;
			long reference_count = all_designators.size();
			long reference_index;
			real_rectangle3d fat_bounds;

			fat_designators.reserve(reference_count);
			if (get_cell_bounds(x_index, NONE, NONE, &fat_bounds))
			{
				long y_index;

				for (reference_index = 0; reference_index < reference_count; reference_index++)
				{
					long current_designator = all_designators[reference_index];
					long index = current_designator & NU_GRID_REFERENCE_INDEX_MASK;
					bool intersects = false;

					if (current_designator & NU_GRID_REFERENCE_TRIANGLE_FLAG)
					{
						intersects = m_mesh->triangle_intersects_rectangle(index, &fat_bounds);
					}
					else
					{
						intersects = m_elements[index]->intersects_cell(&fat_bounds);
					}

					if (intersects)
					{
						fat_designators.push_back(current_designator);
					}
				}

				for (y_index = 0; y_index < m_grid_dim[1]; y_index++)
				{
					std::vector<long, c_lightmap_allocator<long > > thin_designators;
					long fat_reference_count = fat_designators.size();
					long fat_reference_index;
					real_rectangle3d thin_bounds;

					thin_designators.reserve(fat_reference_count);
					if (get_cell_bounds(x_index, y_index, NONE, &thin_bounds))
					{
						long z_index;

						for (fat_reference_index = 0; fat_reference_index < fat_reference_count; fat_reference_index++)
						{
							long current_designator = fat_designators[fat_reference_index];
							long index = current_designator & NU_GRID_REFERENCE_INDEX_MASK;
							bool intersects = false;

							if (current_designator & NU_GRID_REFERENCE_TRIANGLE_FLAG)
							{
								intersects = m_mesh->triangle_intersects_rectangle(index, &thin_bounds);
							}
							else
							{
								intersects = m_elements[index]->intersects_cell(&thin_bounds);
							}

							if (intersects)
							{
								thin_designators.push_back(current_designator);
							}
						}

						if (!thin_designators.empty())
						{
							for (z_index = 0; z_index < m_grid_dim[2]; z_index++)
							{
								std::vector<long, c_lightmap_allocator<long > > cell_designators;
								long thin_reference_count = thin_designators.size();
								long thin_reference_index;
								real_rectangle3d cell_bounds;

								cell_designators.reserve(thin_reference_count);
								if (get_cell_bounds(x_index, y_index, z_index, &cell_bounds))
								{
									for (thin_reference_index = 0; thin_reference_index < thin_reference_count; thin_reference_index++)
									{
										long current_designator = thin_designators[thin_reference_index];
										long index = current_designator & NU_GRID_REFERENCE_INDEX_MASK;
										bool intersects = false;

										if (current_designator & NU_GRID_REFERENCE_TRIANGLE_FLAG)
										{
											intersects = m_mesh->triangle_intersects_rectangle(index, &cell_bounds);
										}
										else
										{
											intersects = m_elements[index]->intersects_cell(&cell_bounds);
										}

										if (intersects)
										{
											cell_designators.push_back(current_designator);
										}
									}

									if (!cell_designators.empty())
									{
										long new_cell_key = nug_designator_build(x_index, y_index, z_index, m_maximum_dimension);
										long new_cell_index = NONE;

										qsort_elements(&cell_designators[0], cell_designators.size(), sizeof(long), nu_grid_reference_compare, NULL);
										occupied_cell_count++;
										occupied_reference_count += cell_designators.size();
										new_cell_index = find_duplicate_cell(x_index, y_index, z_index, &cell_designators[0], cell_designators.size());
										if (new_cell_index == NONE)
										{
											long cell_reference_count = cell_designators.size();

											new_cell_index = m_cells.size();

											/* they do not check what they say: == binds before ?: */
											match_assert(THIS_FILE, 849, cell_bounds.x0==x_index==0 ? m_bounds.x0 : m_cutoffs[x_index-1][0]);
											match_assert(THIS_FILE, 850, cell_bounds.y0==y_index==0 ? m_bounds.y0 : m_cutoffs[y_index-1][1]);
											match_assert(THIS_FILE, 851, cell_bounds.z0==z_index==0 ? m_bounds.z0 : m_cutoffs[z_index-1][2]);
											g_nu_grid_cell_bounds.push_back(cell_bounds);

											long cell_reference_index;
											s_nug_cell new_cell;

											new_cell.first_reference_index = m_references.size();
											new_cell.reference_count = cell_reference_count;
											m_cells.push_back(new_cell);
											for (cell_reference_index = 0; cell_reference_index < cell_reference_count; cell_reference_index++)
											{
												m_references.push_back(cell_designators[cell_reference_index]);
											}
										}
										else
										{
											duplicated_cell_count++;
										}
										m_cell_hash.add(&new_cell_key, &new_cell_index);
									}
								}
							}
						}
					}
				}
			}
		}

		m_cell_hash.sort();
		if (print_statistics)
		{
			real mean_ratio = (real)occupied_reference_count / occupied_cell_count;

			wprintf(
				c_string_resource(3867).c_str(),
				m_mesh ? m_mesh->get_triangle_count() : 0,
				m_elements.size(),
				m_cells.size(),
				m_references.size(),
				duplicated_cell_count,
				mean_ratio);
		}
		m_built = true;
	}

	return success;
}

long c_nug::report_memory_usage(long depth) const
{
	long total_size = 0;
	long size = sizeof(*this);

	total_size += size;

	long hash_size = m_cell_hash.report_memory_usage(depth + 1);

	total_size += hash_size;

	/* an original bug: + where * is meant, three times */
	long cells_size = m_cells.size() + sizeof(s_nug_cell);

	total_size += cells_size;

	long elements_size = m_elements.size() + sizeof(c_nug_element *);

	total_size += elements_size;

	long references_size = m_references.size() + sizeof(long);

	total_size += references_size;

	lightmap_report_memory_usage("c_nug (TOTAL)", total_size, depth);
	lightmap_report_memory_usage("c_nug (hash)", hash_size, depth + 1);
	lightmap_report_memory_usage("c_nug (cells)", cells_size, depth + 1);
	lightmap_report_memory_usage("c_nug (elements)", elements_size, depth + 1);
	lightmap_report_memory_usage("c_nug (designators)", references_size, depth + 1);

	return total_size;
}

/* NONE for all cells of an axis. False if the cell has no size. */
bool c_nug::get_cell_bounds(long x, long y, long z, real_rectangle3d *bounds) const
{
	long indices[3] = { x, y, z };
	long dim_index;
	bool result = true;

	for (dim_index = 0; result && dim_index < 3; dim_index++)
	{
		long index = indices[dim_index];

		if (index == NONE)
		{
			bounds->m[dim_index][0] = m_bounds.m[dim_index][0];
			bounds->m[dim_index][1] = m_bounds.m[dim_index][1];
		}
		else
		{
			match_assert(THIS_FILE, 954, index>=0 && index<m_grid_dim[dim_index]);
			bounds->m[dim_index][0] = index == 0 ? m_bounds.m[dim_index][0] : m_cutoffs[index - 1][dim_index];
			bounds->m[dim_index][1] = m_cutoffs[index][dim_index];
		}
		result = bounds->m[dim_index][0] != bounds->m[dim_index][1];
		bounds->m[dim_index][0] -= k_nu_grid_bounds_epsilon;
		bounds->m[dim_index][1] += k_nu_grid_bounds_epsilon;
	}

	return result;
}

/* A cell near this one with the same things in it can be used again. */
long c_nug::find_duplicate_cell(long x, long y, long z, long const *references, long reference_count)
{
	long duplicate_cell_index = NONE;

	for (long other_x = x - 2; other_x <= x; other_x++)
	{
		for (long other_y = y - 2; other_y <= y; other_y++)
		{
			for (long other_z = z - 2; other_z <= z; other_z++)
			{
				if (other_x >= 0 && other_y >= 0 && other_z >= 0 && (other_x != x || other_y != y || other_z != z))
				{
					long searched_key = nug_designator_build(other_x, other_y, other_z, m_maximum_dimension);
					long *result;
					bool found = m_cell_hash.find_unsorted(&searched_key, &result);

					if (!found)
					{
					}
					else
					{
						long *cell_index = result;
						long first_reference_index = m_cells[*cell_index].first_reference_index;
						long other_reference_count = m_cells[*cell_index].reference_count;

						if (other_reference_count == reference_count && csmemcmp(&m_references[first_reference_index], references, reference_count * sizeof(long)) == 0)
						{
							duplicate_cell_index = *cell_index;
							break;
						}
					}
				}
			}
		}
	}

	return duplicate_cell_index;
}

/* ---------- code: designators */

static long nug_designator_build(long x, long y, long z, long grid_dim)
{
	match_assert(THIS_FILE, 1027, x>=0 && x<grid_dim);
	match_assert(THIS_FILE, 1028, y>=0 && y<grid_dim);
	match_assert(THIS_FILE, 1029, z>=0 && z<grid_dim);

	return (x << 16) | (y << 8) | z;
}

void nug_designator_get_coordinates(long nug_designator, long *x, long *y, long *z)
{
	*x = (nug_designator >> 16) & 0xFF;
	*y = (nug_designator >> 8) & 0xFF;
	*z = nug_designator & 0xFF;
}

/* ---------- code: comparisons */

static bool __cdecl rectangle_upper_bound_compare(void const *a, void const *b, void const *data)
{
	real_rectangle3d const *bounds_a = (real_rectangle3d const *)a;
	real_rectangle3d const *bounds_b = (real_rectangle3d const *)b;
	long dim_index = (long)data;

	return bounds_a->m[dim_index][1] > bounds_b->m[dim_index][1];
}

static bool __cdecl nu_grid_reference_compare(void const *a, void const *b, void const *data)
{
	long const *reference_a = (long const *)a;
	long const *reference_b = (long const *)b;

	return *reference_a < *reference_b;
}

/* ---------- code: c_nu_grid_mesh */

c_nu_grid_mesh::c_nu_grid_mesh(c_lightmap_geometry *geometry, long section_index, bool only_sky)
{
	long triangle_count = geometry->m_mesh_triangles.size();
	long triangle_index;

	m_geometry = geometry;
	m_section_index = section_index;
	if (only_sky)
	{
		m_first_triangle_index = NONE;
		m_triangle_count = 0;
		for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			c_lightmap_triangle const *triangle = &m_geometry->m_triangles[triangle_index];

			if (triangle->m_sky_region_index != NONE)
			{
				if (m_first_triangle_index == NONE)
				{
					m_first_triangle_index = triangle_index;
				}
				m_triangle_count++;
			}
		}
	}
	else if (section_index != NONE)
	{
		m_first_triangle_index = NONE;
		m_triangle_count = 0;
		for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			c_lightmap_triangle const *triangle = &m_geometry->m_triangles[triangle_index];

			if (triangle->m_section_index == section_index)
			{
				if (m_first_triangle_index == NONE)
				{
					m_first_triangle_index = triangle_index;
				}
				m_triangle_count++;
			}
		}
	}
	else
	{
		m_first_triangle_index = 0;
		m_triangle_count = triangle_count;
	}
}

bool c_nu_grid_mesh::triangle_intersects_rectangle(long triangle_index, real_rectangle3d const *bounds) const
{
	/* exact; the other half compares only the bounds */
	if (true)
	{
		c_lightmap_mesh_triangle const *triangle = &m_geometry->m_mesh_triangles[triangle_index + m_first_triangle_index];

		return triangle_intersects_rectangle3d(&m_geometry->m_vertices[triangle->m_vertex_indices[0]].m_position, &m_geometry->m_vertices[triangle->m_vertex_indices[1]].m_position, &m_geometry->m_vertices[triangle->m_vertex_indices[2]].m_position, &triangle->m_plane, bounds);
	}
	else
	{
		real_rectangle3d triangle_bounds;

		get_triangle_bounds(triangle_index, &triangle_bounds);

		return rectangle_intersects_rectangle3d(&triangle_bounds, bounds);
	}
}

inline void shade_point2d(real_point2d const *v0, real_point2d const *v1, real_point2d const *v2, real s, real t, real_point2d *result)
{
	result->x = shade_scalar(v0->x, v1->x, v2->x, s, t);
	result->y = shade_scalar(v0->y, v1->y, v2->y, s, t);
}

/* What a hit needs beside its triangle and distance. */
void c_nu_grid_mesh::finish_hit(s_nu_grid_ray const *ray, s_nu_grid_hit *hit) const
{
	if (!ray->any_hit || hit->type == _nu_grid_hit_type_alpha_tested || hit->type == _nu_grid_hit_type_transparent)
	{
		c_lightmap_mesh_triangle const *triangle = &m_geometry->m_mesh_triangles[hit->triangle_index];
		real_vector3d bary;

		point_from_line3d(&ray->position, &ray->direction, hit->distance, &hit->position);
		triangle_get_barycentric_coordinates(&hit->position, &m_geometry->m_vertices[triangle->m_vertex_indices[0]].m_position, &m_geometry->m_vertices[triangle->m_vertex_indices[1]].m_position, &m_geometry->m_vertices[triangle->m_vertex_indices[2]].m_position, triangle->m_projection, triangle->m_projected_area, &bary);
		hit->u = bary.j;
		hit->v = bary.k;
		hit->geometric_normal = triangle->m_plane.n;
		shade_vector3d(&m_geometry->m_vertices[triangle->m_vertex_indices[0]].m_normal, &m_geometry->m_vertices[triangle->m_vertex_indices[1]].m_normal, &m_geometry->m_vertices[triangle->m_vertex_indices[2]].m_normal, hit->u, hit->v, &hit->normal);
		normalize3d(&hit->normal);
		shade_point2d(&m_geometry->m_vertices[triangle->m_vertex_indices[0]].m_texcoord, &m_geometry->m_vertices[triangle->m_vertex_indices[1]].m_texcoord, &m_geometry->m_vertices[triangle->m_vertex_indices[2]].m_texcoord, hit->u, hit->v, &hit->texcoord);
	}
}

bool c_nu_grid_mesh::test_ray(long triangle_index, s_nu_grid_ray_test const *ray_test, s_nu_grid_ray const *ray, s_nu_grid_hit *hit) const
{
	c_lightmap_mesh_triangle const *triangle = &m_geometry->m_mesh_triangles[triangle_index + m_first_triangle_index];
	bool result = false;

	if (!triangle->is_valid())
	{
		return false;
	}

	/* the other side has a triangle of its own */
	if (triangle->is_two_sided() && dot_product3d(&triangle->m_plane.n, &ray->direction) > 0.0f)
	{
		return false;
	}

	real product0 = plucker_coordinates_product(&ray_test->plucker_coordinates, &triangle->m_side_plucker_coordinates[0]);
	bool side0 = TEST_FLAG(triangle->m_flags, c_lightmap_mesh_triangle::_first_side_reversed_bit) ? product0 >= 0.0f : product0 < 0.0f;
	real product1 = plucker_coordinates_product(&ray_test->plucker_coordinates, &triangle->m_side_plucker_coordinates[1]);
	bool side1 = TEST_FLAG(triangle->m_flags, c_lightmap_mesh_triangle::_first_side_reversed_bit + 1) ? product1 >= 0.0f : product1 < 0.0f;

	if (side0 != side1)
	{
	}
	else
	{
		real product2 = plucker_coordinates_product(&ray_test->plucker_coordinates, &triangle->m_side_plucker_coordinates[2]);
		bool side2 = TEST_FLAG(triangle->m_flags, c_lightmap_mesh_triangle::_first_side_reversed_bit + 2) ? product2 >= 0.0f : product2 < 0.0f;

		if (side0 != side2)
		{
		}
		else
		{
			real distance = triangle_get_ray_distance(ray_test, ray, triangle);

			if (ray->minimum_distance - 0.00001f <= distance && ray->maximum_distance + 0.00001f >= distance)
			{
				if (triangle->m_material_index == NONE)
				{
					hit->type = _nu_grid_hit_type_sky;

					if (ray->ignore_sky)
					{
					}
					else if (ray->sky_region_index != NONE)
					{
						c_lightmap_triangle const *geometry_triangle = &m_geometry->m_triangles[triangle_index + m_first_triangle_index];

						if (geometry_triangle->m_sky_region_index == ray->sky_region_index)
						{
							result = true;
						}
					}
					else
					{
						result = true;
					}
				}
				else if (ray->sky_region_index != NONE)
				{
				}
				else if (triangle->is_transparent())
				{
					hit->type = _nu_grid_hit_type_transparent;
					result = true;
				}
				else if (triangle->is_alpha_tested())
				{
					hit->type = _nu_grid_hit_type_alpha_tested;
					result = true;
				}
				else
				{
					hit->type = _nu_grid_hit_type_opaque;
					result = true;
				}

				if (result)
				{
					hit->distance = distance;
					hit->triangle_index = triangle_index + m_first_triangle_index;
				}
			}
		}
	}

	return result;
}

void c_nu_grid_mesh::get_triangle_bounds(long triangle_index, real_rectangle3d *bounds) const
{
	c_lightmap_mesh_triangle const *triangle = &m_geometry->m_mesh_triangles[triangle_index + m_first_triangle_index];

	*bounds = *global_null_rectangle3d;
	real_rectangle3d_enclose_point(bounds, &m_geometry->m_vertices[triangle->m_vertex_indices[0]].m_position);
	real_rectangle3d_enclose_point(bounds, &m_geometry->m_vertices[triangle->m_vertex_indices[1]].m_position);
	real_rectangle3d_enclose_point(bounds, &m_geometry->m_vertices[triangle->m_vertex_indices[2]].m_position);
}

bool c_nu_grid_mesh::triangle_is_used(long triangle_index) const
{
	c_lightmap_mesh_triangle const *triangle = &m_geometry->m_mesh_triangles[triangle_index + m_first_triangle_index];

	return !TEST_FLAG(triangle->m_flags, c_lightmap_mesh_triangle::_ignored_by_lightmapper_bit);
}

/* ---------- code: c_nug_instance */

bool c_nug_instance::intersects_cell(real_rectangle3d const *bounds)
{
	real_rectangle3d worldspace_bounds;

	get_bounds(&worldspace_bounds);

	return rectangle_intersects_rectangle3d(&worldspace_bounds, bounds);
}

bool c_nug_instance::test_ray(s_nu_grid_ray *ray, s_nu_grid_hit *hit)
{
	s_nu_grid_ray localspace_ray_info;
	s_nu_grid_hit localspace_hit_info;
	bool result;

	match_assert(THIS_FILE, 1453, this->m_nug!=(c_nug *)0xffffffff && this->m_nug!=NULL);
	localspace_ray_info = *ray;
	matrix4x3_inverse_transform_point(&m_transform, &ray->position, &localspace_ray_info.position);
	matrix4x3_inverse_transform_vector(&m_transform, &ray->direction, &localspace_ray_info.direction);
	result = m_nug->test_ray(&localspace_ray_info, &localspace_hit_info);
	if (result)
	{
		csmemcpy(hit, &localspace_hit_info, sizeof(s_nu_grid_hit));
		hit->element = this;
		if (!ray->any_hit || hit->type == _nu_grid_hit_type_transparent || hit->type == _nu_grid_hit_type_alpha_tested)
		{
			matrix4x3_transform_point(&m_transform, &localspace_hit_info.position, &hit->position);
			matrix4x3_transform_vector(&m_transform, &localspace_hit_info.normal, &hit->normal);
			matrix4x3_transform_vector(&m_transform, &localspace_hit_info.geometric_normal, &hit->geometric_normal);
			if (m_transform.scale != 1.0f)
			{
				normalize3d(&hit->normal);
				normalize3d(&hit->geometric_normal);
			}
		}
	}

	return result;
}

void c_nug_instance::get_bounds(real_rectangle3d *bounds)
{
	real_rectangle3d localspace_bounds;
	real_point3d corners[8];
	long vertex_count;

	m_nug->get_bounds(&localspace_bounds);
	vertex_count = rectangle3d_build_vertices(&localspace_bounds, 8, corners);
	*bounds = *global_null_rectangle3d;
	for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		matrix4x3_transform_point(&m_transform, &corners[vertex_index], &corners[vertex_index]);
		real_rectangle3d_enclose_point(bounds, &corners[vertex_index]);
	}
}

/* ---------- code: triangles and rectangles */

static void project_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_vector3d const *axis, real *min, real *max)
{
	real projection;

	*min = REAL_MAX;
	*max = REAL_MIN;
	projection = dot_product3d(axis, (real_vector3d const *)p0);
	*min = MIN(*min, projection);
	*max = MAX(*max, projection);
	projection = dot_product3d(axis, (real_vector3d const *)p1);
	*min = MIN(*min, projection);
	*max = MAX(*max, projection);
	projection = dot_product3d(axis, (real_vector3d const *)p2);
	*min = MIN(*min, projection);
	*max = MAX(*max, projection);
	match_assert(THIS_FILE, 1532, *min<=*max);
}

static void project_rectangle(real_rectangle3d const *bounds, real_vector3d const *axis, real *min, real *max)
{
	real_point3d corners[8];
	long vertex_count = rectangle3d_build_vertices(bounds, NUMBEROF(corners), corners);

	*min = REAL_MAX;
	*max = REAL_MIN;
	for (long vertex_index = 0; vertex_index < (long)NUMBEROF(corners); vertex_index++)
	{
		real projection = dot_product3d(axis, (real_vector3d const *)&corners[vertex_index]);

		*min = MIN(*min, projection);
		*max = MAX(*max, projection);
	}
	match_assert(THIS_FILE, 1558, *min<=*max);
}

/* They are apart if one of these axes separates them: the triangle's normal, those of the rectangle, and the products of their edges. */
static bool triangle_intersects_rectangle3d(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_plane3d const *plane, real_rectangle3d const *bounds)
{
	real_vector3d edges[3];
	bool intersects = false;
	real tri_min;
	real tri_max;
	real box_min;
	real box_max;

	vector_from_points3d(p0, p1, &edges[0]);
	vector_from_points3d(p0, p2, &edges[1]);
	vector_from_points3d(p1, p2, &edges[2]);

	tri_min = dot_product3d(&plane->n, (real_vector3d const *)p0);
	tri_max = tri_min;
	project_rectangle(bounds, &plane->n, &box_min, &box_max);
	if (tri_min - k_nu_grid_bounds_epsilon > box_max || box_min - k_nu_grid_bounds_epsilon > tri_max)
	{
		goto done;
	}

	for (long dim_index = 0; dim_index < 3; dim_index++)
	{
		real_vector3d v = *global_zero_vector3d;

		v.n[dim_index] = 1.0f;
		box_min = bounds->m[dim_index][0];
		box_max = bounds->m[dim_index][1];
		project_triangle(p0, p1, p2, &v, &tri_min, &tri_max);
		if (tri_min - k_nu_grid_bounds_epsilon > box_max || box_min - k_nu_grid_bounds_epsilon > tri_max)
		{
			goto done;
		}
	}

	for (long edge_index = 0; edge_index < 3; edge_index++)
	{
		for (long dim_index = 0; dim_index < 3; dim_index++)
		{
			real_vector3d box_edge = *global_zero_vector3d;
			real_vector3d edge;

			box_edge.n[dim_index] = 1.0f;
			cross_product3d(&box_edge, &edges[edge_index], &edge);
			normalize3d(&edge);
			project_triangle(p0, p1, p2, &edge, &tri_min, &tri_max);
			project_rectangle(bounds, &edge, &box_min, &box_max);
			if (tri_min - k_nu_grid_bounds_epsilon > box_max || box_min - k_nu_grid_bounds_epsilon > tri_max)
			{
				goto done;
			}
		}
	}

	intersects = true;

done:
	return intersects;
}

/* The weights of the three vertices at a point of the triangle, seen along the axis the projection leaves out. */
static void triangle_get_barycentric_coordinates(real_point3d const *point, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, long projection, real projected_area, real_vector3d *weights)
{
	switch (projection)
	{
	case 0:
		weights->i = ((p1->y - p2->y) * (point->z - p2->z) - (p1->z - p2->z) * (point->y - p2->y)) / projected_area;
		weights->j = ((p2->y - p0->y) * (point->z - p0->z) - (p2->z - p0->z) * (point->y - p0->y)) / projected_area;
		weights->k = ((p0->y - p1->y) * (point->z - p1->z) - (p0->z - p1->z) * (point->y - p1->y)) / projected_area;
		break;

	case 1:
		weights->i = ((p1->z - p2->z) * (point->x - p2->x) - (p1->x - p2->x) * (point->z - p2->z)) / projected_area;
		weights->j = ((p2->z - p0->z) * (point->x - p0->x) - (p2->x - p0->x) * (point->z - p0->z)) / projected_area;
		weights->k = ((p0->z - p1->z) * (point->x - p1->x) - (p0->x - p1->x) * (point->z - p1->z)) / projected_area;
		break;

	case 2:
		weights->i = ((p1->x - p2->x) * (point->y - p2->y) - (p1->y - p2->y) * (point->x - p2->x)) / projected_area;
		weights->j = ((p2->x - p0->x) * (point->y - p0->y) - (p2->y - p0->y) * (point->x - p0->x)) / projected_area;
		weights->k = ((p0->x - p1->x) * (point->y - p1->y) - (p0->y - p1->y) * (point->x - p1->x)) / projected_area;
		break;
	}
}

static bool clip_ray_to_rectangle3d(real_point3d const *position, real_vector3d const *direction, real_rectangle3d const *bounds, real *t0, real *t1)
{
	real_vector3d box_relative_origin;

	box_relative_origin.i = position->x - bounds->x0;
	box_relative_origin.j = position->y - bounds->y0;
	box_relative_origin.k = position->z - bounds->z0;

	bool result = clip_ray_to_box(&box_relative_origin, direction, bounds->x1 - bounds->x0, bounds->y1 - bounds->y0, bounds->z1 - bounds->z0, t0, t1);

	return result;
}

/* False if nothing of the ray was cut off, too. */
static bool clip_ray_to_box(real_vector3d const *position, real_vector3d const *direction, real width, real depth, real height, real *t0, real *t1)
{
	real old_t0 = *t0;
	real old_t1 = *t1;
	bool result = clip_ray_to_plane(direction->i, -position->i, t0, t1)
		&& clip_ray_to_plane(-direction->i, position->i - width, t0, t1)
		&& clip_ray_to_plane(direction->j, -position->j, t0, t1)
		&& clip_ray_to_plane(-direction->j, position->j - depth, t0, t1)
		&& clip_ray_to_plane(direction->k, -position->k, t0, t1)
		&& clip_ray_to_plane(-direction->k, position->k - height, t0, t1);

	return result && (*t0 != old_t0 || *t1 != old_t1);
}

/* Keeps the part of t0..t1 where denominator * t is at least numerator. */
static bool clip_ray_to_plane(real denominator, real numerator, real *t0, real *t1)
{
	if (denominator > 0.0f)
	{
		if (numerator > denominator * *t1)
		{
			return false;
		}
		if (numerator > denominator * *t0)
		{
			*t0 = numerator / denominator;
			return true;
		}
		else
		{
			return true;
		}
	}
	else if (denominator < 0.0f)
	{
		if (numerator > denominator * *t0)
		{
			return false;
		}
		if (numerator > denominator * *t1)
		{
			*t1 = numerator / denominator;
			return true;
		}
		else
		{
			return true;
		}
	}
	else
	{
		return numerator <= 0.0f;
	}
}

static long get_next_ray_identifier(void)
{
	if (++g_ray_identifier == LONG_MAX)
	{
		g_ray_identifier = 0;
	}

	return g_ray_identifier;
}

static real triangle_get_ray_distance(s_nu_grid_ray_test const *ray_test, s_nu_grid_ray const *ray, c_lightmap_mesh_triangle const *triangle)
{
	if (triangle->m_last_ray_identifier != ray_test->identifier)
	{
		real epsilon = 0.000001f;
		real direction_dot_normal = dot_product3d(&triangle->m_plane.n, &ray->direction);

		triangle->m_last_ray_identifier = ray_test->identifier;
		if (direction_dot_normal < epsilon && direction_dot_normal > -epsilon)
		{
			triangle->m_last_ray_distance = REAL_MAX;
		}
		else
		{
			real position_dot_normal = -dot_product3d(&triangle->m_plane.n, (real_vector3d const *)&ray->position);
			real plane_distance = -triangle->m_plane.d - position_dot_normal;

			if (plane_distance < epsilon && plane_distance > -epsilon && direction_dot_normal > 0.0f)
			{
				triangle->m_last_ray_distance = REAL_MAX;
			}
			else
			{
				triangle->m_last_ray_distance = plane_distance / -direction_dot_normal;
			}
		}
	}

	return triangle->m_last_ray_distance;
}

/* ---------- code: c_fast_hash_table */

template<typename T_key, typename T_value, long bucket_bits, typename T_functions>
bool c_fast_hash_table<T_key, T_value, bucket_bits, T_functions>::find(T_key const *key, T_value **value)
{
	long bucket_index = T_functions::hash(key);
	c_bucket *bucket = &m_buckets[bucket_index & (k_bucket_count - 1)];
	bool found = false;
	long first_index = 0;
	long last_index = bucket->size() - 1;

	while (first_index <= last_index)
	{
		long middle_index = (first_index + last_index) / 2;
		long difference = T_functions::difference(key, &(*bucket)[middle_index].key);

		if (difference < 0)
		{
			last_index = middle_index - 1;
		}
		else if (difference > 0)
		{
			first_index = middle_index + 1;
		}
		else
		{
			found = true;
			*value = &(*bucket)[middle_index].value;
			break;
		}
	}

	return found;
}

template<typename T_key, typename T_value, long bucket_bits, typename T_functions>
bool c_fast_hash_table<T_key, T_value, bucket_bits, T_functions>::find_unsorted(T_key const *key, T_value **value)
{
	long bucket_index = T_functions::hash(key);
	c_bucket *bucket = &m_buckets[bucket_index & (k_bucket_count - 1)];
	long entry_count = bucket->size();
	long entry_index;
	bool found = false;

	for (entry_index = 0; entry_index < entry_count; entry_index++)
	{
		s_pair *entry = &(*bucket)[entry_index];

		if (entry->key == *key)
		{
			found = true;
			*value = &entry->value;
			break;
		}
	}

	return found;
}

template<typename T_key, typename T_value, long bucket_bits, typename T_functions>
void c_fast_hash_table<T_key, T_value, bucket_bits, T_functions>::add(T_key const *key, T_value const *value)
{
	long bucket_index = T_functions::hash(key);
	c_bucket *bucket = &m_buckets[bucket_index & (k_bucket_count - 1)];
	s_pair pair;

	pair.key = *key;
	pair.value = *value;
	bucket->push_back(pair);
}

template<typename T_key, typename T_value, long bucket_bits, typename T_functions>
bool __cdecl c_fast_hash_table<T_key, T_value, bucket_bits, T_functions>::compare_pairs(void const *a, void const *b, void const *data)
{
	s_pair const *entry_a = (s_pair const *)a;
	s_pair const *entry_b = (s_pair const *)b;

	return T_functions::difference(&entry_a->key, &entry_b->key) > 0;
}

template<typename T_key, typename T_value, long bucket_bits, typename T_functions>
void c_fast_hash_table<T_key, T_value, bucket_bits, T_functions>::sort()
{
	for (long bucket_index = 0; bucket_index < k_bucket_count; bucket_index++)
	{
		c_bucket *bucket = &m_buckets[bucket_index];

		if (bucket->size() != 0)
		{
			qsort_elements(&(*bucket)[0], bucket->size(), sizeof(s_pair), compare_pairs, NULL);
		}
	}
}

template<typename T_key, typename T_value, long bucket_bits, typename T_functions>
long c_fast_hash_table<T_key, T_value, bucket_bits, T_functions>::report_memory_usage(long depth) const
{
	long total_size = 0;

	for (long bucket_index = 0; bucket_index < k_bucket_count; bucket_index++)
	{
		total_size += m_buckets[bucket_index].size() * sizeof(s_pair);
	}

	lightmap_report_memory_usage("c_fast_hash_table (TOTAL)", total_size, depth);

	return total_size;
}
