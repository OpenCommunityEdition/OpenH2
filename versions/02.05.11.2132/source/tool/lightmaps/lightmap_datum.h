#ifndef __LIGHTMAP_DATUM_H__
#define __LIGHTMAP_DATUM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"

#include <vector>

/* ---------- constants */

enum e_lightmap_datum_type
{
	_lightmap_datum_type_structure = 0,
	_lightmap_datum_type_scenery_object
};

/* ---------- types */

struct bitmap_group;
struct geometry_section;
class c_lightmap_intermediate_geometry;
class c_texture_atlas;

/* A section of the structure or of a scenery object, whose light is stored in the lightmap tag. */
class c_lightmap_datum
{
public:
	virtual bool get_bounds(real_rectangle3d *bounds) = 0;
	virtual long compute_rasterized_pixel_count() = 0;
	virtual void rasterize(long *progress, long total_pixel_count) = 0;
	virtual void write_to_tag() = 0;

	virtual ~c_lightmap_datum()
	{
	}

	virtual bool has_texture();

	virtual void convert_texture(bitmap_group *source_bitmap_group, bitmap_group *destination_bitmap_group, long format)
	{
		match_vassert("..\\..\\source\\tool\\lightmaps\\lightmap_datum.h", 57, false, "never call");
	}

	long m_type;
	long unknown_08;
	geometry_section const *m_section;
	long m_section_index;
	long m_scenery_object_index;
};

/* Lit with a texture. */
class c_per_pixel_lightmap_datum : public c_lightmap_datum
{
public:
	virtual bool get_bounds(real_rectangle3d *bounds);
	virtual long compute_rasterized_pixel_count();
	virtual void rasterize(long *progress, long total_pixel_count);
	virtual void write_to_tag();
	virtual ~c_per_pixel_lightmap_datum();
	virtual bool has_texture();
	virtual void convert_texture(bitmap_group *source_bitmap_group, bitmap_group *destination_bitmap_group, long format);

	c_texture_atlas *m_atlas;
};

struct s_per_vertex_lightmap_data
{
	real_rgb_color color;
	real_vector3d incident_direction;
	real incident_intensity;
	long vertex_index;
};

/* Lit at the vertices. */
class c_per_vertex_lightmap_datum : public c_lightmap_datum
{
public:
	virtual bool get_bounds(real_rectangle3d *bounds);
	virtual long compute_rasterized_pixel_count();
	virtual void rasterize(long *progress, long total_pixel_count);
	virtual void write_to_tag();
	virtual ~c_per_vertex_lightmap_datum();

	c_lightmap_intermediate_geometry *m_geometry;
	std::vector<s_per_vertex_lightmap_data> m_vertices;
};

/* ---------- prototypes */

void process_structure();
void process_scenery_object(long scenario_scenery_index);

#endif // __LIGHTMAP_DATUM_H__
