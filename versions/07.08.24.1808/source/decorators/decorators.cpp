/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#ifdef TAG_BUILD
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/runtime_platform.h"
#include "cseries/sort.h"
#endif
#include "decorators/decorators.h"
#ifdef TAG_BUILD
#include "decorators/decorator_projected_decals.h"
#include "decorators/decoratorutils.h"
#include "editor/editor_stubs.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#endif
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/object_lights.h"
#ifdef TAG_BUILD
#include "physics/collisions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#endif
#include "render/render.h"
#include "scenario/scenario.h"
#ifdef TAG_BUILD
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "shell/shell.h"
#endif
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

#include <math.h>
#include <stdlib.h>

#endif

/* ---------- constants */

#define THIS_FILE "..\\decorators\\decorators.cpp"

#ifdef TAG_BUILD

enum
{
	k_kilo = 1024
};

enum
{
	k_decorator_front_collision_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_instanced_geometry_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit),
	k_decorator_back_collision_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_instanced_geometry_bit) |
		FLAG(_collision_test_back_facing_surfaces_bit)
};

/* ---------- macros */

/* the first cell of the grid in one dimension, for the methods of c_decorator_placement_definition */
#define DECORATOR_FIRST_CELL(origin) (real_to_long_floor((origin) * k_decorator_block_inverse_size) - (m_cell_count_per_dimension >> 1))

/* ---------- structures */

struct s_decorator_cache_block_data_v1
{
	tag_block placements;
	rasterizer_vertex_buffer decal_vertex_buffer;
	rasterizer_vertex_buffer sprite_vertex_buffer;
};

/* ---------- prototypes */

void count_decorators_of_cell(c_decorator_placement_definition &placement_definition, c_decorator_cell_collection &collection, long cell_x, long cell_y, long cell_z, long dimension);
static bool compare_placements_x(void const *a, void const *b, void const *data);
static bool compare_placements_y(void const *a, void const *b, void const *data);
static bool compare_placements_z(void const *a, void const *b, void const *data);
static bool convert_decorator_cache_block_data_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements,
	tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

#endif

/* ---------- globals */

c_decorator_placement_definition c_decorator_placement_definition::g_placement;

#ifdef TAG_BUILD

extern enum_definition decorator_type_enum;
extern tag_block_definition decorator_placement_block;
extern tag_block_definition scenario_decorator_set_palette_entry_block;
extern tag_struct_definition global_geometry_block_info_struct;

TAG_BLOCK(decal_vertices_block, 64*k_kilo, sizeof(rasterizer_vertex_decorator_decal), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	{ _field_real_point2d, "texcoord 0*" },
	{ _field_real_point2d, "texcoord 1*" },
	{ _field_rgb_color, "color*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(indices_block, 64*k_kilo, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(sprite_vertices_block, 64*k_kilo, sizeof(rasterizer_vertex_decorator_sprite), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	{ _field_real_vector3d, "offset*" },
	{ _field_real_vector3d, "axis*" },
	{ _field_real_point2d, "texcoord*" },
	{ _field_rgb_color, "color*" },
	FIELD_TERMINATOR
};

static tag_field decorator_cache_block_data_v1[] =
{
	{ _field_block, "placements", &decorator_placement_block },
	{ _field_vertex_buffer, "decal vertex buffer" },
	{ _field_vertex_buffer, "sprite vertex buffer" },
	FIELD_TERMINATOR
};

static tag_field decorator_cache_block_data_v2[] =
{
	{ _field_block, "placements*", &decorator_placement_block },
	{ _field_block, "decal vertices*", &decal_vertices_block },
	{ _field_block, "decal indices*", &indices_block },
	{ _field_vertex_buffer, "decal vertex buffer*" },
	FIELD_PAD(16),
	{ _field_block, "sprite vertices*", &sprite_vertices_block },
	{ _field_block, "sprite indices*", &indices_block },
	{ _field_vertex_buffer, "sprite vertex buffer*" },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

static tag_field_set decorator_cache_block_data_block_field_sets[] =
{
	TAG_FIELD_SET(decorator_cache_block_data_v1, 0, convert_decorator_cache_block_data_v1, sizeof(s_decorator_cache_block_data_v1)),
	TAG_FIELD_SET(decorator_cache_block_data_v2, 0, NULL, sizeof(struct s_decorator_cache_block_data))
};

static TAG_BLOCK_WITH_FIELD_SETS(decorator_cache_block_data_block, "decorator_cache_block_data_block", 1, decorator_cache_block_data_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(decorator_cache_block_block, c_decorator_placement_definition::k_maximum_cache_block_count, sizeof(c_decorator_cache_block), c_decorator_cache_block::postprocess, NULL, c_decorator_cache_block::delete_element)
{
	{ _field_struct, "geometry block info*", &global_geometry_block_info_struct },
	{ _field_block, "cache block data*", &decorator_cache_block_data_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(decorator_group_block, c_decorator_placement_definition::k_maximum_group_count, sizeof(s_decorator_group), NULL, NULL, NULL)
{
	{ _field_char_block_index, "decorator set*", &scenario_decorator_set_palette_entry_block },
	{ _field_char_enum, "decorator_type*", &decorator_type_enum },
	{ _field_char_integer, "shader index*" },
	{ _field_char_integer, "compressed radius*" },
	{ _field_short_integer, "cluster*" },
	{ _field_short_block_index, "cache block*", &decorator_cache_block_block },
	{ _field_short_integer, "decorator start index*" },
	{ _field_short_integer, "decorator count*" },
	{ _field_short_integer, "vertex start offset*" },
	{ _field_short_integer, "vertex count*" },
	{ _field_short_integer, "index start offset*" },
	{ _field_short_integer, "index count*" },
	{ _field_long_integer, "compressed bounding center*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(decorator_cell_collection_block, c_decorator_placement_definition::k_maximum_cell_collection_count, sizeof(c_decorator_cell_collection), NULL, NULL, NULL)
{
	{ _field_array_start, "child indices", (void *)8 },
	{ _field_short_integer, "child index" },
	FIELD_ARRAY_END,
	{ _field_short_block_index, "cache block index", &decorator_cache_block_block },
	{ _field_short_integer, "group count" },
	{ _field_long_integer, "group start index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(decorator_projected_decal_block, c_decorator_placement_definition::k_maximum_projected_decal_count, sizeof(s_decorator_projected_decal), NULL, NULL, NULL)
{
	{ _field_char_block_index, "decorator set", &scenario_decorator_set_palette_entry_block },
	{ _field_char_integer, "decorator class" },
	{ _field_char_integer, "decorator permutation" },
	{ _field_char_integer, "sprite index" },
	{ _field_real_point3d, "position" },
	{ _field_real_vector3d, "left" },
	{ _field_real_vector3d, "up" },
	{ _field_real_vector3d, "extents" },
	{ _field_real_point3d, "previous position" },
	FIELD_TERMINATOR
};

static tag_field decorator_cache_definition_fields[] =
{
	{ _field_real_point3d, "grid origin" },
	{ _field_long_integer, "cell count per dimension" },
	{ _field_block, "cache blocks", &decorator_cache_block_block },
	{ _field_block, "groups", &decorator_group_block },
	{ _field_block, "cells", &decorator_cell_collection_block },
	{ _field_block, "decals", &decorator_projected_decal_block },
	FIELD_TERMINATOR
};

static tag_field_set decorator_cache_definition_field_sets[] =
{
	TAG_FIELD_SET(decorator_cache_definition_fields, 0, NULL, sizeof(c_decorator_placement_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(decorators_block, "decorators", 1, decorator_cache_definition_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(decorators, DECORATORS_DEFINITION_TAG, 1, 0, NONE, NULL, decorators_block);

TAG_BLOCK_DEFINITION(decorator_placement_definition_block, "decorator_placement_definition_block", 1, decorator_cache_definition_field_sets, NULL, NULL, c_decorator_placement_definition::new_block_proc, NULL, NULL);

static long g_decorator_counts[k_number_of_decorator_types];

/* by type */
static long const g_maximum_group_placement_counts[k_number_of_decorator_types] = { 30, 200, 0, 200, 200, 150 };
static long const g_minimum_group_placement_counts[k_number_of_decorator_types] = { 16, 64, 64, 64, 64, 64 };
static long const g_maximum_group_radii[k_number_of_decorator_types] = { 2, 4, 4, 4, 4, 4 };

/* the second four are only for cross quads */
enum
{
	k_vertices_per_cross_quad = 8
};

static real_point3d const k_sprite_corners[k_vertices_per_cross_quad] =
{
	{ 0.0f, 0.0f, 0.0f },
	{ 0.0f, 0.0f, 1.0f },
	{ 0.0f, 1.0f, 1.0f },
	{ 0.0f, 1.0f, 0.0f },
	{ 0.0f, 0.0f, 0.0f },
	{ 0.0f, 0.0f, 1.0f },
	{ 1.0f, 0.0f, 1.0f },
	{ 1.0f, 0.0f, 0.0f }
};

static real_point3d const k_decal_corners[4] =
{
	{ 0.0f, 0.0f, 0.0f },
	{ 0.0f, 1.0f, 0.0f },
	{ 1.0f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.0f }
};

static sort_elements_compare_function g_placement_compare_functions[] =
{
	compare_placements_x,
	compare_placements_y,
	compare_placements_z
};

#endif

/* ---------- public code */

c_decorator_placement_definition const &c_decorator_placement_definition::get()
{
#ifdef TAG_BUILD
	scenario *current_scenario = global_scenario_get();

	return *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 45, current_scenario)->decorators, 0, c_decorator_placement_definition);
#else
	return *TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->decorator_placement, 0, c_decorator_placement_definition);
#endif
}

c_decorator_placement_definition const &c_decorator_placement_definition::get_tag(long tag_index)
{
	return *(c_decorator_placement_definition const *)tag_get(DECORATORS_DEFINITION_TAG, tag_index);
}

void c_decorator_placement_definition::initialize_for_new_structure_bsp()
{
#ifdef TAG_BUILD
	if (game_in_editor())
	{
		c_decorator_placement_definition &placement_definition = get_for_editing();

		placement_definition.rebuild(rasterizer_lightmaps_available(), false, false);
	}
#endif

	m_number_of_visible_cells = 0;
}

void c_decorator_placement_definition::dispose_from_old_structure_bsp()
{
}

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

c_decorator_cell_collection &c_decorator_placement_definition::get_decorator_collection(long collection_index)
{
	return *TAG_BLOCK_GET_ELEMENT(&m_decorator_cell_collections, collection_index, c_decorator_cell_collection);
}

c_decorator_cell_collection const &c_decorator_placement_definition::get_decorator_collection(long collection_index) const
{
	return *TAG_BLOCK_GET_ELEMENT(&m_decorator_cell_collections, collection_index, c_decorator_cell_collection);
}

c_decorator_cache_block &c_decorator_placement_definition::get_decorator_cache_block(long cache_block_index)
{
	return *TAG_BLOCK_GET_ELEMENT(&m_cache_blocks, cache_block_index, c_decorator_cache_block);
}

c_decorator_cache_block const &c_decorator_placement_definition::get_decorator_cache_block(long cache_block_index) const
{
	return *TAG_BLOCK_GET_ELEMENT(&m_cache_blocks, cache_block_index, c_decorator_cache_block);
}

s_decorator_group &c_decorator_placement_definition::get_decorator_group(long group_index)
{
	return *TAG_BLOCK_GET_ELEMENT(&m_groups, group_index, s_decorator_group);
}

s_decorator_group const &c_decorator_placement_definition::get_decorator_group(long group_index) const
{
	return *TAG_BLOCK_GET_ELEMENT(&m_groups, group_index, s_decorator_group);
}

/* nobody calls it; the name is ours */
long c_decorator_placement_definition::get_group_count() const
{
	return m_groups.count;
}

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

c_decorator_cell_collection::c_decorator_cell_collection()
{
	long child_index;

	for (child_index = 0; child_index < k_children_per_decorator_cell; child_index++)
	{
		m_child_indices[child_index] = NONE;
	}
}

s_decorator_placement const &c_decorator_cache_block::get_placement(long placement_index) const
{
	s_decorator_cache_block_data const *data = get_data();

	return *TAG_BLOCK_GET_ELEMENT(&data->placements, placement_index, s_decorator_placement);
}

long c_decorator_cache_block::get_placement_count() const
{
	s_decorator_cache_block_data const *data = get_data();

	match_assert(THIS_FILE, 344, data);

	return data->placements.count;
}

s_decorator_cache_block_data const *c_decorator_cache_block::get_data() const
{
	return TAG_BLOCK_GET_ELEMENT(&m_cache_block_data, 0, s_decorator_cache_block_data);
}

s_decorator_cache_block_data *c_decorator_cache_block::get_data()
{
	return TAG_BLOCK_GET_ELEMENT(&m_cache_block_data, 0, s_decorator_cache_block_data);
}

bool c_decorator_cache_block::loaded_in_cache() const
{
	return geometry_cache_block_load((geometry_block_info *)&m_geometry_block_info);
}

void c_decorator_cache_block::prepare_for_cache(long owner_tag_index)
{
#ifdef TAG_BUILD
	if (get_runtime_platform_type() == _runtime_platform_xbox)
	{
		geometry_section_prepare_for_cache(owner_tag_index, this, sizeof(c_decorator_cache_block), &m_cache_block_data, &m_geometry_block_info, _tag_file_cache_invalid, NULL);
	}
#endif
}

#ifdef TAG_BUILD

/* ---------- code of the tag programs */

c_decorator_placement_definition &c_decorator_placement_definition::get_for_editing()
{
	scenario *current_scenario = global_scenario_get();

	return *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 55, current_scenario)->decorators, 0, c_decorator_placement_definition);
}

long c_decorator_placement_definition::add_group()
{
	return tag_block_add_element(&m_groups);
}

s_decorator_group &c_decorator_placement_definition::insert_group(long group_index)
{
	for (long collection_index = 0; collection_index < m_decorator_cell_collections.count; collection_index++)
	{
		c_decorator_cell_collection *collection = &get_decorator_collection(collection_index);

		if (collection->m_first_group_index >= group_index)
		{
			collection->m_first_group_index++;
		}
	}

	tag_block_insert_element(&m_groups, group_index);

	return get_decorator_group(group_index);
}

void c_decorator_placement_definition::placement_was_inserted(s_decorator_placement_reference const &reference)
{
	for (long group_index = 0; group_index < m_groups.count; group_index++)
	{
		s_decorator_group *group = &get_decorator_group(group_index);

		if (group->first_placement_index > reference.placement_index ||
			(group->first_placement_index == reference.placement_index && group_index != reference.group_index))
		{
			group->first_placement_index++;
		}
		else if (group_index == reference.group_index)
		{
			group->placement_count++;
		}
	}
}

void c_decorator_placement_definition::placement_was_deleted(s_decorator_placement_reference const &reference)
{
	for (long group_index = 0; group_index < m_groups.count; group_index++)
	{
		s_decorator_group *group = &get_decorator_group(group_index);

		if (group->m_decorator_cache_block_index == reference.cache_block_index)
		{
			if (group->first_placement_index > reference.placement_index)
			{
				group->first_placement_index--;
			}
			else if (group->first_placement_index <= reference.placement_index && group->first_placement_index + group->placement_count > reference.placement_index)
			{
				group->placement_count--;
			}
		}
	}
}

void c_decorator_placement_definition::for_each_cell_helper(
	t_cell_function function,
	long collection_index,
	long cell_x,
	long cell_y,
	long cell_z,
	long dimension)
{
	match_assert(THIS_FILE, 685, function!=NULL);

	c_decorator_cell_collection *collection = &get_decorator_collection(collection_index);
	long child_dimension = dimension >> 1;

	function(*this, *collection, cell_x, cell_y, cell_z, dimension);

	for (long child_index = 0; child_index < NUMBEROF(collection->m_child_indices); child_index++)
	{
		if (collection->m_child_indices[child_index] != NONE)
		{
			long child_x = TEST_FLAG(child_index, 2) ? cell_x + child_dimension : cell_x;
			long child_y = TEST_FLAG(child_index, 1) ? cell_y + child_dimension : cell_y;
			long child_z = TEST_FLAG(child_index, 0) ? cell_z + child_dimension : cell_z;

			for_each_cell_helper(
				function,
				collection->m_child_indices[child_index],
				child_x,
				child_y,
				child_z,
				child_dimension);
		}
	}
}

/* Its code was taken out; count_decorators_of_cell is what is left of it. Class, parameter and callers are inferred from the Vista build of August 2007,
	the name from the texts that build_for_structure_bsp gives it. */
void c_decorator_placement_definition::print_status(char const *title)
{
}

/* Adds the placements of a cell to the counts of the types. */
void count_decorators_of_cell(
	c_decorator_placement_definition &placement_definition,
	c_decorator_cell_collection &collection,
	long cell_x,
	long cell_y,
	long cell_z,
	long dimension)
{
	if (dimension == 1)
	{
		scenario *scenario = global_scenario_get();

		for (long group_index = 0; group_index < collection.m_decorator_group_count; group_index++)
		{
			s_decorator_group const &group = placement_definition.get_decorator_group(group_index + collection.m_first_group_index);

			if (group.placement_count > 0)
			{
				tag_reference *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);
				c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(palette_entry->index);

				match_assert(THIS_FILE, 1092, decorator_set);

				c_decorator_class_definition const &decorator_class = decorator_set->get_class(group.class_index);
				long &decorator_count = g_decorator_counts[decorator_class.get_type()];

				decorator_count += group.placement_count;
			}
		}
	}
}

static void build_sprite_vertices(
	rasterizer_vertex_decorator_sprite *vertices,
	word *indices,
	short first_vertex_index,
	real width,
	real height,
	real_point3d const *position,
	real_vector3d const *axis,
	real angle,
	pixel32 color,
	real_rectangle2d const *texture_bounds,
	real_point2d const *origin,
	long decorator_type)
{
	if (decorator_type == _decorator_type_cross_quad)
	{
		for (short vertex_index = 0; vertex_index < 8; vertex_index++)
		{
			real_point3d offset = k_sprite_corners[vertex_index];
			real_matrix4x3 rotation;

			offset.z -= 1.0f - origin->y;
			offset.z *= height;
			if (vertex_index >= 4)
			{
				offset.x -= origin->x;
				offset.x *= width;
			}
			else
			{
				offset.y -= origin->x;
				offset.y *= width;
			}

			matrix4x3_rotation_from_axis_and_angle(&rotation, axis, sin(angle), cos(angle));
			matrix4x3_transform_point(&rotation, &offset, &offset);

			vertices->position = *position;
			vertices->position.x += offset.x;
			vertices->position.y += offset.y;
			vertices->position.z += offset.z;

			if (vertex_index < 4)
			{
				vertices->texcoord.x = k_sprite_corners[vertex_index].y > 0.0f ? texture_bounds->x1 : texture_bounds->x0;
				vertices->texcoord.y = k_sprite_corners[vertex_index].z > 0.0f ? texture_bounds->y0 : texture_bounds->y1;
			}
			else
			{
				vertices->texcoord.x = k_sprite_corners[vertex_index].x > 0.0f ? texture_bounds->x1 : texture_bounds->x0;
				vertices->texcoord.y = k_sprite_corners[vertex_index].z > 0.0f ? texture_bounds->y0 : texture_bounds->y1;
			}
			vertices->color = color;
			vertices++;
		}

		indices[0] = (word)first_vertex_index;
		indices[1] = (word)first_vertex_index + 2;
		indices[2] = (word)first_vertex_index + 1;
		indices[3] = (word)first_vertex_index + 2;
		indices[4] = (word)first_vertex_index;
		indices[5] = (word)first_vertex_index + 3;
		indices[6] = (word)first_vertex_index + 4;
		indices[7] = (word)first_vertex_index + 6;
		indices[8] = (word)first_vertex_index + 5;
		indices[9] = (word)first_vertex_index + 6;
		indices[10] = (word)first_vertex_index + 4;
		indices[11] = (word)first_vertex_index + 7;
	}
	else
	{
		for (short vertex_index = 0; vertex_index < 4; vertex_index++)
		{
			real_point3d offset = k_sprite_corners[vertex_index];

			offset.y -= origin->x;
			offset.z -= 1.0f - origin->y;

			offset.y *= width;
			offset.z *= height;

			vertices->position = *position;
			set_real_vector3d(&vertices->offset, offset.x, offset.y, offset.z);
			vertices->axis = *axis;

			if (decorator_type == _decorator_type_screen_facing_quad)
			{
				vertices->texcoord.x = k_sprite_corners[vertex_index].y > 0.0f ? texture_bounds->x0 : texture_bounds->x1;
			}
			else
			{
				vertices->texcoord.x = k_sprite_corners[vertex_index].y > 0.0f ? texture_bounds->x1 : texture_bounds->x0;
			}
			vertices->texcoord.y = k_sprite_corners[vertex_index].z > 0.0f ? texture_bounds->y0 : texture_bounds->y1;
			vertices->color = color;
			vertices++;
		}

		indices[0] = (word)first_vertex_index;
		indices[1] = (word)first_vertex_index + 2;
		indices[2] = (word)first_vertex_index + 1;
		indices[3] = (word)first_vertex_index + 2;
		indices[4] = (word)first_vertex_index;
		indices[5] = (word)first_vertex_index + 3;
	}
}

void c_decorator_cell_collection::reset()
{
	csmemset(m_child_indices, NONE, sizeof(m_child_indices));
	m_decorator_cache_block_index = NONE;
	m_first_group_index = NONE;
	m_decorator_group_count = 0;
}

long c_decorator_cell_collection::get_group(
	c_decorator_placement_definition &placement_definition,
	long decorator_set_index,
	long class_index,
	long permutation_index,
	bool always_add)
{
	long result = NONE;

	if (!always_add)
	{
		for (long group_index = 0; group_index < m_decorator_group_count; group_index++)
		{
			s_decorator_group *group = &placement_definition.get_decorator_group(m_first_group_index + group_index);

			if (group->decorator_set_index == decorator_set_index &&
				group->class_index == class_index &&
				group->permutation_index == permutation_index)
			{
				result = m_first_group_index + group_index;
				break;
			}
		}
	}

	if (result == NONE)
	{
		s_decorator_group *group = NULL;

		if (m_decorator_group_count > 0)
		{
			result = m_first_group_index + m_decorator_group_count;
			group = &placement_definition.insert_group(m_first_group_index + m_decorator_group_count);
			m_decorator_group_count++;
		}
		else
		{
			m_first_group_index = placement_definition.add_group();
			m_decorator_group_count = 1;
			result = m_first_group_index;
			group = &placement_definition.get_decorator_group(result);
		}

		group->decorator_set_index = (char)decorator_set_index;
		group->class_index = (byte)class_index;
		group->permutation_index = (byte)permutation_index;
	}

	return result;
}

static bool compare_placements_x(
	void const *a,
	void const *b,
	void const *data)
{
	s_decorator_placement const *placement_a = (s_decorator_placement const *)a;
	s_decorator_placement const *placement_b = (s_decorator_placement const *)b;

	return placement_b->x < placement_a->x;
}

static bool compare_placements_y(
	void const *a,
	void const *b,
	void const *data)
{
	s_decorator_placement const *placement_a = (s_decorator_placement const *)a;
	s_decorator_placement const *placement_b = (s_decorator_placement const *)b;

	return placement_b->y < placement_a->y;
}

static bool compare_placements_z(
	void const *a,
	void const *b,
	void const *data)
{
	s_decorator_placement const *placement_a = (s_decorator_placement const *)a;
	s_decorator_placement const *placement_b = (s_decorator_placement const *)b;

	return placement_b->z < placement_a->z;
}

void c_decorator_cache_block::insert_placement(s_decorator_placement const &placement, long placement_index)
{
	s_decorator_cache_block_data *data = get_data();

	long new_placement_index = tag_block_insert_element(&data->placements, placement_index);

	*TAG_BLOCK_GET_ELEMENT(&data->placements, new_placement_index, s_decorator_placement) = placement;
}

long c_decorator_cache_block::add_placement(s_decorator_placement const &placement)
{
	s_decorator_cache_block_data *data = get_data();
	long placement_index = tag_block_add_element(&data->placements);

	*TAG_BLOCK_GET_ELEMENT(&data->placements, placement_index, s_decorator_placement) = placement;

	return placement_index;
}

void c_decorator_cache_block::initialize()
{
	s_decorator_cache_block_data *data;

	tag_block_resize(&m_cache_block_data, 1);
	data = get_data();
	tag_block_resize(&data->placements, 0);
}

void c_decorator_cache_block::delete_placement(long placement_index)
{
	s_decorator_cache_block_data *data = get_data();

	tag_block_delete_element(&data->placements, placement_index);
}

void c_decorator_cache_block::set_placement(long placement_index, s_decorator_placement const &placement)
{
	s_decorator_cache_block_data *data = get_data();

	s_decorator_placement *element = TAG_BLOCK_GET_ELEMENT(&data->placements, placement_index, s_decorator_placement);

	*element = placement;
}

bool c_decorator_cache_block::postprocess(long tag_index, void *element, bool for_editing)
{
	c_decorator_cache_block *cache_block = (c_decorator_cache_block *)element;
	s_decorator_cache_block_data *data = cache_block->get_data();

	if (data == NULL)
	{
		return false;
	}

	geometry_block_info_initialize(&cache_block->m_geometry_block_info);
	data->decal_vertex_buffer.hardware_format = NULL;
	data->sprite_vertex_buffer.hardware_format = NULL;
	data->decal_triangle_buffer.hardware_format = NULL;
	data->sprite_triangle_buffer.hardware_format = NULL;

	return true;
}

/* The conditions of these two are those of the original: the first one tests the other buffer, and NULL is deleted too. */
void c_decorator_cache_block::delete_sprite_index_buffer()
{
	if (m_sprite_index_buffer != NONE || m_decal_index_buffer == 0)
	{
		rasterizer_index_buffer_delete(m_sprite_index_buffer);
		m_sprite_index_buffer = NONE;
	}
}

void c_decorator_cache_block::delete_decal_index_buffer()
{
	if (m_decal_index_buffer != NONE || m_decal_index_buffer == 0)
	{
		rasterizer_index_buffer_delete(m_decal_index_buffer);
		m_decal_index_buffer = NONE;
	}
}

void c_decorator_cache_block::delete_buffers()
{
	geometry_cache_block_delete(&m_geometry_block_info);

	if (m_cache_block_data.count > 0)
	{
		s_decorator_cache_block_data *data = get_data();
		geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();

		vertex_buffer_interface->vertex_buffer_delete(&data->decal_vertex_buffer);
		vertex_buffer_interface->vertex_buffer_delete(&data->sprite_vertex_buffer);

		data->decal_vertex_buffer.hardware_format = NULL;
		data->decal_triangle_buffer.hardware_format = NULL;
		data->sprite_vertex_buffer.hardware_format = NULL;
		data->sprite_triangle_buffer.hardware_format = NULL;
	}
}

void c_decorator_cache_block::build_buffers(long owner_tag_index)
{
	geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();
	s_decorator_cache_block_data *cache_data = get_data();

	if (cache_data == NULL)
	{
		return;
	}

	{
		long declaration_index = get_runtime_platform_type() == _runtime_platform_not_xbox ?
			_rasterizer_vertex_declaration_decorator_decal : _rasterizer_vertex_declaration_decorator_decal_compressed;
		rasterizer_vertex_declaration const *declaration = rasterizer_vertex_get_declaration(declaration_index);

		geometry_block_info_initialize(&m_geometry_block_info);

		if (vertex_buffer_interface->geometry_is_prebuilt == NULL || !vertex_buffer_interface->geometry_is_prebuilt())
		{
			if (vertex_buffer_interface->vertex_buffer_new(&cache_data->decal_vertex_buffer, declaration, cache_data->decal_vertices.count, 0, 0, NULL, 0, 0, owner_tag_index))
			{
				void *data = NULL;
				long buffer_size = 0;
				rasterizer_vertex_decorator_decal const *vertex = TAG_BLOCK_GET_ELEMENT(&cache_data->decal_vertices, 0, rasterizer_vertex_decorator_decal);

				if (vertex_buffer_interface->vertex_buffer_lock(&cache_data->decal_vertex_buffer, 0, cache_data->decal_vertices.count, &data, &buffer_size))
				{
					for (long vertex_index = 0; vertex_index < cache_data->decal_vertices.count; vertex_index++, vertex++)
					{
						for (unsigned long register_index = 0; register_index < MAXIMUM_REGISTER_MAPPINGS_PER_VERTEX_DECLARATION; register_index++)
						{
							rasterizer_vertex_register_mapping const *register_mapping = &declaration->register_mappings[register_index];

							if (register_mapping->attribute >= 0)
							{
								switch (register_mapping->attribute)
								{
								case _rasterizer_vertex_attribute_position:
									rasterizer_vertex_write_real_point3d(register_mapping, &vertex->position, &data);
									break;
								case _rasterizer_vertex_attribute_texcoord:
								case _rasterizer_vertex_attribute_secondary_texcoord:
									rasterizer_vertex_write_real_point2d(register_mapping, &vertex->texcoord0, &data);
									break;
								case _rasterizer_vertex_attribute_color:
									rasterizer_vertex_write_color(register_mapping, vertex->color, &data);
									break;
								default:
									match_unreachable(THIS_FILE, 2636);
									break;
								}
							}
							else if (register_mapping->attribute == _rasterizer_vertex_attribute_skip_bytes)
							{
								match_assert(THIS_FILE, 2641, register_mapping->format>0);
								csmemset(data, 0, register_mapping->format);
								data = (byte *)data + register_mapping->format;
							}
							else if (register_mapping->attribute == _rasterizer_vertex_attribute_terminator)
							{
								break;
							}
						}
					}

					vertex_buffer_interface->vertex_buffer_unlock(&cache_data->decal_vertex_buffer);
				}
			}
		}

		declaration_index = get_runtime_platform_type() == _runtime_platform_not_xbox ?
			_rasterizer_vertex_declaration_billboard : _rasterizer_vertex_declaration_billboard_compressed;
		declaration = rasterizer_vertex_get_declaration(declaration_index);

		if (vertex_buffer_interface->geometry_is_prebuilt == NULL || !vertex_buffer_interface->geometry_is_prebuilt())
		{
			if (vertex_buffer_interface->vertex_buffer_new(&cache_data->sprite_vertex_buffer, declaration, cache_data->sprite_vertices.count, 0, 0, NULL, 0, 0, owner_tag_index))
			{
				void *data = NULL;
				long buffer_size = 0;
				rasterizer_vertex_decorator_sprite const *vertex = TAG_BLOCK_GET_ELEMENT(&cache_data->sprite_vertices, 0, rasterizer_vertex_decorator_sprite);

				if (vertex_buffer_interface->vertex_buffer_lock(&cache_data->sprite_vertex_buffer, 0, cache_data->sprite_vertices.count, &data, &buffer_size))
				{
					for (long vertex_index = 0; vertex_index < cache_data->sprite_vertices.count; vertex_index++, vertex++)
					{
						for (unsigned long register_index = 0; register_index < MAXIMUM_REGISTER_MAPPINGS_PER_VERTEX_DECLARATION; register_index++)
						{
							rasterizer_vertex_register_mapping const *register_mapping = &declaration->register_mappings[register_index];

							if (register_mapping->attribute >= 0)
							{
								switch (register_mapping->attribute)
								{
								case _rasterizer_vertex_attribute_position:
									rasterizer_vertex_write_real_point3d(register_mapping, &vertex->position, &data);
									break;
								case _rasterizer_vertex_attribute_texcoord:
									rasterizer_vertex_write_real_point2d(register_mapping, &vertex->texcoord, &data);
									break;
								case _rasterizer_vertex_attribute_billboard_axis:
									rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->axis, &data);
									break;
								case _rasterizer_vertex_attribute_billboard_offset:
									rasterizer_vertex_write_real_vector3d(register_mapping, &vertex->offset, &data);
									break;
								case _rasterizer_vertex_attribute_color:
									rasterizer_vertex_write_color(register_mapping, vertex->color, &data);
									break;
								default:
									match_unreachable(THIS_FILE, 2698);
									break;
								}
							}
							else if (register_mapping->attribute == _rasterizer_vertex_attribute_skip_bytes)
							{
								match_assert(THIS_FILE, 2703, register_mapping->format>0);
								csmemset(data, 0, register_mapping->format);
								data = (byte *)data + register_mapping->format;
							}
							else if (register_mapping->attribute == _rasterizer_vertex_attribute_terminator)
							{
								break;
							}
						}
					}

					vertex_buffer_interface->vertex_buffer_unlock(&cache_data->sprite_vertex_buffer);
				}
			}
		}

		if (!is_dedicated_server() && shell_application_type() != _shell_application_tool)
		{
			create_sprite_index_buffer();
			create_decal_index_buffer();
		}

		geometry_section_build_block_info(owner_tag_index, &m_cache_block_data, &m_geometry_block_info);
		m_geometry_block_info.flags.set(_geometry_block_is_not_section_bit, true);
	}
}

void c_decorator_cache_block::create_sprite_index_buffer() const
{
	if (get_data()->sprite_indices.count > 0)
	{
		void const *indices = TAG_BLOCK_GET_ELEMENT(&get_data()->sprite_indices, 0, word);

		if (indices)
		{
			rasterizer_index_buffer_new(get_data()->sprite_indices.count, indices, &m_sprite_index_buffer);
		}
	}
}

void c_decorator_cache_block::create_decal_index_buffer() const
{
	if (get_data()->decal_indices.count > 0)
	{
		void const *indices = TAG_BLOCK_GET_ELEMENT(&get_data()->decal_indices, 0, word);

		if (indices)
		{
			rasterizer_index_buffer_new(get_data()->decal_indices.count, indices, &m_decal_index_buffer);
		}
	}
}

long c_decorator_placement_definition::add_cell_collection()
{
	long collection_index = tag_block_add_element(&m_decorator_cell_collections);

	c_decorator_cell_collection &collection = get_decorator_collection(collection_index);

	collection.reset();

	return collection_index;
}

c_decorator_cell_collection &c_decorator_placement_definition::insert_cell_collection(long collection_index)
{
	for (long other_index = 0; other_index < m_decorator_cell_collections.count; other_index++)
	{
		c_decorator_cell_collection *collection = &get_decorator_collection(other_index);

		for (long child_index = 0; child_index < NUMBEROF(collection->m_child_indices); child_index++)
		{
			if (collection->m_child_indices[child_index] != NONE && collection->m_child_indices[child_index] >= collection_index)
			{
				collection->m_child_indices[child_index]++;
			}
		}
	}

	tag_block_insert_element(&m_decorator_cell_collections, collection_index);

	c_decorator_cell_collection *new_collection = &get_decorator_collection(collection_index);
	new_collection->reset();

	return *new_collection;
}

long c_decorator_placement_definition::add_cache_block()
{
	long cache_block_index = tag_block_add_element(&m_cache_blocks);

	c_decorator_cache_block &cache_block = get_decorator_cache_block(cache_block_index);

	cache_block.initialize();

	return cache_block_index;
}

void c_decorator_placement_definition::delete_group(long group_index)
{
	if (group_index >= 0 && group_index < m_groups.count)
	{
		s_decorator_group *deleted_group = &get_decorator_group(group_index);

		for (long other_index = 0; other_index < m_groups.count; other_index++)
		{
			if (other_index != group_index)
			{
				s_decorator_group *group = &get_decorator_group(other_index);

				if (group->m_decorator_cache_block_index == deleted_group->m_decorator_cache_block_index &&
					group->first_placement_index > deleted_group->first_placement_index)
				{
					group->first_placement_index -= deleted_group->placement_count;
				}
			}
		}

		c_decorator_cache_block *cache_block = &get_decorator_cache_block(deleted_group->m_decorator_cache_block_index);

		while (deleted_group->placement_count > 0)
		{
			cache_block->delete_placement(deleted_group->first_placement_index + deleted_group->placement_count - 1);
			deleted_group->placement_count--;
		}

		tag_block_delete_element(&m_groups, group_index);

		for (long collection_index = 0; collection_index < m_decorator_cell_collections.count; collection_index++)
		{
			c_decorator_cell_collection *collection = &get_decorator_collection(collection_index);

			if (collection->m_first_group_index > group_index)
			{
				collection->m_first_group_index--;
			}
			else if (collection->m_first_group_index + collection->m_decorator_group_count > group_index)
			{
				collection->m_decorator_group_count--;
			}
		}
	}
}

void c_decorator_placement_definition::for_each_cell(t_cell_function function)
{
	match_assert(THIS_FILE, 665, function!=NULL);

	if (m_decorator_cell_collections.count > 0)
	{
		long origin_x = DECORATOR_FIRST_CELL(m_grid_origin.x);
		long origin_y = DECORATOR_FIRST_CELL(m_grid_origin.y);
		long origin_z = DECORATOR_FIRST_CELL(m_grid_origin.z);

		for_each_cell_helper(function, 0, origin_x, origin_y, origin_z, m_cell_count_per_dimension);
	}
}

/* Lays a quad on the structure under a floating decal. */
static bool build_decal_vertices(
	rasterizer_vertex_decorator_decal *vertices,
	word *indices,
	short first_vertex_index,
	real_point3d const *position,
	real_vector3d const *up,
	real width,
	real height,
	real rotation,
	pixel32 color,
	real_rectangle2d const *texture_bounds,
	real_point2d const *origin,
	bool upright)
{
	collision_result collision;
	real_point3d source_point;
	real_vector3d vector;
	bool success = false;

	if (width > 0.0f && height > 0.0f)
	{
		point_from_line3d(position, up, 0.1f, &source_point);
		scale_vector3d(up, -1.0f, &vector);

		if (collision_test_vector(k_decorator_front_collision_flags, &source_point, &vector, NONE, NONE, &collision))
		{
			real_matrix4x3 matrix;
			real sine_rotation = 0.0f;
			real cosine_rotation = 0.0f;
			real_vector3d f;
			real_vector3d l;

			matrix.up = collision.plane.n;

			if (!upright)
			{
				perpendicular3d(&matrix.up, &f);
			}
			else
			{
				/* only leans a little */
				f = *global_up3d;
				rotation -= k_half_circle;
				rotation -= k_full_circle / 30.0f;
				rotation *= 0.125f;
				rotation += k_quarter_circle;
			}

			sine_rotation = sine(rotation);
			cosine_rotation = cosine(rotation);

			cross_product3d(&matrix.up, &f, &l);
			cross_product3d(&l, &matrix.up, &f);

			matrix.forward.i = f.i * cosine_rotation + l.i * sine_rotation;
			matrix.forward.j = f.j * cosine_rotation + l.j * sine_rotation;
			matrix.forward.k = f.k * cosine_rotation + l.k * sine_rotation;
			matrix.left.i = -f.i * sine_rotation + l.i * cosine_rotation;
			matrix.left.j = -f.j * sine_rotation + l.j * cosine_rotation;
			matrix.left.k = -f.k * sine_rotation + l.k * cosine_rotation;
			point_from_line3d(&collision.point, &collision.plane.n, 0.001f, &matrix.position);

			matrix.scale = 1.0f;

			for (long vertex_index = 0; vertex_index < 4; vertex_index++)
			{
				real_point3d offset = k_decal_corners[vertex_index];

				offset.x -= origin->x;
				offset.y -= origin->y;
				offset.x *= width;
				offset.y *= height;

				matrix4x3_transform_point(&matrix, &offset, &vertices->position);
				vertices->texcoord0.x = k_decal_corners[vertex_index].x > 0.0f ? texture_bounds->x0 : texture_bounds->x1;
				vertices->texcoord0.y = k_decal_corners[vertex_index].y > 0.0f ? texture_bounds->y1 : texture_bounds->y0;
				vertices->color = color;
				vertices++;
			}

			indices[0] = (word)first_vertex_index;
			indices[1] = (word)first_vertex_index + 2;
			indices[2] = (word)first_vertex_index + 1;
			indices[3] = (word)first_vertex_index + 2;
			indices[4] = (word)first_vertex_index;
			indices[5] = (word)first_vertex_index + 3;

			success = true;
		}
	}

	return success;
}

static __forceinline c_decorator_set_definition const *decorator_set_get_from_palette(
	scenario const *scenario,
	long palette_index)
{
	c_decorator_set_definition const *decorator_set = NULL;

	if (palette_index >= 0 && palette_index < scenario->decorator_palette.count)
	{
		tag_reference *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, palette_index, tag_reference);

		if (palette_entry->index != NONE)
		{
			decorator_set = c_decorator_set_definition::get(palette_entry->index);
		}
	}

	return decorator_set;
}

void c_decorator_placement_definition::delete_duplicates_helper(
	long collection_index,
	long cell_x,
	long cell_y,
	long cell_z,
	long dimension)
{
	if (dimension > 1)
	{
		long child_dimension = dimension >> 1;
		c_decorator_cell_collection *collection = &get_decorator_collection(collection_index);

		for (unsigned long child_index = 0; child_index < k_children_per_decorator_cell; child_index++)
		{
			if (collection->m_child_indices[child_index] != NONE)
			{
				long child_x = TEST_FLAG(child_index, 2) ? cell_x + child_dimension : cell_x;
				long child_y = TEST_FLAG(child_index, 1) ? cell_y + child_dimension : cell_y;
				long child_z = TEST_FLAG(child_index, 0) ? cell_z + child_dimension : cell_z;

				delete_duplicates_helper(
					collection->m_child_indices[child_index],
					child_x,
					child_y,
					child_z,
					child_dimension);
				collection = &get_decorator_collection(collection_index);
			}
		}
	}
	else
	{
		c_decorator_cell_collection *collection = &get_decorator_collection(collection_index);
		scenario *scenario = global_scenario_get();

		for (long group_index = 0; group_index < collection->m_decorator_group_count; group_index++)
		{
			s_decorator_group *group = &get_decorator_group(collection->m_first_group_index + group_index);
			c_decorator_cache_block *cache_block = &get_decorator_cache_block(group->m_decorator_cache_block_index);

			if (group->decorator_set_index >= 0 && group->decorator_set_index < scenario->decorator_palette.count)
			{
				tag_reference *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group->decorator_set_index, tag_reference);

				if (palette_entry->index != NONE)
				{
					c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(palette_entry->index);

					for (long placement_index = group->placement_count - 1; placement_index >= 0; placement_index--)
					{
						long absolute_placement_index = group->first_placement_index + placement_index;

						if (absolute_placement_index >= 0 && absolute_placement_index < cache_block->get_placement_count())
						{
							bool delete_placement = true;
							s_decorator_placement placement = cache_block->get_placement(absolute_placement_index);

							if (placement.class_index < decorator_set->get_class_count())
							{
								c_decorator_class_definition const &decorator_class = decorator_set->get_class(placement.class_index);

								if (placement.permutation_index < decorator_class.get_permutation_count())
								{
									delete_placement = false;

									for (long other_index = 0; other_index < placement_index; other_index++)
									{
										s_decorator_placement compare_placement = cache_block->get_placement(group->first_placement_index + other_index);

										if (compare_placement.x == placement.x &&
											compare_placement.y == placement.y &&
											compare_placement.z == placement.z &&
											compare_placement.class_index == placement.class_index)
										{
											delete_placement = true;
											break;
										}
									}
								}
							}

							if (delete_placement)
							{
								s_decorator_placement_reference handle;

								cache_block->delete_placement(group->first_placement_index + placement_index);

								collection = &get_decorator_collection(collection_index);
								group = &get_decorator_group(collection->m_first_group_index + group_index);
								cache_block = &get_decorator_cache_block(group->m_decorator_cache_block_index);

								handle.cache_block_index = group->m_decorator_cache_block_index;
								handle.group_index = collection->m_first_group_index + group_index;
								handle.placement_index = group->first_placement_index + placement_index;
								placement_was_deleted(handle);
							}
						}
					}
				}
			}
		}
	}
}

void c_decorator_placement_definition::build_cache_block(
	long cache_block_index,
	long cell_x,
	long cell_y,
	long cell_z)
{
	scenario *scenario = global_scenario_get();
	c_decorator_cache_block &cache_block = get_decorator_cache_block(cache_block_index);
	s_decorator_cache_block_data *data = cache_block.get_data();

	cache_block.delete_buffers();
	tag_block_resize(&data->decal_vertices, 0);
	tag_block_resize(&data->decal_indices, 0);
	tag_block_resize(&data->sprite_vertices, 0);
	tag_block_resize(&data->sprite_indices, 0);

	for (long group_index = 0; group_index < m_groups.count; group_index++)
	{
		s_decorator_group &group = get_decorator_group(group_index);

		if (group.m_decorator_cache_block_index == cache_block_index &&
			group.decorator_set_index >= 0 &&
			group.decorator_set_index < scenario->decorator_palette.count)
		{
			tag_reference *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);

			if (palette_entry->index != NONE)
			{
				c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(palette_entry->index);

				if (group.class_index >= 0 && group.class_index < decorator_set->get_class_count())
				{
					c_decorator_class_definition const &decorator_class = decorator_set->get_class(group.class_index);

					if (group.permutation_index >= 0 && group.permutation_index < decorator_class.get_permutation_count())
					{
						c_decorator_permutation_definition const &group_permutation = decorator_class.get_permutation(group.permutation_index);

						if (group_permutation.get_shader_index() >= 0 && group_permutation.get_shader_index() < decorator_set->get_shader_count())
						{
							long shader_index = decorator_set->get_shader_tag_index(group_permutation.get_shader_index());

							if (shader_index != NONE)
							{
								s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
								long bitmap_group_index = NONE;
								bitmap_group const *bitmaps = NULL;
								bitmap_data *bitmap = NULL;

								/* the base map */
								shader_get_property(&shader->parameters, shader->shader_template.index, 0, 1, &bitmap_group_index);
								if (bitmap_group_index != NONE)
								{
									bitmaps = (struct bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap_group_index);
									bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, 0);
								}

								if (group.placement_count > 0 || decorator_class.get_type() == _decorator_type_projected_decal)
								{
									switch (decorator_class.get_type())
									{
									case _decorator_type_floating_decal:
										if (bitmaps != NULL && bitmap != NULL)
										{
											long first_index_index = data->decal_indices.count;
											rasterizer_vertex_decorator_decal *vertices = NULL;
											word *indices = NULL;
											collision_result collision;
											long vertex_count = 0;
											long index_count = 0;

											group.first_vertex_index = (word)data->decal_vertices.count;
											group.first_index_index = (word)first_index_index;
											tag_block_resize(&data->decal_vertices, data->decal_vertices.count + group.placement_count * 4);
											tag_block_resize(&data->decal_indices, group.placement_count * 6 + first_index_index);

											vertices = TAG_BLOCK_GET_ELEMENT(&data->decal_vertices, group.first_vertex_index, rasterizer_vertex_decorator_decal);
											indices = TAG_BLOCK_GET_ELEMENT(&data->decal_indices, first_index_index, word);

											for (long placement_index = 0; placement_index < group.placement_count; placement_index++)
											{
												long absolute_placement_index = group.first_placement_index + placement_index;

												if (absolute_placement_index >= 0 && absolute_placement_index < cache_block.get_placement_count())
												{
													s_decorator_placement const &placement = cache_block.get_placement(absolute_placement_index);
													c_decorator_permutation_definition const &permutation = decorator_class.get_permutation(placement.permutation_index);
													real_point3d position = decompress_position(placement.x, placement.y, placement.z);
													real_vector3d up_vector = decompress_up_vector(placement.compressed_up);
													real_rectangle2d texture_bounds;
													real_point2d registration_point;
													real scale;
													real width;
													real height;
													pixel32 pixel_color;
													real_rgb_color lightmap;
													real_rgb_color tint;

													permutation.apply_tinting(placement, lightmap, tint);
													lightmap.red *= tint.red;
													lightmap.green *= tint.green;
													lightmap.blue *= tint.blue;

													pixel_color = real_rgb_color_to_pixel32(&lightmap);

													if (permutation.get_index() >= 0 && permutation.get_index() < bitmaps->sequences.count)
													{
														bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1819, bitmaps)->sequences, permutation.get_index(), bitmap_group_sequence);

														if (sequence->sprites.count > 0)
														{
															unsigned long sprite_index = placement.tint_interpolation + (placement.x + placement.y + placement.z);
															bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1823, sequence)->sprites, sprite_index % sequence->sprites.count, bitmap_group_sprite);

															texture_bounds = sprite->bounds;
															registration_point = sprite->registration_point;
															registration_point.x /= texture_bounds.x1 - texture_bounds.x0;
															registration_point.y /= texture_bounds.y1 - texture_bounds.y0;
														}
														else
														{
															set_real_rectangle2d(&texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
															set_real_point2d(&registration_point, 0.5f, 0.5f);
														}
													}
													else
													{
														set_real_rectangle2d(&texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
														set_real_point2d(&registration_point, 0.5f, 0.5f);
													}

													scale = decompress_scale(placement.compressed_scale);
													scale = permutation.calculate_scale(scale);
													width = (texture_bounds.x1 - texture_bounds.x0) * scale * bitmap->width / 256.0f;
													height = (texture_bounds.y1 - texture_bounds.y0) * scale * bitmap->height / 256.0f;

													position.x = cell_x * k_decorator_block_size + position.x;
													position.y = cell_y * k_decorator_block_size + position.y;
													position.z = cell_z * k_decorator_block_size + position.z;

													real rotation = decompress_rotation(placement.compressed_rotation) * k_full_circle;

													if (build_decal_vertices(
														vertices,
														indices,
														(short)(group.first_vertex_index + vertex_count),
														&position,
														&up_vector,
														width,
														height,
														rotation,
														pixel_color,
														&texture_bounds,
														&registration_point,
														permutation.upright()))
													{
														vertices += 4;
														vertex_count += 4;
														indices += 6;
														index_count += 6;
													}
												}
											}

											group.vertex_count = (word)vertex_count;
											group.index_count = (word)index_count;
											tag_block_resize(&data->decal_vertices, group.first_vertex_index + vertex_count);
											tag_block_resize(&data->decal_indices, first_index_index + index_count);
										}
										break;

									case _decorator_type_projected_decal:
										group.first_vertex_index = (word)data->decal_vertices.count;
										group.first_index_index = (word)data->decal_indices.count;
										group.vertex_count = 0;
										group.index_count = 0;

										s_decorator_decal_vertex source_vertices[k_maximum_projected_decal_vertices];

										for (long decal_index = 0; decal_index < m_decals.count; decal_index++)
										{
											s_decorator_projected_decal const &decal = get_projected_decal(decal_index);

											if (group.decorator_set_index == decal.decorator_set_index &&
												group.class_index == decal.class_index &&
												group.permutation_index == decal.permutation_index &&
												real_to_long_floor(decal.position.x * k_decorator_block_inverse_size) == cell_x &&
												real_to_long_floor(decal.position.y * k_decorator_block_inverse_size) == cell_y &&
												real_to_long_floor(decal.position.z * k_decorator_block_inverse_size) == cell_z)
											{
												real_rectangle2d texture_bounds;
												s_decorator_decal_projection obb;
												long vertex_count = k_maximum_projected_decal_vertices;
												rasterizer_vertex_decorator_decal *vertex = NULL;

												if (group_permutation.get_index() >= 0 && group_permutation.get_index() < bitmaps->sequences.count)
												{
													bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1905, bitmaps)->sequences, group_permutation.get_index(), bitmap_group_sequence);

													if (sequence->sprites.count > 0)
													{
														bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1908, sequence)->sprites, decal.sprite_index % sequence->sprites.count, bitmap_group_sprite);

														texture_bounds = sprite->bounds;
													}
													else
													{
														set_real_rectangle2d(&texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
													}
												}
												else
												{
													set_real_rectangle2d(&texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
												}

												obb.transform.left = decal.up;
												obb.transform.up = decal.left;
												normalize3d(&obb.transform.left);
												normalize3d(&obb.transform.up);
												cross_product3d(&obb.transform.left, &obb.transform.up, &obb.transform.forward);
												normalize3d(&obb.transform.forward);
												obb.transform.position = decal.position;
												obb.transform.scale = 1.0f;
												obb.extents = decal.extents;

												if (!realcmp(obb.extents.i, 0.0f) &&
													!realcmp(obb.extents.j, 0.0f) &&
													!realcmp(obb.extents.k, 0.0f) &&
													decorator_decal_build_vertices(source_vertices, &vertex_count, &obb) == 1 &&
													vertex_count > 0)
												{
													s_decorator_decal_vertex const *source = source_vertices;

													tag_block_resize(&data->decal_vertices, group.first_vertex_index + (group.vertex_count + vertex_count));
													vertex = TAG_BLOCK_GET_ELEMENT(&data->decal_vertices, group.first_vertex_index + group.vertex_count, rasterizer_vertex_decorator_decal);
													group.vertex_count += vertex_count;

													for (long triangle_index = 0; triangle_index < vertex_count / 3; triangle_index++)
													{
														static long const triangle_vertex_order[3] = { 0, 1, 2 };

														for (long corner_index = 0; corner_index < 3; corner_index++)
														{
															long source_index = triangle_vertex_order[corner_index];
															real_rgb_color lightmap;
															real_rgb_color tint;

															vertex->position = source[source_index].position;
															vertex->texcoord0.x = source[source_index].texcoord.x * (texture_bounds.x1 - texture_bounds.x0) + texture_bounds.x0;
															vertex->texcoord0.y = source[source_index].texcoord.y * (texture_bounds.y1 - texture_bounds.y0) + texture_bounds.y0;

															lightmap = source[source_index].color;
															tint = *global_real_rgb_white;
															group_permutation.apply_tinting(lightmap, tint, decal.sprite_index % 8);
															lightmap.red *= tint.red;
															lightmap.green *= tint.green;
															lightmap.blue *= tint.blue;
															vertex->color = real_rgb_color_to_pixel32(&lightmap);
															vertex++;
														}

														source += 3;
													}
												}
											}
										}
										break;

									case _decorator_type_screen_facing_quad:
									case _decorator_type_axis_rotating_quad:
									case _decorator_type_cross_quad:
										{
											short vertices_per_placement = decorator_class.get_type() == _decorator_type_cross_quad ? 8 : 4;
											short indices_per_placement = (vertices_per_placement / 2) * 3;

											if (bitmaps != NULL && bitmap != NULL)
											{
												long first_index_index = data->sprite_indices.count;
												rasterizer_vertex_decorator_sprite *vertices = NULL;
												word *indices = NULL;
												long vertex_count = 0;
												long index_count = 0;

												group.first_vertex_index = (word)data->sprite_vertices.count;
												group.first_index_index = (word)first_index_index;
												tag_block_resize(&data->sprite_vertices, group.placement_count * vertices_per_placement + data->sprite_vertices.count);
												tag_block_resize(&data->sprite_indices, group.placement_count * indices_per_placement + first_index_index);

												vertices = TAG_BLOCK_GET_ELEMENT(&data->sprite_vertices, group.first_vertex_index, rasterizer_vertex_decorator_sprite);
												indices = TAG_BLOCK_GET_ELEMENT(&data->sprite_indices, first_index_index, word);

												for (long placement_index = 0; placement_index < group.placement_count; placement_index++)
												{
													long absolute_placement_index = group.first_placement_index + placement_index;

													if (absolute_placement_index >= 0 && absolute_placement_index < cache_block.get_placement_count())
													{
														s_decorator_placement const &placement = cache_block.get_placement(absolute_placement_index);
														c_decorator_permutation_definition const &permutation = decorator_class.get_permutation(placement.permutation_index);
														real_point3d position = decompress_position(placement.x, placement.y, placement.z);
														real_vector3d up_vector = decompress_up_vector(placement.compressed_up);
														real_rectangle2d texture_bounds;
														real_point2d registration_point;
														real scale;
														real width;
														real height;
														pixel32 pixel_color;
														real_rgb_color lightmap;
														real_rgb_color tint;

														if (!permutation.align_to_normal())
														{
															up_vector = *global_up3d;
														}

														permutation.apply_tinting(placement, lightmap, tint);
														lightmap.red *= tint.red;
														lightmap.green *= tint.green;
														lightmap.blue *= tint.blue;

														pixel_color = real_rgb_color_to_pixel32(&lightmap);

														if (permutation.get_index() >= 0 && permutation.get_index() < bitmaps->sequences.count)
														{
															bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2035, bitmaps)->sequences, permutation.get_index(), bitmap_group_sequence);

															if (sequence->sprites.count > 0)
															{
																unsigned long sprite_index = placement.tint_interpolation + (placement.x + placement.y + placement.z);
																bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2039, sequence)->sprites, sprite_index % sequence->sprites.count, bitmap_group_sprite);

																texture_bounds = sprite->bounds;
																registration_point = sprite->registration_point;
																registration_point.x /= texture_bounds.x1 - texture_bounds.x0;
																registration_point.y /= texture_bounds.y1 - texture_bounds.y0;
															}
															else
															{
																set_real_rectangle2d(&texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
																set_real_point2d(&registration_point, 0.5f, 0.5f);
															}
														}
														else
														{
															set_real_rectangle2d(&texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
															set_real_point2d(&registration_point, 0.5f, 0.5f);
														}

														scale = decompress_scale(placement.compressed_scale);
														scale = permutation.calculate_scale(scale);
														width = (texture_bounds.x1 - texture_bounds.x0) * scale * bitmap->width / 256.0f;
														height = (texture_bounds.y1 - texture_bounds.y0) * scale * bitmap->height / 256.0f;

														position.x = cell_x * k_decorator_block_size + position.x;
														position.y = cell_y * k_decorator_block_size + position.y;
														position.z = cell_z * k_decorator_block_size + position.z;

														build_sprite_vertices(
															vertices,
															indices,
															(short)(group.first_vertex_index + vertex_count),
															width,
															height,
															&position,
															&up_vector,
															decompress_rotation(placement.compressed_rotation) * k_full_circle,
															pixel_color,
															&texture_bounds,
															&registration_point,
															decorator_class.get_type());
														vertices += vertices_per_placement;
														vertex_count += vertices_per_placement;
														indices += indices_per_placement;
														index_count += indices_per_placement;
													}
												}

												group.vertex_count = (word)vertex_count;
												group.index_count = (word)index_count;
												tag_block_resize(&data->sprite_vertices, group.first_vertex_index + vertex_count);
												tag_block_resize(&data->sprite_indices, first_index_index + index_count);
											}
										}
										break;
									}
								}
							}
						}
					}
				}
				else
				{
					group.index_count = 0;
					group.vertex_count = 0;
				}
			}
			else
			{
				group.index_count = 0;
				group.vertex_count = 0;
			}
		}
	}

	cache_block.build_buffers(global_scenario_index);
}

void c_decorator_placement_definition::build_buffers(long owner_tag_index)
{
	for (long cache_block_index = 0; cache_block_index < m_cache_blocks.count; cache_block_index++)
	{
		c_decorator_cache_block &cache_block = get_decorator_cache_block(cache_block_index);

		cache_block.build_buffers(owner_tag_index);
	}
}

void c_decorator_placement_definition::delete_buffers()
{
	for (long cache_block_index = 0; cache_block_index < m_cache_blocks.count; cache_block_index++)
	{
		c_decorator_cache_block &cache_block = get_decorator_cache_block(cache_block_index);

		cache_block.delete_buffers();
	}
}

long c_decorator_cell_collection::add_placement_to_group(
	c_decorator_placement_definition &placement_definition,
	s_decorator_group *decorator_group,
	s_decorator_placement const &placement)
{
	long result = NONE;
	c_decorator_cache_block &cache_block = placement_definition.get_decorator_cache_block(m_decorator_cache_block_index);

	if (decorator_group->placement_count > 0)
	{
		result = decorator_group->first_placement_index + decorator_group->placement_count;
		cache_block.insert_placement(placement, decorator_group->first_placement_index + decorator_group->placement_count);
		decorator_group->placement_count++;

		for (long group_index = 0; group_index < m_decorator_group_count; group_index++)
		{
			s_decorator_group *group = &placement_definition.get_decorator_group(m_first_group_index + group_index);

			match_assert(THIS_FILE, 2296, group->m_decorator_cache_block_index==decorator_group->m_decorator_cache_block_index);
			if (group != decorator_group && group->first_placement_index >= decorator_group->first_placement_index)
			{
				group->first_placement_index++;
			}
		}
	}
	else
	{
		decorator_group->first_placement_index = (short)cache_block.add_placement(placement);
		decorator_group->placement_count = 1;
		result = decorator_group->first_placement_index;
	}

	return result;
}

void c_decorator_cell_collection::delete_placement_from_group(
	c_decorator_placement_definition &placement_definition,
	s_decorator_group &decorator_group,
	long placement_index)
{
	c_decorator_cache_block &cache_block = placement_definition.get_decorator_cache_block(m_decorator_cache_block_index);

	if (placement_index < decorator_group.placement_count)
	{
		cache_block.delete_placement(decorator_group.first_placement_index + placement_index);
		decorator_group.placement_count--;

		for (long group_index = 0; group_index < m_decorator_group_count; group_index++)
		{
			s_decorator_group *group = &placement_definition.get_decorator_group(m_first_group_index + group_index);

			if (group != &decorator_group &&
				group->m_decorator_cache_block_index == decorator_group.m_decorator_cache_block_index &&
				group->first_placement_index >= decorator_group.first_placement_index)
			{
				group->first_placement_index--;
			}
		}
	}
}

/* Halves a group along its longest side. */
void c_decorator_cell_collection::split_group(
	c_decorator_placement_definition &placement_definition,
	long group_index,
	s_decorator_group_bounds const &bounds)
{
	match_assert(THIS_FILE, 2440, group_index>=0 && group_index<m_decorator_group_count);

	long dimensions[3];

	dimensions[_x] = bounds.x1 - bounds.x0;
	dimensions[_y] = bounds.y1 - bounds.y0;
	dimensions[_z] = bounds.z1 - bounds.z0;

	long size = dimensions[_x];
	long axis = _x;
	s_decorator_group &group = placement_definition.get_decorator_group(m_first_group_index + group_index);
	c_decorator_cache_block &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);
	long placement_count = group.placement_count;
	long first_placement_index = group.first_placement_index;
	long new_group_index;
	long cache_block_index = group.m_decorator_cache_block_index;
	long cluster_index = group.cluster_index;

	for (long dimension_index = 1; dimension_index < NUMBEROF(dimensions); dimension_index++)
	{
		if (size < dimensions[dimension_index])
		{
			axis = dimension_index;
			size = dimensions[dimension_index];
		}
	}

	qsort_elements(
		(void *)&cache_block.get_placement(group.first_placement_index),
		group.placement_count,
		sizeof(s_decorator_placement),
		g_placement_compare_functions[axis],
		NULL);

	group.placement_count = (short)(placement_count >> 1);
	new_group_index = get_group(placement_definition, group.decorator_set_index, group.class_index, group.permutation_index, true);

	s_decorator_group &new_group = placement_definition.get_decorator_group(new_group_index);

	new_group.first_placement_index = (short)((placement_count >> 1) + first_placement_index);
	new_group.placement_count = (short)(placement_count - (placement_count >> 1));
	new_group.m_decorator_cache_block_index = (short)cache_block_index;
	new_group.cluster_index = (short)cluster_index;
}

void c_decorator_cache_block::delete_element(tag_block *block, long element_index)
{
	c_decorator_cache_block *cache_block = TAG_BLOCK_GET_ELEMENT(block, element_index, c_decorator_cache_block);

	if (!is_dedicated_server() && shell_application_type() != _shell_application_tool)
	{
		cache_block->delete_sprite_index_buffer();
		cache_block->delete_decal_index_buffer();
	}

	cache_block->delete_buffers();
}

void s_decorator_group::get_bounds(
	c_decorator_cache_block const &cache_block,
	s_decorator_group_bounds *bounds) const
{
	if (placement_count > 0)
	{
		for (long placement_index = 0; placement_index < placement_count; placement_index++)
		{
			long absolute_placement_index = first_placement_index + placement_index;

			if (absolute_placement_index >= 0 && absolute_placement_index < cache_block.get_placement_count())
			{
				s_decorator_placement const &placement = cache_block.get_placement(absolute_placement_index);

				if (placement_index > 0)
				{
					bounds->x0 = MIN(bounds->x0, placement.x);
					bounds->x1 = MAX(bounds->x1, placement.x);
					bounds->y0 = MIN(bounds->y0, placement.y);
					bounds->y1 = MAX(bounds->y1, placement.y);
					bounds->z0 = MIN(bounds->z0, placement.z);
					bounds->z1 = MAX(bounds->z1, placement.z);
				}
				else
				{
					bounds->x0 = bounds->x1 = placement.x;
					bounds->y0 = bounds->y1 = placement.y;
					bounds->z0 = bounds->z1 = placement.z;
				}
			}
		}
	}
	else
	{
		bounds->x0 = bounds->x1 = 0;
		bounds->y0 = bounds->y1 = 0;
		bounds->z0 = bounds->z1 = 0;
	}
}

long c_decorator_placement_definition::get_cell_helper(
	long collection_index,
	long cell_x,
	long cell_y,
	long cell_z,
	long collection_origin_x,
	long collection_origin_y,
	long collection_origin_z,
	long collection_dimension)
{
	long result = NONE;

	match_assert(THIS_FILE, 462, cell_x>= collection_origin_x && cell_x<collection_origin_x+collection_dimension);
	match_assert(THIS_FILE, 463, cell_y>= collection_origin_y && cell_y<collection_origin_y+collection_dimension);
	match_assert(THIS_FILE, 464, cell_z>= collection_origin_z && cell_z<collection_origin_z+collection_dimension);

	if (collection_dimension > 1)
	{
		long child_index = 0;
		long child_dimension = collection_dimension >> 1;
		c_decorator_cell_collection *collection = &get_decorator_collection(collection_index);

		if (cell_x - collection_origin_x >= child_dimension)
		{
			child_index += 4;
			collection_origin_x += child_dimension;
		}
		if (cell_y - collection_origin_y >= child_dimension)
		{
			child_index += 2;
			collection_origin_y += child_dimension;
		}
		if (cell_z - collection_origin_z >= child_dimension)
		{
			child_index += 1;
			collection_origin_z += child_dimension;
		}

		if (collection->m_child_indices[child_index] == NONE)
		{
			long new_collection_index = add_cell_collection();

			collection = &get_decorator_collection(collection_index);
			collection->m_child_indices[child_index] = (short)new_collection_index;
		}

		result = get_cell_helper(
			collection->m_child_indices[child_index],
			cell_x,
			cell_y,
			cell_z,
			collection_origin_x,
			collection_origin_y,
			collection_origin_z,
			child_dimension);
	}
	else
	{
		result = collection_index;
	}

	return result;
}

/* Deletes the groups whose decorators no longer exist, and joins the groups that can be drawn together. */
static void merge_groups_of_cell(
	c_decorator_placement_definition &placement_definition,
	c_decorator_cell_collection &collection,
	long cell_x,
	long cell_y,
	long cell_z,
	long dimension)
{
	scenario *scenario = global_scenario_get();

	long group_index = collection.m_decorator_group_count - 1;

	while (group_index >= 0)
	{
		bool delete_group = true;
		s_decorator_group const &group = placement_definition.get_decorator_group(group_index + collection.m_first_group_index);

		if (group.decorator_set_index >= 0 && group.decorator_set_index < scenario->decorator_palette.count)
		{
			tag_reference *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);

			if (palette_entry->index != NONE)
			{
				c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(palette_entry->index);

				match_assert(THIS_FILE, 735, decorator_set);

				if (group.class_index < decorator_set->get_class_count())
				{
					c_decorator_class_definition const &decorator_class = decorator_set->get_class(group.class_index);

					if (group.permutation_index < decorator_class.get_permutation_count())
					{
						delete_group = false;
					}
					if (group.placement_count == 0 && decorator_class.get_type() != _decorator_type_projected_decal)
					{
						delete_group = true;
					}
				}
			}
		}

		if (delete_group)
		{
			placement_definition.delete_group(collection.m_first_group_index + group_index);
		}

		group_index--;
	}

	for (group_index = 0; group_index < collection.m_decorator_group_count; group_index++)
	{
		s_decorator_group const &group = placement_definition.get_decorator_group(group_index + collection.m_first_group_index);
		long decorator_set_index = group.decorator_set_index;
		tag_reference *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);
		c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(palette_entry->index);
		c_decorator_class_definition const &decorator_class = decorator_set->get_class(group.class_index);
		c_decorator_permutation_definition const &permutation = decorator_class.get_permutation(group.permutation_index);
		long shader_index = permutation.get_shader_index();
		long class_index = group.class_index;

		long other_index = collection.m_decorator_group_count - 1;
		long fade_distance = permutation.get_fade_distance();

		while (other_index > group_index)
		{
			s_decorator_group const &other_group = placement_definition.get_decorator_group(other_index + collection.m_first_group_index);
			long other_set_index = other_group.decorator_set_index;
			tag_reference *other_palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, other_group.decorator_set_index, tag_reference);
			c_decorator_set_definition const *other_set = c_decorator_set_definition::get(other_palette_entry->index);
			c_decorator_class_definition const &other_class = other_set->get_class(other_group.class_index);
			c_decorator_permutation_definition const &other_permutation = other_class.get_permutation(other_group.permutation_index);
			c_decorator_cache_block &cache_block = placement_definition.get_decorator_cache_block(other_group.m_decorator_cache_block_index);

			if (decorator_set_index == other_set_index &&
				shader_index == other_permutation.get_shader_index() &&
				class_index == other_group.class_index &&
				fade_distance == other_permutation.get_fade_distance())
			{
				for (long placement_index = other_group.placement_count - 1; placement_index >= 0; placement_index--)
				{
					long absolute_placement_index = other_group.first_placement_index + placement_index;

					if (absolute_placement_index >= 0 && absolute_placement_index < cache_block.get_placement_count())
					{
						s_decorator_placement placement = cache_block.get_placement(absolute_placement_index);

						collection.add_placement_to_group(
							placement_definition,
							&placement_definition.get_decorator_group(group_index + collection.m_first_group_index),
							placement);
					}
				}

				placement_definition.delete_group(other_index + collection.m_first_group_index);
			}

			other_index--;
		}
	}
}

/* Afterwards all placements of a group are in one cluster. */
static void split_groups_of_cell_by_cluster(
	c_decorator_placement_definition &placement_definition,
	c_decorator_cell_collection &collection,
	long cell_x,
	long cell_y,
	long cell_z,
	long dimension)
{
	if (dimension == 1)
	{
		long group_count = collection.m_decorator_group_count;

		for (long group_index = 0; group_index < group_count; group_index++)
		{
			s_decorator_group *group = &placement_definition.get_decorator_group(group_index + collection.m_first_group_index);
			c_decorator_cache_block &cache_block = placement_definition.get_decorator_cache_block(group->m_decorator_cache_block_index);
			long group_indices_from_cluster[MAXIMUM_CLUSTERS_PER_STRUCTURE];

			group->cluster_index = NONE;
			csmemset(group_indices_from_cluster, NONE, sizeof(group_indices_from_cluster));

			for (long placement_index = group->placement_count - 1; placement_index >= 0; placement_index--)
			{
				group = &placement_definition.get_decorator_group(group_index + collection.m_first_group_index);
				long absolute_placement_index = group->first_placement_index + placement_index;

				if (absolute_placement_index >= 0 && absolute_placement_index < cache_block.get_placement_count())
				{
					s_decorator_placement const &placement = cache_block.get_placement(absolute_placement_index);
					location placement_location;
					real_point3d placement_position = decompress_position(placement.x, placement.y, placement.z);
					long cluster_index = NONE;

					placement_position.x += cell_x * k_decorator_block_size;
					placement_position.y += cell_y * k_decorator_block_size;
					placement_position.z += cell_z * k_decorator_block_size;

					scenario_location_from_point(&placement_location, &placement_position);
					if (placement_location.cluster_index == NONE)
					{
						real_vector3d up_vector = decompress_up_vector(placement.compressed_up);
						collision_result collision;

						negate_vector3d(&up_vector, &up_vector);
						point_from_line3d(&placement_position, &up_vector, -0.2f, &placement_position);

						if (collision_test_vector(k_decorator_front_collision_flags, &placement_position, &up_vector, NONE, NONE, &collision))
						{
							cluster_index = collision.location.cluster_index;
						}
					}
					else
					{
						cluster_index = placement_location.cluster_index;
					}

					if (cluster_index != NONE)
					{
						if (group->cluster_index != NONE)
						{
							if (group->cluster_index != cluster_index)
							{
						s_decorator_placement placement_copy = placement;

						collection.delete_placement_from_group(placement_definition, *group, placement_index);
						if (group_indices_from_cluster[cluster_index] == NONE)
						{
							group_indices_from_cluster[cluster_index] = collection.get_group(
								placement_definition,
								group->decorator_set_index,
								group->class_index,
								group->permutation_index,
								true);
						}

						s_decorator_group &cluster_group = placement_definition.get_decorator_group(group_indices_from_cluster[cluster_index]);

						cluster_group.m_decorator_cache_block_index = collection.m_decorator_cache_block_index;
						cluster_group.cluster_index = (short)cluster_index;
						collection.add_placement_to_group(placement_definition, &cluster_group, placement_copy);
							}
						}
						else if (cluster_index != NONE)
						{
							group->cluster_index = (short)cluster_index;
						}
					}
					else
					{
						collection.delete_placement_from_group(placement_definition, *group, placement_index);
					}
				}
			}
		}
	}
}


static void split_large_groups_of_cell(
	c_decorator_placement_definition &placement_definition,
	c_decorator_cell_collection &collection,
	long cell_x,
	long cell_y,
	long cell_z,
	long dimension)
{
	if (dimension == 1)
	{
		scenario *scenario = global_scenario_get();

		for (long group_index = 0; group_index < collection.m_decorator_group_count; group_index++)
		{
			s_decorator_group *group = &placement_definition.get_decorator_group(group_index + collection.m_first_group_index);
			c_decorator_cache_block &cache_block = placement_definition.get_decorator_cache_block(group->m_decorator_cache_block_index);

			if (group->placement_count > 0)
			{
				tag_reference *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group->decorator_set_index, tag_reference);
				c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(palette_entry->index);

				match_assert(THIS_FILE, 981, decorator_set);

				c_decorator_class_definition const &decorator_class = decorator_set->get_class(group->class_index);
				s_decorator_group_bounds placement_bounds;
				real_point3d corner_delta;
				real radius;

				group->get_bounds(cache_block, &placement_bounds);
				corner_delta = decompress_position((placement_bounds.x1 - placement_bounds.x0) >> 1, (placement_bounds.y1 - placement_bounds.y0) >> 1, (placement_bounds.z1 - placement_bounds.z0) >> 1);
				radius = magnitude3d((real_vector3d const *)&corner_delta);

				if (group->placement_count > g_minimum_group_placement_counts[decorator_class.get_type()] &&
					(radius > g_maximum_group_radii[decorator_class.get_type()] ||
						group->placement_count > g_maximum_group_placement_counts[decorator_class.get_type()]))
				{
					s_decorator_group const *split_group = NULL;

					do
					{
						collection.split_group(placement_definition, group_index, placement_bounds);

						split_group = &placement_definition.get_decorator_group(group_index + collection.m_first_group_index);

						split_group->get_bounds(cache_block, &placement_bounds);
						corner_delta = decompress_position((placement_bounds.x1 - placement_bounds.x0) >> 1, (placement_bounds.y1 - placement_bounds.y0) >> 1, (placement_bounds.z1 - placement_bounds.z0) >> 1);
						radius = magnitude3d((real_vector3d const *)&corner_delta);
					}
					while (radius > g_maximum_group_radii[decorator_class.get_type()] ||
						split_group->placement_count > g_maximum_group_placement_counts[decorator_class.get_type()]);
				}

				group = &placement_definition.get_decorator_group(group_index + collection.m_first_group_index);

				group->x = (placement_bounds.x0 + placement_bounds.x1) >> 1;
				group->y = (placement_bounds.y0 + placement_bounds.y1) >> 1;
				group->z = (placement_bounds.z0 + placement_bounds.z1) >> 1;
				radius += 1.0f;
				group->compressed_radius = (byte)real_to_long_floor(radius * k_decorator_block_inverse_size * 255.0f);
			}
			else
			{
				group->x = 0;
				group->y = 0;
				group->z = 0;
				group->compressed_radius = 0;
			}
		}
	}
}

void c_decorator_placement_definition::rebuild_helper(
	long collection_index,
	long cell_x,
	long cell_y,
	long cell_z,
	long dimension,
	bool update_lighting)
{
	if (dimension > 1)
	{
		long child_dimension = dimension >> 1;
		c_decorator_cell_collection &parent = get_decorator_collection(collection_index);

		for (unsigned long child_index = 0; child_index < k_children_per_decorator_cell; child_index++)
		{
			match_assert(THIS_FILE, 1370, parent.m_child_indices[child_index]==NONE || (parent.m_child_indices[child_index]>=0 && parent.m_child_indices[child_index]<m_decorator_cell_collections.count));

			if (parent.m_child_indices[child_index] != NONE)
			{
				long child_x = TEST_FLAG(child_index, 2) ? cell_x + child_dimension : cell_x;
				long child_y = TEST_FLAG(child_index, 1) ? cell_y + child_dimension : cell_y;
				long child_z = TEST_FLAG(child_index, 0) ? cell_z + child_dimension : cell_z;

				rebuild_helper(
					parent.m_child_indices[child_index],
					child_x,
					child_y,
					child_z,
					child_dimension,
					update_lighting);
			}
		}
	}
	else
	{
		c_decorator_cell_collection &collection = get_decorator_collection(collection_index);

		if (update_lighting)
		{
			for (long group_index = 0; group_index < collection.m_decorator_group_count; group_index++)
			{
				s_decorator_group &group = get_decorator_group(collection.m_first_group_index + group_index);
				c_decorator_cache_block &cache_block = get_decorator_cache_block(group.m_decorator_cache_block_index);

				for (long placement_index = 0; placement_index < group.placement_count; placement_index++)
				{
					long absolute_placement_index = group.first_placement_index + placement_index;

					if (absolute_placement_index >= 0 && absolute_placement_index < cache_block.get_placement_count())
					{
						s_decorator_placement placement = cache_block.get_placement(absolute_placement_index);

						update_placement_lighting(placement, cell_x, cell_y, cell_z);
						cache_block.set_placement(group.first_placement_index + placement_index, placement);
					}
				}
			}
		}

		if (collection.m_decorator_cache_block_index != NONE)
		{
			build_cache_block(collection.m_decorator_cache_block_index, cell_x, cell_y, cell_z);
		}
	}
}

s_decorator_placement_reference c_decorator_cell_collection::add_placement(
	s_decorator_placement const &placement,
	c_decorator_placement_definition &placement_definition,
	byte decorator_set_index)
{
	s_decorator_placement_reference result;
	long group_index = get_group(placement_definition, decorator_set_index, placement.class_index, placement.permutation_index, false);
	s_decorator_group &group = placement_definition.get_decorator_group(group_index);

	if (m_decorator_cache_block_index == NONE)
	{
		m_decorator_cache_block_index = (short)placement_definition.add_cache_block();
	}

	result.cache_block_index = m_decorator_cache_block_index;
	result.group_index = group_index;
	group.m_decorator_cache_block_index = m_decorator_cache_block_index;
	result.placement_index = add_placement_to_group(placement_definition, &group, placement);

	return result;
}

long c_decorator_placement_definition::get_cell(
	long cell_x,
	long cell_y,
	long cell_z)
{
	long origin_x = DECORATOR_FIRST_CELL(m_grid_origin.x);
	long origin_y = DECORATOR_FIRST_CELL(m_grid_origin.y);
	long origin_z = DECORATOR_FIRST_CELL(m_grid_origin.z);

	if (m_decorator_cell_collections.count == 0)
	{
		add_cell_collection();
	}

	/* the grid grows until it contains the cell: the old root becomes a child of a new one */
	if (cell_x < origin_x || cell_x >= origin_x + m_cell_count_per_dimension ||
		cell_y < origin_y || cell_y >= origin_y + m_cell_count_per_dimension ||
		cell_z < origin_z || cell_z >= origin_z + m_cell_count_per_dimension)
	{
		long old_origin_x = origin_x;
		long old_origin_y = origin_y;
		long old_origin_z = origin_z;
	while (cell_x < origin_x || cell_x >= origin_x + m_cell_count_per_dimension ||
		cell_y < origin_y || cell_y >= origin_y + m_cell_count_per_dimension ||
		cell_z < origin_z || cell_z >= origin_z + m_cell_count_per_dimension)
	{
		c_decorator_cell_collection &root = insert_cell_collection(0);
		long child_index = 0;
		long old_dimension = m_cell_count_per_dimension;

		m_grid_origin.x = (cell_x < origin_x ? origin_x : origin_x + m_cell_count_per_dimension) * k_decorator_block_size;
		m_grid_origin.y = (cell_y < origin_y ? origin_y : origin_y + m_cell_count_per_dimension) * k_decorator_block_size;
		m_grid_origin.z = (cell_z < origin_z ? origin_z : origin_z + m_cell_count_per_dimension) * k_decorator_block_size;
		m_cell_count_per_dimension <<= 1;

		origin_x = DECORATOR_FIRST_CELL(m_grid_origin.x);
		origin_y = DECORATOR_FIRST_CELL(m_grid_origin.y);
		origin_z = DECORATOR_FIRST_CELL(m_grid_origin.z);

		if (old_origin_x - origin_x >= old_dimension)
		{
			child_index += 4;
		}
		if (old_origin_y - origin_y >= old_dimension)
		{
			child_index += 2;
		}
		if (old_origin_z - origin_z >= old_dimension)
		{
			child_index += 1;
		}
		root.m_child_indices[child_index] = 1;
	}
	}

	return get_cell_helper(0, cell_x, cell_y, cell_z, origin_x, origin_y, origin_z, m_cell_count_per_dimension);
}

void c_decorator_placement_definition::merge_groups()
{
	for_each_cell(merge_groups_of_cell);
}

void c_decorator_placement_definition::split_groups_by_cluster()
{
	for_each_cell(split_groups_of_cell_by_cluster);
}

void c_decorator_placement_definition::split_large_groups()
{
	for_each_cell(split_large_groups_of_cell);
}

void c_decorator_placement_definition::add_placements_in_bounds_helper(
	c_decorator_placement_definition const &source,
	s_decorator_block_bounds const &bounds,
	long collection_index,
	long cell_x,
	long cell_y,
	long cell_z,
	long dimension)
{
	long child_dimension = dimension >> 1;
	c_decorator_cell_collection const &source_collection = source.get_decorator_collection(collection_index);
	scenario *scenario = global_scenario_get();

	if (bounds.x0 <= cell_x + dimension - 1 && bounds.x1 >= cell_x &&
		bounds.y0 <= cell_y + dimension - 1 && bounds.y1 >= cell_y &&
		bounds.z0 <= cell_z + dimension - 1 && bounds.z1 >= cell_z)
	{
		if (source_collection.m_decorator_group_count > 0)
		{
			long cell_index = get_cell(cell_x, cell_y, cell_z);
			c_decorator_cell_collection &collection = get_decorator_collection(cell_index);

			collection.reset();
			collection.m_first_group_index = m_groups.count;
			collection.m_decorator_cache_block_index = (short)add_cache_block();

			for (long group_index = 0; group_index < source_collection.m_decorator_group_count; group_index++)
			{
				s_decorator_group const &group = source.get_decorator_group(source_collection.m_first_group_index + group_index);

				if (group.decorator_set_index >= 0 && group.decorator_set_index < scenario->decorator_palette.count)
				{
					c_decorator_cache_block const &cache_block = source.get_decorator_cache_block(group.m_decorator_cache_block_index);

					for (long placement_index = 0; placement_index < group.placement_count; placement_index++)
					{
						long absolute_placement_index = group.first_placement_index + placement_index;

						if (absolute_placement_index >= 0 && absolute_placement_index < cache_block.get_placement_count())
						{
							s_decorator_placement const &placement = cache_block.get_placement(absolute_placement_index);

							collection.add_placement(placement, *this, group.decorator_set_index);
						}
					}
				}
			}
		}

		for (long child_index = 0; child_index < NUMBEROF(source_collection.m_child_indices); child_index++)
		{
			if (source_collection.m_child_indices[child_index] != NONE)
			{
				long child_x = TEST_FLAG(child_index, 2) ? cell_x + child_dimension : cell_x;
				long child_y = TEST_FLAG(child_index, 1) ? cell_y + child_dimension : cell_y;
				long child_z = TEST_FLAG(child_index, 0) ? cell_z + child_dimension : cell_z;

				add_placements_in_bounds_helper(
					source,
					bounds,
					source_collection.m_child_indices[child_index],
					child_x,
					child_y,
					child_z,
					child_dimension);
			}
		}
	}
}

s_decorator_placement_reference c_decorator_placement_definition::add_placement(
	s_decorator_placement const &placement,
	long cell_x,
	long cell_y,
	long cell_z,
	byte decorator_set_index)
{
	long cell_index = get_cell(cell_x, cell_y, cell_z);
	c_decorator_cell_collection &collection = get_decorator_collection(cell_index);

	return collection.add_placement(placement, *this, decorator_set_index);
}

long c_decorator_placement_definition::get_cell(real_point3d const &point)
{
	return get_cell(
		real_to_long_floor(point.x * k_decorator_block_inverse_size),
		real_to_long_floor(point.y * k_decorator_block_inverse_size),
		real_to_long_floor(point.z * k_decorator_block_inverse_size));
}

/* Rounds the components that are almost -1, 0 or 1. */
/* Puts the placements back on the structure when it has changed below them. */
void c_decorator_placement_definition::snap_to_structure_helper(
	long collection_index,
	long cell_x,
	long cell_y,
	long cell_z,
	long dimension,
	bool delete_unsupported)
{
	if (dimension > 1)
	{
		long child_dimension = dimension >> 1;
		c_decorator_cell_collection *collection = &get_decorator_collection(collection_index);

		for (unsigned long child_index = 0; child_index < k_children_per_decorator_cell; child_index++)
		{
			if (collection->m_child_indices[child_index] != NONE)
			{
				long child_x = TEST_FLAG(child_index, 2) ? cell_x + child_dimension : cell_x;
				long child_y = TEST_FLAG(child_index, 1) ? cell_y + child_dimension : cell_y;
				long child_z = TEST_FLAG(child_index, 0) ? cell_z + child_dimension : cell_z;

				snap_to_structure_helper(
					collection->m_child_indices[child_index],
					child_x,
					child_y,
					child_z,
					child_dimension,
					delete_unsupported);
				collection = &get_decorator_collection(collection_index);
			}
		}
	}
	else
	{
		c_decorator_cell_collection *collection = &get_decorator_collection(collection_index);
		scenario *scenario = global_scenario_get();

		for (long group_index = 0; group_index < collection->m_decorator_group_count; group_index++)
		{
			s_decorator_group *group = &get_decorator_group(collection->m_first_group_index + group_index);
			c_decorator_cache_block *cache_block = &get_decorator_cache_block(group->m_decorator_cache_block_index);

			if (group->decorator_set_index >= 0 && group->decorator_set_index < scenario->decorator_palette.count)
			{
				tag_reference *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group->decorator_set_index, tag_reference);

				if (palette_entry->index != NONE)
				{
					c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(palette_entry->index);

					for (long placement_index = group->placement_count - 1; placement_index >= 0; placement_index--)
					{
						long absolute_placement_index = group->first_placement_index + placement_index;

						if (absolute_placement_index >= 0 && absolute_placement_index < cache_block->get_placement_count())
						{
							bool delete_placement = true;
							s_decorator_placement placement = cache_block->get_placement(absolute_placement_index);

							if (placement.class_index < decorator_set->get_class_count())
							{
								c_decorator_class_definition const &decorator_class = decorator_set->get_class(placement.class_index);

								if (placement.permutation_index < decorator_class.get_permutation_count())
								{
									c_decorator_permutation_definition const &permutation = decorator_class.get_permutation(placement.permutation_index);

									collision_result collision_front;
									collision_result collision_back;
									collision_result const *collision = NULL;
									real_point3d collision_position;
									bool front_collision_valid = false;
									bool back_collision_valid = false;

									delete_placement = delete_unsupported;

									real_vector3d surface_normal = decompress_up_vector(placement.compressed_up);
									real_point3d position = decompress_position(placement.x, placement.y, placement.z);
									real_vector3d move_direction;

									surface_normal.i = fabs(surface_normal.i) <= 0.05f ? 0.0f : surface_normal.i;
									surface_normal.j = fabs(surface_normal.j) <= 0.05f ? 0.0f : surface_normal.j;
									surface_normal.k = fabs(surface_normal.k) <= 0.05f ? 0.0f : surface_normal.k;
									surface_normal.i = surface_normal.i >= 0.95f ? 1.0f : surface_normal.i;
									surface_normal.j = surface_normal.j >= 0.95f ? 1.0f : surface_normal.j;
									surface_normal.k = surface_normal.k >= 0.95f ? 1.0f : surface_normal.k;
									surface_normal.i = surface_normal.i <= -0.95f ? -1.0f : surface_normal.i;
									surface_normal.j = surface_normal.j <= -0.95f ? -1.0f : surface_normal.j;
									surface_normal.k = surface_normal.k <= -0.95f ? -1.0f : surface_normal.k;
									move_direction = permutation.only_on_ground() ? *global_up3d : surface_normal;

									position.x += cell_x * k_decorator_block_size;
									position.y += cell_y * k_decorator_block_size;
									position.z += cell_z * k_decorator_block_size;

									scale_vector3d(&move_direction, 0.3f, &move_direction);
									point_from_line3d(&position, &move_direction, -0.15f, &collision_position);
									back_collision_valid = collision_test_vector(k_decorator_back_collision_flags, &collision_position, &move_direction, NONE, NONE, &collision_back);
									point_from_line3d(&position, &move_direction, 0.15f, &collision_position);
									negate_vector3d(&move_direction, &move_direction);

									front_collision_valid = collision_test_vector(k_decorator_front_collision_flags, &collision_position, &move_direction, NONE, NONE, &collision_front);

									if (front_collision_valid && back_collision_valid)
									{
										collision = collision_front.t < collision_back.t ? &collision_front : &collision_back;
									}
									else if (front_collision_valid || back_collision_valid)
									{
										collision = front_collision_valid ? &collision_front : &collision_back;
									}

									if (collision != NULL)
									{
										long new_cell_x = real_to_long_floor(collision->point.x * k_decorator_block_inverse_size);
										long new_cell_y = real_to_long_floor(collision->point.y * k_decorator_block_inverse_size);
										long new_cell_z = real_to_long_floor(collision->point.z * k_decorator_block_inverse_size);
										delete_placement = new_cell_x != cell_x || new_cell_y != cell_y || new_cell_z != cell_z;
										long x = (long)((collision->point.x - new_cell_x * k_decorator_block_size) * k_decorator_block_inverse_size * DECORATOR_POSITION_XY_STEPS);
										long y = (long)((collision->point.y - new_cell_y * k_decorator_block_size) * k_decorator_block_inverse_size * DECORATOR_POSITION_XY_STEPS);
										long z = (long)((collision->point.z - new_cell_z * k_decorator_block_size) * k_decorator_block_inverse_size * DECORATOR_POSITION_Z_STEPS);

										placement.compressed_up = compress_up_vector(collision->plane.n.i, collision->plane.n.j, collision->plane.n.k);

										if (!delete_placement)
										{
											/* no change for rounding errors */
											if (abs(x - (long)placement.x) > 1)
											{
												placement.x = x;
											}
											if (abs(y - (long)placement.y) > 1)
											{
												placement.y = y;
											}
											if (abs(z - (long)placement.z) > 1)
											{
												placement.z = z;
											}
											cache_block->set_placement(group->first_placement_index + placement_index, placement);
										}
										else
										{
											position = collision->point;
											placement.x = (unsigned long)((position.x - new_cell_x * k_decorator_block_size) * k_decorator_block_inverse_size * DECORATOR_POSITION_XY_STEPS);
											placement.y = (unsigned long)((position.y - new_cell_y * k_decorator_block_size) * k_decorator_block_inverse_size * DECORATOR_POSITION_XY_STEPS);
											placement.z = (unsigned long)((position.z - new_cell_z * k_decorator_block_size) * k_decorator_block_inverse_size * DECORATOR_POSITION_Z_STEPS);
											add_placement(placement, new_cell_x, new_cell_y, new_cell_z, group->decorator_set_index);

											/* the blocks may have moved */
											collection = &get_decorator_collection(collection_index);
											group = &get_decorator_group(collection->m_first_group_index + group_index);
											cache_block = &get_decorator_cache_block(group->m_decorator_cache_block_index);
										}
									}
								}
							}

							if (delete_placement)
							{
								s_decorator_placement_reference handle;

								cache_block->delete_placement(group->first_placement_index + placement_index);

								collection = &get_decorator_collection(collection_index);
								group = &get_decorator_group(collection->m_first_group_index + group_index);
								cache_block = &get_decorator_cache_block(group->m_decorator_cache_block_index);

								handle.cache_block_index = group->m_decorator_cache_block_index;
								handle.group_index = collection->m_first_group_index + group_index;
								handle.placement_index = group->first_placement_index + placement_index;
								placement_was_deleted(handle);
							}
						}
					}
				}
			}
		}
	}
}

void c_decorator_placement_definition::add_placements_in_bounds(
	c_decorator_placement_definition const &source,
	s_decorator_block_bounds const &bounds)
{
	if (source.m_decorator_cell_collections.count > 0)
	{
		long origin_x = real_to_long_floor(source.m_grid_origin.x * k_decorator_block_inverse_size) - (source.m_cell_count_per_dimension >> 1);
		long origin_y = real_to_long_floor(source.m_grid_origin.y * k_decorator_block_inverse_size) - (source.m_cell_count_per_dimension >> 1);
		long origin_z = real_to_long_floor(source.m_grid_origin.z * k_decorator_block_inverse_size) - (source.m_cell_count_per_dimension >> 1);

		add_placements_in_bounds_helper(source, bounds, 0, origin_x, origin_y, origin_z, source.m_cell_count_per_dimension);
	}

	tag_block_resize(&m_decals, 0);
	for (long decal_index = 0; decal_index < source.m_decals.count; decal_index++)
	{
		s_decorator_projected_decal const &decal = source.get_projected_decal(decal_index);

		if (bounds.x0 * k_decorator_block_size <= decal.position.x && bounds.x1 * k_decorator_block_size >= decal.position.x &&
			bounds.y0 * k_decorator_block_size <= decal.position.y && bounds.y1 * k_decorator_block_size >= decal.position.y &&
			bounds.z0 * k_decorator_block_size <= decal.position.z && bounds.z1 * k_decorator_block_size >= decal.position.z)
		{
			add_projected_decal(decal);
		}
	}
}

void c_decorator_placement_definition::rebuild(
	bool update_lighting,
	bool snap_to_structure,
	bool delete_unsupported)
{
	long origin_x = DECORATOR_FIRST_CELL(m_grid_origin.x);
	long origin_y = DECORATOR_FIRST_CELL(m_grid_origin.y);
	long origin_z = DECORATOR_FIRST_CELL(m_grid_origin.z);

	if (m_decorator_cell_collections.count > 0)
	{
		if (snap_to_structure)
		{
			snap_to_structure_helper(0, origin_x, origin_y, origin_z, m_cell_count_per_dimension, delete_unsupported);
			delete_duplicates_helper(0, origin_x, origin_y, origin_z, m_cell_count_per_dimension);
		}

		rebuild_helper(0, origin_x, origin_y, origin_z, m_cell_count_per_dimension, update_lighting);
	}
}

static bool convert_decorator_cache_block_data_v1(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	s_decorator_cache_block_data_v1 *old_data = (s_decorator_cache_block_data_v1 *)old_elements;
	s_decorator_cache_block_data *new_data = (s_decorator_cache_block_data *)new_elements;

	tag_block_resize(&new_data->placements, 0);
	duplicate_recursive_tag_block_elements(&old_data->placements, &new_data->placements);
	tag_block_resize(&old_data->placements, 0);

	return true;
}

/* Copies the decorators of the scenario that are within the structure into its tag. */
void c_decorator_placement_definition::build_for_structure_bsp()
{
	scenario const *current_scenario = global_scenario_get();
	scenario_structure_bsp_reference *bsp_reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 96, current_scenario)->structure_bsp_references, global_structure_bsp_index, scenario_structure_bsp_reference);
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, bsp_reference->structure_bsp.index);
	c_decorator_placement_definition &source = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 98, current_scenario)->decorators, 0, c_decorator_placement_definition);
	c_decorator_placement_definition *placement_definition = NULL;
	real size = MAX(global_structure_bsp->world_bounds.x1 - global_structure_bsp->world_bounds.x0, MAX(global_structure_bsp->world_bounds.y1 - global_structure_bsp->world_bounds.y0, global_structure_bsp->world_bounds.z1 - global_structure_bsp->world_bounds.z0));
	long dimension = real_to_long_round(pow(2.0f, ceil(log(size * k_decorator_block_inverse_size))));
	s_decorator_block_bounds dest_bounds;

	tag_block_resize(&structure->decorator_placement, 0);
	tag_block_resize(&structure->decorator_placement, 1);
	placement_definition = TAG_BLOCK_GET_ELEMENT(&structure->decorator_placement, 0, c_decorator_placement_definition);
	tag_block_resize(&placement_definition->m_cache_blocks, 0);
	tag_block_resize(&placement_definition->m_decorator_cell_collections, 0);
	tag_block_resize(&placement_definition->m_groups, 0);
	tag_block_resize(&placement_definition->m_decals, 0);

	placement_definition->m_grid_origin.x = real_to_long_floor((global_structure_bsp->world_bounds.x0 + global_structure_bsp->world_bounds.x1) * 0.5f * k_decorator_block_inverse_size) * k_decorator_block_size;
	placement_definition->m_grid_origin.y = real_to_long_floor((global_structure_bsp->world_bounds.y0 + global_structure_bsp->world_bounds.y1) * 0.5f * k_decorator_block_inverse_size) * k_decorator_block_size;
	placement_definition->m_grid_origin.z = real_to_long_floor((global_structure_bsp->world_bounds.z0 + global_structure_bsp->world_bounds.z1) * 0.5f * k_decorator_block_inverse_size) * k_decorator_block_size;
	placement_definition->m_cell_count_per_dimension = dimension;

	dest_bounds.x0 = real_to_long_floor(global_structure_bsp->world_bounds.x0 * k_decorator_block_inverse_size);
	dest_bounds.x1 = real_to_long_ceiling(global_structure_bsp->world_bounds.x1 * k_decorator_block_inverse_size);
	dest_bounds.y0 = real_to_long_floor(global_structure_bsp->world_bounds.y0 * k_decorator_block_inverse_size);
	dest_bounds.y1 = real_to_long_ceiling(global_structure_bsp->world_bounds.y1 * k_decorator_block_inverse_size);
	dest_bounds.z0 = real_to_long_floor(global_structure_bsp->world_bounds.z0 * k_decorator_block_inverse_size);
	dest_bounds.z1 = real_to_long_ceiling(global_structure_bsp->world_bounds.z1 * k_decorator_block_inverse_size);

	placement_definition->add_placements_in_bounds(source, dest_bounds);
	placement_definition->print_status("DECORATORS STATUS: pre bsp culling");
	placement_definition->merge_groups();
	placement_definition->print_status("DECORATORS STATUS: after merging");
	placement_definition->split_groups_by_cluster();
	placement_definition->print_status("DECORATORS STATUS: after visibility calculations");
	placement_definition->split_large_groups();
	placement_definition->print_status("DECORATORS STATUS: after optimize group size");
	placement_definition->rebuild(true, true, true);
	placement_definition->print_status("DECORATORS STATUS: after rebuild all");

	if (placement_definition->m_decorator_cell_collections.count == 0)
	{
		placement_definition->add_cell_collection();
	}
}

#endif // TAG_BUILD
