#ifndef __LIGHTMAP_PROXY_H__
#define __LIGHTMAP_PROXY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "objects/objects.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmap_memory.h"
#include "tool/lightmaps/nu_grid.h"
#include "tool/lightmaps/parametrized_geometry.h"
#include "tool/lightmaps/photon_map.h"
#include "tool/lightmaps/texture_atlas.h"

/* ---------- constants */

#define LIGHTMAP_PROXY_FILE "e:\\h2v\\main\\source\\h2tool\\lightmaps\\lightmap_proxy.h"

/* ---------- types */

class c_parameterized_geometry;
class c_photon_map;
struct geometry_section;
struct geometry_section_info;
struct lightmap_geometry_section;
struct lightmap_bucket_reference;
struct lightmap_geometry_render_info;
struct lightmap_scenery_object_info;
class c_cluster_proxy;
class c_structure_proxy;

/* ---------- classes */

/* The light that comes to a vertex: the sum of the directions, and what is needed to make a mean of it. */
class c_incident_radiosity_summer
{
public:
	c_incident_radiosity_summer()
	{
		clear();
	}

	void clear()
	{
		luminance = 0.0f;
		direction = *global_zero_vector3d;
		weight = 0.0f;
	}

	void add(real_vector3d const *incident_direction, real scale);

	void add(c_incident_radiosity_summer const *other)
	{
		add_vectors3d(&direction, &other->direction, &direction);
		luminance += other->luminance;
		weight += other->weight;
	}

	bool is_valid() const
	{
		return weight > _real_epsilon;
	}

	void get_mean(real_vector3d *mean) const
	{
		real scale = 1.0f / weight;

		scale_vector3d(&direction, (real)(luminance * scale * scale), mean);
	}

	real_vector3d direction;
	real luminance;
	real weight;
};

/* The color of a vertex as a sum. A weight of -1 belongs to a vertex that is inside of something. */
class c_lightmap_color_summer
{
public:
	c_lightmap_color_summer()
	{
		clear();
	}

	void clear()
	{
		radiance.red = 0.0f;
		radiance.green = 0.0f;
		radiance.blue = 0.0f;
		weight = 0.0f;
	}

	bool is_valid() const
	{
		return weight > _real_epsilon;
	}

	bool is_invalid() const
	{
		return weight <= -1.0f;
	}

	void get_mean(real_rgb_radiance *mean) const
	{
		real scale = 1.0f / weight;

		mean->red = radiance.red * scale;
		mean->green = radiance.green * scale;
		mean->blue = radiance.blue * scale;
	}

	void add(real_rgb_radiance const *color, real color_weight)
	{
		if (!is_invalid())
		{
			radiance.red += color->red;
			radiance.green += color->green;
			radiance.blue += color->blue;
			weight += color_weight;
		}
	}

	void add(c_lightmap_color_summer const *other);
	void get_output_color(real_rgb_color *color) const;

	real_rgb_radiance radiance;
	real weight;
};

typedef c_lightmap_block_array<c_incident_radiosity_summer> c_vertex_incident_lights;
typedef c_lightmap_block_array<c_lightmap_color_summer> c_vertex_radiances;

/* Something that gets a lightmap. */
class i_nug_owner
{
public:
	virtual bool unknown0(long unused0, long unused1) = 0;

	virtual bool get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance) = 0;
	virtual bool get_geometry(s_nu_grid_hit const *hit, c_lightmap_geometry **geometry) = 0;
	virtual bool is_unrasterized(s_nu_grid_hit const *hit) = 0;
	virtual bool is_unlit(s_nu_grid_hit const *hit) = 0;
	virtual c_photon_map *get_photon_map(long photon_map_index) = 0;

	/* for the vertices of a triangle, or fewer: the other indices are NONE */
	virtual void add_light_sample(real_vector3d const *incident_direction, real luminance, long const *vertex_indices, real const *weights) = 0;
};

class c_section_part_proxy
{
public:
	c_section_part_proxy()
	{
		m_chart = NULL;
	}

	~c_section_part_proxy()
	{
		if (m_chart)
		{
			match_delete(LIGHTMAP_PROXY_FILE, 250, m_chart);
		}
	}

	c_texture_chart *m_chart;
};

/* A vertex of a lightmap, as the tag has it. */
struct s_textured_lightmap_vertex_info
{
	long intermediate_vertex_index;
	real_point2d texcoord;
	real_vector3d incident_direction;
};

typedef std::vector<s_textured_lightmap_vertex_info, c_lightmap_allocator<s_textured_lightmap_vertex_info > > c_lightmap_section_vertices;

/* The colors of the vertices, or the pixels, of a part of a geometry. */
class c_section_proxy
{
public:
	~c_section_proxy()
	{
		for (unsigned int chart_index = 0; chart_index < m_chart_references.size(); chart_index++)
		{
			if (m_chart_references[chart_index])
			{
				match_delete(LIGHTMAP_PROXY_FILE, 279, m_chart_references[chart_index]);
			}
		}
	}

	void build_vertices(real_matrix4x3 const *transform, long vertex_count, c_vertex_incident_lights *incident_lights, std::vector<c_texture_chart *, c_lightmap_allocator<c_texture_chart * > > *charts, c_lightmap_section_vertices *vertices, c_lightmap_section_vertices *new_vertices, std::vector<word, c_lightmap_allocator<word > > *triangle_list, std::vector<long, c_lightmap_allocator<long > > *new_vertex_source_indices);
	void write_to_tag(real_matrix4x3 const *transform, c_vertex_incident_lights *incident_lights, long vertex_count, geometry_section const *source_section, geometry_section_info const *source_info, lightmap_geometry_section *section, lightmap_geometry_render_info *render_info, bool per_vertex);

	/* prints how much memory it takes, and returns it */
	long report_memory_usage(long depth);

	/* for every part of the section, NULL if it has no lightmap */
	std::vector<c_section_part_proxy *, c_lightmap_allocator<c_section_part_proxy * > > m_chart_references;
	c_texture_atlas *m_atlas;
};

/* A cluster of the structure. */
class c_cluster_proxy : public i_nug_owner
{
public:
	c_cluster_proxy(c_structure_proxy *structure_proxy)
	{
		m_lightmap = match_new(LIGHTMAP_PROXY_FILE, 313, c_section_proxy);
		m_grid = NULL;
		m_structure_proxy = structure_proxy;
	}

	~c_cluster_proxy();

	virtual bool unknown0(long unused0, long unused1);
	virtual bool get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance);
	virtual bool get_geometry(s_nu_grid_hit const *hit, c_lightmap_geometry **geometry);
	virtual bool is_unrasterized(s_nu_grid_hit const *hit);
	virtual bool is_unlit(s_nu_grid_hit const *hit);
	virtual c_photon_map *get_photon_map(long photon_map_index);
	virtual void add_light_sample(real_vector3d const *incident_direction, real luminance, long const *vertex_indices, real const *weights);

	c_section_proxy *m_lightmap;
	c_nug *m_grid;
	c_structure_proxy *m_structure_proxy;

	/* one for every light transport manager */
	std::vector<c_photon_map *, c_lightmap_allocator<c_photon_map * > > m_photon_maps;
};

struct s_per_vertex_lightmap_data
{
	real_rgb_color color;
	real_vector3d unknown0c;
	real_vector3d incident_direction;

	/* in m_intermediate_vertices of the geometry */
	long vertex_index;
};

/* The lit vertices of a section. */
struct s_scenario_object_section_data : public std::vector<s_per_vertex_lightmap_data, c_lightmap_allocator<s_per_vertex_lightmap_data > >
{
};

/* A section of a render model, which is lit at its vertices. */
class c_render_model_section_proxy
{
public:
	c_render_model_section_proxy()
	{
		m_lightmap = match_new(LIGHTMAP_PROXY_FILE, 346, c_section_proxy);
	}

	~c_render_model_section_proxy()
	{
		if (m_lightmap)
		{
			match_delete(LIGHTMAP_PROXY_FILE, 354, m_lightmap);
		}
	}

	c_section_proxy *m_lightmap;
	long m_section_index;
};

class c_structure_proxy : public i_nug_owner
{
public:
	c_structure_proxy()
	{
		m_parameterized_geometry = NULL;
		m_intermediate_geometry = NULL;
	}

	~c_structure_proxy();

	virtual bool unknown0(long unused0, long unused1);
	virtual bool get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance);
	virtual bool get_geometry(s_nu_grid_hit const *hit, c_lightmap_geometry **geometry);
	virtual bool is_unrasterized(s_nu_grid_hit const *hit);
	virtual bool is_unlit(s_nu_grid_hit const *hit);
	virtual c_photon_map *get_photon_map(long photon_map_index);
	virtual void add_light_sample(real_vector3d const *incident_direction, real luminance, long const *vertex_indices, real const *weights);

	void rasterize_render_model_sections(long *progress, long progress_total);

	/* a render model has no parameterized geometry */
	c_lightmap_geometry *get_intermediate_geometry() const
	{
		return m_parameterized_geometry ? m_parameterized_geometry->m_intermediate_geometry : m_intermediate_geometry;
	}

	std::vector<c_cluster_proxy *, c_lightmap_allocator<c_cluster_proxy * > > m_sections;
	std::vector<c_render_model_section_proxy *, c_lightmap_allocator<c_render_model_section_proxy * > > m_render_model_sections;
	std::vector<s_scenario_object_section_data *, c_lightmap_allocator<s_scenario_object_section_data * > > m_render_model_section_vertices;
	c_parameterized_geometry *m_parameterized_geometry;
	c_lightmap_geometry *m_intermediate_geometry;
	c_nug *m_grid;
	c_indirect_illumination_entries m_indirect_illumination_entries;
	c_vertex_incident_lights m_incident_lights;
	std::vector<c_photon_map *, c_lightmap_allocator<c_photon_map * > > m_photon_maps;
};

/* Where the vertices of a section are. */
struct s_scenario_object_section_bucket_data
{
	long bucket_index;
	long first_vertex_index;
};

/* A piece of geometry that is in the structure more than once. */
class c_poop_instance_proxy : public i_nug_owner
{
public:
	c_poop_instance_proxy()
	{
		m_lightmap = NULL;
		m_grid_element = NULL;
		m_per_vertex = false;
	}

	~c_poop_instance_proxy();

	virtual bool unknown0(long unused0, long unused1);
	virtual bool get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance);
	virtual bool get_geometry(s_nu_grid_hit const *hit, c_lightmap_geometry **geometry);
	virtual bool is_unrasterized(s_nu_grid_hit const *hit);
	virtual bool is_unlit(s_nu_grid_hit const *hit);
	virtual c_photon_map *get_photon_map(long photon_map_index);
	virtual void add_light_sample(real_vector3d const *incident_direction, real luminance, long const *vertex_indices, real const *weights);

	void rasterize_vertices(long *vertex_counter);

	long m_definition_index;
	c_section_proxy *m_lightmap;
	real_matrix4x3 m_transform;
	c_nug_instance *m_grid_element;
	bool m_unlit;
	bool m_unrasterized;
	bool m_per_vertex;

	/* it is in the way of the light only while there are light probes to compute */
	bool m_only_for_light_probes;
	s_scenario_object_section_bucket_data m_bucket_reference;
	c_indirect_illumination_entries m_indirect_illumination_entries;
	c_vertex_incident_lights m_incident_lights;

	/* only if the lightmap is per vertex */
	c_vertex_radiances m_vertex_radiances;
	std::vector<long, c_lightmap_allocator<long > > m_cluster_indices;
	std::vector<c_photon_map *, c_lightmap_allocator<c_photon_map * > > m_photon_maps;
};

/* What all instances of a geometry have in common. */
class c_poop_definition_proxy
{
public:
	c_poop_definition_proxy()
	{
		m_parameterized_geometry = NULL;
		m_written = false;
		m_grid = NULL;
		m_section = NULL;
		m_has_per_pixel_instance = false;
	}

	~c_poop_definition_proxy()
	{
		match_delete(LIGHTMAP_PROXY_FILE, 574, m_parameterized_geometry);
	}

	c_parameterized_geometry *m_parameterized_geometry;
	geometry_section const *m_section;
	long unknown08;

	/* the first instance writes the geometry for all of them */
	bool m_written;
	c_nug *m_grid;
	bool m_has_per_pixel_instance;
};

/* A section of the render model of a scenery object. */
struct s_scenario_object_section_info
{
	short region_index;
	short level_of_detail_flags;
	short permutation_flags;
	short section_index;
};

class c_scenario_object_proxy : public i_nug_owner
{
public:
	c_scenario_object_proxy()
	{
		m_intermediate_geometry = NULL;
	}

	~c_scenario_object_proxy();

	virtual bool unknown0(long unused0, long unused1);
	virtual bool get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance);
	virtual bool get_geometry(s_nu_grid_hit const *hit, c_lightmap_geometry **geometry);
	virtual bool is_unrasterized(s_nu_grid_hit const *hit);
	virtual bool is_unlit(s_nu_grid_hit const *hit);
	virtual c_photon_map *get_photon_map(long photon_map_index);
	virtual void add_light_sample(real_vector3d const *incident_direction, real luminance, long const *vertex_indices, real const *weights);

	s_scenario_object_section_info *find_section(short section_index);

	/* only the highest level of detail is in the way of the light, or only what is seen together with a section */
	void activate_default_grids();
	void activate_section_grids(long section_num);

	void rasterize(long *progress, long progress_total);
	void write_to_tag(lightmap_scenery_object_info *info, lightmap_bucket_reference *bucket_reference);

	c_object_identifier m_object_identifier;
	long m_render_model_checksum;
	std::vector<s_scenario_object_section_bucket_data *, c_lightmap_allocator<s_scenario_object_section_bucket_data * > > m_bucket_references;
	real_point3d m_position;
	long m_cluster_index;
	long m_scenery_object_index;
	long m_import_info_checksum;
	long m_render_model_section_count;
	std::vector<s_scenario_object_section_info, c_lightmap_allocator<s_scenario_object_section_info > > m_sections;
	std::vector<c_section_proxy *, c_lightmap_allocator<c_section_proxy * > > m_lightmaps;
	std::vector<s_scenario_object_section_data *, c_lightmap_allocator<s_scenario_object_section_data * > > m_vertices;
	std::vector<c_nug *, c_lightmap_allocator<c_nug * > > m_section_grids;
	c_lightmap_geometry *m_intermediate_geometry;
	c_nug *m_grid;
	c_indirect_illumination_entries m_indirect_illumination_entries;
	c_vertex_incident_lights m_incident_lights;
	std::vector<c_photon_map *, c_lightmap_allocator<c_photon_map * > > m_photon_maps;
};

/* The 256 colors that some atlases share. */
class c_palette_proxy
{
public:
	bool has_cluster(std::vector<long, c_lightmap_allocator<long > > *cluster_indices);
	void build(bool sample_few_pixels, bool include_neighbors);
	void build_and_get_errors(std::vector<real, c_lightmap_allocator<real > > *errors);
	void write_output_bitmaps(long palette_index, bool sample_few_pixels);

	std::vector<unsigned long, c_lightmap_allocator<unsigned long > > m_colors;
	std::vector<c_texture_atlas *, c_lightmap_allocator<c_texture_atlas * > > m_atlases;

	/* the error of every atlas when it had a palette for itself */
	std::vector<real, c_lightmap_allocator<real > > m_errors;
	std::vector<long, c_lightmap_allocator<long > > m_cluster_indices;
};

struct s_bucket_vertex
{
	bool has_color;
	real_rgb_color color;
	real_vector3d incident_direction;
};

/* The vertices of things that are near each other. */
class c_bucket_proxy
{
public:
	c_bucket_proxy()
	{
		csmemset(m_cluster_bitvector, 0, sizeof(m_cluster_bitvector));
	}

	/* the colors are in a bitmap */
	long m_incident_direction_only;
	long m_cluster_bitvector[16];
	std::vector<s_bucket_vertex, c_lightmap_allocator<s_bucket_vertex > > m_vertices;
};

/* Everything in the level that gets light. */
class c_world_proxy
{
public:
	c_world_proxy()
	{
		m_structure_proxy = match_new(LIGHTMAP_PROXY_FILE, 680, c_structure_proxy);
	}

	~c_world_proxy();

	void prepare_photon_maps();
	void compute_indirect_illumination_entries();
	void prepare_rasterization();
	void rasterize();
	void finish_rasterization();
	void create_radiance_bitmaps(long bitmap_group_index);
	void write_radiance_bitmaps(long bitmap_group_index);
	void read_radiance_bitmaps(long bitmap_group_index, long *next_bitmap_index);
	void write_truecolor_bitmaps(long bitmap_group_index);

	/* the vertices that are inside of something get the color of a neighbor */
	void fill_invalid_vertices();
	void palettize();
	void write_to_tag(long structure_lightmap_index);
	/* prints how much memory it takes, and returns it */
	long report_memory_usage(long depth);

	/* sets the bits of the lights that have photons near the point */
	void find_lights_near_point(long photon_map_index, real search_distance, real_point3d const *point, long *light_bit_vector);

	c_structure_proxy *m_structure_proxy;
	std::vector<c_palette_proxy, c_lightmap_allocator<c_palette_proxy > > m_palettes;

	/* for everything that gets no light */
	c_palette_proxy m_unrasterized_palette;
	std::vector<c_scenario_object_proxy *, c_lightmap_allocator<c_scenario_object_proxy * > > m_scenery_objects;
	std::vector<c_poop_definition_proxy *, c_lightmap_allocator<c_poop_definition_proxy * > > m_instanced_geometry_definitions;
	std::vector<c_poop_instance_proxy *, c_lightmap_allocator<c_poop_instance_proxy * > > m_instanced_geometries;
	std::vector<c_bucket_proxy, c_lightmap_allocator<c_bucket_proxy > > m_geometry_buckets;

	/* of the objects that are only in the way of the light */
	std::vector<c_nug *, c_lightmap_allocator<c_nug * > > m_blocking_grids;
	std::vector<c_lightmap_geometry *, c_lightmap_allocator<c_lightmap_geometry * > > m_blocking_geometries;

private:
	void add_atlas_to_palette(c_texture_atlas *atlas, long cluster_index, std::vector<long, c_lightmap_allocator<long > > *cluster_indices, bool unrasterized);
	void build_geometry_buckets();
	void unknown_palettes_added();
	void unknown_lights_near_point(long unused0, long unused1, long unused2);
};

/* ---------- inline code */

inline c_cluster_proxy::~c_cluster_proxy()
{
	if (m_lightmap)
	{
		match_delete(LIGHTMAP_PROXY_FILE, 323, m_lightmap);
	}
	for (unsigned int photon_map_index = 0; photon_map_index < m_photon_maps.size(); photon_map_index++)
	{
		if (m_photon_maps[photon_map_index])
		{
			match_delete(LIGHTMAP_PROXY_FILE, 329, m_photon_maps[photon_map_index]);
		}
	}
}

inline c_scenario_object_proxy::~c_scenario_object_proxy()
{
	long lightmap_count = m_lightmaps.size();

	for (long lightmap_index = 0; lightmap_index < lightmap_count; lightmap_index++)
	{
		if (m_lightmaps[lightmap_index])
		{
			match_delete(LIGHTMAP_PROXY_FILE, 440, m_lightmaps[lightmap_index]);
		}
		if (m_vertices[lightmap_index])
		{
			match_delete(LIGHTMAP_PROXY_FILE, 441, m_vertices[lightmap_index]);
		}
	}
	for (unsigned int photon_map_index = 0; photon_map_index < m_photon_maps.size(); photon_map_index++)
	{
		if (m_photon_maps[photon_map_index])
		{
			match_delete(LIGHTMAP_PROXY_FILE, 448, m_photon_maps[photon_map_index]);
		}
	}
	if (m_intermediate_geometry)
	{
		match_delete(LIGHTMAP_PROXY_FILE, 454, m_intermediate_geometry);
	}
}

inline c_structure_proxy::~c_structure_proxy()
{
	if (m_parameterized_geometry)
	{
		match_delete(LIGHTMAP_PROXY_FILE, 498, m_parameterized_geometry->m_intermediate_geometry);
		match_delete(LIGHTMAP_PROXY_FILE, 499, m_parameterized_geometry);
	}
	if (m_intermediate_geometry)
	{
		match_delete(LIGHTMAP_PROXY_FILE, 504, m_intermediate_geometry);
	}
	for (unsigned int section_index = 0; section_index < m_sections.size(); section_index++)
	{
		if (m_sections[section_index])
		{
			match_delete(LIGHTMAP_PROXY_FILE, 511, m_sections[section_index]);
		}
	}
	for (unsigned int render_model_section_index = 0; render_model_section_index < m_render_model_sections.size(); render_model_section_index++)
	{
		if (m_render_model_sections[render_model_section_index])
		{
			match_delete(LIGHTMAP_PROXY_FILE, 519, m_render_model_sections[render_model_section_index]);
		}
	}
	for (unsigned int photon_map_index = 0; photon_map_index < m_photon_maps.size(); photon_map_index++)
	{
		if (m_photon_maps[photon_map_index])
		{
			match_delete(LIGHTMAP_PROXY_FILE, 527, m_photon_maps[photon_map_index]);
		}
	}
}

inline c_poop_instance_proxy::~c_poop_instance_proxy()
{
	match_delete(LIGHTMAP_PROXY_FILE, 621, m_lightmap);
	for (unsigned int photon_map_index = 0; photon_map_index < m_photon_maps.size(); photon_map_index++)
	{
		if (m_photon_maps[photon_map_index])
		{
			match_delete(LIGHTMAP_PROXY_FILE, 627, m_photon_maps[photon_map_index]);
		}
	}
}

inline c_world_proxy::~c_world_proxy()
{
	long scenery_object_count = m_scenery_objects.size();

	for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
	{
		if (m_scenery_objects[scenery_object_index])
		{
			match_delete(LIGHTMAP_PROXY_FILE, 695, m_scenery_objects[scenery_object_index]);
		}
	}

	long definition_count = m_instanced_geometry_definitions.size();
	for (long definition_index = 0; definition_index < definition_count; definition_index++)
	{
		if (m_instanced_geometry_definitions[definition_index])
		{
			match_delete(LIGHTMAP_PROXY_FILE, 708, m_instanced_geometry_definitions[definition_index]);
		}
	}

	long instance_count = m_instanced_geometries.size();
	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		if (m_instanced_geometries[instance_index])
		{
			match_delete(LIGHTMAP_PROXY_FILE, 721, m_instanced_geometries[instance_index]);
		}
	}
	match_delete(LIGHTMAP_PROXY_FILE, 726, m_structure_proxy);
}

#endif // __LIGHTMAP_PROXY_H__
