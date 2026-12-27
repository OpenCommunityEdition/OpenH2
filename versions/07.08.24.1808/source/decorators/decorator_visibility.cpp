/* ---------- headers */

#include "cseries/cseries.h"
#include "decorators/decorator_projected_decals.h"
#include "decorators/decorators.h"
#include "math/color_math.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "..\\decorators\\decorator_visibility.cpp"

static real const k_cell_bounding_sphere_scale = 1.7320508f;

/* ---------- globals */

s_visible_cell c_decorator_placement_definition::m_visible_cells[k_max_number_of_visible_cells];
long c_decorator_placement_definition::m_number_of_visible_cells;

/* ---------- public code */

void c_decorator_placement_definition::process_visibility(render_camera const *camera) const
{
	real_rectangle3d extents;
	real_rectangle3d clipped_aabb;
	real_plane3d const *planes;
	c_visibility_collection *camera_collection = visibility_collection_get_global_camera_collection();
	s_visibility_region const *region = camera_collection->get_region();

	extents = region->projections[0].volume.world_bounds;

	clip_aabb_to_cell(&clipped_aabb, &extents, &camera->position, k_decorator_block_fade_distance);

	planes = region->projections[0].volume.world_planes;

	m_number_of_visible_cells = 0;
	if (m_decorator_cell_collections.count > 0)
	{
		process_visibility_helper(0, planes, &clipped_aabb, &m_grid_origin, (m_cell_count_per_dimension * k_decorator_block_size) / 2.0f);
	}
}

void c_decorator_placement_definition::query_intersect_cells(real_rectangle3d const &bounds) const
{
	real_plane3d planes[6];

	planes[0].d = -bounds.x0;
	planes[0].n = *global_backward3d;
	planes[1].d = bounds.x1;
	planes[1].n = *global_forward3d;
	planes[2].d = -bounds.y0;
	planes[2].n = *global_right3d;
	planes[3].d = bounds.y1;
	planes[3].n = *global_left3d;
	planes[4].d = -bounds.z0;
	planes[4].n = *global_down3d;
	planes[5].d = bounds.z1;
	planes[5].n = *global_up3d;

	m_number_of_visible_cells = 0;
	if (m_decorator_cell_collections.count > 0)
	{
		process_visibility_helper(0, planes, &bounds, &m_grid_origin, (m_cell_count_per_dimension * k_decorator_block_size) / 2.0f);
	}
}

void c_decorator_placement_definition::process_visibility_helper(
	short cell_index,
	real_plane3d const *planes,
	real_rectangle3d const *bounds,
	real_point3d const *center,
	real size) const
{
	if (cell_index == NONE)
	{
		return;
	}

	c_decorator_cell_collection const &cell = get_decorator_collection(cell_index);

	if (bounds->x0 > center->x + size || bounds->x1 < center->x - size
		|| bounds->y0 > center->y + size || bounds->y1 < center->y - size
		|| bounds->z0 > center->z + size || bounds->z1 < center->z - size)
	{
		return;
	}
	else
	{
		if (size - k_decorator_block_half_size < _real_epsilon && size - k_decorator_block_half_size > -_real_epsilon)
		{
			bool culled = frustum_cull_cell(center, size, planes);

			if (!culled && VALID_INDEX(m_number_of_visible_cells, k_max_number_of_visible_cells))
			{
				m_visible_cells[m_number_of_visible_cells].cell_index = cell_index;
				m_visible_cells[m_number_of_visible_cells].center = *center;
				m_number_of_visible_cells++;
			}

			return;
		}

		match_assert(THIS_FILE, 144, &cell);

		real_point3d child_center;
		real half_size = 0.5f * size;

		child_center.x = center->x - half_size;
		child_center.y = center->y - half_size;
		child_center.z = center->z - half_size;
		process_visibility_helper(cell.m_child_indices[0], planes, bounds, &child_center, half_size);

		child_center.x = center->x - half_size;
		child_center.y = center->y - half_size;
		child_center.z = center->z + half_size;
		process_visibility_helper(cell.m_child_indices[1], planes, bounds, &child_center, half_size);

		child_center.x = center->x - half_size;
		child_center.y = center->y + half_size;
		child_center.z = center->z - half_size;
		process_visibility_helper(cell.m_child_indices[2], planes, bounds, &child_center, half_size);

		child_center.x = center->x - half_size;
		child_center.y = center->y + half_size;
		child_center.z = center->z + half_size;
		process_visibility_helper(cell.m_child_indices[3], planes, bounds, &child_center, half_size);

		child_center.x = center->x + half_size;
		child_center.y = center->y - half_size;
		child_center.z = center->z - half_size;
		process_visibility_helper(cell.m_child_indices[4], planes, bounds, &child_center, half_size);

		child_center.x = center->x + half_size;
		child_center.y = center->y - half_size;
		child_center.z = center->z + half_size;
		process_visibility_helper(cell.m_child_indices[5], planes, bounds, &child_center, half_size);

		child_center.x = center->x + half_size;
		child_center.y = center->y + half_size;
		child_center.z = center->z - half_size;
		process_visibility_helper(cell.m_child_indices[6], planes, bounds, &child_center, half_size);

		child_center.x = center->x + half_size;
		child_center.y = center->y + half_size;
		child_center.z = center->z + half_size;
		process_visibility_helper(cell.m_child_indices[7], planes, bounds, &child_center, half_size);
	}
}

bool c_decorator_placement_definition::frustum_cull_cell(real_point3d const *center, real size, real_plane3d const *planes) const
{
	for (long i = 0; i < 6; i++)
	{
		real distance = plane3d_distance_to_point(&planes[i], center);

		if (distance >= size * k_cell_bounding_sphere_scale)
		{
			return true;
		}
	}

	return false;
}

void c_decorator_placement_definition::debug_draw_octree() const
{
	if (m_decorator_cell_collections.count > 0)
	{
		debug_draw_octree_helper(0, &m_grid_origin, (m_cell_count_per_dimension * k_decorator_block_size) / 2.0f);
	}
}

void c_decorator_placement_definition::debug_draw_octree_helper(short cell_index, real_point3d const *center, real size) const
{
	if (cell_index == NONE)
	{
		return;
	}

	c_decorator_cell_collection const &cell = get_decorator_collection(cell_index);

	match_assert(THIS_FILE, 239, &cell);

	if (cell.m_child_indices[0] == NONE
		|| cell.m_child_indices[1] == NONE
		|| cell.m_child_indices[2] == NONE
		|| cell.m_child_indices[3] == NONE
		|| cell.m_child_indices[4] == NONE
		|| cell.m_child_indices[5] == NONE
		|| cell.m_child_indices[6] == NONE
		|| cell.m_child_indices[7] == NONE)
	{
		real_rectangle3d bounds;
		real_argb_color color;

		bounds.x0 = center->x - size;
		bounds.x1 = center->x + size;
		bounds.y0 = center->y - size;
		bounds.y1 = center->y + size;
		bounds.z0 = center->z - size;
		bounds.z1 = center->z + size;
		color.alpha = 1.0f;
		color.red = 1.0f;
		color.green = 0.6f;
		color.blue = 1.0f;
		render_debug_box_outline(false, &bounds, &color);
	}

	real_point3d child_center;
	real half_size = 0.5f * size;

	child_center.x = center->x - half_size;
	child_center.y = center->y - half_size;
	child_center.z = center->z - half_size;
	debug_draw_octree_helper(cell.m_child_indices[0], &child_center, half_size);

	child_center.x = center->x - half_size;
	child_center.y = center->y - half_size;
	child_center.z = center->z + half_size;
	debug_draw_octree_helper(cell.m_child_indices[1], &child_center, half_size);

	child_center.x = center->x - half_size;
	child_center.y = center->y + half_size;
	child_center.z = center->z - half_size;
	debug_draw_octree_helper(cell.m_child_indices[2], &child_center, half_size);

	child_center.x = center->x - half_size;
	child_center.y = center->y + half_size;
	child_center.z = center->z + half_size;
	debug_draw_octree_helper(cell.m_child_indices[3], &child_center, half_size);

	child_center.x = center->x + half_size;
	child_center.y = center->y - half_size;
	child_center.z = center->z - half_size;
	debug_draw_octree_helper(cell.m_child_indices[4], &child_center, half_size);

	child_center.x = center->x + half_size;
	child_center.y = center->y - half_size;
	child_center.z = center->z + half_size;
	debug_draw_octree_helper(cell.m_child_indices[5], &child_center, half_size);

	child_center.x = center->x + half_size;
	child_center.y = center->y + half_size;
	child_center.z = center->z - half_size;
	debug_draw_octree_helper(cell.m_child_indices[6], &child_center, half_size);

	child_center.x = center->x + half_size;
	child_center.y = center->y + half_size;
	child_center.z = center->z + half_size;
	debug_draw_octree_helper(cell.m_child_indices[7], &child_center, half_size);
}

void c_decorator_placement_definition::debug_draw_visible_cells() const
{
	for (long i = 0; i < m_number_of_visible_cells; i++)
	{
		real_rectangle3d bounds;
		real_argb_color color;

		bounds.x0 = m_visible_cells[i].center.x - k_decorator_block_size * 0.5f;
		bounds.x1 = m_visible_cells[i].center.x + k_decorator_block_size * 0.5f;
		bounds.y0 = m_visible_cells[i].center.y - k_decorator_block_size * 0.5f;
		bounds.y1 = m_visible_cells[i].center.y + k_decorator_block_size * 0.5f;
		bounds.z0 = m_visible_cells[i].center.z - k_decorator_block_size * 0.5f;
		bounds.z1 = m_visible_cells[i].center.z + k_decorator_block_size * 0.5f;
		color.alpha = 1.0f;
		color.red = 0.0f;
		color.green = 0.6f;
		color.blue = 1.0f;
		render_debug_box_outline(false, &bounds, &color);
	}
}

void c_decorator_placement_definition::debug_draw_visible_placements() const
{
	c_decorator_placement_definition const &placement_definition = get();

	match_assert(THIS_FILE, 343, &placement_definition);

	for (long i = 0; i < m_number_of_visible_cells; i++)
	{
		real_point3d cell_origin;
		c_decorator_cell_collection const &collection = placement_definition.get_decorator_collection(m_visible_cells[i].cell_index);

		cell_origin.x = m_visible_cells[i].center.x - k_decorator_block_size * 0.5f;
		cell_origin.y = m_visible_cells[i].center.y - k_decorator_block_size * 0.5f;
		cell_origin.z = m_visible_cells[i].center.z - k_decorator_block_size * 0.5f;

		match_assert(THIS_FILE, 354, &collection);

		for (long group_index = 0; group_index < collection.m_decorator_group_count; group_index++)
		{
			s_decorator_group const &decorator_group = placement_definition.get_decorator_group(group_index + collection.m_first_group_index);

			match_assert(THIS_FILE, 359, &decorator_group);

			if (decorator_group.decorator_set_index != NONE)
			{
				c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(decorator_group.m_decorator_cache_block_index);

				match_assert(THIS_FILE, 364, &cache_block);

				if (cache_block.loaded_in_cache())
				{
					for (long j = 0; j < decorator_group.placement_count; j++)
					{
						long placement_index = decorator_group.first_placement_index + j;

						if (placement_index >= 0 && placement_index < cache_block.get_placement_count())
						{
							s_decorator_placement const &placement = cache_block.get_placement(decorator_group.first_placement_index + j);
							real_point3d position = decompress_position(placement.x, placement.y, placement.z);
							real_vector3d normal = decompress_up_vector(placement.compressed_up);

							position.x += cell_origin.x;
							position.y += cell_origin.y;
							position.z += cell_origin.z;
							render_debug_vector(false, &position, &normal, 0.25f, global_real_argb_yellow);
						}
					}
				}
			}
		}
	}

	for (long decal_index = 0; decal_index < m_decals.count; decal_index++)
	{
		s_decorator_projected_decal const &decal = get_projected_decal(decal_index);
		real_matrix4x3 matrix;
		real_rectangle3d bounds;

		decorator_build_decal_bounding_volume(decal, &matrix, &bounds);
		render_debug_box_outline_oriented(false, &bounds, &matrix, global_real_argb_blue);
	}
}
