/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/progress.h"
#include "cseries/track_memory.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "structures/structures.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmap_memory.h"
#include "tool/lightmaps/lightmap_proxy.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"
#include "tool/lightmaps/NEUQUANT.h"
#include "tool/lightmaps/nu_grid.h"
#include "tool/lightmaps/parametrized_geometry.h"
#include "tool/lightmaps/photon_map.h"
#include "tool/lightmaps/texture_atlas.h"
#include "architect/h2alang/h2alang.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\lightmap_proxy.cpp"

/* how far a point is moved away from its surface, so that the surface is not in its way */
#define SURFACE_OFFSET 0.001f

#define BUCKET_CLUSTER_RADIUS 4.0f

enum
{
	k_maximum_section_palettes = 32,
	k_colors_per_palette = 256,
	k_expected_photon_count = 500000,
	k_radiance_bitmap_dimension = 512,
	k_maximum_clusters_near_object = 512,

	/* fewer color components than the quantizer needs */
	k_minimum_color_components = 3 * 503
};

/* ---------- structures */

/* A vertex of the section becomes more than one if it is on the texture more than once. */
struct vertex_lookup_datum
{
	long chart_index;
	long subchart_index;
	long parameterized_vertex_index;
	long vertex_index;
};

/* An element of lightmap_vertex_buffer_bucket.raw_vertices. */
struct lightmap_bucket_vertex
{
	real_rgb_color color;
	real_vector3d incident_direction;
};

/* ---------- prototypes */

void radiance_to_output_color(real_rgb_radiance const *radiance, real_linear_rgb_color *color);

static void copy_section_without_lightmap(geometry_section const *source_section, geometry_section_info const *source_info, lightmap_geometry_section *section, lightmap_geometry_render_info *render_info, long additional_vertex_count);
static real get_maximum_error_increase(std::vector<real, c_lightmap_allocator<real > > *original_errors, std::vector<real, c_lightmap_allocator<real > > *errors);
static void share_incident_light(c_lightmap_geometry const *geometry, c_vertex_incident_lights *incident_lights, long *bitvector_bits, long vertex_index, long pass);
static void share_incident_lights(c_lightmap_geometry const *geometry, c_vertex_incident_lights *incident_lights);
static void fill_invalid_geometry_vertices(c_lightmap_geometry const *geometry, c_vertex_radiances *radiances, c_vertex_incident_lights *incident_lights);

/* ---------- code */

void c_incident_radiosity_summer::add(real_vector3d const *incident_direction, real scale)
{
	real_vector3d sample_copy = *incident_direction;
	real magnitude = normalize3d(&sample_copy);

	scale_vector3d(&sample_copy, scale, &sample_copy);
	add_vectors3d(&sample_copy, &direction, &direction);
	luminance += magnitude * scale;
	weight += scale;
}

void c_lightmap_color_summer::add(c_lightmap_color_summer const *other)
{
	if ((is_invalid() || !is_valid()) && other->is_invalid())
	{
		radiance.red = 1.0f;
		radiance.green = 1.0f;
		radiance.blue = 1.0f;
		weight = -1.0f;
	}
	else if (is_invalid())
	{
		radiance.red = other->radiance.red;
		radiance.green = other->radiance.green;
		radiance.blue = other->radiance.blue;
		weight = other->weight;
	}
	else if (other->is_invalid())
	{
	}
	else
	{
		radiance.red += other->radiance.red;
		radiance.green += other->radiance.green;
		radiance.blue += other->radiance.blue;
		weight += other->weight;
	}
}

void c_lightmap_color_summer::get_output_color(real_rgb_color *color) const
{
	if (is_valid() && !is_invalid())
	{
		real_rgb_radiance radiance;
		real_linear_rgb_color linear_color;

		get_mean(&radiance);
		radiance_to_output_color(&radiance, &linear_color);
		color_regamma(&linear_color, color);
		color->red = PIN(color->red, 0.0f, 1.0f);
		color->green = PIN(color->green, 0.0f, 1.0f);
		color->blue = PIN(color->blue, 0.0f, 1.0f);
	}
	else
	{
		color->red = color->green = color->blue = 0.0f;
	}
}

static void copy_section_without_lightmap(geometry_section const *source_section, geometry_section_info const *source_info, lightmap_geometry_section *section, lightmap_geometry_render_info *render_info, long additional_vertex_count)
{
	tag_block_resize(&section->section_data, 1);
	geometry_section *destination_section = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, geometry_section);
	render_info->bitmap_index = NONE;
	render_info->palette_index = NONE;

	section->section_info.total_vertex_count = source_info->total_vertex_count + additional_vertex_count;
	section->section_info.total_triangle_count = source_info->total_triangle_count;
	section->section_info.total_part_count = source_info->total_part_count;
	section->section_info.shadow_casting_triangle_count = source_info->shadow_casting_triangle_count;
	section->section_info.shadow_casting_part_count = source_info->shadow_casting_part_count;
	section->section_info.opaque_point_count = source_info->opaque_point_count;
	section->section_info.opaque_vertex_count = source_info->opaque_vertex_count;
	section->section_info.opaque_part_count = source_info->opaque_part_count;
	section->section_info.opaque_maximum_nodes_per_vertex = source_info->opaque_maximum_nodes_per_vertex;
	section->section_info.transparent_maximum_nodes_per_vertex = source_info->transparent_maximum_nodes_per_vertex;
	section->section_info.shadow_casting_rigid_triangle_count = source_info->shadow_casting_rigid_triangle_count;
	section->section_info.geometry_classification_OLD = source_info->geometry_classification_OLD;
	section->section_info.geometry_compression_flags = source_info->geometry_compression_flags;
	tag_block_delete_all_elements(&section->section_info.compression_info);
	tag_block_move(&section->section_info.compression_info, (tag_block *)&source_info->compression_info);
	section->section_info.hardware_node_count = source_info->hardware_node_count;
	section->section_info.node_map_size = source_info->node_map_size;
	section->section_info.software_plane_count = source_info->software_plane_count;
	section->section_info.total_subpart_count = source_info->total_subpart_count;
	section->section_info.section_lighting_flags = source_info->section_lighting_flags;

	tag_block_delete_all_elements(&destination_section->parts);
	tag_block_move(&destination_section->parts, (tag_block *)&source_section->parts);
	tag_block_delete_all_elements(&destination_section->subparts);
	tag_block_move(&destination_section->subparts, (tag_block *)&source_section->subparts);
	tag_block_delete_all_elements(&destination_section->visibility_bounds);
	tag_block_move(&destination_section->visibility_bounds, (tag_block *)&source_section->visibility_bounds);
	tag_block_delete_all_elements(&destination_section->raw_vertices);
	tag_block_move(&destination_section->raw_vertices, (tag_block *)&source_section->raw_vertices);
	tag_block_delete_all_elements(&destination_section->indices);
	tag_block_move(&destination_section->indices, (tag_block *)&source_section->indices);
	tag_block_delete_all_elements(&destination_section->mopp_reorder_table);
	tag_block_move(&destination_section->mopp_reorder_table, (tag_block *)&source_section->mopp_reorder_table);
	tag_block_delete_all_elements(&destination_section->vertex_buffers);
	tag_block_move(&destination_section->vertex_buffers, (tag_block *)&source_section->vertex_buffers);
	tag_data_free(&destination_section->visibility_mopp_code);
	reassign_tag_data_and_memory(&destination_section->visibility_mopp_code, (tag_data *)&source_section->visibility_mopp_code);
}

bool c_cluster_proxy::unknown0(long unused0, long unused1)
{
	return m_structure_proxy->unknown0(unused0, unused1);
}

bool c_cluster_proxy::get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	return m_structure_proxy->get_indirect_illumination(hit, radiance);
}

bool c_cluster_proxy::get_geometry(s_nu_grid_hit const *hit, c_lightmap_geometry **geometry)
{
	return m_structure_proxy->get_geometry(hit, geometry);
}

bool c_cluster_proxy::is_unrasterized(s_nu_grid_hit const *hit)
{
	return m_structure_proxy->is_unrasterized(hit);
}

bool c_cluster_proxy::is_unlit(s_nu_grid_hit const *hit)
{
	return m_structure_proxy->is_unlit(hit);
}

void c_cluster_proxy::add_light_sample(real_vector3d const *incident_direction, real luminance, long const *vertex_indices, real const *weights)
{
	m_structure_proxy->add_light_sample(incident_direction, luminance, vertex_indices, weights);
}

bool c_structure_proxy::unknown0(long unused0, long unused1)
{
	return true;
}

bool c_structure_proxy::get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	if (m_parameterized_geometry)
	{
		m_parameterized_geometry->m_intermediate_geometry->get_indirect_illumination(&m_indirect_illumination_entries, hit->triangle_index, hit->u, hit->v, global_identity4x3, radiance);
	}
	else
	{
		m_intermediate_geometry->get_indirect_illumination(&m_indirect_illumination_entries, hit->triangle_index, hit->u, hit->v, global_identity4x3, radiance);
	}

	return true;
}

bool c_structure_proxy::get_geometry(s_nu_grid_hit const *hit, c_lightmap_geometry **geometry)
{
	if (m_parameterized_geometry)
	{
		*geometry = m_parameterized_geometry->m_intermediate_geometry;
	}
	else
	{
		*geometry = m_intermediate_geometry;
	}

	return true;
}

bool c_structure_proxy::is_unrasterized(s_nu_grid_hit const *hit)
{
	bool result = false;

	if (m_parameterized_geometry)
	{
		c_lightmap_mesh_triangle const *triangle = &m_parameterized_geometry->m_intermediate_geometry->m_mesh_triangles[hit->triangle_index];

		result = triangle->is_unrasterized();
	}
	else
	{
		c_lightmap_mesh_triangle const *triangle = &m_intermediate_geometry->m_mesh_triangles[hit->triangle_index];

		result = triangle->is_unrasterized();
	}

	return result;
}

bool c_structure_proxy::is_unlit(s_nu_grid_hit const *hit)
{
	bool result = false;

	if (m_parameterized_geometry)
	{
		c_lightmap_mesh_triangle const *triangle = &m_parameterized_geometry->m_intermediate_geometry->m_mesh_triangles[hit->triangle_index];

		result = triangle->is_unlit();
	}
	else
	{
		c_lightmap_mesh_triangle const *triangle = &m_intermediate_geometry->m_mesh_triangles[hit->triangle_index];

		result = triangle->is_unlit();
	}

	return result;
}

bool c_poop_instance_proxy::is_unrasterized(s_nu_grid_hit const *hit)
{
	return m_unrasterized;
}

bool c_poop_instance_proxy::is_unlit(s_nu_grid_hit const *hit)
{
	return m_unlit;
}

bool c_scenario_object_proxy::unknown0(long unused0, long unused1)
{
	return true;
}

bool c_scenario_object_proxy::get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	m_intermediate_geometry->get_indirect_illumination(&m_indirect_illumination_entries, hit->triangle_index, hit->u, hit->v, global_identity4x3, radiance);

	return true;
}

bool c_scenario_object_proxy::get_geometry(s_nu_grid_hit const *hit, c_lightmap_geometry **geometry)
{
	*geometry = m_intermediate_geometry;

	return true;
}

bool c_scenario_object_proxy::is_unrasterized(s_nu_grid_hit const *hit)
{
	return lightmap_cluster_is_unrasterized(m_cluster_index);
}

bool c_scenario_object_proxy::is_unlit(s_nu_grid_hit const *hit)
{
	return lightmap_cluster_is_unlit(m_cluster_index);
}

void c_world_proxy::compute_indirect_illumination_entries()
{
	if (m_structure_proxy->m_parameterized_geometry)
	{
		m_structure_proxy->m_parameterized_geometry->m_intermediate_geometry->compute_indirect_illumination_entries(NULL, &m_structure_proxy->m_indirect_illumination_entries, global_identity4x3, "structure", false);
	}
	else
	{
		m_structure_proxy->m_intermediate_geometry->compute_indirect_illumination_entries(NULL, &m_structure_proxy->m_indirect_illumination_entries, global_identity4x3, "structure", false);
	}

	{
		long scenery_object_count = m_scenery_objects.size();
		for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
		{
			char buff[100];
			c_scenario_object_proxy *scenery_object;

			sprintf_s(buff, sizeof(buff), "object %d of %d", scenery_object_index, scenery_object_count);
			scenery_object = m_scenery_objects[scenery_object_index];
			if (scenery_object)
			{
				scenery_object->m_intermediate_geometry->compute_indirect_illumination_entries(scenery_object, &scenery_object->m_indirect_illumination_entries, global_identity4x3, buff, lightmap_cluster_is_unlit(scenery_object->m_cluster_index));
			}
		}
	}

	{
		long instance_count = m_instanced_geometries.size();
		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			char buff[100];
			c_poop_instance_proxy *instance;

			sprintf_s(buff, sizeof(buff), "poop %d of %d", instance_index, instance_count);
			instance = m_instanced_geometries[instance_index];
			if (instance && instance->m_lightmap)
			{
				c_poop_definition_proxy *definition = m_instanced_geometry_definitions[instance->m_definition_index];

				if (definition)
				{
					definition->m_parameterized_geometry->m_intermediate_geometry->compute_indirect_illumination_entries(instance, &instance->m_indirect_illumination_entries, &instance->m_transform, buff, instance->m_unlit);
				}
			}
		}
	}
}

void c_world_proxy::create_radiance_bitmaps(long bitmap_group_index)
{
	long chart_index = 0;

	{
		long section_count = m_structure_proxy->m_sections.size();

		for (long section_index = 0; section_index < section_count; section_index++)
		{
			c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

			if (section)
			{
				long reference_count = section->m_lightmap->m_chart_references.size();

				for (long reference_index = 0; reference_index < reference_count; reference_index++)
				{
					c_section_part_proxy *reference = section->m_lightmap->m_chart_references[reference_index];

					if (reference)
					{
						c_texture_chart *chart = reference->m_chart;

						chart->create_radiance_bitmap(bitmap_group_index, chart_index++);
					}
				}
			}
		}
	}
	{
		long instance_count = m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

			if (instance && !instance->m_per_vertex)
			{
				long reference_count = instance->m_lightmap->m_chart_references.size();

				for (long reference_index = 0; reference_index < reference_count; reference_index++)
				{
					c_section_part_proxy *reference = instance->m_lightmap->m_chart_references[reference_index];

					if (reference)
					{
						c_texture_chart *chart = reference->m_chart;

						chart->create_radiance_bitmap(bitmap_group_index, chart_index++);
					}
				}
			}
		}
	}
	{
		long incident_light_count = 0;

		incident_light_count += m_structure_proxy->m_incident_lights.size();
		{
			long scenery_object_count = m_scenery_objects.size();

			for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
			{
				c_scenario_object_proxy *scenery_object = m_scenery_objects[scenery_object_index];

				if (scenery_object)
				{
					incident_light_count += scenery_object->m_incident_lights.size();
				}
			}
		}
		{
			long instance_count = m_instanced_geometries.size();

			for (long instance_index = 0; instance_index < instance_count; instance_index++)
			{
				c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

				if (instance && instance->m_lightmap)
				{
					c_poop_definition_proxy const *definition = m_instanced_geometry_definitions[instance->m_definition_index];

					incident_light_count += instance->m_incident_lights.size();
				}
			}
		}

		long const bitmap_dimension = k_radiance_bitmap_dimension;
		long const bitmap_size = bitmap_dimension * bitmap_dimension * sizeof(long);
		long incident_lights_per_bitmap = bitmap_size / sizeof(c_incident_radiosity_summer);
		long bitmap_count = incident_light_count / incident_lights_per_bitmap + 1;

		for (long bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
		{
			bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
			long new_bitmap_index = bitmap_group_add_bitmap_without_pixels(bitmap_group, bitmap_dimension, bitmap_dimension, 1, 0, _bitmap_format_x8r8g8b8, 0);

			if (new_bitmap_index == NONE)
			{
				wprintf(c_string_resource(3796).c_str());
				exit(-1);
			}
		}
	}
	{
		long radiance_count = 0;
		long instance_count = m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

			if (instance && instance->m_lightmap && instance->m_per_vertex)
			{
				c_poop_definition_proxy const *definition = m_instanced_geometry_definitions[instance->m_definition_index];

				radiance_count += instance->m_vertex_radiances.size();
			}
		}

		long const bitmap_dimension = k_radiance_bitmap_dimension;
		long const bitmap_size = bitmap_dimension * bitmap_dimension * sizeof(long);
		long radiances_per_bitmap = bitmap_size / sizeof(c_lightmap_color_summer);
		long bitmap_count = radiance_count / radiances_per_bitmap + 1;

		for (long bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
		{
			bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
			long new_bitmap_index = bitmap_group_add_bitmap_without_pixels(bitmap_group, bitmap_dimension, bitmap_dimension, 1, 0, _bitmap_format_a8r8g8b8, 0);

			if (new_bitmap_index == NONE)
			{
				wprintf(c_string_resource(3796).c_str());
				exit(-1);
			}
		}
	}
}

void c_world_proxy::write_truecolor_bitmaps(long bitmap_group_index)
{
	{
		long section_count = m_structure_proxy->m_sections.size();

		for (long section_index = 0; section_index < section_count; section_index++)
		{
			c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

			if (section)
			{
				section->m_lightmap->m_atlas->analyze_subcharts(true);
				section->m_lightmap->m_atlas->pack(true);

				long bitmap_index = section->m_lightmap->m_atlas->rasterize(bitmap_group_index);

				section->m_lightmap->m_atlas->m_bitmap_index = bitmap_index;
			}
		}
	}
	{
		long section_count = m_structure_proxy->m_render_model_sections.size();

		for (long section_index = 0; section_index < section_count; section_index++)
		{
			c_render_model_section_proxy *section = m_structure_proxy->m_render_model_sections[section_index];

			if (section)
			{
				section->m_lightmap->m_atlas->analyze_subcharts(true);
				section->m_lightmap->m_atlas->pack(true);

				long bitmap_index = section->m_lightmap->m_atlas->rasterize(bitmap_group_index);

				section->m_lightmap->m_atlas->m_bitmap_index = bitmap_index;
			}
		}
	}
	{
		long instance_count = m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

			if (instance && instance->m_lightmap && instance->m_lightmap->m_atlas && !instance->m_per_vertex)
			{
				instance->m_lightmap->m_atlas->analyze_subcharts(false);
				instance->m_lightmap->m_atlas->pack(true);

				long bitmap_index = instance->m_lightmap->m_atlas->rasterize(bitmap_group_index);

				instance->m_lightmap->m_atlas->m_bitmap_index = bitmap_index;
			}
		}
	}
}

void c_world_proxy::find_lights_near_point(long photon_map_index, real search_distance, real_point3d const *point, long *light_bit_vector)
{
	long section_count = m_structure_proxy->m_sections.size();
	for (long section_index = 0; section_index < section_count; section_index++)
	{
		c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

		if (section)
		{
			c_photon_map *photon_map = section->get_photon_map(photon_map_index);

			if (photon_map->get_photon_count() > 0 && sphere_intersects_rectangle3d(point, search_distance, photon_map->get_bounds()))
			{
				photon_map->find_lights_near_point(search_distance, point, light_bit_vector);
			}
		}
	}

	long instance_count = m_instanced_geometries.size();
	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

		if (instance)
		{
			c_photon_map *photon_map = instance->get_photon_map(photon_map_index);

			if (photon_map->get_photon_count() > 0 && sphere_intersects_rectangle3d(point, search_distance, photon_map->get_bounds()))
			{
				photon_map->find_lights_near_point(search_distance, point, light_bit_vector);
			}
		}
	}

	long scenery_object_count = m_scenery_objects.size();
	for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
	{
		c_scenario_object_proxy *scenery_object = m_scenery_objects[scenery_object_index];

		if (scenery_object)
		{
			c_photon_map *photon_map = scenery_object->get_photon_map(photon_map_index);

			if (photon_map->get_photon_count() > 0 && sphere_intersects_rectangle3d(point, search_distance, photon_map->get_bounds()))
			{
				photon_map->find_lights_near_point(search_distance, point, light_bit_vector);
			}
		}
	}
}

/* does nothing and nobody calls it; class, name and parameters (three, 12 bytes) are a guess */
void c_world_proxy::unknown_lights_near_point(long unused0, long unused1, long unused2)
{
}

bool c_palette_proxy::has_cluster(std::vector<long, c_lightmap_allocator<long > > *cluster_indices)
{
	std::vector<long, c_lightmap_allocator<long > > &indices = *cluster_indices;
	long count = indices.size();
	long index;
	bool result = false;

	for (index = 0; index < count; index++)
	{
		long cluster_count = m_cluster_indices.size();

		for (long cluster_num = 0; cluster_num < cluster_count; cluster_num++)
		{
			if (m_cluster_indices[cluster_num] == indices[index])
			{
				result = true;
				break;
			}
		}
	}

	return result;
}

s_scenario_object_section_info *c_scenario_object_proxy::find_section(short section_index)
{
	long section_count = m_sections.size();
	long section_num;
	s_scenario_object_section_info *result = NULL;

	for (section_num = 0; section_num < section_count; section_num++)
	{
		if (m_sections[section_num].section_index == section_index)
		{
			result = &m_sections[section_num];
			break;
		}
	}

	return result;
}

/* set_active(true) takes a grid out of the way of the rays. */
void c_scenario_object_proxy::activate_default_grids()
{
	long section_count = m_sections.size();
	long section_num;
	long unused = 0;

	for (section_num = 0; section_num < section_count; section_num++)
	{
		bool visible = false;

		if (TEST_FLAG(m_sections[section_num].level_of_detail_flags, 5) && TEST_FLAG(m_sections[section_num].permutation_flags, 0))
		{
			visible = true;
		}
		if (m_section_grids[section_num])
		{
			m_section_grids[section_num]->set_active(!visible);
		}
	}
}

void c_scenario_object_proxy::activate_section_grids(long section_num)
{
	s_scenario_object_section_info const *section = &m_sections[section_num];
	long section_count = m_sections.size();

	activate_default_grids();
	m_section_grids[section_num]->set_active(false);
	for (long other_section_num = 0; other_section_num < section_count; other_section_num++)
	{
		if (other_section_num != section_num)
		{
			s_scenario_object_section_info const *other_section = &m_sections[other_section_num];

			if (other_section->region_index == section->region_index)
			{
				m_section_grids[other_section_num]->set_active(true);
			}
		}
	}
}

void c_world_proxy::prepare_photon_maps()
{
	long photon_map_count = m_structure_proxy->m_photon_maps.size();
	for (long photon_map_index = 0; photon_map_index < photon_map_count; photon_map_index++)
	{
		m_structure_proxy->m_photon_maps[photon_map_index]->balance();
	}

	long section_count = m_structure_proxy->m_sections.size();
	for (long section_index = 0; section_index < section_count; section_index++)
	{
		c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

		if (section)
		{
			long photon_map_count = section->m_photon_maps.size();
			for (long photon_map_index = 0; photon_map_index < photon_map_count; photon_map_index++)
			{
				if (section->m_photon_maps[photon_map_index])
				{
					section->m_photon_maps[photon_map_index]->balance();
				}
			}
		}
	}

	long instance_count = m_instanced_geometries.size();
	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

		if (instance)
		{
			long photon_map_count = instance->m_photon_maps.size();
			for (long photon_map_index = 0; photon_map_index < photon_map_count; photon_map_index++)
			{
				if (instance->m_photon_maps[photon_map_index])
				{
					instance->m_photon_maps[photon_map_index]->balance();
				}
			}
		}
	}

	long scenery_object_count = m_scenery_objects.size();
	for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
	{
		c_scenario_object_proxy *scenery_object = m_scenery_objects[scenery_object_index];

		if (scenery_object)
		{
			long photon_map_count = scenery_object->m_photon_maps.size();
			for (long photon_map_index = 0; photon_map_index < photon_map_count; photon_map_index++)
			{
				if (scenery_object->m_photon_maps[photon_map_index])
				{
					scenery_object->m_photon_maps[photon_map_index]->balance();
				}
			}
		}
	}
}

bool c_poop_instance_proxy::unknown0(long unused0, long unused1)
{
	return true;
}

bool c_poop_instance_proxy::get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	if (m_unlit)
	{
		radiance->red = radiance->green = radiance->blue = 0.0f;
	}
	else
	{
		c_poop_definition_proxy const *definition = global_lightmap_control.world_proxy->m_instanced_geometry_definitions[m_definition_index];

		if (definition)
		{
			definition->m_parameterized_geometry->m_intermediate_geometry->get_indirect_illumination(&m_indirect_illumination_entries, hit->triangle_index, hit->u, hit->v, &m_transform, radiance);
		}
	}

	return true;
}

bool c_poop_instance_proxy::get_geometry(s_nu_grid_hit const *hit, c_lightmap_geometry **geometry)
{
	bool result = false;
	c_poop_definition_proxy const *definition = global_lightmap_control.world_proxy->m_instanced_geometry_definitions[m_definition_index];

	if (definition)
	{
		*geometry = definition->m_parameterized_geometry->m_intermediate_geometry;
		result = true;
	}

	return result;
}

/* How much worse the errors of the atlases of a palette have become. */
static real get_maximum_error_increase(std::vector<real, c_lightmap_allocator<real > > *original_errors, std::vector<real, c_lightmap_allocator<real > > *errors)
{
	long count = MIN(original_errors->size(), errors->size());
	long index;
	real maximum_increase = 0.0f;

	for (index = 0; index < count; index++)
	{
		real increase = (*errors)[index] - (*original_errors)[index];

		maximum_increase = MAX(maximum_increase, increase);
	}

	return maximum_increase;
}

void c_world_proxy::read_radiance_bitmaps(long bitmap_group_index, long *next_bitmap_index)
{
	{
		long section_count = m_structure_proxy->m_sections.size();

		for (long section_index = 0; section_index < section_count; section_index++)
		{
			c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

			if (section)
			{
				long reference_count = section->m_lightmap->m_chart_references.size();

				for (long reference_index = 0; reference_index < reference_count; reference_index++)
				{
					c_section_part_proxy *reference = section->m_lightmap->m_chart_references[reference_index];

					if (reference)
					{
						c_texture_chart *chart = reference->m_chart;

						chart->read_in_radiance_bitmaps(bitmap_group_index, next_bitmap_index);
					}
				}
			}
		}
	}
	{
		long instance_count = m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

			if (instance && !instance->m_per_vertex)
			{
				long reference_count = instance->m_lightmap->m_chart_references.size();

				for (long reference_index = 0; reference_index < reference_count; reference_index++)
				{
					c_section_part_proxy *reference = instance->m_lightmap->m_chart_references[reference_index];

					if (reference)
					{
						c_texture_chart *chart = reference->m_chart;

						chart->read_in_radiance_bitmaps(bitmap_group_index, next_bitmap_index);
					}
				}
			}
		}
	}
	{
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
		long const bitmap_dimension = k_radiance_bitmap_dimension;
		long const bitmap_size = bitmap_dimension * bitmap_dimension * sizeof(long);
		long incident_lights_per_bitmap = bitmap_size / sizeof(c_incident_radiosity_summer);
		long bitmap_index = *next_bitmap_index;
		bitmap_data *current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 639, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
		c_incident_radiosity_summer const *incident_light = (c_incident_radiosity_summer const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
		long remaining_count = incident_lights_per_bitmap;

		bitmap_index++;
		{
			long vertex_index;
			long incident_light_count = m_structure_proxy->m_incident_lights.size();

			for (vertex_index = 0; vertex_index < incident_light_count; vertex_index++)
			{
				m_structure_proxy->m_incident_lights[vertex_index] = *incident_light++;
				if (--remaining_count == 0)
				{
					current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 660, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
					incident_light = (c_incident_radiosity_summer const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
					remaining_count = incident_lights_per_bitmap;
					bitmap_index++;
				}
			}
		}
		{
			long scenery_object_count = m_scenery_objects.size();

			for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
			{
				c_scenario_object_proxy *scenery_object = m_scenery_objects[scenery_object_index];

				if (scenery_object)
				{
					long vertex_index;
					long incident_light_count = scenery_object->m_incident_lights.size();

					for (vertex_index = 0; vertex_index < incident_light_count; vertex_index++)
					{
						scenery_object->m_incident_lights[vertex_index] = *incident_light++;
						if (--remaining_count == 0)
						{
							current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 690, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
							incident_light = (c_incident_radiosity_summer const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
							remaining_count = incident_lights_per_bitmap;
							bitmap_index++;
						}
					}
				}
			}
		}
		{
			long instance_count = m_instanced_geometries.size();

			for (long instance_index = 0; instance_index < instance_count; instance_index++)
			{
				c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

				if (instance && instance->m_lightmap)
				{
					c_poop_definition_proxy const *definition = m_instanced_geometry_definitions[instance->m_definition_index];
					long vertex_index;
					long incident_light_count = instance->m_incident_lights.size();

					for (vertex_index = 0; vertex_index < incident_light_count; vertex_index++)
					{
						instance->m_incident_lights[vertex_index] = *incident_light++;
						if (--remaining_count == 0)
						{
							current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 724, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
							incident_light = (c_incident_radiosity_summer const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
							remaining_count = incident_lights_per_bitmap;
							bitmap_index++;
						}
					}
				}
			}
		}
		*next_bitmap_index = bitmap_index;
	}
	{
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
		long const bitmap_dimension = k_radiance_bitmap_dimension;
		long const bitmap_size = bitmap_dimension * bitmap_dimension * sizeof(long);
		long radiances_per_bitmap = bitmap_size / sizeof(c_lightmap_color_summer);
		long bitmap_index = *next_bitmap_index;
		bitmap_data *current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 746, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
		c_lightmap_color_summer const *radiance = (c_lightmap_color_summer const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
		long remaining_count = radiances_per_bitmap;

		bitmap_index++;
		if (current_bitmap->format != _bitmap_format_a8r8g8b8)
		{
			current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 753, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
			radiance = (c_lightmap_color_summer const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
			remaining_count = radiances_per_bitmap;
			bitmap_index++;
			match_assert(THIS_FILE, 757, current_bitmap->format==_bitmap_format_a8r8g8b8);
		}
		{
			long instance_count = m_instanced_geometries.size();

			for (long instance_index = 0; instance_index < instance_count; instance_index++)
			{
				c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

				if (instance && instance->m_lightmap && instance->m_per_vertex)
				{
					c_poop_definition_proxy const *definition = m_instanced_geometry_definitions[instance->m_definition_index];
					/* there are as many as directions */
					long vertex_index;
					long radiance_count = instance->m_incident_lights.size();

					for (vertex_index = 0; vertex_index < radiance_count; vertex_index++)
					{
						instance->m_vertex_radiances[vertex_index] = *radiance++;
						if (--remaining_count == 0)
						{
							current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 785, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
							radiance = (c_lightmap_color_summer const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
							remaining_count = radiances_per_bitmap;
							bitmap_index++;
						}
					}
				}
			}
		}
	}
}

void c_world_proxy::write_radiance_bitmaps(long bitmap_group_index)
{
	long bitmap_index = 0;

	{
		long section_count = m_structure_proxy->m_sections.size();

		for (long section_index = 0; section_index < section_count; section_index++)
		{
			c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

			if (section)
			{
				long reference_count = section->m_lightmap->m_chart_references.size();

				for (long reference_index = 0; reference_index < reference_count; reference_index++)
				{
					c_section_part_proxy *reference = section->m_lightmap->m_chart_references[reference_index];

					if (reference)
					{
						c_texture_chart *chart = reference->m_chart;

						chart->write_out_radiance_bitmap(bitmap_group_index, bitmap_index++);
					}
				}
			}
		}
	}
	{
		long instance_count = m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

			if (instance && !instance->m_per_vertex)
			{
				long reference_count = instance->m_lightmap->m_chart_references.size();

				for (long reference_index = 0; reference_index < reference_count; reference_index++)
				{
					c_section_part_proxy *reference = instance->m_lightmap->m_chart_references[reference_index];

					if (reference)
					{
						c_texture_chart *chart = reference->m_chart;

						chart->write_out_radiance_bitmap(bitmap_group_index, bitmap_index++);
					}
				}
			}
		}
	}
	{
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
		long const bitmap_dimension = k_radiance_bitmap_dimension;
		long const bitmap_size = bitmap_dimension * bitmap_dimension * sizeof(long);
		long incident_lights_per_bitmap = bitmap_size / sizeof(c_incident_radiosity_summer);
		bitmap_data *current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1041, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
		c_incident_radiosity_summer *incident_light = (c_incident_radiosity_summer *)bitmap_2d_address(current_bitmap, 0, 0, 0);
		long remaining_count = incident_lights_per_bitmap;

		bitmap_index++;
		{
			long vertex_index;
			long incident_light_count = m_structure_proxy->m_incident_lights.size();

			for (vertex_index = 0; vertex_index < incident_light_count; vertex_index++)
			{
				*incident_light++ = m_structure_proxy->m_incident_lights[vertex_index];
				if (--remaining_count == 0)
				{
					current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1061, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
					incident_light = (c_incident_radiosity_summer *)bitmap_2d_address(current_bitmap, 0, 0, 0);
					remaining_count = incident_lights_per_bitmap;
					bitmap_index++;
				}
			}
		}
		{
			long scenery_object_count = m_scenery_objects.size();

			for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
			{
				c_scenario_object_proxy *scenery_object = m_scenery_objects[scenery_object_index];

				if (scenery_object)
				{
					long vertex_index;
					long incident_light_count = scenery_object->m_incident_lights.size();

					for (vertex_index = 0; vertex_index < incident_light_count; vertex_index++)
					{
						*incident_light++ = scenery_object->m_incident_lights[vertex_index];
						if (--remaining_count == 0)
						{
							current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1091, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
							incident_light = (c_incident_radiosity_summer *)bitmap_2d_address(current_bitmap, 0, 0, 0);
							remaining_count = incident_lights_per_bitmap;
							bitmap_index++;
						}
					}
				}
			}
		}
		{
			long instance_count = m_instanced_geometries.size();

			for (long instance_index = 0; instance_index < instance_count; instance_index++)
			{
				c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

				if (instance && instance->m_lightmap)
				{
					c_poop_definition_proxy const *definition = m_instanced_geometry_definitions[instance->m_definition_index];
					long vertex_index;
					long incident_light_count = instance->m_incident_lights.size();

					for (vertex_index = 0; vertex_index < incident_light_count; vertex_index++)
					{
						*incident_light++ = instance->m_incident_lights[vertex_index];
						if (--remaining_count == 0)
						{
							current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1125, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
							incident_light = (c_incident_radiosity_summer *)bitmap_2d_address(current_bitmap, 0, 0, 0);
							remaining_count = incident_lights_per_bitmap;
							bitmap_index++;
						}
					}
				}
			}
		}
	}
	{
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
		bitmap_data *current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1140, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
		c_lightmap_color_summer *radiance = (c_lightmap_color_summer *)bitmap_2d_address(current_bitmap, 0, 0, 0);
		long const bitmap_dimension = k_radiance_bitmap_dimension;
		long const bitmap_size = bitmap_dimension * bitmap_dimension * sizeof(long);
		long radiances_per_bitmap = bitmap_size / sizeof(c_lightmap_color_summer);
		long remaining_count = radiances_per_bitmap;

		if (current_bitmap->format != _bitmap_format_a8r8g8b8)
		{
			current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1149, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
			radiance = (c_lightmap_color_summer *)bitmap_2d_address(current_bitmap, 0, 0, 0);
			remaining_count = radiances_per_bitmap;
			bitmap_index++;
			match_assert(THIS_FILE, 1153, current_bitmap->format==_bitmap_format_a8r8g8b8);
		}
		{
			long instance_count = m_instanced_geometries.size();

			for (long instance_index = 0; instance_index < instance_count; instance_index++)
			{
				c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

				if (instance && instance->m_lightmap && instance->m_per_vertex)
				{
					c_poop_definition_proxy const *definition = m_instanced_geometry_definitions[instance->m_definition_index];
					long vertex_index;
					long radiance_count = instance->m_vertex_radiances.size();

					for (vertex_index = 0; vertex_index < radiance_count; vertex_index++)
					{
						*radiance++ = instance->m_vertex_radiances[vertex_index];
						if (--remaining_count == 0)
						{
							current_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1180, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
							radiance = (c_lightmap_color_summer *)bitmap_2d_address(current_bitmap, 0, 0, 0);
							remaining_count = radiances_per_bitmap;
							bitmap_index++;
						}
					}
				}
			}
		}
	}
}

void c_world_proxy::write_to_tag(long structure_lightmap_index)
{
	structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, structure_lightmap_index);
	tag_block_resize(&lightmap->groups, 1);
	structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
	build_geometry_buckets();

	bool has_unrasterized_palette = !m_unrasterized_palette.m_atlases.empty();
	long palette_count = m_palettes.size();
	if (tag_block_resize(&group->section_palettes, palette_count + (has_unrasterized_palette ? 1 : 0)))
	{
		for (long palette_index = 0; palette_index < palette_count; palette_index++)
		{
			void *colors = tag_block_get_element(&group->section_palettes, palette_index);

			csmemcpy(colors, &m_palettes[palette_index].m_colors[0], k_colors_per_palette * sizeof(unsigned long));
		}
		if (has_unrasterized_palette)
		{
			void *colors = tag_block_get_element(&group->section_palettes, palette_count);

			csmemcpy(colors, &m_unrasterized_palette.m_colors[0], k_colors_per_palette * sizeof(unsigned long));
		}
	}
	else
	{
		match_vassert(THIS_FILE, 1298, false, "c_world_proxy::write_to_tag tag_block_resize failed");
	}

	if (m_structure_proxy)
	{
		long section_count = m_structure_proxy->m_sections.size();

		if (tag_block_resize(&group->clusters, section_count) && tag_block_resize(&group->cluster_render_infos, section_count))
		{
			for (long section_index = 0; section_index < section_count; section_index++)
			{
				lightmap_geometry_section *section = TAG_BLOCK_GET_ELEMENT(&group->clusters, section_index, lightmap_geometry_section);
				lightmap_geometry_render_info *render_info = TAG_BLOCK_GET_ELEMENT(&group->cluster_render_infos, section_index, lightmap_geometry_render_info);
				structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1314, global_structure_bsp_get())->clusters, section_index, structure_cluster);
				structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
				c_cluster_proxy *section_proxy = m_structure_proxy->m_sections[section_index];

				if (section_proxy)
				{
					section_proxy->m_lightmap->write_to_tag(NULL, &m_structure_proxy->m_incident_lights, cluster_data->section.raw_vertices.count, &cluster_data->section, &cluster->section_info, section, render_info, false);
				}
				else
				{
					copy_section_without_lightmap(&cluster_data->section, &cluster->section_info, section, render_info, 0);
				}
			}
		}
		else
		{
			match_vassert(THIS_FILE, 1331, false, "c_world_proxy::write_to_tag tag_block_resize failed");
		}
	}

	if (global_lightmap_control.role != _lightmap_role_merge)
	{
		long scenery_object_count = m_scenery_objects.size();

		for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
		{
			long info_index = tag_block_add_element(&group->scenery_object_infos);
			long reference_index = tag_block_add_element(&group->scenery_object_bucket_references);

			if (scenery_object_index == info_index && scenery_object_index == reference_index)
			{
				m_scenery_objects[scenery_object_index]->write_to_tag(TAG_BLOCK_GET_ELEMENT(&group->scenery_object_infos, info_index, lightmap_scenery_object_info), TAG_BLOCK_GET_ELEMENT(&group->scenery_object_bucket_references, reference_index, lightmap_bucket_reference));
			}
			else
			{
				match_vassert(THIS_FILE, 1354, false, "c_world_proxy::write_to_tag tag_block_add_element failed");
			}
		}
	}

	long definition_count = m_instanced_geometry_definitions.size();
	long instance_count = m_instanced_geometries.size();
	if (tag_block_resize(&group->poop_definitions, definition_count) && tag_block_resize(&group->instance_render_infos, instance_count) && tag_block_resize(&group->instance_bucket_references, instance_count))
	{
		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];
			lightmap_geometry_render_info *render_info = TAG_BLOCK_GET_ELEMENT(&group->instance_render_infos, instance_index, lightmap_geometry_render_info);
			lightmap_bucket_reference *bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->instance_bucket_references, instance_index, lightmap_bucket_reference);

			if (!tag_block_resize(&bucket_reference->section_offsets, 1))
			{
				match_vassert(THIS_FILE, 1381, false, "c_world_proxy::write_to_tag tag_block_resize failed");
			}
			short *section_offset = TAG_BLOCK_GET_ELEMENT(&bucket_reference->section_offsets, 0, short);

			if (instance)
			{
				bucket_reference->bucket_index = (word)instance->m_bucket_reference.bucket_index;
				*section_offset = (short)instance->m_bucket_reference.first_vertex_index;
			}
			else
			{
				bucket_reference->bucket_index = 0;
				*section_offset = NONE;
			}

			render_info->bitmap_index = NONE;
			render_info->palette_index = NONE;
			if (instance && instance->m_lightmap && !instance->m_lightmap->m_chart_references.empty() && !instance->m_per_vertex)
			{
				long reference_count = instance->m_lightmap->m_chart_references.size();

				for (long reference_index = 0; reference_index < reference_count; reference_index++)
				{
					c_section_part_proxy const *reference = instance->m_lightmap->m_chart_references[reference_index];

					if (reference && reference->m_chart)
					{
						render_info->bitmap_index = (short)reference->m_chart->m_atlas->m_bitmap_index;
						render_info->palette_index = (char)reference->m_chart->m_atlas->m_palette_index;
						break;
					}
				}
			}
			if (instance && instance->m_definition_index != NONE)
			{
				c_poop_definition_proxy *definition = m_instanced_geometry_definitions[instance->m_definition_index];

				if (definition && !definition->m_written && (!definition->m_has_per_pixel_instance || !instance->m_per_vertex))
				{
					structure_bsp *structure = global_structure_bsp_get();
					structure_instanced_geometry_definition const *geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->m_definition_index, structure_instanced_geometry_definition);
					geometry_section const *source_section = TAG_BLOCK_GET_ELEMENT(&geometry_definition->render_data, 0, geometry_section);
					lightmap_geometry_section *section = TAG_BLOCK_GET_ELEMENT(&group->poop_definitions, instance->m_definition_index, lightmap_geometry_section);
					lightmap_geometry_render_info garbage;

					instance->m_lightmap->write_to_tag(&instance->m_transform, &instance->m_incident_lights, source_section->raw_vertices.count, source_section, &geometry_definition->section_info, section, &garbage, !definition->m_has_per_pixel_instance);
					definition->m_written = true;

					/* the directions are different for every instance: they are in the buckets */
					SET_FLAG(section->section_info.section_lighting_flags, _geometry_section_has_lightmap_incident_radiosity_bit, false);
				}
			}
		}
	}
	else
	{
		match_vassert(THIS_FILE, 1460, false, "c_world_proxy::write_to_tag tag_block_resize failed");
	}

	long bucket_count = m_geometry_buckets.size();
	wprintf(c_string_resource(3848).c_str(), bucket_count);
	if (tag_block_resize(&group->geometry_buckets, bucket_count))
	{
		for (long bucket_index = 0; bucket_index < bucket_count; bucket_index++)
		{
			c_bucket_proxy *source_bucket = &m_geometry_buckets[bucket_index];
			lightmap_vertex_buffer_bucket *bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_index, lightmap_vertex_buffer_bucket);

			if (!source_bucket->m_incident_direction_only)
			{
				SET_FLAG(bucket->flags, _structure_lightmap_geometry_bucket_incident_direction_bit, true);
				SET_FLAG(bucket->flags, _structure_lightmap_geometry_bucket_color_bit, true);
			}
			else
			{
				SET_FLAG(bucket->flags, _structure_lightmap_geometry_bucket_incident_direction_bit, true);
			}
			if (tag_block_resize(&bucket->raw_vertices, source_bucket->m_vertices.size()))
			{
				long vertex_count = source_bucket->m_vertices.size();

				for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					lightmap_bucket_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&bucket->raw_vertices, vertex_index, lightmap_bucket_vertex);
					s_bucket_vertex const *source_vertex = &source_bucket->m_vertices[vertex_index];

					if (global_lightmap_control.role != _lightmap_role_merge || !source_vertex->has_color)
					{
						vertex->color = source_vertex->color;
						vertex->incident_direction = source_vertex->incident_direction;
					}
				}
			}
			else
			{
				match_vassert(THIS_FILE, 1509, false, "c_world_proxy::write_to_tag tag_block_resize failed");
			}
		}
	}
	else
	{
		match_vassert(THIS_FILE, 1515, false, "c_world_proxy::write_to_tag tag_block_resize failed");
	}
}

/* A vertex that is on the texture more than once is added to the section again for every further place. */
void c_section_proxy::build_vertices(real_matrix4x3 const *transform, long vertex_count, c_vertex_incident_lights *incident_lights, std::vector<c_texture_chart *, c_lightmap_allocator<c_texture_chart * > > *charts, c_lightmap_section_vertices *vertices, c_lightmap_section_vertices *new_vertices, std::vector<word, c_lightmap_allocator<word > > *triangle_list, std::vector<long, c_lightmap_allocator<long > > *new_vertex_source_indices)
{
	std::vector<std::vector<vertex_lookup_datum, c_lightmap_allocator<vertex_lookup_datum > >, c_lightmap_allocator<std::vector<vertex_lookup_datum, c_lightmap_allocator<vertex_lookup_datum > > > > vertex_lookup;
	long reference_count = m_chart_references.size();

	charts->resize(0);
	vertices->resize(vertex_count);
	vertex_lookup.resize(vertex_count);
	for (long reference_index = 0; reference_index < reference_count; reference_index++)
	{
		c_section_part_proxy *reference = m_chart_references[reference_index];

		if (reference)
		{
			charts->push_back(reference->m_chart);
		}
	}

	long last_solid_triangle_index = NONE;
	long chart_count = charts->size();

	for (long chart_index = 0; chart_index < chart_count; chart_index++)
	{
		c_texture_chart *chart = (*charts)[chart_index];
		long triangle_count = chart->m_triangles.size();

		for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			c_texture_chart_triangle const *triangle = &chart->m_triangles[triangle_index];
			long subchart_index = triangle->m_subchart_index;
			real_point2d packed_vertices[k_vertices_per_triangle_count];
			long section_vertex_indices[k_vertices_per_triangle_count];
			long corner_index;

			match_assert(THIS_FILE, 1576, triangle->m_subchart_index==subchart_index);
			chart->get_packed_triangle_vertices(triangle_index, packed_vertices);

			c_parameterized_triangle const *parameterized_triangle = &chart->m_parameterized_geometry->m_triangles[triangle->m_parameterized_triangle_index];
			c_lightmap_triangle const *intermediate_triangle = &chart->m_parameterized_geometry->m_intermediate_geometry->m_triangles[parameterized_triangle->m_intermediate_triangle_index];
			c_lightmap_mesh_triangle const *mesh_triangle = &chart->m_parameterized_geometry->m_intermediate_geometry->m_mesh_triangles[parameterized_triangle->m_intermediate_triangle_index];

			match_assert(THIS_FILE, 1585, last_solid_triangle_index+1==intermediate_triangle->m_section_solid_triangle_index);
			last_solid_triangle_index++;
			section_vertex_indices[0] = chart->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices[mesh_triangle->m_vertex_indices[0]].m_section_vertex_index;
			section_vertex_indices[1] = chart->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices[mesh_triangle->m_vertex_indices[1]].m_section_vertex_index;
			section_vertex_indices[2] = chart->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices[mesh_triangle->m_vertex_indices[2]].m_section_vertex_index;

			for (corner_index = 0; corner_index < k_vertices_per_triangle_count; corner_index++)
			{
				long chart_vertex_index = triangle->m_vertex_indices[corner_index];
				s_texture_chart_vertex const *chart_vertex = &chart->m_vertices[chart_vertex_index];
				c_parameterized_vertex const *parameterized_vertex = &chart->m_parameterized_geometry->m_vertices[chart_vertex->parameterized_vertex_index];
				long intermediate_vertex_index = parameterized_vertex->m_intermediate_vertex_index;
				c_lightmap_vertex const *intermediate_vertex = &chart->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices[intermediate_vertex_index];
				c_lightmap_mesh_vertex const *mesh_vertex = &chart->m_parameterized_geometry->m_intermediate_geometry->m_vertices[intermediate_vertex_index];
				std::vector<vertex_lookup_datum, c_lightmap_allocator<vertex_lookup_datum > > &lookup_data = vertex_lookup[section_vertex_indices[corner_index]];

				if (lookup_data.empty())
				{
					s_textured_lightmap_vertex_info new_vertex_info;
					vertex_lookup_datum datum;

					datum.chart_index = chart_index;
					datum.subchart_index = subchart_index;
					datum.parameterized_vertex_index = chart_vertex->parameterized_vertex_index;
					datum.vertex_index = section_vertex_indices[corner_index];
					triangle_list->push_back((word)section_vertex_indices[corner_index]);
					lookup_data.push_back(datum);
					new_vertex_info.texcoord = packed_vertices[corner_index];
					new_vertex_info.intermediate_vertex_index = intermediate_vertex_index;
					if (intermediate_vertex_index < incident_lights->size())
					{
						if ((*incident_lights)[parameterized_vertex->m_intermediate_vertex_index].is_valid())
						{
							(*incident_lights)[parameterized_vertex->m_intermediate_vertex_index].get_mean(&new_vertex_info.incident_direction);
						}
						else
						{
							real_vector3d normal = mesh_vertex->m_normal;

							if (transform)
							{
								matrix4x3_transform_normal(transform, &normal, &normal);
								normalize3d(&normal);
							}
							scale_vector3d(&normal, 0.5f, &new_vertex_info.incident_direction);
						}
					}
					(*vertices)[section_vertex_indices[corner_index]] = new_vertex_info;
				}
				else
				{
					long datum_count = lookup_data.size();
					long datum_index;

					for (datum_index = 0; datum_index < datum_count; datum_index++)
					{
						vertex_lookup_datum const *datum = &lookup_data[datum_index];

						if (datum->chart_index == chart_index && datum->subchart_index == subchart_index && datum->parameterized_vertex_index == chart_vertex->parameterized_vertex_index)
						{
							triangle_list->push_back((word)datum->vertex_index);
							break;
						}
					}
					if (datum_index == datum_count)
					{
						long new_vertex_index = new_vertex_source_indices->size() + vertex_count;
						vertex_lookup_datum datum;
						s_textured_lightmap_vertex_info new_vertex_info;

						datum.chart_index = chart_index;
						datum.subchart_index = subchart_index;
						datum.parameterized_vertex_index = chart_vertex->parameterized_vertex_index;
						datum.vertex_index = new_vertex_index;
						new_vertex_source_indices->push_back(section_vertex_indices[corner_index]);
						lookup_data.push_back(datum);
						triangle_list->push_back((word)new_vertex_index);
						new_vertex_info.texcoord = packed_vertices[corner_index];
						new_vertex_info.intermediate_vertex_index = intermediate_vertex_index;
						if (intermediate_vertex_index < incident_lights->size())
						{
							if ((*incident_lights)[parameterized_vertex->m_intermediate_vertex_index].is_valid())
							{
								(*incident_lights)[parameterized_vertex->m_intermediate_vertex_index].get_mean(&new_vertex_info.incident_direction);
							}
							else
							{
								real_vector3d normal = mesh_vertex->m_normal;

								if (transform)
								{
									matrix4x3_transform_normal(transform, &normal, &normal);
									normalize3d(&normal);
								}
								scale_vector3d(&normal, 0.5f, &new_vertex_info.incident_direction);
							}
						}
						new_vertices->push_back(new_vertex_info);
					}
				}
			}
		}
	}
}

void c_section_proxy::write_to_tag(real_matrix4x3 const *transform, c_vertex_incident_lights *incident_lights, long vertex_count, geometry_section const *source_section, geometry_section_info const *source_info, lightmap_geometry_section *section, lightmap_geometry_render_info *render_info, bool per_vertex)
{
	tag_block_resize(&section->section_data, 1);

	geometry_section *lightmap_section = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, geometry_section);
	std::vector<word, c_lightmap_allocator<word > > triangle_list;
	c_lightmap_section_vertices initial_vertex_info;
	c_lightmap_section_vertices duplicate_vertex_info;
	std::vector<long, c_lightmap_allocator<long > > duplicate_index_list;
	long unused = NONE;
	std::vector<c_texture_chart *, c_lightmap_allocator<c_texture_chart * > > charts;

	if (!per_vertex)
	{
		build_vertices(transform, vertex_count, incident_lights, &charts, &initial_vertex_info, &duplicate_vertex_info, &triangle_list, &duplicate_index_list);
	}
	if (global_lightmap_control.role != _lightmap_role_merge)
	{
		copy_section_without_lightmap(source_section, source_info, section, render_info, duplicate_vertex_info.size());
		lightmap_section = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, geometry_section);
	}
	if (!m_chart_references.empty())
	{
		c_section_part_proxy const *reference = m_chart_references[0];

		render_info->bitmap_index = (short)reference->m_chart->m_atlas->m_bitmap_index;
		render_info->palette_index = (char)reference->m_chart->m_atlas->m_palette_index;
	}
	else
	{
		render_info->bitmap_index = NONE;
		render_info->palette_index = NONE;
	}

	if (m_atlas && !per_vertex)
	{
		real_point2d texture_bounds = m_atlas->m_texture_bounds;
		long source_vertex_count = lightmap_section->raw_vertices.count;

		if (global_lightmap_control.role != _lightmap_role_merge)
		{
			if (tag_block_resize(&lightmap_section->raw_vertices, lightmap_section->raw_vertices.count + duplicate_index_list.size()))
			{
				long new_vertex_index;
				long new_vertex_count = duplicate_index_list.size();

				for (new_vertex_index = 0; new_vertex_index < new_vertex_count; new_vertex_index++)
				{
					long source_vertex_index = duplicate_index_list[new_vertex_index];
					geometry_vertex const *source_vertex = TAG_BLOCK_GET_ELEMENT(&lightmap_section->raw_vertices, source_vertex_index, geometry_vertex);
					geometry_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&lightmap_section->raw_vertices, source_vertex_count + new_vertex_index, geometry_vertex);

					csmemcpy(vertex, source_vertex, sizeof(geometry_vertex));
				}
			}
			else
			{
				wprintf(c_string_resource(3796).c_str());
				exit(-1);
			}
		}
		else
		{
			/* the slaves have added them already */
			source_vertex_count -= duplicate_index_list.size();
		}
		if ((unsigned long)lightmap_section->indices.count >= triangle_list.size())
		{
			void *indices = tag_block_get_address(&lightmap_section->indices);

			csmemcpy(indices, &triangle_list[0], triangle_list.size() * sizeof(word));
		}
		else
		{
			match_vassert(THIS_FILE, 1858, false, "lightmap_section->indices.count<triangle_list.size()?!");
		}
		SET_FLAG(section->section_info.section_lighting_flags, _geometry_section_has_lightmap_texcoords_bit, true);
		SET_FLAG(section->section_info.section_lighting_flags, _geometry_section_has_lightmap_incident_radiosity_bit, true);

		for (long vertex_index = 0; vertex_index < source_vertex_count; vertex_index++)
		{
			geometry_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&lightmap_section->raw_vertices, vertex_index, geometry_vertex);

			if (global_lightmap_control.role != _lightmap_role_merge)
			{
				vertex->primary_lightmap_incident_direction = initial_vertex_info[vertex_index].incident_direction;
			}
			vertex->primary_lightmap_texcoord.x = initial_vertex_info[vertex_index].texcoord.x / texture_bounds.x;
			vertex->primary_lightmap_texcoord.y = initial_vertex_info[vertex_index].texcoord.y / texture_bounds.y;
		}
		for (vertex_index = 0; vertex_index < duplicate_vertex_info.size(); vertex_index++)
		{
			geometry_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&lightmap_section->raw_vertices, vertex_index + source_vertex_count, geometry_vertex);

			if (global_lightmap_control.role != _lightmap_role_merge)
			{
				vertex->primary_lightmap_incident_direction = duplicate_vertex_info[vertex_index].incident_direction;
			}
			vertex->primary_lightmap_texcoord.x = duplicate_vertex_info[vertex_index].texcoord.x / texture_bounds.x;
			vertex->primary_lightmap_texcoord.y = duplicate_vertex_info[vertex_index].texcoord.y / texture_bounds.y;
		}
		SET_FLAG(section->section_info.geometry_compression_flags, _geometry_compression_secondary_texcoord_bit, true);
	}
}

void c_world_proxy::palettize()
{
	long final_format = _bitmap_format_p8;
	bitmap_group *rasterized_group = global_lightmap_control.editable_bitmap_group.get();
	bitmap_group *output_group = global_lightmap_control.output_bitmap_group.get();
	long bitmap_count = rasterized_group->bitmaps.count;

	match_assert(THIS_FILE, 1914, final_format==_bitmap_format_p8);
	for (long bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
	{
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1918, rasterized_group)->bitmaps, bitmap_index, bitmap_data);
		short output_data_index = bitmap_group_add_bitmap(output_group, bitmap->width, bitmap->height, 1, _bitmap_type_2d, final_format, 0);

		match_assert(THIS_FILE, 1921, output_data_index==bitmap_index);
		if (output_data_index != bitmap_index)
		{
			wprintf(c_string_resource(3796).c_str());
			exit(-1);
		}
	}

	{
		long section_count = m_structure_proxy->m_sections.size();

		for (long section_index = 0; section_index < section_count; section_index++)
		{
			c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

			if (section)
			{
				add_atlas_to_palette(section->m_lightmap->m_atlas, section_index, NULL, lightmap_cluster_is_unrasterized(section_index));
			}
		}
	}
	{
		long section_count = m_structure_proxy->m_render_model_sections.size();

		for (long section_index = 0; section_index < section_count; section_index++)
		{
			c_render_model_section_proxy *section = m_structure_proxy->m_render_model_sections[section_index];

			add_atlas_to_palette(section->m_lightmap->m_atlas, section_index, NULL, false);
		}
	}
	{
		long instance_count = m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

			if (instance && instance->m_lightmap && instance->m_lightmap->m_atlas && !instance->m_per_vertex)
			{
				add_atlas_to_palette(instance->m_lightmap->m_atlas, NONE, &instance->m_cluster_indices, instance->m_unrasterized);
			}
		}
	}

	unknown_palettes_added();

	long palette_count = m_palettes.size();
	for (long palette_index = 0; palette_index < palette_count; palette_index++)
	{
		c_palette_proxy *palette = &m_palettes[palette_index];

		palette->write_output_bitmaps(palette_index, false);
	}
	if (!m_unrasterized_palette.m_atlases.empty())
	{
		m_unrasterized_palette.write_output_bitmaps(palette_count, true);
	}
}

/* The name is a guess. */
inline bool cluster_bitvectors_overlap(long const *cluster_bitvector0, long const *cluster_bitvector1)
{
	bool overlap = false;

	for (long long_index = 0; long_index < 16; long_index++)
	{
		if (cluster_bitvector0[long_index] & cluster_bitvector1[long_index])
		{
			overlap = true;
			break;
		}
	}

	return overlap;
}

void c_world_proxy::build_geometry_buckets()
{
	real cluster_radius = BUCKET_CLUSTER_RADIUS;

	{
		long scenery_object_count = m_scenery_objects.size();

		for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
		{
			c_scenario_object_proxy *scenery_object = m_scenery_objects[scenery_object_index];

			if (scenery_object)
			{
				long nearby_clusters[16];
				long total_vertex_count = 0;
				long section_count = scenery_object->m_vertices.size();
				long section_num;
				long bucket_index = NONE;

				csmemset(nearby_clusters, 0, sizeof(nearby_clusters));
				for (section_num = 0; section_num < section_count; section_num++)
				{
					std::vector<s_per_vertex_lightmap_data, c_lightmap_allocator<s_per_vertex_lightmap_data > > *section_vertices = scenery_object->m_vertices[section_num];

					if (section_vertices)
					{
						s_scenario_object_section_bucket_data *new_bucket_data = new s_scenario_object_section_bucket_data();

						total_vertex_count += section_vertices->size();
						scenery_object->m_bucket_references.push_back(new_bucket_data);
					}
					else
					{
						scenery_object->m_bucket_references.push_back(NULL);
					}
				}

				short nearby_cluster_indices[k_maximum_clusters_near_object];
				long nearby_cluster_count = structure_clusters_in_sphere((short)scenery_object->m_cluster_index, &scenery_object->m_position, cluster_radius, k_maximum_clusters_near_object, nearby_cluster_indices, NULL);

				for (long cluster_num = 0; cluster_num < nearby_cluster_count; cluster_num++)
				{
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2076, nearby_clusters), nearby_cluster_indices[cluster_num], true);
				}

				long bucket_count = m_geometry_buckets.size();

				for (long search_index = 0; search_index < bucket_count; search_index++)
				{
					if (m_geometry_buckets[search_index].m_incident_direction_only == false
						&& cluster_bitvectors_overlap(m_geometry_buckets[search_index].m_cluster_bitvector, nearby_clusters)
						&& m_geometry_buckets[search_index].m_vertices.size() + total_vertex_count < MAXIMUM_VERTICES_PER_GEOMETRY_SECTION)
					{
						bucket_index = search_index;
						break;
					}
				}
				if (bucket_index == NONE)
				{
					c_bucket_proxy new_proxy;

					bucket_index = m_geometry_buckets.size();
					new_proxy.m_incident_direction_only = false;
					m_geometry_buckets.push_back(new_proxy);
				}

				c_bucket_proxy *bucket_proxy = &m_geometry_buckets[bucket_index];
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2112, bucket_proxy->m_cluster_bitvector), scenery_object->m_cluster_index, true);

				for (section_num = 0; section_num < section_count; section_num++)
				{
					std::vector<s_per_vertex_lightmap_data, c_lightmap_allocator<s_per_vertex_lightmap_data > > *section_vertices = scenery_object->m_vertices[section_num];

					if (section_vertices)
					{
						s_scenario_object_section_bucket_data *reference = scenery_object->m_bucket_references[section_num];
						long vertex_count = section_vertices->size();

						reference->bucket_index = bucket_index;
						reference->first_vertex_index = bucket_proxy->m_vertices.size();
						bucket_proxy->m_vertices.resize(bucket_proxy->m_vertices.size() + vertex_count);
						for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
						{
							s_per_vertex_lightmap_data const *rasterized_vertex = &(*section_vertices)[vertex_index];
							c_lightmap_vertex const *vertex = &scenery_object->m_intermediate_geometry->m_intermediate_vertices[rasterized_vertex->vertex_index];
							s_bucket_vertex *bucket_vertex;

							match_assert(THIS_FILE, 2134, vertex->m_section_vertex_index>=0 && vertex->m_section_vertex_index<vertex_count);
							bucket_vertex = &bucket_proxy->m_vertices[reference->first_vertex_index + vertex->m_section_vertex_index];
							bucket_vertex->has_color = true;
							bucket_vertex->color = rasterized_vertex->color;
							bucket_vertex->incident_direction = rasterized_vertex->incident_direction;
						}
					}
				}
			}
		}
	}

	long instance_count = m_instanced_geometries.size();
	long instance_index;
	std::vector<word, c_lightmap_allocator<word > > triangle_list;
	c_lightmap_section_vertices initial_vertex_info;
	c_lightmap_section_vertices duplicate_vertex_info;
	std::vector<long, c_lightmap_allocator<long > > duplicate_index_list;
	std::vector<c_texture_chart *, c_lightmap_allocator<c_texture_chart * > > charts;

	for (instance_index = 0; instance_index < instance_count; instance_index++)
	{
		c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

		if (instance && instance->m_definition_index != NONE)
		{
			long nearby_clusters[16];
			c_poop_definition_proxy const *definition = m_instanced_geometry_definitions[instance->m_definition_index];
			long bucket_index = NONE;
			long incident_direction_only = !instance->m_per_vertex;

			csmemset(nearby_clusters, 0, sizeof(nearby_clusters));
			triangle_list.resize(0);
			initial_vertex_info.resize(0);
			duplicate_vertex_info.resize(0);
			duplicate_index_list.resize(0);
			charts.resize(0);

			long definition_index = instance->m_definition_index;
			structure_instanced_geometry_instance const *geometry_instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance);
			structure_instanced_geometry_definition const *geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);
			geometry_section const *section = TAG_BLOCK_GET_ELEMENT(&geometry_definition->render_data, 0, geometry_section);

			instance->m_lightmap->build_vertices(&instance->m_transform, section->raw_vertices.count, &instance->m_incident_lights, &charts, &initial_vertex_info, &duplicate_vertex_info, &triangle_list, &duplicate_index_list);

			/* no instance is on a texture: the vertices are those of the section */
			if (!definition->m_has_per_pixel_instance)
			{
				long vertex_index;
				long vertex_count = definition->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices.size();
				s_textured_lightmap_vertex_info garbage;

				garbage.intermediate_vertex_index = 0;
				duplicate_vertex_info.resize(0);
				initial_vertex_info.resize(0);
				duplicate_vertex_info.reserve(vertex_count);
				initial_vertex_info.reserve(vertex_count);
				for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					initial_vertex_info.push_back(garbage);
				}
				for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					c_lightmap_vertex const *vertex = &definition->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices[vertex_index];

					initial_vertex_info[vertex->m_section_vertex_index].intermediate_vertex_index = vertex_index;
				}
			}

			long total_vertex_count = initial_vertex_info.size() + duplicate_vertex_info.size();
			short nearby_cluster_indices[k_maximum_clusters_near_object];
			long nearest_cluster_index = instance->m_cluster_indices.empty() ? 0 : instance->m_cluster_indices[0];
			long nearby_cluster_count = structure_clusters_in_sphere((short)nearest_cluster_index, &instance->m_transform.position, cluster_radius, k_maximum_clusters_near_object, nearby_cluster_indices, NULL);

			for (long cluster_num = 0; cluster_num < nearby_cluster_count; cluster_num++)
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2223, nearby_clusters), nearby_cluster_indices[cluster_num], true);
			}

			long bucket_count = m_geometry_buckets.size();

			for (long search_index = 0; search_index < bucket_count; search_index++)
			{
				if (m_geometry_buckets[search_index].m_incident_direction_only == incident_direction_only
					&& cluster_bitvectors_overlap(m_geometry_buckets[search_index].m_cluster_bitvector, nearby_clusters)
					&& m_geometry_buckets[search_index].m_vertices.size() + total_vertex_count < MAXIMUM_VERTICES_PER_GEOMETRY_SECTION)
				{
					bucket_index = search_index;
					break;
				}
			}
			if (bucket_index == NONE)
			{
				c_bucket_proxy new_proxy;

				bucket_index = m_geometry_buckets.size();
				new_proxy.m_incident_direction_only = incident_direction_only;
				m_geometry_buckets.push_back(new_proxy);
			}

			c_bucket_proxy *bucket_proxy = &m_geometry_buckets[bucket_index];
			long cluster_count = instance->m_cluster_indices.size();

			for (long cluster_num = 0; cluster_num < cluster_count; cluster_num++)
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2266, bucket_proxy->m_cluster_bitvector), instance->m_cluster_indices[cluster_num], true);
			}

			s_scenario_object_section_bucket_data *reference = &instance->m_bucket_reference;
			long initial_vertex_count = initial_vertex_info.size();
			long vertex_count = total_vertex_count;
			long vertex_index;

			reference->bucket_index = bucket_index;
			reference->first_vertex_index = bucket_proxy->m_vertices.size();
			bucket_proxy->m_vertices.resize(bucket_proxy->m_vertices.size() + vertex_count);

			/* only set, never read; the name is a guess */
			long unused_count = 0;

			if (instance->m_per_vertex)
			{
				for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					s_textured_lightmap_vertex_info const *vertex = vertex_index >= initial_vertex_count ? &duplicate_vertex_info[vertex_index - initial_vertex_count] : &initial_vertex_info[vertex_index];
					long intermediate_vertex_index = vertex->intermediate_vertex_index;
					c_lightmap_color_summer const *radiance = &instance->m_vertex_radiances[intermediate_vertex_index];
					c_incident_radiosity_summer const *incident_light = &instance->m_incident_lights[intermediate_vertex_index];
					s_bucket_vertex *bucket_vertex = &bucket_proxy->m_vertices[reference->first_vertex_index + vertex_index];

					radiance->get_output_color(&bucket_vertex->color);
					if (incident_light->is_valid())
					{
						incident_light->get_mean(&bucket_vertex->incident_direction);
					}
					else
					{
						real_vector3d transformed_normal;

						matrix4x3_transform_normal(&instance->m_transform, &definition->m_parameterized_geometry->m_intermediate_geometry->m_vertices[intermediate_vertex_index].m_normal, &transformed_normal);
						normalize3d(&transformed_normal);
						scale_vector3d(&transformed_normal, 0.5f, &bucket_vertex->incident_direction);
					}
				}
			}
			else
			{
				for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					s_textured_lightmap_vertex_info const *vertex = vertex_index >= initial_vertex_count ? &duplicate_vertex_info[vertex_index - initial_vertex_count] : &initial_vertex_info[vertex_index];
					s_bucket_vertex *bucket_vertex = &bucket_proxy->m_vertices[reference->first_vertex_index + vertex_index];

					bucket_vertex->has_color = false;
					bucket_vertex->incident_direction = vertex->incident_direction;
				}
			}
		}
	}
}

/* Without include_neighbors the colors of the clusters behind the portals do not count. */
void c_palette_proxy::build(bool sample_few_pixels, bool include_neighbors)
{
	long unused = 0;
	long y;
	long x;
	std::vector<byte, c_lightmap_allocator<byte > > rasterized_pixel_triples;
	std::vector<byte, c_lightmap_allocator<byte > > color_table;
	long atlas_count = m_atlases.size();
	long atlas_index;
	long maximum_component_count = 0;
	long neighbor_clusters[16];

	color_table.resize(3 * k_colors_per_palette, 0);
	for (atlas_index = 0; atlas_index < atlas_count; atlas_index++)
	{
		bitmap_group *rasterized_group = global_lightmap_control.editable_bitmap_group.get();
		long bitmap_index = m_atlases[atlas_index]->m_bitmap_index;
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2545, rasterized_group)->bitmaps, bitmap_index, bitmap_data);

		maximum_component_count += bitmap->width * bitmap->height * 3;
	}

	if (include_neighbors && !sample_few_pixels)
	{
		structure_bsp *bsp = global_structure_bsp_get();

		csmemset(neighbor_clusters, 0, sizeof(neighbor_clusters));

		long cluster_index;
		std::vector<long, c_lightmap_allocator<long > > cluster_vector;

		cluster_vector.push_back(0);
		for (cluster_index = 0; cluster_index < bsp->clusters.count; cluster_index++)
		{
			cluster_vector[0] = cluster_index;
			if (has_cluster(&cluster_vector))
			{
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2567, bsp)->clusters, cluster_index, structure_cluster);
				long portal_count = cluster->portal_indices.count;

				for (long portal_num = 0; portal_num < portal_count; portal_num++)
				{
					short portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2575, cluster)->portal_indices, portal_num, short);
					cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2576, bsp)->cluster_portals, portal_index, cluster_portal);
					long neighbor_cluster_index = portal->cluster_indices[0] == cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

					cluster_vector[0] = neighbor_cluster_index;
					if (!has_cluster(&cluster_vector)
						&& global_lightmap_control.world_proxy->m_structure_proxy->m_sections[neighbor_cluster_index]
						&& global_lightmap_control.world_proxy->m_structure_proxy->m_sections[neighbor_cluster_index]->m_lightmap
						&& global_lightmap_control.world_proxy->m_structure_proxy->m_sections[neighbor_cluster_index]->m_lightmap->m_atlas
						&& !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2585, neighbor_clusters), neighbor_cluster_index))
					{
						c_texture_atlas const *atlas = global_lightmap_control.world_proxy->m_structure_proxy->m_sections[neighbor_cluster_index]->m_lightmap->m_atlas;

						BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2588, neighbor_clusters), neighbor_cluster_index, true);

						bitmap_group *rasterized_group = global_lightmap_control.editable_bitmap_group.get();
						long bitmap_index = atlas->m_bitmap_index;
						bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2592, rasterized_group)->bitmaps, bitmap_index, bitmap_data);

						maximum_component_count += bitmap->width * bitmap->height * 3;
					}
				}
			}
		}
	}

	rasterized_pixel_triples.reserve(maximum_component_count);
	for (atlas_index = 0; atlas_index < atlas_count; atlas_index++)
	{
		bitmap_group *rasterized_group = global_lightmap_control.editable_bitmap_group.get();
		long bitmap_index = m_atlases[atlas_index]->m_bitmap_index;
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2607, rasterized_group)->bitmaps, bitmap_index, bitmap_data);
		unsigned long const *pixel = (unsigned long const *)bitmap_2d_address(bitmap, 0, 0, 0);

		for (y = 0; y < bitmap->height; y++)
		{
			for (x = 0; x < bitmap->width; x++)
			{
				if (*pixel >> 24 == 0xFF)
				{
					rasterized_pixel_triples.push_back((byte)((*pixel >> 16) & 0xFF));
					rasterized_pixel_triples.push_back((byte)((*pixel >> 8) & 0xFF));
					rasterized_pixel_triples.push_back((byte)((*pixel) & 0xFF));
				}
				if (sample_few_pixels && rasterized_pixel_triples.size() > 64)
				{
					x = bitmap->width;
					y = bitmap->height;
					atlas_index = atlas_count;
				}
				pixel++;
			}
		}
	}

	if (include_neighbors && !sample_few_pixels)
	{
		structure_bsp *bsp = global_structure_bsp_get();

		for (long cluster_index = 0; cluster_index < bsp->clusters.count; cluster_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2643, neighbor_clusters), cluster_index))
			{
				c_texture_atlas const *atlas = global_lightmap_control.world_proxy->m_structure_proxy->m_sections[cluster_index]->m_lightmap->m_atlas;
				bitmap_group *rasterized_group = global_lightmap_control.editable_bitmap_group.get();
				long bitmap_index = atlas->m_bitmap_index;
				bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2648, rasterized_group)->bitmaps, bitmap_index, bitmap_data);
				unsigned long const *pixel = (unsigned long const *)bitmap_2d_address(bitmap, 0, 0, 0);

				for (y = 0; y < bitmap->height; y++)
				{
					for (x = 0; x < bitmap->width; x++)
					{
						if (*pixel >> 24 == 0xFF)
						{
							rasterized_pixel_triples.push_back((byte)((*pixel >> 16) & 0xFF));
							rasterized_pixel_triples.push_back((byte)((*pixel >> 8) & 0xFF));
							rasterized_pixel_triples.push_back((byte)((*pixel) & 0xFF));
						}
						if (sample_few_pixels && rasterized_pixel_triples.size() > 64)
						{
							x = bitmap->width;
							y = bitmap->height;
							atlas_index = atlas_count;
						}
						pixel++;
					}
				}
			}
		}
		wprintf(c_string_resource(2870).c_str());
	}

	/* the quantizer needs something: shades of gray */
	if (rasterized_pixel_triples.empty())
	{
		for (long component_index = 0; component_index < k_minimum_color_components; component_index += 3)
		{
			rasterized_pixel_triples.push_back((byte)((component_index / 3) & 0xFF));
			rasterized_pixel_triples.push_back((byte)((component_index / 3) & 0xFF));
			rasterized_pixel_triples.push_back((byte)((component_index / 3) & 0xFF));
		}
	}
	match_assert(THIS_FILE, 2692, !rasterized_pixel_triples.empty());
	while (rasterized_pixel_triples.size() < k_minimum_color_components)
	{
		rasterized_pixel_triples.insert(rasterized_pixel_triples.end(), rasterized_pixel_triples.begin(), rasterized_pixel_triples.end());
	}

	initnet(&rasterized_pixel_triples[0], rasterized_pixel_triples.size(), 1);
	learn();
	unbiasnet();
	writecolourmap(&color_table[0]);
	m_colors.resize(k_colors_per_palette);

	unsigned long *color = &m_colors[0];

	for (long color_index = 0; color_index < k_colors_per_palette; color_index++)
	{
		unsigned long pixel = 0xFF000000 | color_table[3 * color_index] << 16 | color_table[3 * color_index + 1] << 8 | color_table[3 * color_index + 2];

		*color++ = pixel;
	}
	inxbuild();
}

void c_palette_proxy::build_and_get_errors(std::vector<real, c_lightmap_allocator<real > > *errors)
{
	long atlas_count = m_atlases.size();

	build(false, false);
	errors->clear();
	for (long atlas_index = 0; atlas_index < atlas_count; atlas_index++)
	{
		bitmap_group *rasterized_group = global_lightmap_control.editable_bitmap_group.get();
		long bitmap_index = m_atlases[atlas_index]->m_bitmap_index;
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3126, rasterized_group)->bitmaps, bitmap_index, bitmap_data);
		real error_squared = 0.0f;
		long pixel_count = 0;

		for (long y = 0; y < bitmap->height; y++)
		{
			for (long x = 0; x < bitmap->width; x++)
			{
				unsigned long pixel = *(unsigned long const *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);

				if (pixel >> 24 == 0xFF)
				{
					real_rgb_color actual_color;
					real_rgb_color palette_color;
					byte color_index = (byte)inxsearch((pixel >> 16) & 0xFF, (pixel >> 8) & 0xFF, pixel & 0xFF);

					pixel32_to_real_rgb_color(pixel, &actual_color);
					pixel32_to_real_rgb_color(m_colors[color_index], &palette_color);
					scale_vector3d((real_vector3d *)&actual_color, 256.0f, (real_vector3d *)&actual_color);
					scale_vector3d((real_vector3d *)&palette_color, 256.0f, (real_vector3d *)&palette_color);

					real difference_squared = distance_squared3d((real_point3d *)&actual_color, (real_point3d *)&palette_color);

					error_squared += difference_squared;
					pixel_count++;
				}
			}
		}

		real atlas_error = (real)(sqrt(error_squared) / pixel_count);

		errors->push_back(atlas_error);
	}
}

void c_palette_proxy::write_output_bitmaps(long palette_index, bool sample_few_pixels)
{
	long atlas_count = m_atlases.size();

	if (global_lightmap_control.smooth_palettes_with_neighbors)
	{
		build(sample_few_pixels, true);
	}
	else
	{
		build(sample_few_pixels, false);
	}
	for (long atlas_index = 0; atlas_index < atlas_count; atlas_index++)
	{
		bitmap_group *rasterized_group = global_lightmap_control.editable_bitmap_group.get();
		bitmap_group *output_group = global_lightmap_control.output_bitmap_group.get();
		long bitmap_index = m_atlases[atlas_index]->m_bitmap_index;
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3222, rasterized_group)->bitmaps, bitmap_index, bitmap_data);
		bitmap_data *output_bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3223, output_group)->bitmaps, bitmap_index, bitmap_data);

		m_atlases[atlas_index]->m_palette_index = palette_index;
		for (long y = 0; y < bitmap->height; y++)
		{
			for (long x = 0; x < bitmap->width; x++)
			{
				unsigned long pixel = *(unsigned long const *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);
				byte *output_pixel = (byte *)bitmap_2d_address(output_bitmap, (short)x, (short)y, 0);

				if (pixel >> 24 == 0xFF)
				{
					byte color_index = (byte)inxsearch((pixel >> 16) & 0xFF, (pixel >> 8) & 0xFF, pixel & 0xFF);

					*output_pixel = color_index;
				}
				else
				{
					*output_pixel = UNSIGNED_CHAR_MAX;
				}
			}
		}
		SET_FLAG(output_bitmap->flags, _bitmap_swizzled_bit, true);
	}
}

/* The atlas goes to the palette that it makes least worse, or to a new one. */
void c_world_proxy::add_atlas_to_palette(c_texture_atlas *atlas, long cluster_index, std::vector<long, c_lightmap_allocator<long > > *cluster_indices, bool unrasterized)
{
	if (unrasterized)
	{
		m_unrasterized_palette.m_atlases.push_back(atlas);
	}
	else
	{
		long palette_proxy_count = m_palettes.size();
		long palette_index;
		long best_palette_proxy_index = NONE;
		real best_error_increase = REAL_MAX;
		long const maximum_palette_count = k_maximum_section_palettes - 1;
		real const maximum_error_increase = 0.01f;
		real lonesome_error = 0.0f;

		{
			c_palette_proxy proxy;
			std::vector<real, c_lightmap_allocator<real > > errors;

			proxy.m_atlases.push_back(atlas);
			proxy.build_and_get_errors(&errors);
			lonesome_error = errors[0];
		}
		for (palette_index = 0; palette_index < palette_proxy_count; palette_index++)
		{
			c_palette_proxy *palette = &m_palettes[palette_index];

			if (!cluster_indices || palette->has_cluster(cluster_indices) || palette_index == palette_proxy_count - 1 && best_palette_proxy_index == NONE)
			{
				std::vector<real, c_lightmap_allocator<real > > current_errors;

				palette->m_atlases.push_back(atlas);
				palette->build_and_get_errors(&current_errors);
				palette->m_errors.push_back(lonesome_error);
				real error_increase = get_maximum_error_increase(&palette->m_errors, &current_errors);
				palette->m_errors.pop_back();
				palette->m_atlases.pop_back();
				if (error_increase < best_error_increase)
				{
					best_palette_proxy_index = palette_index;
					best_error_increase = error_increase;
				}
			}
		}
		match_assert(THIS_FILE, 2911, !palette_proxy_count || best_palette_proxy_index!=NONE);

		if (palette_proxy_count >= maximum_palette_count || best_error_increase <= maximum_error_increase)
		{
			c_palette_proxy *palette = &m_palettes[best_palette_proxy_index];

			if (cluster_index != NONE)
			{
				palette->m_cluster_indices.push_back(cluster_index);
			}
			palette->m_atlases.push_back(atlas);
			palette->m_errors.push_back(lonesome_error);
		}
		else
		{
			m_palettes.push_back(c_palette_proxy());

			c_palette_proxy *palette = &m_palettes[m_palettes.size() - 1];
			if (cluster_index != NONE)
			{
				palette->m_cluster_indices.push_back(cluster_index);
			}
			palette->m_atlases.push_back(atlas);
			palette->m_errors.push_back(lonesome_error);
		}
	}
}

/* does nothing in this build; the name is a guess */
void c_world_proxy::unknown_palettes_added()
{
}

void c_scenario_object_proxy::rasterize(long *progress, long progress_total)
{
	long section_count = m_sections.size();

	for (long section_num = 0; section_num < section_count; section_num++)
	{
		s_scenario_object_section_info const *section = &m_sections[section_num];
		c_section_proxy *lightmap = m_lightmaps[section_num];
		std::vector<s_per_vertex_lightmap_data, c_lightmap_allocator<s_per_vertex_lightmap_data > > *vertices = m_vertices[section_num];
		long section_index = section->section_index;

		if (lightmap && vertices)
		{
			long vertex_count = m_intermediate_geometry->m_intermediate_vertices.size();
			long vertex_index;
			long *inside_bsp_bitvector = new long[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_VERTICES_PER_GEOMETRY_SECTION)];
			std::vector<long, c_lightmap_allocator<long > > vertex_indices_to_vertex_data_indices(m_intermediate_geometry->m_intermediate_vertices.size(), NONE);
			real *best_distances = new real[MAXIMUM_VERTICES_PER_GEOMETRY_SECTION];
			long *best_distance_indices = new long[MAXIMUM_VERTICES_PER_GEOMETRY_SECTION];
			bool rasterize_vertices = false;

			match_assert(THIS_FILE, 3287, inside_bsp_bitvector);
			match_assert(THIS_FILE, 3288, best_distances);
			match_assert(THIS_FILE, 3289, best_distance_indices);
			/* of several slaves only the first lights the vertices of the objects */
			if (global_lightmap_control.slave_index == NONE)
			{
				rasterize_vertices = true;
			}
			else if (global_lightmap_control.slave_index == 0)
			{
				rasterize_vertices = true;
			}

			if (rasterize_vertices)
			{
				bool unrasterized = lightmap_cluster_is_unrasterized(m_cluster_index);

				activate_section_grids(section_num);
				csmemset(inside_bsp_bitvector, 0, BIT_VECTOR_SIZE_IN_BYTES(MAXIMUM_VERTICES_PER_GEOMETRY_SECTION));
				for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					c_lightmap_vertex const *intermediate_vertex = &m_intermediate_geometry->m_intermediate_vertices[vertex_index];
					c_lightmap_mesh_vertex const *vertex = &m_intermediate_geometry->m_vertices[vertex_index];

					if (intermediate_vertex->m_section_index == section_index)
					{
						s_per_vertex_lightmap_data data;
						real_rgb_radiance radiance;
						real_linear_rgb_color degamma_color;
						long vertex_data_index = vertices->size();

						data.vertex_index = vertex_index;

						bool outside_geometry = lightmap_point_is_outside_geometry(&vertex->m_position, &vertex->m_normal, &vertex->m_normal);

						BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3332, inside_bsp_bitvector), vertex_data_index, outside_geometry);
						best_distance_indices[vertex_data_index] = NONE;
						best_distances[vertex_data_index] = 1024.0f;
						if (!unrasterized)
						{
							real_point3d offset_position;
							real_vector3d i_r_v;
							real_xyz_radiance radiance_xyz;

							point_from_line3d(&vertex->m_position, &vertex->m_normal, SURFACE_OFFSET, &offset_position);
							compute_light_value(NONE, &offset_position, &vertex->m_normal, &vertex->m_normal, &radiance, true, &i_r_v);

							long vertex_indices[k_vertices_per_triangle_count] = { vertex_index, NONE, NONE };
							real vertex_scales[k_vertices_per_triangle_count] = { 1.0f, 0.0f, 0.0f };

							rgb_radiance_to_xyz(&radiance, &radiance_xyz);
							if (global_lightmap_control.current_proxy)
							{
								global_lightmap_control.current_proxy->add_light_sample(&i_r_v, radiance_xyz.y, vertex_indices, vertex_scales);
							}
							if (intermediate_vertex->m_material_index != NONE)
							{
								c_lightmap_material const *material = &((c_lightmap_geometry *)m_intermediate_geometry)->m_materials[intermediate_vertex->m_material_index];

								if (material->m_foliage_scale > 0.0f)
								{
									real_vector3d other_normal;
									real_rgb_radiance other_radiance;

									negate_vector3d(&vertex->m_normal, &other_normal);
									point_from_line3d(&vertex->m_position, &other_normal, SURFACE_OFFSET, &offset_position);
									compute_light_value(NONE, &offset_position, &other_normal, &other_normal, &other_radiance, true, &i_r_v);
									radiance.red = (1.0f - material->m_foliage_scale) * radiance.red + other_radiance.red * material->m_foliage_scale;
									radiance.green = (1.0f - material->m_foliage_scale) * radiance.green + other_radiance.green * material->m_foliage_scale;
									radiance.blue = (1.0f - material->m_foliage_scale) * radiance.blue + other_radiance.blue * material->m_foliage_scale;
								}
							}
						}
						else
						{
							radiance.red = radiance.green = radiance.blue = 0.0f;
						}
						radiance_to_output_color(&radiance, &degamma_color);
						color_regamma(&degamma_color, &data.color);
						data.color.red = PIN(data.color.red, 0.0f, 1.0f);
						data.color.green = PIN(data.color.green, 0.0f, 1.0f);
						data.color.blue = PIN(data.color.blue, 0.0f, 1.0f);
						if (m_incident_lights[vertex_index].is_valid())
						{
							m_incident_lights[vertex_index].get_mean(&data.incident_direction);
						}
						else
						{
							scale_vector3d(&vertex->m_normal, 0.5f, &data.incident_direction);
						}
						match_assert(THIS_FILE, 3420, vertex_data_index<MAXIMUM_VERTICES_PER_GEOMETRY_SECTION);
						vertex_indices_to_vertex_data_indices[vertex_index] = vertex_data_index;
						vertices->push_back(data);
						++*progress;
						lightmap_progress_update(*progress, progress_total);
					}
				}

				/* a vertex that is inside of something gets the color of the nearest vertex of its triangles that is not */
				if (!unrasterized)
				{
					long triangle_count = m_intermediate_geometry->m_triangles.size();

					for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
					{
						c_lightmap_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[triangle_index];
						c_lightmap_mesh_triangle const *triangle = &m_intermediate_geometry->m_mesh_triangles[triangle_index];

						if (intermediate_triangle->m_section_index == section_index)
						{
							for (long corner_index = 0; corner_index < k_vertices_per_triangle_count; corner_index++)
							{
								long vertex_index = triangle->m_vertex_indices[corner_index];
								c_lightmap_vertex const *intermediate_vertex = &m_intermediate_geometry->m_intermediate_vertices[vertex_index];
								c_lightmap_mesh_vertex const *vertex = &m_intermediate_geometry->m_vertices[vertex_index];
								long vertex_data_index = vertex_indices_to_vertex_data_indices[vertex_index];

								if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 3454, inside_bsp_bitvector), vertex_data_index))
								{
									for (long other_corner_index = 0; other_corner_index < k_vertices_per_triangle_count; other_corner_index++)
									{
										if (other_corner_index != corner_index)
										{
											long other_vertex_index = triangle->m_vertex_indices[other_corner_index];
											c_lightmap_vertex const *other_intermediate_vertex = &m_intermediate_geometry->m_intermediate_vertices[other_vertex_index];
											c_lightmap_mesh_vertex const *other_vertex = &m_intermediate_geometry->m_vertices[other_vertex_index];
											long other_vertex_data_index = vertex_indices_to_vertex_data_indices[other_vertex_index];

											if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 3468, inside_bsp_bitvector), other_vertex_data_index))
											{
												real distance = distance3d(&other_vertex->m_position, &vertex->m_position);

												if (distance < best_distances[vertex_data_index])
												{
													best_distances[vertex_data_index] = distance;
													best_distance_indices[vertex_data_index] = other_vertex_data_index;
												}
											}
										}
									}
								}
							}
						}
					}
					for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
					{
						c_lightmap_vertex const *intermediate_vertex = &m_intermediate_geometry->m_intermediate_vertices[vertex_index];

						if (intermediate_vertex->m_section_index == section_index)
						{
							long vertex_data_index = vertex_indices_to_vertex_data_indices[vertex_index];

							if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 3496, inside_bsp_bitvector), vertex_data_index))
							{
								long nearest_vertex_index = best_distance_indices[vertex_data_index];

								if (nearest_vertex_index != NONE)
								{
									(*vertices)[vertex_data_index].color = (*vertices)[nearest_vertex_index].color;
									(*vertices)[vertex_data_index].incident_direction = (*vertices)[nearest_vertex_index].incident_direction;
								}
							}
						}
					}
				}
			}
			delete[] inside_bsp_bitvector;
			delete[] best_distances;
			delete[] best_distance_indices;
		}
	}
	activate_default_grids();
	global_lightmap_control.current_proxy = NULL;
}

void c_scenario_object_proxy::write_to_tag(lightmap_scenery_object_info *info, lightmap_bucket_reference *bucket_reference)
{
	long render_model_section_count = m_render_model_section_count;
	long section_index;
	long section_count = m_sections.size();
	long section_num;

	if (!tag_block_resize(&bucket_reference->section_offsets, render_model_section_count))
	{
		match_vassert(THIS_FILE, 3617, false, "c_scenario_object_proxy::write_to_tag - tag_block_resize failed");
	}
	for (section_index = 0; section_index < render_model_section_count; section_index++)
	{
		short *section_offset = TAG_BLOCK_GET_ELEMENT(&bucket_reference->section_offsets, section_index, short);

		*section_offset = NONE;
	}
	for (section_num = 0; section_num < section_count; section_num++)
	{
		s_scenario_object_section_info const *section = &m_sections[section_num];
		long section_index = section->section_index;
		short *section_offset = TAG_BLOCK_GET_ELEMENT(&bucket_reference->section_offsets, section_index, short);
		s_scenario_object_section_bucket_data const *reference = m_bucket_references[section_num];

		if (reference)
		{
			bucket_reference->bucket_index = (word)reference->bucket_index;
			*section_offset = (short)reference->first_vertex_index;
		}
		else
		{
			*section_offset = NONE;
		}
	}
	info->object_identifier = m_object_identifier;
	info->render_model_checksum = m_render_model_checksum;
}

void c_structure_proxy::add_light_sample(real_vector3d const *incident_direction, real luminance, long const *vertex_indices, real const *weights)
{
	for (long index = 0; index < k_vertices_per_triangle_count; index++)
	{
		if (vertex_indices[index] != NONE && weights[index] > _real_epsilon)
		{
			m_incident_lights[vertex_indices[index]].add(incident_direction, luminance * weights[index]);
		}
	}
}

void c_poop_instance_proxy::add_light_sample(real_vector3d const *incident_direction, real luminance, long const *vertex_indices, real const *weights)
{
	for (long index = 0; index < k_vertices_per_triangle_count; index++)
	{
		if (vertex_indices[index] != NONE && weights[index] > _real_epsilon)
		{
			m_incident_lights[vertex_indices[index]].add(incident_direction, luminance * weights[index]);
		}
	}
}

static bool vertex_is_ours(long *vertex_counter)
{
	bool result = false;

	++*vertex_counter;
	if (global_lightmap_control.role != _lightmap_role_slave || *vertex_counter % global_lightmap_control.slave_count == global_lightmap_control.slave_index)
	{
		result = true;
	}

	return result;
}

/* The slaves share the work: every one takes the points whose number fits. */
void c_poop_instance_proxy::rasterize_vertices(long *vertex_counter)
{
	c_poop_definition_proxy *definition = global_lightmap_control.world_proxy->m_instanced_geometry_definitions[m_definition_index];
	c_lightmap_geometry *geometry = definition->m_parameterized_geometry->m_intermediate_geometry;
	bool unrasterized = true;
	long cluster_count = m_cluster_indices.size();

	for (long cluster_num = 0; cluster_num < cluster_count; cluster_num++)
	{
		if (!lightmap_cluster_is_unrasterized(m_cluster_indices[cluster_num]))
		{
			unrasterized = false;
			break;
		}
	}

	long vertex_count = geometry->m_intermediate_vertices.size();
	for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		c_lightmap_vertex const *intermediate_vertex = &geometry->m_intermediate_vertices[vertex_index];
		c_lightmap_mesh_vertex const *vertex = &geometry->m_vertices[vertex_index];
		real_point3d worldspace_point;
		real_vector3d worldspace_normal;

		matrix4x3_transform_point(&m_transform, &vertex->m_position, &worldspace_point);
		matrix4x3_transform_normal(&m_transform, &vertex->m_normal, &worldspace_normal);
		normalize3d(&worldspace_normal);
		if (!unrasterized)
		{
			if (vertex_is_ours(vertex_counter))
			{
				real_point3d offset_position;

				point_from_line3d(&worldspace_point, &worldspace_normal, SURFACE_OFFSET, &offset_position);

				bool outside_geometry = lightmap_point_is_outside_geometry(&offset_position, &worldspace_normal, &worldspace_normal);

				if (outside_geometry)
				{
					real_vector3d i_r_v;
					real_rgb_radiance radiance;
					real_xyz_radiance radiance_xyz;

					compute_light_value(NONE, &offset_position, &worldspace_normal, &worldspace_normal, &radiance, true, &i_r_v);

					long vertex_indices[k_vertices_per_triangle_count] = { vertex_index, NONE, NONE };
					real vertex_scales[k_vertices_per_triangle_count] = { 1.0f, 0.0f, 0.0f };

					rgb_radiance_to_xyz(&radiance, &radiance_xyz);
					if (global_lightmap_control.current_proxy)
					{
						add_light_sample(&i_r_v, radiance_xyz.y, vertex_indices, vertex_scales);
					}
					if (intermediate_vertex->m_material_index != NONE)
					{
						c_lightmap_material const *material = &((c_lightmap_geometry *)geometry)->m_materials[intermediate_vertex->m_material_index];

						if (material->m_foliage_scale > 0.0f)
						{
							real_vector3d other_normal;
							real_rgb_radiance other_radiance;

							negate_vector3d(&worldspace_normal, &other_normal);
							point_from_line3d(&worldspace_point, &other_normal, SURFACE_OFFSET, &offset_position);
							compute_light_value(NONE, &offset_position, &other_normal, &other_normal, &other_radiance, true, &i_r_v);
							radiance.red = (1.0f - material->m_foliage_scale) * radiance.red + other_radiance.red * material->m_foliage_scale;
							radiance.green = (1.0f - material->m_foliage_scale) * radiance.green + other_radiance.green * material->m_foliage_scale;
							radiance.blue = (1.0f - material->m_foliage_scale) * radiance.blue + other_radiance.blue * material->m_foliage_scale;
						}
					}
					m_vertex_radiances[vertex_index].add(&radiance, 1.0f);
				}
				else
				{
					real_rgb_radiance garbage = { 1.0f, 1.0f, 1.0f };

					m_vertex_radiances[vertex_index].add(&garbage, -1.0f);
				}
			}
		}
	}

	/* the middle of every edge counts for both of its vertices */
	if (!unrasterized)
	{
		long edge_count = geometry->m_edges.size();

		for (long edge_index = 0; edge_index < edge_count; edge_index++)
		{
			if (vertex_is_ours(vertex_counter))
			{
				c_lightmap_edge const *edge = &geometry->m_edges[edge_index];
				c_lightmap_vertex const *intermediate_vertex = &geometry->m_intermediate_vertices[edge->m_vertex_indices[0]];
				real_point3d midpoint;
				real_vector3d midnormal;
				real_point3d offset_position;

				add_vectors3d((real_vector3d const *)&geometry->m_vertices[edge->m_vertex_indices[0]].m_position, (real_vector3d const *)&geometry->m_vertices[edge->m_vertex_indices[1]].m_position, (real_vector3d *)&midpoint);
				scale_vector3d((real_vector3d *)&midpoint, 0.5f, (real_vector3d *)&midpoint);
				add_vectors3d(&geometry->m_vertices[edge->m_vertex_indices[0]].m_normal, &geometry->m_vertices[edge->m_vertex_indices[1]].m_normal, &midnormal);
				scale_vector3d(&midnormal, 0.5f, &midnormal);
				matrix4x3_transform_point(&m_transform, &midpoint, &midpoint);
				matrix4x3_transform_normal(&m_transform, &midnormal, &midnormal);
				normalize3d(&midnormal);
				point_from_line3d(&midpoint, &midnormal, SURFACE_OFFSET, &offset_position);

				bool outside_geometry = lightmap_point_is_outside_geometry(&offset_position, &midnormal, &midnormal);

				if (outside_geometry)
				{
					real_vector3d i_r_v;
					real_rgb_radiance radiance;
					real_xyz_radiance radiance_xyz;

					compute_light_value(NONE, &offset_position, &midnormal, &midnormal, &radiance, true, &i_r_v);

					long vertex_indices[k_vertices_per_triangle_count] = { edge->m_vertex_indices[0], edge->m_vertex_indices[1], NONE };
					real vertex_scales[k_vertices_per_triangle_count] = { 0.5f, 0.5f, 0.0f };

					rgb_radiance_to_xyz(&radiance, &radiance_xyz);
					if (global_lightmap_control.current_proxy)
					{
						add_light_sample(&i_r_v, radiance_xyz.y, vertex_indices, vertex_scales);
					}
					if (intermediate_vertex->m_material_index != NONE)
					{
						c_lightmap_material const *material = &((c_lightmap_geometry *)geometry)->m_materials[intermediate_vertex->m_material_index];

						if (material->m_foliage_scale > 0.0f)
						{
							real_vector3d other_normal;
							real_rgb_radiance other_radiance;

							negate_vector3d(&midnormal, &other_normal);
							point_from_line3d(&midpoint, &other_normal, SURFACE_OFFSET, &offset_position);
							compute_light_value(NONE, &offset_position, &other_normal, &other_normal, &other_radiance, true, &i_r_v);
							radiance.red = (1.0f - material->m_foliage_scale) * radiance.red + other_radiance.red * material->m_foliage_scale;
							radiance.green = (1.0f - material->m_foliage_scale) * radiance.green + other_radiance.green * material->m_foliage_scale;
							radiance.blue = (1.0f - material->m_foliage_scale) * radiance.blue + other_radiance.blue * material->m_foliage_scale;
						}
					}
					if (m_vertex_radiances[edge->m_vertex_indices[0]].is_invalid())
					{
						m_vertex_radiances[edge->m_vertex_indices[0]].clear();
					}
					m_vertex_radiances[edge->m_vertex_indices[0]].add(&radiance, 0.5f);
					if (m_vertex_radiances[edge->m_vertex_indices[1]].is_invalid())
					{
						m_vertex_radiances[edge->m_vertex_indices[1]].clear();
					}
					m_vertex_radiances[edge->m_vertex_indices[1]].add(&radiance, 0.5f);
				}
			}
		}
	}
}

void c_scenario_object_proxy::add_light_sample(real_vector3d const *incident_direction, real luminance, long const *vertex_indices, real const *weights)
{
	for (long index = 0; index < k_vertices_per_triangle_count; index++)
	{
		if (vertex_indices[index] != NONE && weights[index] > _real_epsilon)
		{
			m_incident_lights[vertex_indices[index]].add(incident_direction, luminance * weights[index]);
		}
	}
}

/* The first pass gives a vertex the light of all vertices that are the same, the second gives it back to them. */
static void share_incident_light(c_lightmap_geometry const *geometry, c_vertex_incident_lights *incident_lights, long *bitvector_bits, long vertex_index, long pass)
{
	c_vertex_incident_lights &lights = *incident_lights;
	long edge_count = geometry->m_edges.size();

	if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4569, bitvector_bits), vertex_index))
	{
		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4571, bitvector_bits), vertex_index, true);
		for (long edge_index = 0; edge_index < edge_count; edge_index++)
		{
			c_lightmap_edge const *edge = &geometry->m_edges[edge_index];

			if (edge->m_shared_edge_index != NONE)
			{
				for (long side_index = 0; side_index < k_vertices_per_edge_count; side_index++)
				{
					if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4585, bitvector_bits), edge->m_vertex_indices[side_index]))
					{
						if (pass == 0)
						{
							if (geometry->vertices_match(edge->m_vertex_indices[side_index], vertex_index))
							{
								lights[vertex_index].add(&lights[edge->m_vertex_indices[side_index]]);
								BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4592, bitvector_bits), edge->m_vertex_indices[side_index], true);
							}
						}
						else if (pass == 1)
						{
							if (geometry->vertices_match(edge->m_vertex_indices[side_index], vertex_index))
							{
								lights[edge->m_vertex_indices[side_index]] = lights[vertex_index];
								BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4605, bitvector_bits), edge->m_vertex_indices[side_index], true);
							}
						}
					}
				}
			}
		}
	}
}

/* A vertex that is inside of something gets the light of the nearest vertex of its triangles that is not. */
static void fill_invalid_geometry_vertices(c_lightmap_geometry const *geometry, c_vertex_radiances *radiances, c_vertex_incident_lights *incident_lights)
{
	long vertex_count = geometry->m_intermediate_vertices.size();
	long vertex_index;

	match_assert(THIS_FILE, 4662, vertex_count);

	c_vertex_radiances &color_summers = *radiances;
	c_vertex_incident_lights &radiosity_summers = *incident_lights;
	long *inside_bsp_bitvector = NULL;
	real *best_distances = NULL;
	long *best_distance_indices = NULL;

	try
	{
		inside_bsp_bitvector = new long[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_VERTICES_PER_GEOMETRY_SECTION)];
		best_distances = new real[MAXIMUM_VERTICES_PER_GEOMETRY_SECTION];
		best_distance_indices = new long[MAXIMUM_VERTICES_PER_GEOMETRY_SECTION];
		match_assert(THIS_FILE, 4676, inside_bsp_bitvector);
		match_assert(THIS_FILE, 4677, best_distances);
		match_assert(THIS_FILE, 4678, best_distance_indices);
		csmemset(inside_bsp_bitvector, 0, BIT_VECTOR_SIZE_IN_BYTES(MAXIMUM_VERTICES_PER_GEOMETRY_SECTION));

		for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			if (!color_summers[vertex_index].is_invalid())
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4686, inside_bsp_bitvector), vertex_index, true);
			}
			best_distance_indices[vertex_index] = NONE;
			best_distances[vertex_index] = 1048576.0f;
		}

		long triangle_count = geometry->m_triangles.size();
		for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			c_lightmap_triangle const *intermediate_triangle = &geometry->m_triangles[triangle_index];
			c_lightmap_mesh_triangle const *triangle = &geometry->m_mesh_triangles[triangle_index];

			for (long corner_index = 0; corner_index < k_vertices_per_triangle_count; corner_index++)
			{
				long corner_vertex_index = triangle->m_vertex_indices[corner_index];
				c_lightmap_vertex const *intermediate_vertex = &geometry->m_intermediate_vertices[corner_vertex_index];
				c_lightmap_mesh_vertex const *vertex = &geometry->m_vertices[corner_vertex_index];

				if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4710, inside_bsp_bitvector), corner_vertex_index))
				{
					for (long other_corner_index = 0; other_corner_index < k_vertices_per_triangle_count; other_corner_index++)
					{
						if (other_corner_index != corner_index)
						{
							long other_vertex_index = triangle->m_vertex_indices[other_corner_index];
							c_lightmap_vertex const *other_intermediate_vertex = &geometry->m_intermediate_vertices[other_vertex_index];
							c_lightmap_mesh_vertex const *other_vertex = &geometry->m_vertices[other_vertex_index];

							if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4723, inside_bsp_bitvector), other_vertex_index))
							{
								real distance_squared = distance_squared3d(&other_vertex->m_position, &vertex->m_position);

								if (distance_squared < best_distances[corner_vertex_index])
								{
									best_distances[corner_vertex_index] = distance_squared;
									best_distance_indices[corner_vertex_index] = other_vertex_index;
								}
							}
						}
					}
				}
			}
		}

		for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			c_lightmap_vertex const *intermediate_vertex = &geometry->m_intermediate_vertices[vertex_index];

			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4746, inside_bsp_bitvector), vertex_index))
			{
				long nearest_vertex_index = best_distance_indices[vertex_index];

				if (nearest_vertex_index != NONE)
				{
					color_summers[vertex_index].clear();
					color_summers[vertex_index].add(&color_summers[nearest_vertex_index]);
					radiosity_summers[vertex_index].clear();
					radiosity_summers[vertex_index].add(&radiosity_summers[nearest_vertex_index]);
				}
			}
		}
	}
	catch (...)
	{
		if (inside_bsp_bitvector)
		{
			delete[] inside_bsp_bitvector;
			inside_bsp_bitvector = NULL;
		}
		if (best_distances)
		{
			delete[] best_distances;
			best_distances = NULL;
		}
		if (best_distance_indices)
		{
			delete[] best_distance_indices;
			best_distance_indices = NULL;
		}
		throw;
	}

	if (inside_bsp_bitvector)
	{
		delete[] inside_bsp_bitvector;
	}
	if (best_distances)
	{
		delete[] best_distances;
	}
	if (best_distance_indices)
	{
		delete[] best_distance_indices;
	}
}

void c_world_proxy::fill_invalid_vertices()
{
	long instance_count = m_instanced_geometries.size();

	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		char buff[100];
		c_poop_instance_proxy *instance;

		sprintf_s(buff, sizeof(buff), "poop %d of %d", instance_index, instance_count);
		instance = m_instanced_geometries[instance_index];
		if (instance && instance->m_lightmap && instance->m_per_vertex)
		{
			c_poop_definition_proxy const *definition = m_instanced_geometry_definitions[instance->m_definition_index];

			fill_invalid_geometry_vertices(definition->m_parameterized_geometry->m_intermediate_geometry, &instance->m_vertex_radiances, &instance->m_incident_lights);
		}
	}
}

static void share_incident_lights(c_lightmap_geometry const *geometry, c_vertex_incident_lights *incident_lights)
{
	c_vertex_incident_lights *lights = incident_lights;
	std::vector<long, c_lightmap_allocator<long > > replaced_bitvector;
	long edge_count = geometry->m_edges.size();
	long edge_index;
	long pass;

	replaced_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(geometry->m_intermediate_vertices.size()), 0);

	long *bitvector_bits = &replaced_bitvector[0];

	for (pass = 0; pass < 2; pass++)
	{
		csmemset(bitvector_bits, 0, BIT_VECTOR_SIZE_IN_BYTES(geometry->m_intermediate_vertices.size()));
		for (edge_index = 0; edge_index < edge_count; edge_index++)
		{
			c_lightmap_edge const *edge = &geometry->m_edges[edge_index];

			if (edge->m_shared_edge_index != NONE)
			{
				share_incident_light(geometry, incident_lights, bitvector_bits, edge->m_vertex_indices[0], pass);
				share_incident_light(geometry, incident_lights, bitvector_bits, edge->m_vertex_indices[1], pass);
			}
		}
	}
}

void c_world_proxy::finish_rasterization()
{
	if (m_structure_proxy->m_parameterized_geometry)
	{
		share_incident_lights(m_structure_proxy->m_parameterized_geometry->m_intermediate_geometry, &m_structure_proxy->m_incident_lights);
	}
	else
	{
		share_incident_lights(m_structure_proxy->m_intermediate_geometry, &m_structure_proxy->m_incident_lights);
	}

	{
		long scenery_object_count = m_scenery_objects.size();

		for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
		{
			char buff[100];
			c_scenario_object_proxy *scenery_object;

			sprintf_s(buff, sizeof(buff), "object %d of %d", scenery_object_index, scenery_object_count);
			scenery_object = m_scenery_objects[scenery_object_index];
			if (scenery_object)
			{
				share_incident_lights(scenery_object->m_intermediate_geometry, &scenery_object->m_incident_lights);
			}
		}
	}

	{
		long instance_count = m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			char buff[100];
			c_poop_instance_proxy *instance;

			sprintf_s(buff, sizeof(buff), "poop %d of %d", instance_index, instance_count);
			instance = m_instanced_geometries[instance_index];
			if (instance && instance->m_lightmap)
			{
				c_poop_definition_proxy const *definition = m_instanced_geometry_definitions[instance->m_definition_index];

				share_incident_lights(definition->m_parameterized_geometry->m_intermediate_geometry, &instance->m_incident_lights);
			}
		}
	}
}

void c_world_proxy::prepare_rasterization()
{
	if (m_structure_proxy->m_parameterized_geometry)
	{
		m_structure_proxy->m_incident_lights.resize(m_structure_proxy->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices.size(), c_incident_radiosity_summer());
	}
	else
	{
		m_structure_proxy->m_incident_lights.resize(m_structure_proxy->m_intermediate_geometry->m_intermediate_vertices.size(), c_incident_radiosity_summer());
	}

	{
		long scenery_object_count = m_scenery_objects.size();

		for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
		{
			char buff[100];
			c_scenario_object_proxy *scenery_object;

			sprintf_s(buff, sizeof(buff), "object %d of %d", scenery_object_index, scenery_object_count);
			scenery_object = m_scenery_objects[scenery_object_index];
			if (scenery_object)
			{
				scenery_object->m_incident_lights.resize(scenery_object->m_intermediate_geometry->m_intermediate_vertices.size(), c_incident_radiosity_summer());
			}
		}
	}

	{
		long instance_count = m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			char buff[100];
			c_poop_instance_proxy *instance;

			sprintf_s(buff, sizeof(buff), "poop %d of %d", instance_index, instance_count);
			instance = m_instanced_geometries[instance_index];
			if (instance && instance->m_lightmap)
			{
				c_poop_definition_proxy const *definition = m_instanced_geometry_definitions[instance->m_definition_index];

				instance->m_incident_lights.resize(definition->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices.size(), c_incident_radiosity_summer());
				if (instance->m_per_vertex)
				{
					instance->m_vertex_radiances.resize(definition->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices.size(), c_lightmap_color_summer());
				}
			}
		}
	}
}

c_photon_map *c_cluster_proxy::get_photon_map(long photon_map_index)
{
	while ((unsigned long)photon_map_index >= m_photon_maps.size())
	{
		m_photon_maps.push_back(NULL);
	}
	if (!m_photon_maps[photon_map_index])
	{
		m_photon_maps[photon_map_index] = match_new(THIS_FILE, 3712, c_photon_map)(k_expected_photon_count);
	}

	return m_photon_maps[photon_map_index];
}

void c_structure_proxy::rasterize_render_model_sections(long *progress, long progress_total)
{
	long section_count = m_render_model_sections.size();

	global_lightmap_control.current_proxy = this;
	for (long section_num = 0; section_num < section_count; section_num++)
	{
		c_render_model_section_proxy *section = m_render_model_sections[section_num];
		std::vector<s_per_vertex_lightmap_data, c_lightmap_allocator<s_per_vertex_lightmap_data > > *vertices = m_render_model_section_vertices[section_num];

		if (section && vertices)
		{
			long vertex_count = m_intermediate_geometry->m_intermediate_vertices.size();
			long vertex_index;
			std::vector<long, c_lightmap_allocator<long > > vertex_indices_to_vertex_data_indices(m_intermediate_geometry->m_intermediate_vertices.size(), NONE);
			bool rasterize_vertices = false;

			/* of several slaves only the first lights the vertices of the objects */
			if (global_lightmap_control.slave_index == NONE)
			{
				rasterize_vertices = true;
			}
			else if (global_lightmap_control.slave_index == 0)
			{
				rasterize_vertices = true;
			}

			if (rasterize_vertices)
			{
				bool unrasterized = false;

				for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					c_lightmap_vertex const *intermediate_vertex = &m_intermediate_geometry->m_intermediate_vertices[vertex_index];
					c_lightmap_mesh_vertex const *vertex = &m_intermediate_geometry->m_vertices[vertex_index];

					if (intermediate_vertex->m_section_index == section->m_section_index)
					{
						s_per_vertex_lightmap_data data;
						real_rgb_radiance radiance;
						real_linear_rgb_color degamma_color;
						long vertex_data_index = vertices->size();

						data.vertex_index = vertex_index;
						if (!unrasterized)
						{
							real_point3d offset_position;
							real_vector3d i_r_v;
							real_xyz_radiance radiance_xyz;

							point_from_line3d(&vertex->m_position, &vertex->m_normal, SURFACE_OFFSET, &offset_position);
							compute_light_value(NONE, &offset_position, &vertex->m_normal, &vertex->m_normal, &radiance, true, &i_r_v);

							long vertex_indices[k_vertices_per_triangle_count] = { vertex_index, NONE, NONE };
							real vertex_scales[k_vertices_per_triangle_count] = { 1.0f, 0.0f, 0.0f };

							rgb_radiance_to_xyz(&radiance, &radiance_xyz);
							if (global_lightmap_control.current_proxy)
							{
								global_lightmap_control.current_proxy->add_light_sample(&i_r_v, radiance_xyz.y, vertex_indices, vertex_scales);
							}
						}
						else
						{
							radiance.red = radiance.green = radiance.blue = 0.0f;
						}
						radiance_to_output_color(&radiance, &degamma_color);
						color_regamma(&degamma_color, &data.color);
						data.color.red = PIN(data.color.red, 0.0f, 1.0f);
						data.color.green = PIN(data.color.green, 0.0f, 1.0f);
						data.color.blue = PIN(data.color.blue, 0.0f, 1.0f);
						if (m_incident_lights[vertex_index].is_valid())
						{
							m_incident_lights[vertex_index].get_mean(&data.incident_direction);
						}
						else
						{
							scale_vector3d(&vertex->m_normal, 0.5f, &data.incident_direction);
						}
						match_assert(THIS_FILE, 3967, vertex_data_index<MAXIMUM_VERTICES_PER_GEOMETRY_SECTION);
						vertex_indices_to_vertex_data_indices[vertex_index] = vertex_data_index;
						vertices->push_back(data);
						++*progress;
						lightmap_progress_update(*progress, progress_total);
					}
				}
			}
		}
	}
	global_lightmap_control.current_proxy = NULL;
}

c_photon_map *c_structure_proxy::get_photon_map(long photon_map_index)
{
	while ((unsigned long)photon_map_index >= m_photon_maps.size())
	{
		m_photon_maps.push_back(NULL);
	}
	if (!m_photon_maps[photon_map_index])
	{
		m_photon_maps[photon_map_index] = match_new(THIS_FILE, 4086, c_photon_map)(k_expected_photon_count);
	}

	return m_photon_maps[photon_map_index];
}

c_photon_map *c_poop_instance_proxy::get_photon_map(long photon_map_index)
{
	while ((unsigned long)photon_map_index >= m_photon_maps.size())
	{
		m_photon_maps.push_back(NULL);
	}
	if (!m_photon_maps[photon_map_index])
	{
		m_photon_maps[photon_map_index] = match_new(THIS_FILE, 4185, c_photon_map)(k_expected_photon_count);
	}

	return m_photon_maps[photon_map_index];
}

c_photon_map *c_scenario_object_proxy::get_photon_map(long photon_map_index)
{
	while ((unsigned long)photon_map_index >= m_photon_maps.size())
	{
		m_photon_maps.push_back(NULL);
	}
	if (!m_photon_maps[photon_map_index])
	{
		m_photon_maps[photon_map_index] = match_new(THIS_FILE, 4489, c_photon_map)(k_expected_photon_count);
	}

	return m_photon_maps[photon_map_index];
}

void c_world_proxy::rasterize()
{
	long running_total = 0;
	long progress_total = 0;

	{
		long section_count = m_structure_proxy->m_sections.size();

		for (long section_index = 0; section_index < section_count; section_index++)
		{
			c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

			if (section)
			{
				long reference_count = section->m_lightmap->m_chart_references.size();

				for (long reference_index = 0; reference_index < reference_count; reference_index++)
				{
					c_section_part_proxy *reference = section->m_lightmap->m_chart_references[reference_index];

					if (reference)
					{
						c_texture_chart *chart = reference->m_chart;
						long subchart_count = chart->m_subcharts.size();

						for (long subchart_index = 0; subchart_index < subchart_count; subchart_index++)
						{
							c_texture_chart_subchart const *subchart = &chart->m_subcharts[subchart_index]; // operator[], as everywhere: the original has no accessor

							progress_total += (subchart->m_bounds.x1 - subchart->m_bounds.x0) * (subchart->m_bounds.y1 - subchart->m_bounds.y0);
						}
					}
				}
			}
		}
	}
	{
		long render_model_section_count = m_structure_proxy->m_render_model_sections.size();

		for (long section_num = 0; section_num < render_model_section_count; section_num++)
		{
			c_render_model_section_proxy *section = m_structure_proxy->m_render_model_sections[section_num];

			if (section)
			{
				long vertex_count = 0;
				long geometry_vertex_count = m_structure_proxy->m_intermediate_geometry->m_intermediate_vertices.size();

				for (long vertex_index = 0; vertex_index < geometry_vertex_count; vertex_index++)
				{
					c_lightmap_vertex const *vertex = &m_structure_proxy->m_intermediate_geometry->m_intermediate_vertices[vertex_index];

					if (vertex->m_section_index == section->m_section_index)
					{
						vertex_count++;
					}
				}
				progress_total += vertex_count;
			}
		}
	}
	{
		long scenery_object_count = m_scenery_objects.size();

		for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
		{
			c_scenario_object_proxy *scenery_object = m_scenery_objects[scenery_object_index];

			progress_total += scenery_object->m_intermediate_geometry->m_intermediate_vertices.size();
		}
	}
	{
		long instance_count = m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

			if (instance && instance->m_lightmap)
			{
				if (instance->m_per_vertex)
				{
					c_poop_definition_proxy const *definition = m_instanced_geometry_definitions[instance->m_definition_index];

					progress_total += definition->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices.size();
				}
				else
				{
					long reference_count = instance->m_lightmap->m_chart_references.size();

					for (long reference_index = 0; reference_index < reference_count; reference_index++)
					{
						c_section_part_proxy *reference = instance->m_lightmap->m_chart_references[reference_index];

						if (reference)
						{
							c_texture_chart *chart = reference->m_chart;
							long subchart_count = chart->m_subcharts.size();

							for (long subchart_index = 0; subchart_index < subchart_count; subchart_index++)
							{
								c_texture_chart_subchart const *subchart = &chart->m_subcharts[subchart_index]; // operator[], as everywhere: the original has no accessor

								progress_total += (subchart->m_bounds.x1 - subchart->m_bounds.x0) * (subchart->m_bounds.y1 - subchart->m_bounds.y0);
							}
						}
					}
				}
			}
		}
	}

	{
		long section_count = m_structure_proxy->m_sections.size();

		for (long section_index = 0; section_index < section_count; section_index++)
		{
			c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

			if (section)
			{
				long reference_count = section->m_lightmap->m_chart_references.size();

				for (long reference_index = 0; reference_index < reference_count; reference_index++)
				{
					c_section_part_proxy *reference = section->m_lightmap->m_chart_references[reference_index];

					if (reference)
					{
						c_texture_chart *chart = reference->m_chart;

						global_lightmap_control.current_proxy = section;
						chart->rasterize_subcharts(&running_total, progress_total, NULL, false);
						global_lightmap_control.current_proxy = NULL;
					}
				}
			}
		}
	}
	m_structure_proxy->rasterize_render_model_sections(&running_total, progress_total);
	{
		long scenery_object_count = m_scenery_objects.size();

		for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
		{
			c_scenario_object_proxy *scenery_object = m_scenery_objects[scenery_object_index];

			global_lightmap_control.current_proxy = scenery_object;
			scenery_object->rasterize(&running_total, progress_total);
			global_lightmap_control.current_proxy = NULL;
		}
	}
	{
		long instance_count = m_instanced_geometries.size();
		long instance_index;
		long counter = 0;

		for (instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

			if (instance)
			{
				global_lightmap_control.current_proxy = instance;
				if (instance->m_per_vertex)
				{
					if (global_lightmap_control.role != _lightmap_role_merge)
					{
						instance->rasterize_vertices(&counter);
					}
				}
				else
				{
					long reference_count = instance->m_lightmap->m_chart_references.size();

					for (long reference_index = 0; reference_index < reference_count; reference_index++)
					{
						c_section_part_proxy *reference = instance->m_lightmap->m_chart_references[reference_index];

						if (reference)
						{
							c_texture_chart *chart = reference->m_chart;

							chart->rasterize_subcharts(&running_total, progress_total, &instance->m_transform, instance->m_unrasterized);
						}
					}
				}
				global_lightmap_control.current_proxy = NULL;
			}
		}
	}
}

long c_section_proxy::report_memory_usage(long depth)
{
	long total_size = 0;
	long size = sizeof(*this);

	total_size += size;

	long atlas_size = m_atlas ? m_atlas->report_memory_usage(depth + 1) : 0;

	total_size += atlas_size;
	for (long reference_index = 0; reference_index < m_chart_references.size(); reference_index++)
	{
		if (m_chart_references[reference_index])
		{
			total_size += sizeof(c_section_part_proxy);
		}
	}
	lightmap_report_memory_usage("c_section_proxy (TOTAL)", total_size, depth);

	return total_size;
}

long c_world_proxy::report_memory_usage(long depth)
{
	long total_size = 0;
	long structure_size = 0;

	{
		long section_count = m_structure_proxy->m_sections.size();

		for (long section_index = 0; section_index < section_count; section_index++)
		{
			c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

			if (section)
			{
				long lightmap_size = section->m_lightmap->report_memory_usage(depth + 1);

				structure_size += lightmap_size;

				long grid_size = section->m_grid->report_memory_usage(depth + 1);

				structure_size += grid_size;

				long photon_map_count = section->m_photon_maps.size();
				long photon_map_index;
				long photon_size = 0;

				for (photon_map_index = 0; photon_map_index < photon_map_count; photon_map_index++)
				{
					if (section->m_photon_maps[photon_map_index])
					{
						photon_size += section->m_photon_maps[photon_map_index]->report_memory_usage(depth + 2);
					}
				}
				structure_size += photon_size;
				lightmap_report_memory_usage("cluster (photons)", photon_size, depth + 2);
				lightmap_report_memory_usage("cluster (nug)", grid_size, depth + 2);
				lightmap_report_memory_usage("cluster (section)", lightmap_size, depth + 2);
			}
		}
	}

	long parameterized_size = m_structure_proxy->m_parameterized_geometry ? m_structure_proxy->m_parameterized_geometry->report_memory_usage(depth + 2) : 0;

	structure_size += parameterized_size;

	long intermediate_size = m_structure_proxy->m_parameterized_geometry ? m_structure_proxy->m_parameterized_geometry->m_intermediate_geometry->report_memory_usage(depth + 2) : m_structure_proxy->m_intermediate_geometry->report_memory_usage(depth + 2);

	structure_size += intermediate_size;

	long grid_size = m_structure_proxy->m_grid->report_memory_usage(depth + 2);

	structure_size += grid_size;

	long indirect_size = m_structure_proxy->m_indirect_illumination_entries.size() * sizeof(s_indirect_illumination_entry);

	structure_size += indirect_size;

	long incident_size = m_structure_proxy->m_incident_lights.size() * sizeof(c_incident_radiosity_summer);

	structure_size += incident_size;
	lightmap_report_memory_usage("structure (TOTAL)", structure_size, depth + 1);
	lightmap_report_memory_usage("structure (parameterized)", parameterized_size, depth + 2);
	lightmap_report_memory_usage("structure (intermediate)", intermediate_size, depth + 2);
	lightmap_report_memory_usage("structure (incident)", incident_size, depth + 2);
	lightmap_report_memory_usage("structure (indirect)", indirect_size, depth + 2);
	lightmap_report_memory_usage("structure (nug)", grid_size, depth + 2);
	total_size += structure_size;

	long scenery_size = 0;
	{
		long scenery_object_count = m_scenery_objects.size();

		for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
		{
			c_scenario_object_proxy *scenery_object = m_scenery_objects[scenery_object_index];

			if (scenery_object)
			{
				long object_size = sizeof(*scenery_object);

				scenery_size += object_size;

				long grid_count = scenery_object->m_section_grids.size();

				for (long grid_index = 0; grid_index < grid_count; grid_index++)
				{
					if (scenery_object->m_section_grids[grid_index])
					{
						scenery_size += scenery_object->m_section_grids[grid_index]->report_memory_usage(depth + 2);
					}
				}
				scenery_size += scenery_object->m_intermediate_geometry->report_memory_usage(depth + 2);
				scenery_size += scenery_object->m_indirect_illumination_entries.size() * sizeof(s_indirect_illumination_entry);
				scenery_size += scenery_object->m_incident_lights.size() * sizeof(c_incident_radiosity_summer);

				long photon_map_count = scenery_object->m_photon_maps.size();
				long photon_map_index;
				long photon_size = 0;

				for (photon_map_index = 0; photon_map_index < photon_map_count; photon_map_index++)
				{
					if (scenery_object->m_photon_maps[photon_map_index])
					{
						photon_size += scenery_object->m_photon_maps[photon_map_index]->report_memory_usage(depth + 2);
					}
				}
				scenery_size += photon_size;
			}
		}
	}
	lightmap_report_memory_usage("world (scenery objects)", scenery_size, depth + 1);
	total_size += scenery_size;

	long definition_size = 0;
	{
		long definition_count = m_instanced_geometry_definitions.size();

		for (long definition_index = 0; definition_index < definition_count; definition_index++)
		{
			c_poop_definition_proxy *definition = m_instanced_geometry_definitions[definition_index];

			if (definition)
			{
				definition_size += definition->m_parameterized_geometry->report_memory_usage(depth + 2);
				definition_size += definition->m_parameterized_geometry->m_intermediate_geometry->report_memory_usage(depth + 2);
				definition_size += definition->m_grid->report_memory_usage(depth + 2);
			}
		}
	}
	lightmap_report_memory_usage("world (poop def's)", definition_size, depth + 1);
	total_size += definition_size;

	long instance_size = 0;
	{
		long instance_count = m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

			if (instance)
			{
				instance_size += instance->m_lightmap->report_memory_usage(depth + 2);

				long photon_map_count = instance->m_photon_maps.size();
				long photon_map_index;
				long photon_size = 0;

				for (photon_map_index = 0; photon_map_index < photon_map_count; photon_map_index++)
				{
					if (instance->m_photon_maps[photon_map_index])
					{
						photon_size += instance->m_photon_maps[photon_map_index]->report_memory_usage(depth + 2);
					}
				}
				instance_size += photon_size;
				instance_size += instance->m_indirect_illumination_entries.size() * sizeof(s_indirect_illumination_entry);
				instance_size += instance->m_incident_lights.size() * sizeof(c_incident_radiosity_summer);
				instance_size += instance->m_vertex_radiances.size() * sizeof(c_lightmap_color_summer);
			}
		}
	}
	lightmap_report_memory_usage("world (poop inst's)", instance_size, depth + 1);
	total_size += instance_size;
	lightmap_report_memory_usage("world (TOTAL)", total_size, depth);

	return total_size;
}
