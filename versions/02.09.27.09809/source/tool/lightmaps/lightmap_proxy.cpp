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
	k_incident_lights_per_bitmap = k_radiance_bitmap_dimension * k_radiance_bitmap_dimension * sizeof(unsigned long) / sizeof(s_vertex_incident_light),
	k_radiances_per_bitmap = k_radiance_bitmap_dimension * k_radiance_bitmap_dimension * sizeof(unsigned long) / sizeof(s_vertex_radiance),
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

static void copy_section_without_lightmap(geometry_section_info const *source_info, lightmap_geometry_section *section, geometry_section const *source_section, lightmap_geometry_render_info *render_info, short additional_vertex_count);
static real get_maximum_error_increase(std::vector<real, c_lightmap_allocator<real > > const *original_errors, std::vector<real, c_lightmap_allocator<real > > const *errors);
static void share_incident_light(c_lightmap_intermediate_geometry const *geometry, c_vertex_incident_lights *incident_lights, long *bitvector_bits, long vertex_index, long pass);
static void share_incident_lights(c_lightmap_intermediate_geometry const *geometry, c_vertex_incident_lights *incident_lights);
static void fill_invalid_geometry_vertices(c_lightmap_intermediate_geometry const *geometry, c_vertex_radiances *radiances, c_vertex_incident_lights *incident_lights);

/* ---------- code */

void s_vertex_incident_light::add(real_vector3d const *incident_direction, real scale)
{
	real_vector3d sample_copy = *incident_direction;
	real magnitude = normalize3d(&sample_copy);
	real_vector3d scaled;
	scaled.i = sample_copy.i * scale;
	scaled.j = sample_copy.j * scale;
	scaled.k = sample_copy.k * scale;

	direction.i += scaled.i;
	direction.j += scaled.j;
	direction.k += scaled.k;
	luminance += magnitude * scale;
	weight += scale;
}

void s_vertex_radiance::add(s_vertex_radiance const *other)
{
	if ((weight <= -1.0f || !(weight > _real_epsilon)) && other->weight <= -1.0f)
	{
		radiance.red = 1.0f;
		radiance.green = 1.0f;
		radiance.blue = 1.0f;
		weight = -1.0f;
	}
	else if (weight <= -1.0f)
	{
		*this = *other;
	}
	else if (!(other->weight <= -1.0f))
	{
		radiance.red += other->radiance.red;
		radiance.green += other->radiance.green;
		radiance.blue += other->radiance.blue;
		weight += other->weight;
	}
}

void s_vertex_radiance::get_output_color(real_rgb_color *color) const
{
	if (weight > _real_epsilon && !(weight <= -1.0f))
	{
		real scale = 1.0f / weight;
		real_rgb_radiance mean;
		real_linear_rgb_color linear_color;

		mean.red = scale * radiance.red;
		mean.green = scale * radiance.green;
		mean.blue = scale * radiance.blue;
		radiance_to_output_color(&mean, &linear_color);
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

static void copy_section_without_lightmap(geometry_section_info const *source_info, lightmap_geometry_section *section, geometry_section const *source_section, lightmap_geometry_render_info *render_info, short additional_vertex_count)
{
	geometry_section *destination_section;
	geometry_section *source = (geometry_section *)source_section;

	tag_block_resize(&section->section_data, 1);
	destination_section = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, geometry_section);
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
	tag_block_move(&destination_section->parts, &source->parts);
	tag_block_delete_all_elements(&destination_section->subparts);
	tag_block_move(&destination_section->subparts, &source->subparts);
	tag_block_delete_all_elements(&destination_section->visibility_bounds);
	tag_block_move(&destination_section->visibility_bounds, &source->visibility_bounds);
	tag_block_delete_all_elements(&destination_section->raw_vertices);
	tag_block_move(&destination_section->raw_vertices, &source->raw_vertices);
	tag_block_delete_all_elements(&destination_section->indices);
	tag_block_move(&destination_section->indices, &source->indices);
	tag_block_delete_all_elements(&destination_section->mopp_reorder_table);
	tag_block_move(&destination_section->mopp_reorder_table, &source->mopp_reorder_table);
	tag_block_delete_all_elements(&destination_section->vertex_buffers);
	tag_block_move(&destination_section->vertex_buffers, &source->vertex_buffers);
	tag_data_free(&destination_section->visibility_mopp_code);
	reassign_tag_data_and_memory(&destination_section->visibility_mopp_code, &source->visibility_mopp_code);
}

bool c_cluster_proxy::unknown0(long unused0, long unused1)
{
	return m_structure_proxy->unknown0(unused0, unused1);
}

bool c_cluster_proxy::get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	return m_structure_proxy->get_indirect_illumination(hit, radiance);
}

bool c_cluster_proxy::get_geometry(s_nu_grid_hit const *hit, c_lightmap_intermediate_geometry const **geometry)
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

bool c_structure_proxy::get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	if (m_parameterized_geometry)
	{
		m_parameterized_geometry->m_intermediate_geometry->get_indirect_illumination(&m_indirect_illumination_entries, hit->triangle_index, hit->u, hit->v, (long)global_identity4x3, radiance);
	}
	else
	{
		m_intermediate_geometry->get_indirect_illumination(&m_indirect_illumination_entries, hit->triangle_index, hit->u, hit->v, (long)global_identity4x3, radiance);
	}

	return true;
}

bool c_structure_proxy::get_geometry(s_nu_grid_hit const *hit, c_lightmap_intermediate_geometry const **geometry)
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
	if (m_parameterized_geometry)
	{
		c_lightmap_mesh_triangle const *triangle = &m_parameterized_geometry->m_intermediate_geometry->m_mesh_triangles[hit->triangle_index];

		bool result = triangle->test_flag(c_lightmap_mesh_triangle::_unrasterized_bit);

		return result;
	}
	else
	{
		c_lightmap_mesh_triangle const *triangle = &m_intermediate_geometry->m_mesh_triangles[hit->triangle_index];

		bool result = triangle->test_flag(c_lightmap_mesh_triangle::_unrasterized_bit);

		return result;
	}
}

bool c_structure_proxy::is_unlit(s_nu_grid_hit const *hit)
{
	if (m_parameterized_geometry)
	{
		c_lightmap_mesh_triangle const *triangle = &m_parameterized_geometry->m_intermediate_geometry->m_mesh_triangles[hit->triangle_index];

		bool result = triangle->test_flag(c_lightmap_mesh_triangle::_unlit_bit);

		return result;
	}
	else
	{
		c_lightmap_mesh_triangle const *triangle = &m_intermediate_geometry->m_mesh_triangles[hit->triangle_index];

		bool result = triangle->test_flag(c_lightmap_mesh_triangle::_unlit_bit);

		return result;
	}
}

bool c_poop_instance_proxy::is_unrasterized(s_nu_grid_hit const *hit)
{
	return m_unrasterized;
}

bool c_poop_instance_proxy::is_unlit(s_nu_grid_hit const *hit)
{
	return m_unlit;
}

bool c_scenario_object_proxy::get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	m_intermediate_geometry->get_indirect_illumination(&m_indirect_illumination_entries, hit->triangle_index, hit->u, hit->v, (long)global_identity4x3, radiance);

	return true;
}

bool c_scenario_object_proxy::get_geometry(s_nu_grid_hit const *hit, c_lightmap_intermediate_geometry const **geometry)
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
	char buff[100];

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
			c_scenario_object_proxy *scenery_object;

			sprintf(buff, "object %d of %d", scenery_object_index, scenery_object_count);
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
			c_poop_instance_proxy *instance;

			sprintf(buff, "poop %d of %d", instance_index, instance_count);
			instance = m_instanced_geometries[instance_index];
			if (instance && instance->m_lightmap)
			{
				s_instanced_geometry_definition *definition = m_instanced_geometry_definitions[instance->m_definition_index];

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
	long section_count = m_structure_proxy->m_sections.size();
	long instance_count;
	long incident_light_count;
	long radiance_count;
	long scenery_object_count;
	long bitmap_count;

	for (long section_index = 0; section_index < section_count; section_index++)
	{
		c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

		if (section)
		{
			long reference_count = section->m_lightmap->m_chart_references.size();

			for (long reference_index = 0; reference_index < reference_count; reference_index++)
			{
				c_texture_chart_reference *reference = section->m_lightmap->m_chart_references[reference_index];

				if (reference)
				{
					reference->m_chart->create_radiance_bitmap(bitmap_group_index, chart_index);
					chart_index++;
				}
			}
		}
	}

	instance_count = m_instanced_geometries.size();
	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

		if (instance && !instance->m_per_vertex)
		{
			long reference_count = instance->m_lightmap->m_chart_references.size();

			for (long reference_index = 0; reference_index < reference_count; reference_index++)
			{
				c_texture_chart_reference *reference = instance->m_lightmap->m_chart_references[reference_index];

				if (reference)
				{
					reference->m_chart->create_radiance_bitmap(bitmap_group_index, chart_index);
					chart_index++;
				}
			}
		}
	}

	incident_light_count = m_structure_proxy->m_incident_lights.size();
	scenery_object_count = m_scenery_objects.size();
	for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
	{
		if (m_scenery_objects[scenery_object_index])
		{
			incident_light_count += m_scenery_objects[scenery_object_index]->m_incident_lights.size();
		}
	}
	instance_count = m_instanced_geometries.size();
	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

		if (instance && instance->m_lightmap)
		{
			incident_light_count += instance->m_incident_lights.size();
		}
	}

	bitmap_count = incident_light_count / k_incident_lights_per_bitmap + 1;
	for (long bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
	{
		bitmap_group *group = bitmap_group_get(bitmap_group_index);

		if (bitmap_group_add_bitmap_without_pixels(group, k_radiance_bitmap_dimension, k_radiance_bitmap_dimension, 1, 0, _bitmap_format_x8r8g8b8, 0) == NONE)
		{
			printf("ERROR: lightmapper ran out of memory!  you sick bastard!\n");
			exit(-1);
		}
	}

	radiance_count = 0;
	instance_count = m_instanced_geometries.size();
	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

		if (instance && instance->m_lightmap && instance->m_per_vertex)
		{
			radiance_count += instance->m_vertex_radiances.size();
		}
	}

	bitmap_count = radiance_count / k_radiances_per_bitmap + 1;
	for (long bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
	{
		bitmap_group *group = bitmap_group_get(bitmap_group_index);

		if (bitmap_group_add_bitmap_without_pixels(group, k_radiance_bitmap_dimension, k_radiance_bitmap_dimension, 1, 0, _bitmap_format_a8r8g8b8, 0) == NONE)
		{
			printf("ERROR: lightmapper ran out of memory!  you sick bastard!\n");
			exit(-1);
		}
	}
}

void c_world_proxy::write_truecolor_bitmaps(long bitmap_group_index)
{
	long section_count = m_structure_proxy->m_sections.size();
	long render_model_section_count;
	long instance_count;

	for (long section_index = 0; section_index < section_count; section_index++)
	{
		c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

		if (section)
		{
			section->m_lightmap->m_atlas->analyze_subcharts(true);
			section->m_lightmap->m_atlas->pack(true);
			section->m_lightmap->m_atlas->m_bitmap_index = section->m_lightmap->m_atlas->rasterize(bitmap_group_index);
		}
	}

	render_model_section_count = m_structure_proxy->m_render_model_sections.size();
	for (long section_index = 0; section_index < render_model_section_count; section_index++)
	{
		c_render_model_section_proxy *section = m_structure_proxy->m_render_model_sections[section_index];

		if (section)
		{
			section->m_lightmap->m_atlas->analyze_subcharts(true);
			section->m_lightmap->m_atlas->pack(true);
			section->m_lightmap->m_atlas->m_bitmap_index = section->m_lightmap->m_atlas->rasterize(bitmap_group_index);
		}
	}

	instance_count = m_instanced_geometries.size();
	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

		if (instance && instance->m_lightmap && instance->m_lightmap->m_atlas && !instance->m_per_vertex)
		{
			instance->m_lightmap->m_atlas->analyze_subcharts(false);
			instance->m_lightmap->m_atlas->pack(true);
			instance->m_lightmap->m_atlas->m_bitmap_index = instance->m_lightmap->m_atlas->rasterize(bitmap_group_index);
		}
	}
}

void c_world_proxy::find_lights_near_point(long photon_map_index, real search_distance, real_point3d const *point, unsigned long *light_bit_vector)
{
	long section_count = m_structure_proxy->m_sections.size();
	long instance_count;
	long scenery_object_count;

	for (long section_index = 0; section_index < section_count; section_index++)
	{
		c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

		if (section)
		{
			c_photon_map *photon_map = section->get_photon_map(photon_map_index);

			if (sphere_intersects_rectangle3d(point, search_distance, photon_map->get_bounds()))
			{
				photon_map->find_lights_near_point(search_distance, point, light_bit_vector);
			}
		}
	}

	instance_count = m_instanced_geometries.size();
	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

		if (instance)
		{
			c_photon_map *photon_map = instance->get_photon_map(photon_map_index);

			if (sphere_intersects_rectangle3d(point, search_distance, photon_map->get_bounds()))
			{
				photon_map->find_lights_near_point(search_distance, point, light_bit_vector);
			}
		}
	}

	scenery_object_count = m_scenery_objects.size();
	for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
	{
		c_scenario_object_proxy *scenery_object = m_scenery_objects[scenery_object_index];

		if (scenery_object)
		{
			c_photon_map *photon_map = scenery_object->get_photon_map(photon_map_index);

			if (sphere_intersects_rectangle3d(point, search_distance, photon_map->get_bounds()))
			{
				photon_map->find_lights_near_point(search_distance, point, light_bit_vector);
			}
		}
	}
}

bool c_section_palette::has_cluster(std::vector<long, c_lightmap_allocator<long > > const *cluster_indices) const
{
	long count = cluster_indices->size();
	bool result = false;

	for (long index = 0; index < count; index++)
	{
		long cluster_count = m_cluster_indices.size();

		for (long cluster_num = 0; cluster_num < cluster_count; cluster_num++)
		{
			if (m_cluster_indices[cluster_num] == (*cluster_indices)[index])
			{
				result = true;
				break;
			}
		}
	}

	return result;
}

s_scenery_section *c_scenario_object_proxy::find_section(short section_index)
{
	long section_count = m_sections.size();
	s_scenery_section *result = NULL;

	for (long section_num = 0; section_num < section_count; section_num++)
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

	for (long section_num = 0; section_num < section_count; section_num++)
	{
		s_scenery_section const *section = &m_sections[section_num];
		bool visible = false;

		if (TEST_FLAG(section->level_of_detail_flags, 5) && TEST_FLAG(section->permutation_flags, 0))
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
	s_scenery_section const *section = &m_sections[section_num];
	long section_count = m_sections.size();

	activate_default_grids();
	m_section_grids[section_num]->set_active(false);
	for (long other_section_num = 0; other_section_num < section_count; other_section_num++)
	{
		s_scenery_section const *other_section = &m_sections[other_section_num];

		if (other_section_num != section_num && other_section->region_index == section->region_index)
		{
			m_section_grids[other_section_num]->set_active(true);
		}
	}
}

void c_world_proxy::prepare_photon_maps()
{
	long photon_map_count = m_structure_proxy->m_photon_maps.size();
	long section_count;
	long instance_count;
	long scenery_object_count;

	for (long photon_map_index = 0; photon_map_index < photon_map_count; photon_map_index++)
	{
		m_structure_proxy->m_photon_maps[photon_map_index]->balance();
	}

	section_count = m_structure_proxy->m_sections.size();
	for (long section_index = 0; section_index < section_count; section_index++)
	{
		c_cluster_proxy *section = m_structure_proxy->m_sections[section_index];

		if (section)
		{
			photon_map_count = section->m_photon_maps.size();
			for (long photon_map_index = 0; photon_map_index < photon_map_count; photon_map_index++)
			{
				if (section->m_photon_maps[photon_map_index])
				{
					section->m_photon_maps[photon_map_index]->balance();
				}
			}
		}
	}

	instance_count = m_instanced_geometries.size();
	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

		if (instance)
		{
			photon_map_count = instance->m_photon_maps.size();
			for (long photon_map_index = 0; photon_map_index < photon_map_count; photon_map_index++)
			{
				if (instance->m_photon_maps[photon_map_index])
				{
					instance->m_photon_maps[photon_map_index]->balance();
				}
			}
		}
	}

	scenery_object_count = m_scenery_objects.size();
	for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
	{
		c_scenario_object_proxy *scenery_object = m_scenery_objects[scenery_object_index];

		if (scenery_object)
		{
			photon_map_count = scenery_object->m_photon_maps.size();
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

bool c_poop_instance_proxy::get_indirect_illumination(s_nu_grid_hit const *hit, real_rgb_radiance *radiance)
{
	if (m_unlit)
	{
		radiance->red = radiance->green = radiance->blue = 0.0f;
	}
	else
	{
		s_instanced_geometry_definition const *definition = global_lightmap_control.world_proxy->m_instanced_geometry_definitions[m_definition_index];

		if (definition)
		{
			definition->m_parameterized_geometry->m_intermediate_geometry->get_indirect_illumination(&m_indirect_illumination_entries, hit->triangle_index, hit->u, hit->v, (long)&m_transform, radiance);
		}
	}

	return true;
}

bool c_poop_instance_proxy::get_geometry(s_nu_grid_hit const *hit, c_lightmap_intermediate_geometry const **geometry)
{
	bool result = false;
	s_instanced_geometry_definition const *definition = global_lightmap_control.world_proxy->m_instanced_geometry_definitions[m_definition_index];

	if (definition)
	{
		*geometry = definition->m_parameterized_geometry->m_intermediate_geometry;
		result = true;
	}

	return result;
}

/* How much worse the errors of the atlases of a palette have become. */
static real get_maximum_error_increase(std::vector<real, c_lightmap_allocator<real > > const *original_errors, std::vector<real, c_lightmap_allocator<real > > const *errors)
{
	long count = MIN(original_errors->size(), errors->size());
	real maximum_increase = 0.0f;

	for (long index = 0; index < count; index++)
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
					c_texture_chart_reference *reference = section->m_lightmap->m_chart_references[reference_index];

					if (reference)
					{
						reference->m_chart->read_in_radiance_bitmaps(bitmap_group_index, next_bitmap_index);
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
					s_section_lightmap const *lightmap = instance->m_lightmap;
					c_texture_chart_reference *reference = lightmap->m_chart_references[reference_index];

					if (reference)
					{
						reference->m_chart->read_in_radiance_bitmaps(bitmap_group_index, next_bitmap_index);
					}
				}
			}
		}
	}
	{
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
		long bitmap_index = *next_bitmap_index;
		bitmap_data *current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
		s_vertex_incident_light const *incident_light = (s_vertex_incident_light const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
		long remaining_count = k_incident_lights_per_bitmap;

		bitmap_index++;
		{
			long incident_light_count = m_structure_proxy->m_incident_lights.size();

			for (long vertex_index = 0; vertex_index < incident_light_count; vertex_index++)
			{
				m_structure_proxy->m_incident_lights[vertex_index] = *incident_light++;
				if (--remaining_count == 0)
				{
					current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
					incident_light = (s_vertex_incident_light const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
					remaining_count = k_incident_lights_per_bitmap;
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
					long incident_light_count = scenery_object->m_incident_lights.size();

					for (long vertex_index = 0; vertex_index < incident_light_count; vertex_index++)
					{
						scenery_object->m_incident_lights[vertex_index] = *incident_light++;
						if (--remaining_count == 0)
						{
							current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
							incident_light = (s_vertex_incident_light const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
							remaining_count = k_incident_lights_per_bitmap;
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
					long incident_light_count = instance->m_incident_lights.size();

					for (long vertex_index = 0; vertex_index < incident_light_count; vertex_index++)
					{
						instance->m_incident_lights[vertex_index] = *incident_light++;
						if (--remaining_count == 0)
						{
							current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
							incident_light = (s_vertex_incident_light const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
							remaining_count = k_incident_lights_per_bitmap;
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
		long bitmap_index = *next_bitmap_index;
		bitmap_data *current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
		s_vertex_radiance const *radiance = (s_vertex_radiance const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
		long remaining_count = k_radiances_per_bitmap;

		bitmap_index++;
		if (current_bitmap->format != _bitmap_format_a8r8g8b8)
		{
			current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
			radiance = (s_vertex_radiance const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
			remaining_count = k_radiances_per_bitmap;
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
					/* there are as many as directions */
					long radiance_count = instance->m_incident_lights.size();

					for (long vertex_index = 0; vertex_index < radiance_count; vertex_index++)
					{
						instance->m_vertex_radiances[vertex_index] = *radiance++;
						if (--remaining_count == 0)
						{
							current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
							radiance = (s_vertex_radiance const *)bitmap_2d_address(current_bitmap, 0, 0, 0);
							remaining_count = k_radiances_per_bitmap;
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
					c_texture_chart_reference *reference = section->m_lightmap->m_chart_references[reference_index];

					if (reference)
					{
						reference->m_chart->write_out_radiance_bitmap(bitmap_group_index, bitmap_index);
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

			if (instance && !instance->m_per_vertex)
			{
				long reference_count = instance->m_lightmap->m_chart_references.size();

				for (long reference_index = 0; reference_index < reference_count; reference_index++)
				{
					c_texture_chart_reference *reference = instance->m_lightmap->m_chart_references[reference_index];

					if (reference)
					{
						reference->m_chart->write_out_radiance_bitmap(bitmap_group_index, bitmap_index);
						bitmap_index++;
					}
				}
			}
		}
	}
	{
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
		bitmap_data *current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
		s_vertex_incident_light *incident_light = (s_vertex_incident_light *)bitmap_2d_address(current_bitmap, 0, 0, 0);
		long remaining_count = k_incident_lights_per_bitmap;

		bitmap_index++;
		{
			long incident_light_count = m_structure_proxy->m_incident_lights.size();

			for (long vertex_index = 0; vertex_index < incident_light_count; vertex_index++)
			{
				*incident_light++ = m_structure_proxy->m_incident_lights[vertex_index];
				if (--remaining_count == 0)
				{
					current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
					incident_light = (s_vertex_incident_light *)bitmap_2d_address(current_bitmap, 0, 0, 0);
					remaining_count = k_incident_lights_per_bitmap;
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
					long incident_light_count = scenery_object->m_incident_lights.size();

					for (long vertex_index = 0; vertex_index < incident_light_count; vertex_index++)
					{
						*incident_light++ = scenery_object->m_incident_lights[vertex_index];
						if (--remaining_count == 0)
						{
							current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
							incident_light = (s_vertex_incident_light *)bitmap_2d_address(current_bitmap, 0, 0, 0);
							remaining_count = k_incident_lights_per_bitmap;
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
					long incident_light_count = instance->m_incident_lights.size();

					for (long vertex_index = 0; vertex_index < incident_light_count; vertex_index++)
					{
						*incident_light++ = instance->m_incident_lights[vertex_index];
						if (--remaining_count == 0)
						{
							current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
							incident_light = (s_vertex_incident_light *)bitmap_2d_address(current_bitmap, 0, 0, 0);
							remaining_count = k_incident_lights_per_bitmap;
							bitmap_index++;
						}
					}
				}
			}
		}
	}
	{
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
		bitmap_data *current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
		s_vertex_radiance *radiance = (s_vertex_radiance *)bitmap_2d_address(current_bitmap, 0, 0, 0);
		long remaining_count = k_radiances_per_bitmap;

		if (current_bitmap->format != _bitmap_format_a8r8g8b8)
		{
			current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
			radiance = (s_vertex_radiance *)bitmap_2d_address(current_bitmap, 0, 0, 0);
			remaining_count = k_radiances_per_bitmap;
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
					long radiance_count = instance->m_vertex_radiances.size();

					for (long vertex_index = 0; vertex_index < radiance_count; vertex_index++)
					{
						*radiance++ = instance->m_vertex_radiances[vertex_index];
						if (--remaining_count == 0)
						{
							current_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
							radiance = (s_vertex_radiance *)bitmap_2d_address(current_bitmap, 0, 0, 0);
							remaining_count = k_radiances_per_bitmap;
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
	structure_lightmap_group *group;
	bool has_unrasterized_palette;
	long palette_count;
	long definition_count;
	long instance_count;
	long bucket_count;

	tag_block_resize(&lightmap->groups, 1);
	group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
	build_geometry_buckets();

	has_unrasterized_palette = m_unrasterized_palette.m_atlases.size() != 0;
	palette_count = m_palettes.size();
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
				structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, section_index, structure_cluster);
				structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
				c_cluster_proxy *section_proxy = m_structure_proxy->m_sections[section_index];

				if (section_proxy)
				{
					section_proxy->m_lightmap->write_to_tag(NULL, &m_structure_proxy->m_incident_lights, cluster_data->section.raw_vertices.count, &cluster_data->section, &cluster->section_info, section, render_info, false);
				}
				else
				{
					copy_section_without_lightmap(&cluster->section_info, section, &cluster_data->section, render_info, 0);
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

	definition_count = m_instanced_geometry_definitions.size();
	instance_count = m_instanced_geometries.size();
	if (tag_block_resize(&group->poop_definitions, definition_count) && tag_block_resize(&group->instance_render_infos, instance_count) && tag_block_resize(&group->instance_bucket_references, instance_count))
	{
		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];
			lightmap_geometry_render_info *render_info = TAG_BLOCK_GET_ELEMENT(&group->instance_render_infos, instance_index, lightmap_geometry_render_info);
			lightmap_bucket_reference *bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->instance_bucket_references, instance_index, lightmap_bucket_reference);
			short *section_offset;

			if (!tag_block_resize(&bucket_reference->section_offsets, 1))
			{
				match_vassert(THIS_FILE, 1381, false, "c_world_proxy::write_to_tag tag_block_resize failed");
			}
			section_offset = TAG_BLOCK_GET_ELEMENT(&bucket_reference->section_offsets, 0, short);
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
			if (instance)
			{
				if (instance->m_lightmap && instance->m_lightmap->m_chart_references.size() && !instance->m_per_vertex)
				{
					long reference_count = instance->m_lightmap->m_chart_references.size();

					for (long reference_index = 0; reference_index < reference_count; reference_index++)
					{
						c_texture_chart_reference const *reference = instance->m_lightmap->m_chart_references[reference_index];

						if (reference && reference->m_chart)
						{
							render_info->bitmap_index = (short)reference->m_chart->m_atlas->m_bitmap_index;
							render_info->palette_index = (char)reference->m_chart->m_atlas->m_palette_index;
							break;
						}
					}
				}
				if (instance->m_definition_index != NONE)
				{
					s_instanced_geometry_definition *definition = m_instanced_geometry_definitions[instance->m_definition_index];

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
	}
	else
	{
		match_vassert(THIS_FILE, 1460, false, "c_world_proxy::write_to_tag tag_block_resize failed");
	}

	bucket_count = m_geometry_buckets.size();
	printf("writing out %d buckets\n", bucket_count);
	if (tag_block_resize(&group->geometry_buckets, bucket_count))
	{
		for (long bucket_index = 0; bucket_index < bucket_count; bucket_index++)
		{
			s_geometry_bucket const *source_bucket = &m_geometry_buckets[bucket_index];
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
					s_geometry_bucket_vertex const *source_vertex = &source_bucket->m_vertices[vertex_index];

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
void s_section_lightmap::build_vertices(real_matrix4x3 const *transform, long vertex_count, c_vertex_incident_lights *incident_lights, std::vector<c_texture_chart *, c_lightmap_allocator<c_texture_chart * > > *charts, c_lightmap_section_vertices *vertices, c_lightmap_section_vertices *new_vertices, std::vector<word, c_lightmap_allocator<word > > *triangle_list, std::vector<long, c_lightmap_allocator<long > > *new_vertex_source_indices)
{
	std::vector<std::vector<vertex_lookup_datum, c_lightmap_allocator<vertex_lookup_datum > >, c_lightmap_allocator<std::vector<vertex_lookup_datum, c_lightmap_allocator<vertex_lookup_datum > > > > vertex_lookup;
	long reference_count = m_chart_references.size();

	charts->resize(0);
	vertices->resize(vertex_count, s_lightmap_section_vertex());
	vertex_lookup.resize(vertex_count, std::vector<vertex_lookup_datum, c_lightmap_allocator<vertex_lookup_datum > >());
	for (long reference_index = 0; reference_index < reference_count; reference_index++)
	{
		c_texture_chart_reference *reference = m_chart_references[reference_index];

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

			chart->get_packed_triangle_vertices(triangle_index, packed_vertices);

			c_parameterized_triangle const *parameterized_triangle = &chart->m_parameterized_geometry->m_triangles[triangle->m_parameterized_triangle_index];
			long intermediate_triangle_index = parameterized_triangle->m_intermediate_triangle_index;
			c_lightmap_intermediate_triangle const *intermediate_triangle = &chart->m_parameterized_geometry->m_intermediate_geometry->m_triangles[intermediate_triangle_index];
			c_lightmap_mesh_triangle const *mesh_triangle = &chart->m_parameterized_geometry->m_intermediate_geometry->m_mesh_triangles[intermediate_triangle_index];

			match_assert(THIS_FILE, 1585, last_solid_triangle_index+1==intermediate_triangle->m_section_solid_triangle_index);
			last_solid_triangle_index++;
			section_vertex_indices[0] = chart->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices[mesh_triangle->m_vertex_indices[0]].m_section_vertex_index;
			section_vertex_indices[1] = chart->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices[mesh_triangle->m_vertex_indices[1]].m_section_vertex_index;
			section_vertex_indices[2] = chart->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices[mesh_triangle->m_vertex_indices[2]].m_section_vertex_index;

			for (long corner_index = 0; corner_index < k_vertices_per_triangle_count; corner_index++)
			{
				s_texture_chart_vertex const *chart_vertex = &chart->m_vertices[triangle->m_vertex_indices[corner_index]];
				c_parameterized_vertex const *parameterized_vertex = &chart->m_parameterized_geometry->m_vertices[chart_vertex->parameterized_vertex_index];
				long intermediate_vertex_index = parameterized_vertex->m_intermediate_vertex_index;
				c_lightmap_mesh_vertex const *mesh_vertex = &chart->m_parameterized_geometry->m_intermediate_geometry->m_vertices[intermediate_vertex_index];
				std::vector<vertex_lookup_datum, c_lightmap_allocator<vertex_lookup_datum > > *lookup_data = &vertex_lookup[section_vertex_indices[corner_index]];
				long datum_count = lookup_data->size();

				if (datum_count == 0)
				{
					vertex_lookup_datum datum;
					s_lightmap_section_vertex new_vertex_info;

					datum.chart_index = chart_index;
					datum.subchart_index = subchart_index;
					datum.parameterized_vertex_index = chart_vertex->parameterized_vertex_index;
					datum.vertex_index = section_vertex_indices[corner_index];
					triangle_list->push_back((word)section_vertex_indices[corner_index]);
					lookup_data->push_back(datum);
					new_vertex_info.intermediate_vertex_index = intermediate_vertex_index;
					new_vertex_info.texcoord = packed_vertices[corner_index];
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
					long datum_index;

					for (datum_index = 0; datum_index < datum_count; datum_index++)
					{
						vertex_lookup_datum const *datum = &(*lookup_data)[datum_index];

						if (datum->chart_index == chart_index && datum->subchart_index == subchart_index && datum->parameterized_vertex_index == chart_vertex->parameterized_vertex_index)
						{
							triangle_list->push_back((word)datum->vertex_index);
							break;
						}
					}
					if (datum_index == datum_count)
					{
						long new_vertex_index = vertex_count + new_vertex_source_indices->size();
						vertex_lookup_datum datum;
						s_lightmap_section_vertex new_vertex_info;

						datum.chart_index = chart_index;
						datum.subchart_index = subchart_index;
						datum.parameterized_vertex_index = chart_vertex->parameterized_vertex_index;
						datum.vertex_index = new_vertex_index;
						new_vertex_source_indices->push_back(section_vertex_indices[corner_index]);
						lookup_data->push_back(datum);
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

void s_section_lightmap::write_to_tag(real_matrix4x3 const *transform, c_vertex_incident_lights *incident_lights, long vertex_count, geometry_section const *source_section, geometry_section_info const *source_info, lightmap_geometry_section *section, lightmap_geometry_render_info *render_info, bool per_vertex)
{
	tag_block_resize(&section->section_data, 1);

	geometry_section *lightmap_section = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, geometry_section);
	std::vector<word, c_lightmap_allocator<word > > triangle_list;
	c_lightmap_section_vertices initial_vertex_info;
	c_lightmap_section_vertices duplicate_vertex_info;
	std::vector<long, c_lightmap_allocator<long > > duplicate_index_list;
	std::vector<c_texture_chart *, c_lightmap_allocator<c_texture_chart * > > charts;

	if (!per_vertex)
	{
		build_vertices(transform, vertex_count, incident_lights, &charts, &initial_vertex_info, &duplicate_vertex_info, &triangle_list, &duplicate_index_list);
	}
	if (global_lightmap_control.role != _lightmap_role_merge)
	{
		copy_section_without_lightmap(source_info, section, source_section, render_info, (short)duplicate_vertex_info.size());
	}
	if (m_chart_references.size())
	{
		c_texture_chart_reference const *reference = m_chart_references[0];

		render_info->bitmap_index = (short)reference->m_chart->m_atlas->m_bitmap_index;
		render_info->palette_index = (char)reference->m_chart->m_atlas->m_palette_index;
	}
	else
	{
		render_info->bitmap_index = NONE;
		render_info->palette_index = NONE;
	}

	c_texture_atlas const *atlas = m_atlas;

	if (atlas && !per_vertex)
	{
		real_point2d texture_bounds;

		texture_bounds.x = atlas->m_width;
		texture_bounds.y = atlas->m_height;

		long source_vertex_count = lightmap_section->raw_vertices.count;

		if (global_lightmap_control.role != _lightmap_role_merge)
		{
			if (tag_block_resize(&lightmap_section->raw_vertices, lightmap_section->raw_vertices.count + duplicate_index_list.size()))
			{
				long new_vertex_count = duplicate_index_list.size();

				for (long new_vertex_index = 0; new_vertex_index < new_vertex_count; new_vertex_index++)
				{
					long source_vertex_index = duplicate_index_list[new_vertex_index];
					geometry_vertex const *source_vertex = TAG_BLOCK_GET_ELEMENT(&lightmap_section->raw_vertices, source_vertex_index, geometry_vertex);
					geometry_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&lightmap_section->raw_vertices, source_vertex_count + new_vertex_index, geometry_vertex);

					csmemcpy(vertex, source_vertex, sizeof(geometry_vertex));
				}
			}
			else
			{
				printf("ERROR: lightmapper ran out of memory!  you sick bastard!\n");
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
			void *indices = lightmap_section->indices.address;

			csmemcpy(indices, &triangle_list[0], triangle_list.size() * sizeof(word));
		}
		else
		{
			match_vassert(THIS_FILE, 1856, false, "lightmap_section->indices.count<triangle_list.size()?!");
		}
		SET_FLAG(section->section_info.section_lighting_flags, _geometry_section_has_lightmap_texcoords_bit, true);
		SET_FLAG(section->section_info.section_lighting_flags, _geometry_section_has_lightmap_incident_radiosity_bit, true);

		for (long vertex_index = 0; vertex_index < source_vertex_count; vertex_index++)
		{
			geometry_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&lightmap_section->raw_vertices, vertex_index, geometry_vertex);
			real inverse_width = 1.0f / texture_bounds.x;
			real inverse_height = 1.0f / texture_bounds.y;

			if (global_lightmap_control.role != _lightmap_role_merge)
			{
				vertex->primary_lightmap_incident_direction = initial_vertex_info[vertex_index].incident_direction;
			}
			vertex->primary_lightmap_texcoord.x = inverse_width * initial_vertex_info[vertex_index].texcoord.x;
			vertex->primary_lightmap_texcoord.y = inverse_height * initial_vertex_info[vertex_index].texcoord.y;
		}
		for (unsigned int new_vertex_index = 0; new_vertex_index < duplicate_vertex_info.size(); new_vertex_index++)
		{
			geometry_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&lightmap_section->raw_vertices, source_vertex_count + new_vertex_index, geometry_vertex);

			if (global_lightmap_control.role != _lightmap_role_merge)
			{
				vertex->primary_lightmap_incident_direction = duplicate_vertex_info[new_vertex_index].incident_direction;
			}
			vertex->primary_lightmap_texcoord.x = duplicate_vertex_info[new_vertex_index].texcoord.x / texture_bounds.x;
			vertex->primary_lightmap_texcoord.y = duplicate_vertex_info[new_vertex_index].texcoord.y / texture_bounds.y;
		}
		SET_FLAG(section->section_info.geometry_compression_flags, _geometry_compression_secondary_texcoord_bit, true);
	}
}

void c_world_proxy::palettize()
{
	bitmap_group *rasterized_group = bitmap_group_get(global_lightmap_control.editable_bitmap_group.m_tag_index);
	bitmap_group *output_group = bitmap_group_get(global_lightmap_control.output_bitmap_group.m_tag_index);
	long bitmap_count = rasterized_group->bitmaps.count;
	long palette_count;

	for (long bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
	{
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&rasterized_group->bitmaps, bitmap_index, bitmap_data);
		short output_data_index = bitmap_group_add_bitmap(output_group, bitmap->width, bitmap->height, 1, _bitmap_type_2d, _bitmap_format_p8, 0);

		match_assert(THIS_FILE, 1919, output_data_index==bitmap_index);
		if (output_data_index != bitmap_index)
		{
			printf("ERROR: lightmapper ran out of memory!  you sick bastard!\n");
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
		long render_model_section_count = m_structure_proxy->m_render_model_sections.size();

		for (long section_num = 0; section_num < render_model_section_count; section_num++)
		{
			add_atlas_to_palette(m_structure_proxy->m_render_model_sections[section_num]->m_lightmap->m_atlas, section_num, NULL, false);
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

	palette_count = m_palettes.size();
	for (long palette_index = 0; palette_index < palette_count; palette_index++)
	{
		c_section_palette *palette = &m_palettes[palette_index];

		palette->write_output_bitmaps(palette_index, false);
	}
	if (m_unrasterized_palette.m_atlases.size())
	{
		m_unrasterized_palette.write_output_bitmaps(palette_count, true);
	}
}

/* The name is a guess. */
inline bool cluster_bitvectors_overlap(unsigned long const *cluster_bitvector0, unsigned long const *cluster_bitvector1)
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

/* Written after the unoptimized tool of Halo 2 for Windows Vista (2007), which has the search for a bucket in both halves, the radius in a local and the
	unused count at the end. The names nearby_clusters, nearby_cluster_indices, new_bucket_data, new_proxy, bucket_proxy, triangle_list,
	initial_vertex_info, duplicate_vertex_info, duplicate_index_list, garbage and transformed_normal are from there. Unlike there, one array of cluster
	indices serves both halves: with two the code differs. */
void c_world_proxy::build_geometry_buckets()
{
	real cluster_radius = BUCKET_CLUSTER_RADIUS;
	short nearby_cluster_indices[k_maximum_clusters_near_object];

	{
		long scenery_object_count = m_scenery_objects.size();

		for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
		{
			c_scenario_object_proxy *scenery_object = m_scenery_objects[scenery_object_index];

			if (scenery_object)
			{
				unsigned long nearby_clusters[16];
				long total_vertex_count = 0;
				long section_count = scenery_object->m_vertices.size();
				long section_num;
				long bucket_index = NONE;

				csmemset(nearby_clusters, 0, sizeof(nearby_clusters));
				for (section_num = 0; section_num < section_count; section_num++)
				{
					std::vector<s_rasterized_vertex, c_lightmap_allocator<s_rasterized_vertex > > const *section_vertices = scenery_object->m_vertices[section_num];

					if (section_vertices)
					{
						s_scenery_section_bucket_reference *new_bucket_data = new s_scenery_section_bucket_reference();

						total_vertex_count += section_vertices->size();
						scenery_object->m_bucket_references.push_back(new_bucket_data);
					}
					else
					{
						scenery_object->m_bucket_references.push_back(NULL);
					}
				}

				long nearby_cluster_count = structure_clusters_in_sphere((short)scenery_object->m_cluster_index, &scenery_object->m_position, cluster_radius, k_maximum_clusters_near_object, nearby_cluster_indices, NULL);

				for (long cluster_num = 0; cluster_num < nearby_cluster_count; cluster_num++)
				{
					BIT_VECTOR_SET_FLAG(nearby_clusters, nearby_cluster_indices[cluster_num], true);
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
					s_geometry_bucket new_proxy;

					bucket_index = m_geometry_buckets.size();
					new_proxy.m_incident_direction_only = false;
					m_geometry_buckets.push_back(new_proxy);
				}

				s_geometry_bucket *bucket_proxy = &m_geometry_buckets[bucket_index];
				BIT_VECTOR_SET_FLAG(bucket_proxy->m_cluster_bitvector, scenery_object->m_cluster_index, true);

				for (section_num = 0; section_num < section_count; section_num++)
				{
					std::vector<s_rasterized_vertex, c_lightmap_allocator<s_rasterized_vertex > > const *section_vertices = scenery_object->m_vertices[section_num];

					if (section_vertices)
					{
						s_scenery_section_bucket_reference *reference = scenery_object->m_bucket_references[section_num];
						long vertex_count = section_vertices->size();

						reference->bucket_index = bucket_index;
						reference->first_vertex_index = bucket_proxy->m_vertices.size();
						bucket_proxy->m_vertices.resize(bucket_proxy->m_vertices.size() + vertex_count);
						for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
						{
							s_rasterized_vertex const *rasterized_vertex = &(*section_vertices)[vertex_index];
							c_lightmap_intermediate_vertex const *vertex = &scenery_object->m_intermediate_geometry->m_intermediate_vertices[rasterized_vertex->vertex_index];
							s_geometry_bucket_vertex *bucket_vertex;

							match_assert(THIS_FILE, 2132, vertex->m_section_vertex_index>=0 && vertex->m_section_vertex_index<vertex_count);
							bucket_vertex = &bucket_proxy->m_vertices[vertex->m_section_vertex_index + reference->first_vertex_index];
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
	std::vector<word, c_lightmap_allocator<word > > triangle_list;
	c_lightmap_section_vertices initial_vertex_info;
	c_lightmap_section_vertices duplicate_vertex_info;
	std::vector<long, c_lightmap_allocator<long > > duplicate_index_list;
	std::vector<c_texture_chart *, c_lightmap_allocator<c_texture_chart * > > charts;

	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		c_poop_instance_proxy *instance = m_instanced_geometries[instance_index];

		if (instance && instance->m_definition_index != NONE)
		{
			s_instanced_geometry_definition const *definition = m_instanced_geometry_definitions[instance->m_definition_index];
			long bucket_index = NONE;
			long incident_direction_only = !instance->m_per_vertex;
			unsigned long nearby_clusters[16];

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
				long vertex_count = definition->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices.size();
				s_lightmap_section_vertex garbage;

				garbage.intermediate_vertex_index = 0;
				duplicate_vertex_info.resize(0);
				initial_vertex_info.resize(0);
				duplicate_vertex_info.reserve(vertex_count);
				initial_vertex_info.reserve(vertex_count);
				for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					initial_vertex_info.push_back(garbage);
				}
				for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					c_lightmap_intermediate_vertex const *vertex = &definition->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices[vertex_index];

					initial_vertex_info[vertex->m_section_vertex_index].intermediate_vertex_index = vertex_index;
				}
			}

			long total_vertex_count = initial_vertex_info.size() + duplicate_vertex_info.size();
			long nearest_cluster_index = instance->m_cluster_indices.empty() ? 0 : instance->m_cluster_indices[0];
			long nearby_cluster_count = structure_clusters_in_sphere((short)nearest_cluster_index, &instance->m_transform.position, cluster_radius, k_maximum_clusters_near_object, nearby_cluster_indices, NULL);

			for (long cluster_num = 0; cluster_num < nearby_cluster_count; cluster_num++)
			{
				BIT_VECTOR_SET_FLAG(nearby_clusters, nearby_cluster_indices[cluster_num], true);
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
				s_geometry_bucket new_proxy;

				bucket_index = m_geometry_buckets.size();
				new_proxy.m_incident_direction_only = incident_direction_only;
				m_geometry_buckets.push_back(new_proxy);
			}

			s_geometry_bucket *bucket_proxy = &m_geometry_buckets[bucket_index];
			long cluster_count = instance->m_cluster_indices.size();

			for (long cluster_num = 0; cluster_num < cluster_count; cluster_num++)
			{
				BIT_VECTOR_SET_FLAG(bucket_proxy->m_cluster_bitvector, instance->m_cluster_indices[cluster_num], true);
			}

			s_scenery_section_bucket_reference *reference = &instance->m_bucket_reference;
			long initial_vertex_count = initial_vertex_info.size();
			long vertex_count = total_vertex_count;

			reference->bucket_index = bucket_index;
			reference->first_vertex_index = bucket_proxy->m_vertices.size();
			bucket_proxy->m_vertices.resize(bucket_proxy->m_vertices.size() + vertex_count);

			/* nothing uses it: the Vista tool has a local here that is only set to 0. The name is a guess */
			long unused_count = 0;

			if (instance->m_per_vertex)
			{
				for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					s_lightmap_section_vertex const *vertex = vertex_index >= initial_vertex_count ? &duplicate_vertex_info[vertex_index - initial_vertex_count] : &initial_vertex_info[vertex_index];
					long intermediate_vertex_index = vertex->intermediate_vertex_index;
					s_vertex_radiance const *radiance = &instance->m_vertex_radiances[intermediate_vertex_index];
					s_vertex_incident_light const *incident_light = &instance->m_incident_lights[intermediate_vertex_index];
					s_geometry_bucket_vertex *bucket_vertex = &bucket_proxy->m_vertices[vertex_index + reference->first_vertex_index];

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
				for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					s_lightmap_section_vertex const *vertex = vertex_index >= initial_vertex_count ? &duplicate_vertex_info[vertex_index - initial_vertex_count] : &initial_vertex_info[vertex_index];
					s_geometry_bucket_vertex *bucket_vertex = &bucket_proxy->m_vertices[vertex_index + reference->first_vertex_index];

					bucket_vertex->has_color = false;
					bucket_vertex->incident_direction = vertex->incident_direction;
				}
			}
		}
	}
}

/* Without include_neighbors the colors of the clusters behind the portals do not count. */
void c_section_palette::build(bool sample_few_pixels, bool include_neighbors)
{
	std::vector<byte, c_lightmap_allocator<byte > > rasterized_pixel_triples;
	std::vector<byte, c_lightmap_allocator<byte > > color_table;
	unsigned long neighbor_clusters[16];
	long atlas_count = m_atlases.size();
	long maximum_component_count = 0;
	long y;
	long x;
	long component_count;

	color_table.resize(3 * k_colors_per_palette, 0);
	for (long atlas_index = 0; atlas_index < atlas_count; atlas_index++)
	{
		bitmap_group *rasterized_group = bitmap_group_get(global_lightmap_control.editable_bitmap_group.m_tag_index);
		long bitmap_index = m_atlases[atlas_index]->m_bitmap_index;
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&rasterized_group->bitmaps, bitmap_index, bitmap_data);

		maximum_component_count += 3 * bitmap->width * bitmap->height;
	}

	if (include_neighbors && !sample_few_pixels)
	{
		structure_bsp *structure = global_structure_bsp_get();

		csmemset(neighbor_clusters, 0, sizeof(neighbor_clusters));

		std::vector<long, c_lightmap_allocator<long > > cluster_vector;

		cluster_vector.push_back(0);
		for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
		{
			cluster_vector[0] = cluster_index;
			if (has_cluster(&cluster_vector))
			{
				structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
				long portal_count = cluster->portal_indices.count;

				for (long portal_num = 0; portal_num < portal_count; portal_num++)
				{
					short portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, portal_num, short);
					cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);
					long neighbor_cluster_index = portal->cluster_indices[0] == cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

					cluster_vector[0] = neighbor_cluster_index;
					if (!has_cluster(&cluster_vector))
					{
						if (global_lightmap_control.world_proxy->m_structure_proxy->m_sections[neighbor_cluster_index] && global_lightmap_control.world_proxy->m_structure_proxy->m_sections[neighbor_cluster_index]->m_lightmap && global_lightmap_control.world_proxy->m_structure_proxy->m_sections[neighbor_cluster_index]->m_lightmap->m_atlas && !BIT_VECTOR_TEST_FLAG(neighbor_clusters, neighbor_cluster_index))
						{
							c_texture_atlas const *atlas = global_lightmap_control.world_proxy->m_structure_proxy->m_sections[neighbor_cluster_index]->m_lightmap->m_atlas;
							bitmap_group *rasterized_group;
							bitmap_data const *bitmap;
							long bitmap_index;

							BIT_VECTOR_SET_FLAG(neighbor_clusters, neighbor_cluster_index, true);
							rasterized_group = bitmap_group_get(global_lightmap_control.editable_bitmap_group.m_tag_index);
							bitmap_index = atlas->m_bitmap_index;
							bitmap = TAG_BLOCK_GET_ELEMENT(&rasterized_group->bitmaps, bitmap_index, bitmap_data);
							maximum_component_count += 3 * bitmap->width * bitmap->height;
						}
					}
				}
			}
		}
	}

	rasterized_pixel_triples.reserve(maximum_component_count);
	for (long atlas_index = 0; atlas_index < atlas_count; atlas_index++)
	{
		bitmap_group *rasterized_group = bitmap_group_get(global_lightmap_control.editable_bitmap_group.m_tag_index);
		long bitmap_index = m_atlases[atlas_index]->m_bitmap_index;
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&rasterized_group->bitmaps, bitmap_index, bitmap_data);
		unsigned long const *pixel = (unsigned long const *)bitmap_2d_address(bitmap, 0, 0, 0);

		for (y = 0; y < bitmap->height; y++)
		{
			for (x = 0; x < bitmap->width; x++)
			{
				if ((*pixel & 0xFF000000) == 0xFF000000)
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
		structure_bsp *structure = global_structure_bsp_get();

		for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(neighbor_clusters, cluster_index))
			{
				c_texture_atlas const *atlas = global_lightmap_control.world_proxy->m_structure_proxy->m_sections[cluster_index]->m_lightmap->m_atlas;
				bitmap_group *rasterized_group = bitmap_group_get(global_lightmap_control.editable_bitmap_group.m_tag_index);
				long bitmap_index = atlas->m_bitmap_index;
				bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&rasterized_group->bitmaps, bitmap_index, bitmap_data);
				unsigned long const *pixel = (unsigned long const *)bitmap_2d_address(bitmap, 0, 0, 0);

				for (y = 0; y < bitmap->height; y++)
				{
					for (x = 0; x < bitmap->width; x++)
					{
						if ((*pixel & 0xFF000000) == 0xFF000000)
						{
							rasterized_pixel_triples.push_back((byte)((*pixel >> 16) & 0xFF));
							rasterized_pixel_triples.push_back((byte)((*pixel >> 8) & 0xFF));
							rasterized_pixel_triples.push_back((byte)((*pixel) & 0xFF));
						}
						pixel++;
					}
				}
			}
		}
		printf("\n");
	}

	/* the quantizer needs something: shades of gray */
	if (rasterized_pixel_triples.empty())
	{
		for (long component_index = 0; component_index < k_minimum_color_components; component_index += 3)
		{
			long gray = component_index / 3;

			rasterized_pixel_triples.push_back((byte)gray);
			rasterized_pixel_triples.push_back((byte)gray);
			rasterized_pixel_triples.push_back((byte)gray);
		}
	}
	match_assert(THIS_FILE, 2678, !rasterized_pixel_triples.empty());
	while (rasterized_pixel_triples.size() < k_minimum_color_components)
	{
		rasterized_pixel_triples.insert(rasterized_pixel_triples.end(), rasterized_pixel_triples.begin(), rasterized_pixel_triples.end());
	}

	component_count = rasterized_pixel_triples.size();
	initnet(&rasterized_pixel_triples[0], component_count, 1);
	learn();
	unbiasnet();
	writecolourmap(&color_table[0]);
	m_colors.resize(k_colors_per_palette, 0);
	unsigned long *color = &m_colors[0];

	for (long color_index = 0; color_index < k_colors_per_palette; color_index++)
	{
		*color++ = 0xFF000000 | color_table[3 * color_index] << 16 | color_table[3 * color_index + 1] << 8 | color_table[3 * color_index + 2];
	}
	inxbuild();
}

void c_section_palette::build_and_get_errors(std::vector<real, c_lightmap_allocator<real > > *errors)
{
	long atlas_count = m_atlases.size();

	build(false, false);
	errors->clear();
	for (long atlas_index = 0; atlas_index < atlas_count; atlas_index++)
	{
		bitmap_group *rasterized_group = bitmap_group_get(global_lightmap_control.editable_bitmap_group.m_tag_index);
		long bitmap_index = m_atlases[atlas_index]->m_bitmap_index;
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&rasterized_group->bitmaps, bitmap_index, bitmap_data);
		real error_squared = 0.0f;
		long pixel_count = 0;

		for (long y = 0; y < bitmap->height; y++)
		{
			for (long x = 0; x < bitmap->width; x++)
			{
				unsigned long pixel = *(unsigned long const *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);

				if ((pixel & 0xFF000000) == 0xFF000000)
				{
					byte color_index = (byte)inxsearch((pixel >> 16) & 0xFF, (pixel >> 8) & 0xFF, pixel & 0xFF);
					real_rgb_color actual_color;
					real_rgb_color palette_color;
					real red_difference;
					real green_difference;
					real blue_difference;

					pixel32_to_real_rgb_color(pixel, &actual_color);
					pixel32_to_real_rgb_color(m_colors[color_index], &palette_color);
					pixel_count++;
					actual_color.red *= 256.0f;
					actual_color.green *= 256.0f;
					actual_color.blue *= 256.0f;
					palette_color.red *= 256.0f;
					palette_color.green *= 256.0f;
					palette_color.blue *= 256.0f;
					red_difference = palette_color.red - actual_color.red;
					green_difference = palette_color.green - actual_color.green;
					blue_difference = palette_color.blue - actual_color.blue;
					error_squared += red_difference * red_difference + green_difference * green_difference + blue_difference * blue_difference;
				}
			}
		}
		errors->push_back((real)(sqrt(error_squared) / pixel_count));
	}
}

void c_section_palette::write_output_bitmaps(long palette_index, bool sample_few_pixels)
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
		bitmap_group *rasterized_group = bitmap_group_get(global_lightmap_control.editable_bitmap_group.m_tag_index);
		bitmap_group *output_group = bitmap_group_get(global_lightmap_control.output_bitmap_group.m_tag_index);
		long bitmap_index = m_atlases[atlas_index]->m_bitmap_index;
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&rasterized_group->bitmaps, bitmap_index, bitmap_data);
		bitmap_data *output_bitmap = TAG_BLOCK_GET_ELEMENT(&output_group->bitmaps, bitmap_index, bitmap_data);

		m_atlases[atlas_index]->m_palette_index = palette_index;
		for (long y = 0; y < bitmap->height; y++)
		{
			for (long x = 0; x < bitmap->width; x++)
			{
				unsigned long pixel = *(unsigned long const *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);
				byte *output_pixel = (byte *)bitmap_2d_address(output_bitmap, (short)x, (short)y, 0);

				if ((pixel & 0xFF000000) == 0xFF000000)
				{
					*output_pixel = (byte)inxsearch((pixel >> 16) & 0xFF, (pixel >> 8) & 0xFF, pixel & 0xFF);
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
void c_world_proxy::add_atlas_to_palette(c_texture_atlas *atlas, long cluster_index, std::vector<long, c_lightmap_allocator<long > > const *cluster_indices, bool unrasterized)
{
	if (unrasterized)
	{
		m_unrasterized_palette.m_atlases.push_back(atlas);
	}
	else
	{
		long palette_proxy_count = m_palettes.size();
		long best_palette_proxy_index = NONE;
		real best_error_increase = FLT_MAX;
		real lonesome_error;

		{
			c_section_palette proxy;
			std::vector<real, c_lightmap_allocator<real > > errors;

			proxy.m_atlases.push_back(atlas);
			proxy.build_and_get_errors(&errors);
			lonesome_error = errors[0];
		}
		for (long palette_index = 0; palette_index < palette_proxy_count; palette_index++)
		{
			c_section_palette *palette = &m_palettes[palette_index];

			if (!cluster_indices || palette->has_cluster(cluster_indices) || palette_index == palette_proxy_count - 1 && best_palette_proxy_index == NONE)
			{
				std::vector<real, c_lightmap_allocator<real > > current_errors;
				real error_increase;

				palette->m_atlases.push_back(atlas);
				palette->build_and_get_errors(&current_errors);
				palette->m_errors.push_back(lonesome_error);
				error_increase = get_maximum_error_increase(&palette->m_errors, &current_errors);
				palette->m_errors.pop_back();
				palette->m_atlases.pop_back();
				if (error_increase < best_error_increase)
				{
					best_error_increase = error_increase;
					best_palette_proxy_index = palette_index;
				}
			}
		}
		match_assert(THIS_FILE, 2897, !palette_proxy_count || best_palette_proxy_index!=NONE);

		if (palette_proxy_count >= k_maximum_section_palettes - 1 || best_error_increase <= 0.01f)
		{
			c_section_palette *palette = &m_palettes[best_palette_proxy_index];

			if (cluster_index != NONE)
			{
				palette->m_cluster_indices.push_back(cluster_index);
			}
			palette->m_atlases.push_back(atlas);
			palette->m_errors.push_back(lonesome_error);
		}
		else
		{
			c_section_palette *palette;

			m_palettes.push_back(c_section_palette());
			palette = &m_palettes[m_palettes.size() - 1];
			if (cluster_index != NONE)
			{
				palette->m_cluster_indices.push_back(cluster_index);
			}
			palette->m_atlases.push_back(atlas);
			palette->m_errors.push_back(lonesome_error);
		}
	}
}

/* Of several slaves only the first lights the vertices of the objects. */
static bool lightmap_rasterizes_vertices()
{
	return global_lightmap_control.slave_index == NONE || global_lightmap_control.slave_index == 0;
}

void c_scenario_object_proxy::rasterize(long *progress, long progress_total)
{
	long section_count = m_sections.size();

	for (long section_num = 0; section_num < section_count; section_num++)
	{
		s_scenery_section const *section = &m_sections[section_num];
		s_section_lightmap *lightmap = m_lightmaps[section_num];
		std::vector<s_rasterized_vertex, c_lightmap_allocator<s_rasterized_vertex > > *vertices = m_vertices[section_num];
		long section_index = section->section_index;

		if (lightmap && vertices)
		{
			long vertex_count = m_intermediate_geometry->m_intermediate_vertices.size();
			std::vector<long, c_lightmap_allocator<long > > vertex_indices_to_vertex_data_indices(m_intermediate_geometry->m_intermediate_vertices.size(), NONE);

			if (lightmap_rasterizes_vertices())
			{
				bool unrasterized = lightmap_cluster_is_unrasterized(m_cluster_index);
				unsigned long inside_bsp_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_VERTICES_PER_GEOMETRY_SECTION + 1)];
				long best_distance_indices[MAXIMUM_VERTICES_PER_GEOMETRY_SECTION];
				real best_distances[MAXIMUM_VERTICES_PER_GEOMETRY_SECTION];
				long vertex_index;

				activate_section_grids(section_num);
				csmemset(inside_bsp_bitvector, 0, sizeof(inside_bsp_bitvector));
				for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					c_lightmap_intermediate_vertex const *intermediate_vertex = &m_intermediate_geometry->m_intermediate_vertices[vertex_index];
					c_lightmap_mesh_vertex const *vertex = &m_intermediate_geometry->m_vertices[vertex_index];

					if (intermediate_vertex->m_section_index == section_index)
					{
						long vertex_data_index = vertices->size();
						s_rasterized_vertex data;
						real_rgb_radiance radiance;
						real_linear_rgb_color degamma_color;

						data.vertex_index = vertex_index;
						bool outside_geometry = lightmap_point_is_outside_geometry(&vertex->m_position, &vertex->m_normal, &vertex->m_normal);

						if (outside_geometry)
						{
							BIT_VECTOR_SET_FLAG(inside_bsp_bitvector, vertex_data_index, true);
						}
						else
						{
							BIT_VECTOR_SET_FLAG(inside_bsp_bitvector, vertex_data_index, false);
						}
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
								c_lightmap_material const *material = &m_intermediate_geometry->m_materials[intermediate_vertex->m_material_index];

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
						match_assert(THIS_FILE, 3402, vertex_data_index<MAXIMUM_VERTICES_PER_GEOMETRY_SECTION);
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
						c_lightmap_intermediate_triangle const *intermediate_triangle = &m_intermediate_geometry->m_triangles[triangle_index];
						c_lightmap_mesh_triangle const *triangle = &m_intermediate_geometry->m_mesh_triangles[triangle_index];

						if (intermediate_triangle->m_section_index == section_index)
						{
							for (long corner_index = 0; corner_index < k_vertices_per_triangle_count; corner_index++)
							{
								long vertex_index = triangle->m_vertex_indices[corner_index];
								c_lightmap_mesh_vertex const *vertex = &m_intermediate_geometry->m_vertices[vertex_index];
								long vertex_data_index = vertex_indices_to_vertex_data_indices[vertex_index];

								if (!BIT_VECTOR_TEST_FLAG(inside_bsp_bitvector, vertex_data_index))
								{
									for (long other_corner_index = 0; other_corner_index < k_vertices_per_triangle_count; other_corner_index++)
									{
										if (other_corner_index != corner_index)
										{
											long other_vertex_index = triangle->m_vertex_indices[other_corner_index];
											c_lightmap_mesh_vertex const *other_vertex = &m_intermediate_geometry->m_vertices[other_vertex_index];
											long other_vertex_data_index = vertex_indices_to_vertex_data_indices[other_vertex_index];

											if (BIT_VECTOR_TEST_FLAG(inside_bsp_bitvector, other_vertex_data_index))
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
						if (m_intermediate_geometry->m_intermediate_vertices[vertex_index].m_section_index == section_index)
						{
							long vertex_data_index = vertex_indices_to_vertex_data_indices[vertex_index];

							if (!BIT_VECTOR_TEST_FLAG(inside_bsp_bitvector, vertex_data_index) && best_distance_indices[vertex_data_index] != NONE)
							{
								long nearest_vertex_index = best_distance_indices[vertex_data_index];

								(*vertices)[vertex_data_index].color = (*vertices)[nearest_vertex_index].color;
								(*vertices)[vertex_data_index].incident_direction = (*vertices)[nearest_vertex_index].incident_direction;
							}
						}
					}
				}
			}
		}
	}
	activate_default_grids();
	global_lightmap_control.current_proxy = NULL;
}

void c_scenario_object_proxy::write_to_tag(lightmap_scenery_object_info *info, lightmap_bucket_reference *bucket_reference)
{
	long render_model_section_count = m_render_model_section_count;
	long section_count = m_sections.size();

	if (!tag_block_resize(&bucket_reference->section_offsets, render_model_section_count))
	{
		match_vassert(THIS_FILE, 3596, false, "c_scenario_object_proxy::write_to_tag - tag_block_resize failed");
	}
	for (long section_index = 0; section_index < render_model_section_count; section_index++)
	{
		*TAG_BLOCK_GET_ELEMENT(&bucket_reference->section_offsets, section_index, short) = NONE;
	}
	for (long section_num = 0; section_num < section_count; section_num++)
	{
		s_scenery_section const *section = &m_sections[section_num];
		long section_index = section->section_index;
		short *section_offset = TAG_BLOCK_GET_ELEMENT(&bucket_reference->section_offsets, section_index, short);
		s_scenery_section_bucket_reference const *reference = m_bucket_references[section_num];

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
			s_vertex_incident_light *light = &m_incident_lights[vertex_indices[index]];
			light->add(incident_direction, luminance * weights[index]);
		}
	}

}

void c_poop_instance_proxy::add_light_sample(real_vector3d const *incident_direction, real luminance, long const *vertex_indices, real const *weights)
{
	for (long index = 0; index < k_vertices_per_triangle_count; index++)
	{
		if (vertex_indices[index] != NONE && weights[index] > _real_epsilon)
		{
			s_vertex_incident_light *light = &m_incident_lights[vertex_indices[index]];
			light->add(incident_direction, luminance * weights[index]);
		}
	}

}

static bool vertex_is_ours(long vertex_index)
{
	return global_lightmap_control.role != _lightmap_role_slave || vertex_index % global_lightmap_control.slave_count == global_lightmap_control.slave_index;
}

/* The slaves share the work: every one takes the points whose number fits. */
void c_poop_instance_proxy::rasterize_vertices(long *vertex_counter)
{
	c_lightmap_intermediate_geometry const *geometry = global_lightmap_control.world_proxy->m_instanced_geometry_definitions[m_definition_index]->m_parameterized_geometry->m_intermediate_geometry;
	bool unrasterized = true;
	long cluster_count = m_cluster_indices.size();
	long vertex_count;

	for (long cluster_num = 0; cluster_num < cluster_count; cluster_num++)
	{
		if (!lightmap_cluster_is_unrasterized(m_cluster_indices[cluster_num]))
		{
			unrasterized = false;
			break;
		}
	}

	vertex_count = geometry->m_intermediate_vertices.size();
	for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		c_lightmap_intermediate_vertex const *intermediate_vertex = &geometry->m_intermediate_vertices[vertex_index];
		c_lightmap_mesh_vertex const *vertex = &geometry->m_vertices[vertex_index];
		real_point3d worldspace_point;
		real_vector3d worldspace_normal;

		matrix4x3_transform_point(&m_transform, &vertex->m_position, &worldspace_point);
		matrix4x3_transform_normal(&m_transform, &vertex->m_normal, &worldspace_normal);
		normalize3d(&worldspace_normal);
		if (!unrasterized)
		{
			++*vertex_counter;
			if (vertex_is_ours(*vertex_counter))
			{
				real_point3d offset_position;

				point_from_line3d(&worldspace_point, &worldspace_normal, SURFACE_OFFSET, &offset_position);
				if (lightmap_point_is_outside_geometry(&offset_position, &worldspace_normal, &worldspace_normal))
				{
					real_rgb_radiance radiance;
					real_vector3d i_r_v;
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
						c_lightmap_material const *material = &geometry->m_materials[intermediate_vertex->m_material_index];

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
					s_vertex_radiance *vertex_radiance = &m_vertex_radiances[vertex_index];

					vertex_radiance->add(&radiance, 1.0f);
				}
				else
				{
					real_rgb_radiance garbage = { 1.0f, 1.0f, 1.0f };
					s_vertex_radiance *vertex_radiance = &m_vertex_radiances[vertex_index];

					vertex_radiance->add(&garbage, -1.0f);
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
			++*vertex_counter;
			if (vertex_is_ours(*vertex_counter))
			{
				c_lightmap_intermediate_edge const *edge = &geometry->m_edges[edge_index];
				c_lightmap_intermediate_vertex const *intermediate_vertex = &geometry->m_intermediate_vertices[edge->m_vertex_indices[0]];
				real_point3d midpoint;
				real_vector3d midnormal;
				real_point3d offset_position;

				real_vector3d *position_vector = (real_vector3d *)&midpoint;

				add_vectors3d((real_vector3d const *)&geometry->m_vertices[edge->m_vertex_indices[0]].m_position, (real_vector3d const *)&geometry->m_vertices[edge->m_vertex_indices[1]].m_position, position_vector);
				scale_vector3d(position_vector, 0.5f, position_vector);
				add_vectors3d(&geometry->m_vertices[edge->m_vertex_indices[0]].m_normal, &geometry->m_vertices[edge->m_vertex_indices[1]].m_normal, &midnormal);
				scale_vector3d(&midnormal, 0.5f, &midnormal);
				matrix4x3_transform_point(&m_transform, &midpoint, &midpoint);
				matrix4x3_transform_normal(&m_transform, &midnormal, &midnormal);
				normalize3d(&midnormal);
				point_from_line3d(&midpoint, &midnormal, SURFACE_OFFSET, &offset_position);
				if (lightmap_point_is_outside_geometry(&offset_position, &midnormal, &midnormal))
				{
					real_rgb_radiance radiance;
					real_vector3d i_r_v;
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
						c_lightmap_material const *material = &geometry->m_materials[intermediate_vertex->m_material_index];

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
					s_vertex_radiance *vertex_radiance0 = &m_vertex_radiances[edge->m_vertex_indices[0]];

					vertex_radiance0->add(&radiance, 0.5f);
					if (m_vertex_radiances[edge->m_vertex_indices[1]].is_invalid())
					{
						m_vertex_radiances[edge->m_vertex_indices[1]].clear();
					}
					s_vertex_radiance *vertex_radiance1 = &m_vertex_radiances[edge->m_vertex_indices[1]];

					vertex_radiance1->add(&radiance, 0.5f);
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
			s_vertex_incident_light *light = &m_incident_lights[vertex_indices[index]];
			light->add(incident_direction, luminance * weights[index]);
		}
	}

}

/* The first pass gives a vertex the light of all vertices that are the same, the second gives it back to them. */
static void share_incident_light(c_lightmap_intermediate_geometry const *geometry, c_vertex_incident_lights *incident_lights, long *bitvector_bits, long vertex_index, long pass)
{
	long edge_count = geometry->m_edges.size();

	if (!BIT_VECTOR_TEST_FLAG(bitvector_bits, vertex_index))
	{
		BIT_VECTOR_SET_FLAG(bitvector_bits, vertex_index, true);
		for (long edge_index = 0; edge_index < edge_count; edge_index++)
		{
			c_lightmap_intermediate_edge const *edge = &geometry->m_edges[edge_index];

			if (edge->m_shared_edge_index != NONE)
			{
				for (long side_index = 0; side_index < k_vertices_per_edge_count; side_index++)
				{
					if (!BIT_VECTOR_TEST_FLAG(bitvector_bits, edge->m_vertex_indices[side_index]))
					{
						if (pass == 0)
						{
							if (geometry->vertices_match(edge->m_vertex_indices[side_index], vertex_index))
							{
								long other_vertex_index = edge->m_vertex_indices[side_index];
								s_vertex_incident_light *light = &(*incident_lights)[vertex_index];

								light->add(&(*incident_lights)[other_vertex_index]);
								BIT_VECTOR_SET_FLAG(bitvector_bits, edge->m_vertex_indices[side_index], true);
							}
						}
						else if (pass == 1)
						{
							if (geometry->vertices_match(edge->m_vertex_indices[side_index], vertex_index))
							{
								long other_vertex_index = edge->m_vertex_indices[side_index];
								s_vertex_incident_light *light = &(*incident_lights)[other_vertex_index];
								s_vertex_incident_light const *other_light = &(*incident_lights)[vertex_index];

								*light = *other_light;
								BIT_VECTOR_SET_FLAG(bitvector_bits, edge->m_vertex_indices[side_index], true);
							}
						}
					}
				}
			}
		}
	}
}

/* A vertex that is inside of something gets the light of the nearest vertex of its triangles that is not. */
static void fill_invalid_geometry_vertices(c_lightmap_intermediate_geometry const *geometry, c_vertex_radiances *radiances, c_vertex_incident_lights *incident_lights)
{
	unsigned long inside_bsp_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_VERTICES_PER_GEOMETRY_SECTION + 1)];
	real best_distances[MAXIMUM_VERTICES_PER_GEOMETRY_SECTION];
	long best_distance_indices[MAXIMUM_VERTICES_PER_GEOMETRY_SECTION];
	long vertex_count = geometry->m_intermediate_vertices.size();
	long triangle_count;

	csmemset(inside_bsp_bitvector, 0, sizeof(inside_bsp_bitvector));
	for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		best_distance_indices[vertex_index] = NONE;
		best_distances[vertex_index] = 1048576.0f;
		if (!(*radiances)[vertex_index].is_invalid())
		{
			BIT_VECTOR_SET_FLAG(inside_bsp_bitvector, vertex_index, true);
		}
	}

	triangle_count = geometry->m_triangles.size();
	for (long triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_lightmap_mesh_triangle const *triangle = &geometry->m_mesh_triangles[triangle_index];

		for (long corner_index = 0; corner_index < k_vertices_per_triangle_count; corner_index++)
		{
			long vertex_index = triangle->m_vertex_indices[corner_index];
			c_lightmap_mesh_vertex const *vertex = &geometry->m_vertices[vertex_index];

			if (!BIT_VECTOR_TEST_FLAG(inside_bsp_bitvector, vertex_index))
			{
				for (long other_corner_index = 0; other_corner_index < k_vertices_per_triangle_count; other_corner_index++)
				{
					if (other_corner_index != corner_index)
					{
						long other_vertex_index = triangle->m_vertex_indices[other_corner_index];
						c_lightmap_mesh_vertex const *other_vertex = &geometry->m_vertices[other_vertex_index];

						if (BIT_VECTOR_TEST_FLAG(inside_bsp_bitvector, other_vertex_index))
						{
							real distance_squared = distance_squared3d(&other_vertex->m_position, &vertex->m_position);

							if (distance_squared < best_distances[vertex_index])
							{
								best_distances[vertex_index] = distance_squared;
								best_distance_indices[vertex_index] = other_vertex_index;
							}
						}
					}
				}
			}
		}
	}

	for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		if (!BIT_VECTOR_TEST_FLAG(inside_bsp_bitvector, vertex_index) && best_distance_indices[vertex_index] != NONE)
		{
			long nearest_vertex_index = best_distance_indices[vertex_index];

			(*radiances)[vertex_index].clear();
			(*radiances)[vertex_index].add(&(*radiances)[nearest_vertex_index]);
			(*incident_lights)[vertex_index].clear();
			(*incident_lights)[vertex_index].add(&(*incident_lights)[nearest_vertex_index]);
		}
	}
}

void c_world_proxy::fill_invalid_vertices()
{
	long instance_count = m_instanced_geometries.size();
	char buff[100];

	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		c_poop_instance_proxy *instance;

		sprintf(buff, "poop %d of %d", instance_index, instance_count);
		instance = m_instanced_geometries[instance_index];
		if (instance && instance->m_lightmap && instance->m_per_vertex)
		{
			fill_invalid_geometry_vertices(m_instanced_geometry_definitions[instance->m_definition_index]->m_parameterized_geometry->m_intermediate_geometry, &instance->m_vertex_radiances, &instance->m_incident_lights);
		}
	}
}

static void share_incident_lights(c_lightmap_intermediate_geometry const *geometry, c_vertex_incident_lights *incident_lights)
{
	std::vector<long, c_lightmap_allocator<long > > replaced_bitvector;
	long edge_count = geometry->m_edges.size();

	replaced_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(geometry->m_intermediate_vertices.size()), 0);
	for (long pass = 0; pass < 2; pass++)
	{
		csmemset(&replaced_bitvector[0], 0, BIT_VECTOR_SIZE_IN_BYTES(geometry->m_intermediate_vertices.size()));
		for (long edge_index = 0; edge_index < edge_count; edge_index++)
		{
			c_lightmap_intermediate_edge const *edge = &geometry->m_edges[edge_index];

			if (edge->m_shared_edge_index != NONE)
			{
				share_incident_light(geometry, incident_lights, &replaced_bitvector[0], edge->m_vertex_indices[0], pass);
				share_incident_light(geometry, incident_lights, &replaced_bitvector[0], edge->m_vertex_indices[1], pass);
			}
		}
	}
}

void c_world_proxy::finish_rasterization()
{
	long scenery_object_count;
	long instance_count;
	char buff[100];

	if (m_structure_proxy->m_parameterized_geometry)
	{
		share_incident_lights(m_structure_proxy->m_parameterized_geometry->m_intermediate_geometry, &m_structure_proxy->m_incident_lights);
	}
	else
	{
		share_incident_lights(m_structure_proxy->m_intermediate_geometry, &m_structure_proxy->m_incident_lights);
	}

	scenery_object_count = m_scenery_objects.size();
	for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
	{
		c_scenario_object_proxy *scenery_object;

		sprintf(buff, "object %d of %d", scenery_object_index, scenery_object_count);
		scenery_object = m_scenery_objects[scenery_object_index];
		if (scenery_object)
		{
			share_incident_lights(scenery_object->m_intermediate_geometry, &scenery_object->m_incident_lights);
		}
	}

	instance_count = m_instanced_geometries.size();
	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		c_poop_instance_proxy *instance;

		sprintf(buff, "poop %d of %d", instance_index, instance_count);
		instance = m_instanced_geometries[instance_index];
		if (instance && instance->m_lightmap)
		{
			share_incident_lights(m_instanced_geometry_definitions[instance->m_definition_index]->m_parameterized_geometry->m_intermediate_geometry, &instance->m_incident_lights);
		}
	}
}

void c_world_proxy::prepare_rasterization()
{
	char buff[100];

	if (m_structure_proxy->m_parameterized_geometry)
	{
		m_structure_proxy->m_incident_lights.resize(m_structure_proxy->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices.size(), s_vertex_incident_light());
	}
	else
	{
		m_structure_proxy->m_incident_lights.resize(m_structure_proxy->m_intermediate_geometry->m_intermediate_vertices.size(), s_vertex_incident_light());
	}

	{
		long scenery_object_count = m_scenery_objects.size();

		for (long scenery_object_index = 0; scenery_object_index < scenery_object_count; scenery_object_index++)
		{
			c_scenario_object_proxy *scenery_object;

			sprintf(buff, "object %d of %d", scenery_object_index, scenery_object_count);
			scenery_object = m_scenery_objects[scenery_object_index];
			if (scenery_object)
			{
				scenery_object->m_incident_lights.resize(scenery_object->m_intermediate_geometry->m_intermediate_vertices.size(), s_vertex_incident_light());
			}
		}
	}

	{
		long instance_count = m_instanced_geometries.size();

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
		{
			c_poop_instance_proxy *instance;

			sprintf(buff, "poop %d of %d", instance_index, instance_count);
			instance = m_instanced_geometries[instance_index];
			if (instance && instance->m_lightmap)
			{
				s_instanced_geometry_definition const *definition = m_instanced_geometry_definitions[instance->m_definition_index];

				instance->m_incident_lights.resize(definition->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices.size(), s_vertex_incident_light());
				if (instance->m_per_vertex)
				{
					instance->m_vertex_radiances.resize(definition->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices.size(), s_vertex_radiance());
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
		m_photon_maps[photon_map_index] = match_new(THIS_FILE, 3691, c_photon_map)(k_expected_photon_count);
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
		std::vector<s_rasterized_vertex, c_lightmap_allocator<s_rasterized_vertex > > *vertices = m_render_model_section_vertices[section_num];

		if (section && vertices)
		{
			long vertex_count = m_intermediate_geometry->m_intermediate_vertices.size();
			std::vector<long, c_lightmap_allocator<long > > vertex_indices_to_vertex_data_indices(m_intermediate_geometry->m_intermediate_vertices.size(), NONE);

			if (lightmap_rasterizes_vertices())
			{
				for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					c_lightmap_intermediate_vertex const *intermediate_vertex = &m_intermediate_geometry->m_intermediate_vertices[vertex_index];
					c_lightmap_mesh_vertex const *vertex = &m_intermediate_geometry->m_vertices[vertex_index];

					if (intermediate_vertex->m_section_index == section->m_section_index)
					{
						long vertex_data_index = vertices->size();
						s_rasterized_vertex data;
						real_point3d offset_position;
						real_vector3d i_r_v;
						real_rgb_radiance radiance;
						real_xyz_radiance radiance_xyz;
						real_linear_rgb_color degamma_color;

						data.vertex_index = vertex_index;
						point_from_line3d(&vertex->m_position, &vertex->m_normal, SURFACE_OFFSET, &offset_position);
						compute_light_value(NONE, &offset_position, &vertex->m_normal, &vertex->m_normal, &radiance, true, &i_r_v);

						long vertex_indices[k_vertices_per_triangle_count] = { vertex_index, NONE, NONE };
						real vertex_scales[k_vertices_per_triangle_count] = { 1.0f, 0.0f, 0.0f };

						rgb_radiance_to_xyz(&radiance, &radiance_xyz);
						if (global_lightmap_control.current_proxy)
						{
							global_lightmap_control.current_proxy->add_light_sample(&i_r_v, radiance_xyz.y, vertex_indices, vertex_scales);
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
						match_assert(THIS_FILE, 3946, vertex_data_index<MAXIMUM_VERTICES_PER_GEOMETRY_SECTION);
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
		m_photon_maps[photon_map_index] = match_new(THIS_FILE, 4065, c_photon_map)(k_expected_photon_count);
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
		m_photon_maps[photon_map_index] = match_new(THIS_FILE, 4164, c_photon_map)(k_expected_photon_count);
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
		m_photon_maps[photon_map_index] = match_new(THIS_FILE, 4468, c_photon_map)(k_expected_photon_count);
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
					c_texture_chart_reference *reference = section->m_lightmap->m_chart_references[reference_index];

					if (reference)
					{
						c_texture_chart *chart = reference->m_chart;
						long subchart_count = chart->m_subcharts.size();

						for (long subchart_index = 0; subchart_index < subchart_count; subchart_index++)
						{
							c_texture_chart_subchart const *subchart = &chart->m_subcharts[subchart_index];

							progress_total += (subchart->m_bounds.y1 - subchart->m_bounds.y0) * (subchart->m_bounds.x1 - subchart->m_bounds.x0);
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
					if (m_structure_proxy->m_intermediate_geometry->m_intermediate_vertices[vertex_index].m_section_index == section->m_section_index)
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
			progress_total += m_scenery_objects[scenery_object_index]->m_intermediate_geometry->m_intermediate_vertices.size();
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
					progress_total += m_instanced_geometry_definitions[instance->m_definition_index]->m_parameterized_geometry->m_intermediate_geometry->m_intermediate_vertices.size();
				}
				else
				{
					long reference_count = instance->m_lightmap->m_chart_references.size();

					for (long reference_index = 0; reference_index < reference_count; reference_index++)
					{
						c_texture_chart_reference *reference = instance->m_lightmap->m_chart_references[reference_index];

						if (reference)
						{
							c_texture_chart *chart = reference->m_chart;
							long subchart_count = chart->m_subcharts.size();

							for (long subchart_index = 0; subchart_index < subchart_count; subchart_index++)
							{
								c_texture_chart_subchart const *subchart = &chart->m_subcharts[subchart_index];

								progress_total += (subchart->m_bounds.y1 - subchart->m_bounds.y0) * (subchart->m_bounds.x1 - subchart->m_bounds.x0);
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
					c_texture_chart_reference *reference = section->m_lightmap->m_chart_references[reference_index];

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
		long counter = 0;

		for (long instance_index = 0; instance_index < instance_count; instance_index++)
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
						c_texture_chart_reference *reference = instance->m_lightmap->m_chart_references[reference_index];

						if (reference)
						{
							reference->m_chart->rasterize_subcharts(&running_total, progress_total, &instance->m_transform, instance->m_unrasterized);
						}
					}
				}
				global_lightmap_control.current_proxy = NULL;
			}
		}
	}
}
