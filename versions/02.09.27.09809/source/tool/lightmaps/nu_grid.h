#ifndef __NU_GRID_H__
#define __NU_GRID_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tool/lightmaps/lightmap_memory.h"

/* ---------- constants */

enum e_nu_grid_hit_type
{
	_nu_grid_hit_type_opaque = 0,
	_nu_grid_hit_type_alpha_tested,
	_nu_grid_hit_type_transparent,
	_nu_grid_hit_type_sky
};

enum
{
	k_nu_grid_maximum_dimension = 256,
	k_nu_grid_cell_hash_bucket_count = 256
};

/* ---------- types */

class c_lightmap_intermediate_geometry;
class i_nug_owner;
class c_nug;
class c_nug_element;
class c_nu_grid_mesh;

struct s_nu_grid_ray
{
	real_point3d position;
	real_vector3d direction;
	real minimum_distance;
	real maximum_distance;

	/* the ray goes through the triangles of the sky */
	bool ignore_sky;

	/* the first hit is as good as the nearest */
	bool any_hit;

	/* NONE for a ray that can hit everything, else it hits only this region of the sky */
	long sky_region_index;
};

struct s_nu_grid_hit
{
	real distance;
	real_point3d position;
	real_vector3d geometric_normal;
	real_vector3d normal;
	real_point2d texcoord;
	c_nug_element *element;
	long triangle_index;
	real u;
	real v;
	long type;                                                 /* e_nu_grid_hit_type */
};

/* The cell where the rays from one point begin. */
struct s_nu_grid_ray_origin
{
	c_nug const *initializer;
	long nug_designator;
};

/* ---------- classes */

/* What can be in the grid: triangles, or another grid. */
class c_nug_element
{
public:
	virtual bool intersects_cell(real_rectangle3d const *bounds) = 0;
	virtual bool test_ray(s_nu_grid_ray *ray, s_nu_grid_hit *hit) = 0;
	virtual void get_bounds(real_rectangle3d *bounds) = 0;
	virtual i_nug_owner *get_owner() = 0;
	virtual void set_active(bool active) = 0;
	virtual bool is_active() = 0;
};

/* The references of one cell are a run in the list of the grid. */
struct s_nu_grid_cell
{
	long first_reference_index;
	long reference_count;
};

struct s_nu_grid_cell_hash_entry
{
	long nug_designator;
	long cell_index;
};

/* Finds the cell of a designator. Cells without anything in them are not here. */
class c_fast_hash_table
{
public:
	void add(long nug_designator, long cell_index);
	void sort();

	/* only after sort */
	bool find(long const *nug_designator, long **cell_index);

	/* while the grid is being built */
	bool find_unsorted(long nug_designator, long **cell_index);

private:
	static long get_bucket_index(long nug_designator)
	{
		return (nug_designator ^ ((nug_designator ^ (nug_designator >> 6)) >> 7)) & 0xFF;
	}

	std::vector<s_nu_grid_cell_hash_entry, c_lightmap_allocator<s_nu_grid_cell_hash_entry > > m_buckets[k_nu_grid_cell_hash_bucket_count];
};

class c_nug : public c_nug_element
{
public:
	c_nug(long dimension);

	virtual bool intersects_cell(real_rectangle3d const *bounds);
	virtual bool test_ray(s_nu_grid_ray *ray, s_nu_grid_hit *hit);
	virtual void get_bounds(real_rectangle3d *bounds);
	virtual i_nug_owner *get_owner();
	virtual void set_active(bool active);
	virtual bool is_active();
	virtual ~c_nug();

	/* NONE for the triangles of all sections */
	void add_geometry(c_lightmap_intermediate_geometry const *geometry, long section_index, bool only_sky);
	void add_element(c_nug_element *element);
	bool build(bool print_statistics);

	bool get_ray_origin(real_point3d const *point, s_nu_grid_ray_origin *ray_origin, bool clamp) const;
	bool test_ray_from_origin(s_nu_grid_ray_origin const *ray_origin, s_nu_grid_ray *ray, s_nu_grid_hit *hit);

private:
	bool get_cell_bounds(long x, long y, long z, real_rectangle3d *bounds) const;
	long get_nug_designator(real_point3d const *point, bool clamp) const;
	long find_duplicate_cell(long x, long y, long z, long const *references, long reference_count);
	bool reference_intersects_rectangle(long reference, real_rectangle3d const *bounds) const;

public:
	long m_dimension_bits;
	long m_maximum_dimension;
	bool m_active;
	i_nug_owner *m_owner;

private:
	c_nu_grid_mesh *m_mesh;
	std::vector<c_nug_element *, c_lightmap_allocator<c_nug_element * > > m_elements;
	std::vector<s_nu_grid_cell, c_lightmap_allocator<s_nu_grid_cell > > m_cells;
	std::vector<long, c_lightmap_allocator<long > > m_references;
	c_fast_hash_table m_cell_hash;
	bool m_built;
	long m_grid_dim[3];

	/* where the cells end; the first begins at the bounds */
	real m_cutoffs[k_nu_grid_maximum_dimension][3];
	real_rectangle3d m_bounds;
};


/* A grid that is in another one somewhere else, turned, or more than once. */
class c_nug_instance : public c_nug_element
{
public:
	c_nug_instance()
	{
		m_nug = NULL;
		m_owner = NULL;
		m_active = false;
	}

	virtual bool intersects_cell(real_rectangle3d const *bounds);
	virtual bool test_ray(s_nu_grid_ray *ray, s_nu_grid_hit *hit);
	virtual void get_bounds(real_rectangle3d *bounds);
	virtual i_nug_owner *get_owner();

	virtual void set_active(bool active)
	{
		m_active = active;
	}

	virtual bool is_active()
	{
		return m_active;
	}

	c_nug *m_nug;
	i_nug_owner *m_owner;
	real_matrix4x3 m_transform;
	bool m_active;
};

/* ---------- prototypes */

void nug_designator_get_coordinates(long nug_designator, long *x, long *y, long *z);

#endif // __NU_GRID_H__
