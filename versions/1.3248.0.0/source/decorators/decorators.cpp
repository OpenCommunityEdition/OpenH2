#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "decorators/decorators.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/object_lights.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\decorators\\decorators.cpp"

/* ---------- globals */

c_decorator_placement_definition c_decorator_placement_definition::g_placement;

/* ---------- public code */

void c_decorator_placement_definition::new_block_proc(void *block)
{
	c_decorator_placement_definition *placement = (c_decorator_placement_definition *)block;

	placement->m_grid_origin.x = 0.0f;
	placement->m_grid_origin.y = 0.0f;
	placement->m_grid_origin.z = 0.0f;
	placement->m_cell_count_per_dimension = k_default_decorator_cells_per_dimension;
}

c_decorator_placement_definition::c_decorator_placement_definition()
{
	m_number_of_visible_cells = 0;
	m_cell_count_per_dimension = k_maximum_decorator_cells_per_dimension;
}

c_decorator_cache_block &c_decorator_placement_definition::get_decorator_cache_block(long cache_block_index)
{
	return *TAG_BLOCK_GET_ELEMENT(&m_cache_blocks, cache_block_index, c_decorator_cache_block);
}

c_decorator_cache_block const &c_decorator_placement_definition::get_decorator_cache_block(long cache_block_index) const
{
	return *TAG_BLOCK_GET_ELEMENT(&m_cache_blocks, cache_block_index, c_decorator_cache_block);
}

/* nobody calls it; the name is ours */

void c_decorator_placement_definition::prepare_for_cache(long owner_tag_index)
{
	long index;

	for (index = 0; index < m_cache_blocks.count; index++)
	{
		c_decorator_cache_block &cache_block = get_decorator_cache_block(index);

		cache_block.prepare_for_cache(owner_tag_index);
	}
}

bool c_decorator_placement_definition::update_placement_lighting(s_decorator_placement &placement, long cell_x, long cell_y, long cell_z) const
{
	render_radiosity radiosity;
	real_point3d position = decompress_position(placement.x, placement.y, placement.z);
	bool lighting_valid = false;
	real_rgb_color lightmap_color = {0.0f, 0.0f, 0.0f};
	real_rgb_color diffuse_color = {0.0f, 0.0f, 0.0f};
	real intensity = 0.0f;
	long sample_count = 0;
	real const k_sample_distance = 0.05f;
	static real_vector2d const sample_offsets[] =
	{
		{0.0f, 0.0f},
		{k_sample_distance, 0.0f},
		{-k_sample_distance, 0.0f},
		{0.0f, k_sample_distance},
		{0.0f, -k_sample_distance},
		{k_sample_distance, k_sample_distance},
		{-k_sample_distance, k_sample_distance},
		{k_sample_distance, -k_sample_distance},
		{-k_sample_distance, -k_sample_distance}
	};

	position.x += cell_x * k_decorator_block_size;
	position.y += cell_y * k_decorator_block_size;
	position.z += cell_z * k_decorator_block_size + 0.1f;

	for (long sample_index = 0; sample_index < NUMBEROF(sample_offsets); sample_index++)
	{
		real_point3d offset_position = position;

		offset_position.x += sample_offsets[sample_index].i;
		offset_position.y += sample_offsets[sample_index].j;

		lighting_valid = !lights_distant_lighting_at_point(2, NONE, true, &offset_position, &radiosity, NULL);
		if (lighting_valid)
		{
			real_rgb_color temp;

			pixel32_to_real_rgb_color(radiosity.lightmap_color, &temp);
			lightmap_color.red += temp.red;
			lightmap_color.green += temp.green;
			lightmap_color.blue += temp.blue;

			pixel32_to_real_rgb_color(radiosity.diffuse_color, &temp);
			diffuse_color.red += temp.red;
			diffuse_color.green += temp.green;
			diffuse_color.blue += temp.blue;

			intensity += magnitude3d(&radiosity.incident_radiosity_vector);
			sample_count++;

			if (sample_count == 1)
			{
				normalize3d(&radiosity.incident_radiosity_vector);
				placement.compressed_light_direction = compress_light_vector(
					radiosity.incident_radiosity_vector.i,
					radiosity.incident_radiosity_vector.j,
					radiosity.incident_radiosity_vector.k);
			}
		}
	}

	if (sample_count > 0)
	{
		real scale = 1.0f / sample_count;

		lightmap_color.red *= scale;
		lightmap_color.green *= scale;
		lightmap_color.blue *= scale;
		diffuse_color.red *= scale;
		diffuse_color.green *= scale;
		diffuse_color.blue *= scale;
		intensity *= scale;

		placement.lightmap_color = real_rgb_color_to_pixel32(&lightmap_color);
		placement.tint_color = real_rgb_color_to_pixel32(&diffuse_color);
		placement.light_intensity = intensity;
	}

	return sample_count > 0;
}

void c_decorator_cache_block::prepare_for_cache(long owner_tag_index)
{
}

void c_decorator_placement_definition::dispose_from_old_structure_bsp(void)
{
}
