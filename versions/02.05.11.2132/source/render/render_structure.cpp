/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "cseries/profile.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_primitive.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_structure.h"
#include "render/render_visibility.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\render_structure.cpp"

enum
{
	MAXIMUM_STRIP_SECTIONS_PER_CLUSTER = 16384
};

/* ---------- types */

struct s_render_structure_debug_strip
{
	structure_cluster const *cluster;
	structure_cluster_data const *cluster_data;
};

/* ---------- prototypes */

static void render_structure_build_geometry(long visible_cluster_count, long *visible_cluster_indices, long *visible_cluster_first_subcluster_indices, unsigned long *visible_cluster_bitvector, long visible_subcluster_count, unsigned long *visible_subcluster_bitvector, s_render_structure_built_geometry *out_geometry);
static long render_structure_build_material_strip(long cluster_index, long part_index, unsigned long const *section_bitvector, word *strip_indices, long max_strip_indices);
static long append_strip_to_strip(word *strip_indices, long max_strip_indices, long index_count, bool flipped, word const *new_indices, long new_index_count);
static void append_strip_index(word *strip_indices, long max_strip_indices, long *index_count, long index);
static void append_strip_section(word *strip_indices, long max_strip_indices, long *index_count, word const *indices, long add_index_count);

/* ---------- globals */

s_render_structure_globals render_structure_globals;
static s_render_structure_debug_strip debug_strip;

/* ---------- public code */

s_render_structure_built_geometry *render_structure_get_built_geometry(long scene_type)
{
	match_assert(THIS_FILE, 62, scene_type>=0 && scene_type<NUMBEROF(render_structure_globals.geometry));

	return &render_structure_globals.geometry[scene_type];
}

bool render_structure_find_camera(render_camera const *camera, long *out_cluster_index, long *out_leaf_index)
{
	structure_bsp *structure = global_structure_bsp_get();
	bool result = false;
	long leaf_index;

	match_assert(THIS_FILE, 76, out_cluster_index);
	match_assert(THIS_FILE, 77, out_leaf_index);

	leaf_index = small_bsp3d_test_point(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d, 0, &camera->position);

	if (leaf_index != NONE)
	{
		*out_leaf_index = leaf_index;
		*out_cluster_index = TAG_BLOCK_GET_ELEMENT(&structure->leaves, leaf_index, structure_leaf)->cluster_index;
		result = true;
	}
	else if (*out_leaf_index < 0 || *out_leaf_index >= structure->leaves.count)
	{
		*out_leaf_index = NONE;
		*out_cluster_index = NONE;
	}

	return result;
}

bool render_structure_find_mirror(render_camera const *camera, render_projection const *projection, long camera_cluster_index, render_mirror *mirror)
{
	bool result = false;

	if (camera_cluster_index != NONE)
	{
		structure_bsp *structure = global_structure_bsp_get();
		real_point2d projection_points[4] =
		{
			{ projection->projection_bounds.x0, projection->projection_bounds.y0 },
			{ projection->projection_bounds.x1, projection->projection_bounds.y0 },
			{ projection->projection_bounds.x1, projection->projection_bounds.y1 },
			{ projection->projection_bounds.x0, projection->projection_bounds.y1 }
		};
		unsigned long *pvs;
		long cluster_index;

		for (pvs = structure_bsp_get_cluster_pvs(structure, (short)camera_cluster_index), cluster_index = 0; cluster_index < structure->clusters.count; pvs++)
		{
			if (*pvs == 0)
			{
				cluster_index += LONG_BITS;
			}
			else
			{
				for (long bit = 0; bit < LONG_BITS && cluster_index < structure->clusters.count; bit++, cluster_index++)
				{
				}
			}
		}
	}

	return result;
}

void render_structure_build_visible_geometry(long depth_range)
{
	static profile_section profile_section_visibility_build_visible_strips = { "visibility_build_visible_strips", NONE, true };

	profile_enter(profile_section_visibility_build_visible_strips);
	render_structure_build_geometry(
		render_visibility.cluster_count,
		render_visibility.cluster_indices,
		render_visibility.cluster_first_subcluster_indices,
		render_visibility.cluster_bitvector,
		render_visibility.subcluster_count,
		render_visibility.subcluster_bitvector,
		&render_structure_globals.geometry[_render_scene_type_visible]);
	profile_exit(profile_section_visibility_build_visible_strips);
}

void render_structure_build_lit_geometry(void)
{
	if (render_visible_light.valid)
	{
		static profile_section profile_section_visibility_build_lit_strips = { "visibility_build_lit_strips", NONE, true };

		profile_enter(profile_section_visibility_build_lit_strips);
		render_structure_build_geometry(
			render_visible_light.cluster_count,
			render_visible_light.cluster_indices,
			render_visible_light.cluster_first_subcluster_indices,
			render_visible_light.cluster_bitvector,
			render_visible_light.subcluster_count,
			render_visible_light.subcluster_lit_bitvector,
			&render_structure_globals.geometry[_render_scene_type_lit]);
		profile_exit(profile_section_visibility_build_lit_strips);
	}
}

/* ---------- private code */

static void render_structure_build_geometry(long visible_cluster_count, long *visible_cluster_indices, long *visible_cluster_first_subcluster_indices, unsigned long *visible_cluster_bitvector, long visible_subcluster_count, unsigned long *visible_subcluster_bitvector, s_render_structure_built_geometry *out_geometry)
{
	structure_bsp *structure = global_structure_bsp_get();
	unsigned long section_visible_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_STRIP_SECTIONS_PER_CLUSTER)];
	long material_strip_count = 0;
	long strip_index_count = 0;
	long index;

	match_assert(THIS_FILE, 255, visible_cluster_indices);
	match_assert(THIS_FILE, 256, visible_cluster_first_subcluster_indices);
	match_assert(THIS_FILE, 257, visible_cluster_bitvector);
	match_assert(THIS_FILE, 258, visible_subcluster_bitvector);
	match_assert(THIS_FILE, 259, out_geometry);

	for (index = 0; index < visible_cluster_count; index++)
	{
		long cluster_index = visible_cluster_indices[index];
		long subcluster_base_index = visible_cluster_first_subcluster_indices[index];
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

		if (geometry_cache_block_load(&cluster->block_info))
		{
			structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);

			if (subcluster_base_index != NONE)
			{
				match_assert(THIS_FILE, 279, (subcluster_base_index >= 0) && (subcluster_base_index + cluster->subclusters.count <= visible_subcluster_count));

				csmemset(section_visible_bitvector, 0, BIT_VECTOR_SIZE_IN_LONGS(cluster_data->strip_section_end_indices.count) * sizeof(long));

				for (long subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
				{
					structure_subcluster *subcluster = TAG_BLOCK_GET_ELEMENT(&cluster->subclusters, subcluster_index, structure_subcluster);

					if (BIT_VECTOR_TEST_FLAG(visible_subcluster_bitvector, subcluster_base_index + subcluster_index))
					{
						for (long reference_index = 0; reference_index < subcluster->strip_section_reference_count; reference_index++)
						{
							structure_strip_section_reference *reference = TAG_BLOCK_GET_ELEMENT(&cluster_data->strip_section_references, subcluster->first_strip_section_reference_index + reference_index, structure_strip_section_reference);

							BIT_VECTOR_SET_FLAG(section_visible_bitvector, reference->strip_section_index, true);
						}
					}
				}

				for (long part_index = 0; part_index < cluster_data->geometry.parts.count; part_index++)
				{
					long material_strip_index_count = render_structure_build_material_strip(cluster_index, part_index, section_visible_bitvector, &out_geometry->strip_indices[strip_index_count], NUMBEROF(out_geometry->strip_indices) - strip_index_count);

					if (material_strip_index_count > 0 && material_strip_count < NUMBEROF(out_geometry->material_strips))
					{
						s_render_structure_material_strip *material_strip = &out_geometry->material_strips[material_strip_count++];

						material_strip->cluster_index = cluster_index;
						material_strip->part_index = part_index;
						material_strip->first_strip_index_offset = strip_index_count;
						material_strip->strip_index_count = material_strip_index_count;
						strip_index_count += material_strip_index_count;
					}
				}
			}
		}
	}

	match_assert(THIS_FILE, 337, material_strip_count <= NUMBEROF(out_geometry->material_strips));
	match_assert(THIS_FILE, 338, strip_index_count <= NUMBEROF(out_geometry->strip_indices));

	out_geometry->material_strip_count = material_strip_count;
	out_geometry->strip_index_count = strip_index_count;
}

static long render_structure_build_material_strip(long cluster_index, long part_index, unsigned long const *section_bitvector, word *strip_indices, long max_strip_indices)
{
	structure_bsp *structure = global_structure_bsp_get();
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
	structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
	geometry_part *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.parts, part_index, geometry_part);
	long index_count = 0;
	word const *indices = (word const *)cluster_data->geometry.strip_indices.address;
	long end_index;
	long section_index;
	long section_end;

	debug_strip.cluster = cluster;
	debug_strip.cluster_data = cluster_data;

	end_index = part->first_strip_segment_index + part->strip_segment_count;
	section_index = part->first_strip_segment_index;
	section_end = NONE;

	while (true)
	{
		while (section_index < end_index && !BIT_VECTOR_TEST_FLAG(section_bitvector, section_index))
		{
			section_index++;
		}
		if (section_index >= end_index)
		{
			break;
		}

		section_end = section_index;
		while (section_end < end_index && BIT_VECTOR_TEST_FLAG(section_bitvector, section_end))
		{
			section_end++;
		}

		word const *start_reference = TAG_BLOCK_GET_ELEMENT(&cluster_data->strip_section_end_indices, section_index, word);
		word const *end_reference = TAG_BLOCK_GET_ELEMENT(&cluster_data->strip_section_end_indices, section_end, word);
		bool is_first_section = section_index == part->first_strip_segment_index;
		long first_offset = is_first_section ? *start_reference : *start_reference - 2;
		long last_offset = *end_reference;
		long strip_index_count = last_offset - first_offset;

		if (strip_index_count > 0 && index_count + strip_index_count + 3 <= max_strip_indices)
		{
			index_count = append_strip_to_strip(strip_indices, max_strip_indices, index_count, (first_offset & 1) != (part->strip_start_index & 1), &indices[first_offset], strip_index_count);
		}

		section_index = section_end + 1;
	}

	debug_strip.cluster = NULL;
	debug_strip.cluster_data = NULL;

	return index_count;
}

static inline void append_strip_index(word *strip_indices, long max_strip_indices, long *index_count, long index)
{
	if (*index_count < max_strip_indices)
	{
		strip_indices[*index_count] = (word)index;
		(*index_count)++;
	}
	else
	{
		match_vassert(THIS_FILE, 447, false, csprintf(temporary, "### ERROR environment material strip overflowed max indices %d", max_strip_indices));
	}
}

static inline void append_strip_section(word *strip_indices, long max_strip_indices, long *index_count, word const *indices, long add_index_count)
{
	match_assert(THIS_FILE, 460, add_index_count > 0);

	if (*index_count + add_index_count <= max_strip_indices)
	{
		csmemcpy(&strip_indices[*index_count], indices, add_index_count * sizeof(word));
		*index_count += add_index_count;
	}
	else
	{
		match_vassert(THIS_FILE, 469, false, csprintf(temporary, "### ERROR environment material strip overflowed max indices %d", max_strip_indices));
	}
}

/* Joins the strips with degenerate triangles, so that the winding of the new one stays what it was. */
static long append_strip_to_strip(word *strip_indices, long max_strip_indices, long index_count, bool flipped, word const *new_indices, long new_index_count)
{
	match_assert(THIS_FILE, 510, index_count + new_index_count + 3 <= max_strip_indices);

	if (index_count < 3)
	{
		match_assert(THIS_FILE, 514, index_count==0);

		if (flipped)
		{
			append_strip_index(strip_indices, max_strip_indices, &index_count, new_indices[0]);
		}
		append_strip_section(strip_indices, max_strip_indices, &index_count, new_indices, new_index_count);
	}
	else
	{
		word last_index = strip_indices[index_count - 1];
		word second_to_last_index = strip_indices[index_count - 2];
		word new_strip_second = new_indices[1];
		word new_strip_first = new_indices[0];

		flipped = flipped ^ (index_count & 1);

		if (last_index == new_strip_second && second_to_last_index == new_strip_first)
		{
			if (flipped)
			{
				real_point3d points[4];

				if (debug_strip.cluster && debug_strip.cluster_data &&
					rasterizer_debug_get_cluster_vertex_position(debug_strip.cluster, debug_strip.cluster_data, last_index, &points[0]) &&
					rasterizer_debug_get_cluster_vertex_position(debug_strip.cluster, debug_strip.cluster_data, second_to_last_index, &points[1]) &&
					rasterizer_debug_get_cluster_vertex_position(debug_strip.cluster, debug_strip.cluster_data, strip_indices[index_count - 3], &points[2]) &&
					rasterizer_debug_get_cluster_vertex_position(debug_strip.cluster, debug_strip.cluster_data, new_indices[2], &points[3]))
				{
					OLD_render_debug_k_graph(points, NUMBEROF(points), global_real_argb_cyan);
				}
				match_vwarn(THIS_FILE, 546, false, "append_strip_to_strip: triangle is incorrectly flipped");
			}
			append_strip_section(strip_indices, max_strip_indices, &index_count, &new_indices[2], new_index_count - 2);
		}
		else if (last_index == new_strip_first && second_to_last_index == new_strip_second)
		{
			if (!flipped)
			{
				real_point3d points[4];

				if (debug_strip.cluster && debug_strip.cluster_data &&
					rasterizer_debug_get_cluster_vertex_position(debug_strip.cluster, debug_strip.cluster_data, last_index, &points[0]) &&
					rasterizer_debug_get_cluster_vertex_position(debug_strip.cluster, debug_strip.cluster_data, second_to_last_index, &points[1]) &&
					rasterizer_debug_get_cluster_vertex_position(debug_strip.cluster, debug_strip.cluster_data, strip_indices[index_count - 3], &points[2]) &&
					rasterizer_debug_get_cluster_vertex_position(debug_strip.cluster, debug_strip.cluster_data, new_indices[2], &points[3]))
				{
					OLD_render_debug_k_graph(points, NUMBEROF(points), global_real_argb_magenta);
				}
				match_vwarn(THIS_FILE, 568, false, "append_strip_to_strip: triangle is incorrectly not flipped");
			}
			append_strip_index(strip_indices, max_strip_indices, &index_count, new_strip_second);
			append_strip_section(strip_indices, max_strip_indices, &index_count, &new_indices[2], new_index_count - 2);
		}
		else
		{
			if (last_index == new_strip_second)
			{
				append_strip_index(strip_indices, max_strip_indices, &index_count, last_index);
				if (!flipped)
				{
					append_strip_index(strip_indices, max_strip_indices, &index_count, new_strip_first);
				}
			}
			else if (second_to_last_index == new_strip_first)
			{
				append_strip_index(strip_indices, max_strip_indices, &index_count, new_strip_first);
				if (!flipped)
				{
					append_strip_index(strip_indices, max_strip_indices, &index_count, new_strip_first);
				}
			}
			else
			{
				if (last_index != new_strip_first)
				{
					append_strip_index(strip_indices, max_strip_indices, &index_count, last_index);
					append_strip_index(strip_indices, max_strip_indices, &index_count, new_strip_first);
				}
				if (flipped)
				{
					append_strip_index(strip_indices, max_strip_indices, &index_count, new_strip_first);
				}
			}
			append_strip_index(strip_indices, max_strip_indices, &index_count, new_strip_first);
			append_strip_index(strip_indices, max_strip_indices, &index_count, new_strip_second);
			append_strip_section(strip_indices, max_strip_indices, &index_count, &new_indices[2], new_index_count - 2);
		}
	}

	match_assert(THIS_FILE, 604, index_count<max_strip_indices);

	return index_count;
}

/* ---------- public code */

void render_structure(long scene_type, void (*begin_proc)(void), bool (*begin_cluster_proc)(structure_cluster const *, structure_cluster_data const *), bool (*begin_part_proc)(structure_cluster const *, structure_cluster_data const *, geometry_part const *), void (*render_strip_proc)(structure_cluster const *, structure_cluster_data const *, geometry_part const *, long, unsigned short const *, long), void (*end_part_proc)(structure_cluster const *, structure_cluster_data const *, geometry_part const *), void (*end_cluster_proc)(structure_cluster const *, structure_cluster_data const *), void (*end_proc)(void))
{
	structure_bsp *structure = global_structure_bsp_get();
	structure_cluster *cluster = NULL;
	structure_cluster_data const *data = NULL;
	bool cluster_valid = true;
	long current_cluster_index = NONE;
	long index;
	s_render_structure_built_geometry *built_geometry = NULL;

	match_assert(THIS_FILE, 636, (scene_type >= 0) && (scene_type < NUMBER_OF_RENDER_SCENE_TYPES));

	if (scene_type == _render_scene_type_lit && !render_visible_light.valid)
	{
		scene_type = _render_scene_type_visible;
	}

	built_geometry = &render_structure_globals.geometry[scene_type];

	if (begin_proc)
	{
		begin_proc();
	}

	for (index = 0; index < built_geometry->material_strip_count; index++)
	{
		s_render_structure_material_strip *strip = &built_geometry->material_strips[index];

		if (strip->cluster_index != current_cluster_index)
		{
			if (end_cluster_proc && cluster)
			{
				end_cluster_proc(cluster, data);
			}

			current_cluster_index = strip->cluster_index;
			cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, current_cluster_index, structure_cluster);
			data = structure_bsp_cluster_get_cached_data(cluster);
			cluster_valid = true;
			if (begin_cluster_proc)
			{
				cluster_valid = begin_cluster_proc(cluster, data);
			}
		}

		if (cluster_valid)
		{
			geometry_part *part = TAG_BLOCK_GET_ELEMENT(&data->geometry.parts, strip->part_index, geometry_part);
			bool part_valid = true;

			if (begin_part_proc)
			{
				part_valid = begin_part_proc(cluster, data, part);
			}

			if (part_valid && render_strip_proc)
			{
				geometry_material *material = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->materials, part->material_index, geometry_material);
				long shader_definition_index = material->shader.index;

				match_assert(THIS_FILE, 693, (strip->first_strip_index_offset >= 0) && (strip->first_strip_index_offset + strip->strip_index_count <= built_geometry->strip_index_count));

				render_strip_proc(cluster, data, part, strip->strip_index_count, &built_geometry->strip_indices[strip->first_strip_index_offset], shader_definition_index);
			}

			if (end_part_proc)
			{
				end_part_proc(cluster, data, part);
			}
		}
	}

	if (end_cluster_proc && cluster)
	{
		end_cluster_proc(cluster, data);
	}

	if (end_proc)
	{
		end_proc();
	}
}

long render_structure_get_clusters(long scene_type, long maximum_cluster_count, long *out_cluster_count, long *out_cluster_first_subcluster_indices, unsigned long const **out_subcluster_rendered_bitvector, unsigned long const **out_subcluster_carmack_reverse_bitvector)
{
	structure_bsp *structure = global_structure_bsp_get();
	long cluster_count;
	long const *cluster_indices;
	long const *cluster_first_subcluster_indices;
	long subcluster_bitvector_count;
	unsigned long const *subcluster_rendered_bitvector;
	unsigned long const *subcluster_carmack_reverse_bitvector;
	long index;

	match_assert(THIS_FILE, 745, structure->clusters.count <= maximum_cluster_count);
	match_assert(THIS_FILE, 746, out_cluster_count);
	match_assert(THIS_FILE, 747, out_cluster_first_subcluster_indices);
	match_assert(THIS_FILE, 748, out_subcluster_rendered_bitvector);
	match_assert(THIS_FILE, 749, (scene_type != _render_scene_type_shadow_casting) || out_subcluster_carmack_reverse_bitvector);

	switch (scene_type)
	{
	case _render_scene_type_visible:
		cluster_count = render_visibility.cluster_count;
		cluster_indices = render_visibility.cluster_indices;
		cluster_first_subcluster_indices = render_visibility.cluster_first_subcluster_indices;
		subcluster_bitvector_count = render_visibility.subcluster_count;
		subcluster_rendered_bitvector = render_visibility.subcluster_bitvector;
		subcluster_carmack_reverse_bitvector = NULL;
		break;

	case _render_scene_type_lit:
	case _render_scene_type_shadow_casting:
		cluster_count = render_visible_light.cluster_count;
		cluster_indices = render_visible_light.cluster_indices;
		cluster_first_subcluster_indices = render_visible_light.cluster_first_subcluster_indices;
		subcluster_bitvector_count = render_visible_light.subcluster_count;
		if (scene_type == _render_scene_type_lit)
		{
			subcluster_rendered_bitvector = render_visible_light.subcluster_lit_bitvector;
			subcluster_carmack_reverse_bitvector = NULL;
		}
		else
		{
			subcluster_rendered_bitvector = render_visible_light.subcluster_shadow_casting_bitvector;
			subcluster_carmack_reverse_bitvector = render_visible_light.subcluster_carmack_reverse_bitvector;
		}
		break;

	default:
		match_unreachable(THIS_FILE, 783);
	}

	*out_cluster_count = structure->clusters.count;
	*out_subcluster_rendered_bitvector = subcluster_rendered_bitvector;
	if (out_subcluster_carmack_reverse_bitvector)
	{
		*out_subcluster_carmack_reverse_bitvector = subcluster_carmack_reverse_bitvector;
	}

	csmemset(out_cluster_first_subcluster_indices, NONE, structure->clusters.count * sizeof(long));

	match_assert(THIS_FILE, 795, cluster_count <= structure->clusters.count);

	for (index = 0; index < cluster_count; index++)
	{
		long cluster_index = cluster_indices[index];
		long first_subcluster_index = cluster_first_subcluster_indices[index];
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

		if (geometry_cache_block_load(&cluster->block_info))
		{
			out_cluster_first_subcluster_indices[cluster_index] = first_subcluster_index;

#ifdef _XBOX
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

			if (first_subcluster_index != NONE)
			{
				match_assert(THIS_FILE, 815, (first_subcluster_index >= 0) && (first_subcluster_index + cluster->subclusters.count <= subcluster_bitvector_count));
			}
#endif // _XBOX
		}
	}

	return cluster_count;
}

void structure_material_enumerate_strip_sections(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part, long const *section_bitvector, structure_material_strip_section_proc proc, void *user_data)
{
	long section_index = part->first_strip_segment_index;
	long end_index = part->first_strip_segment_index + part->strip_segment_count;
	long section_end = NONE;
	structure_cluster_isq_info const *stencil_shadow_data = &cluster_data->isq_info;

	for (;;)
	{
		while (section_index < end_index && !BIT_VECTOR_TEST_FLAG(section_bitvector, section_index))
		{
			section_index++;
		}
		if (section_index >= end_index)
		{
			break;
		}

		section_end = section_index;
		while (section_end < end_index && BIT_VECTOR_TEST_FLAG(section_bitvector, section_end))
		{
			section_end++;
		}

		word const *start_reference = TAG_BLOCK_GET_ELEMENT(&cluster_data->strip_section_end_indices, section_index, word);
		word const *end_reference = TAG_BLOCK_GET_ELEMENT(&cluster_data->strip_section_end_indices, section_end, word);
		long shadow_plane_index = stencil_shadow_data ? *TAG_BLOCK_GET_ELEMENT(&stencil_shadow_data->strip_section_shadow_indices, section_index, word) : 0;
		bool is_first_section = section_index == part->first_strip_segment_index;
		long first_offset = is_first_section ? *start_reference : *start_reference - 2;
		long last_offset = *end_reference;
		long strip_index_count = last_offset - first_offset;

		if (strip_index_count)
		{
			proc(cluster, cluster_data, part, first_offset, strip_index_count, shadow_plane_index, user_data);
		}

		section_index = section_end + 1;
	}
}
