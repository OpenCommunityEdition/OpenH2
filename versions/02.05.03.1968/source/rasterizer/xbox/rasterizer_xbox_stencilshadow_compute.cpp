/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_models.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_stencilshadow_compute.h"
#include "rasterizer/xbox/rasterizer_xbox_stencilshadow_draw.h"
#include "rasterizer/xbox/rasterizer_xbox_stencilshadow_helpers.h"
#include "render/old_render_debug.h"
#include "render/render_structure.h"
#include "render/render_visibility.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>
#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_stencilshadow_compute.cpp"

enum
{
	k_maximum_cluster_strip_sections = 16384,
	k_maximum_cluster_strip_indices = 0xFFFF
};

/* stencilshadow_control.shadow_debug_cluster */
enum
{
	_shadow_debug_front_stitches = 1,
	_shadow_debug_back_stitches,
	_shadow_debug_front_subclusters,
	_shadow_debug_back_subclusters
};

/* ---------- macros */

#define TRIANGLE_IS_DEGENERATE(v0, v1, v2) (!(((v0) ^ (v1)) && ((v1) ^ (v2)) && ((v2) ^ (v0))))

#define TRIANGLE_FROM_STRIP(triangle, strip, index, flipped) \
	(triangle)[0] = (strip)[(index) + ((flipped) ? 1 : 0)]; \
	(triangle)[1] = (strip)[(index) + ((flipped) ? 0 : 1)]; \
	(triangle)[2] = (strip)[(index) + 2]

/* Collects the signs of the distances, and inverts them when a long is full. */
#define WRITE_FACING_BIT(plane_distance) \
	{ \
		real distance = (plane_distance); \
		unsigned long sign = *(unsigned long *)&distance >> (LONG_BITS - 1); \
\
		*output_bits |= sign << bit_position; \
		bit_position++; \
		if (bit_position == LONG_BITS) \
		{ \
			*output_bits = ~*output_bits; \
			output_bits++; \
			bit_position = 0; \
			*output_bits = 0; \
		} \
	}

/* ---------- types */

/* What shadow_strip_builder adds to. */
struct s_cluster_strip_state
{
	long index_count;
	long maximum_index_count;
	word *indices;
	unsigned long const *facing_bitvector;
};

/* ---------- prototypes */

static void rasterizer_stencilshadow_isq_cluster_shadow_draw_caps(rasterizer_light const *light, long cluster_index, long const *cluster_first_subcluster_offsets, unsigned long const *subcluster_visible_bitvector, unsigned long const *subcluster_carmack_bitvector, long first_subcluster_offset);
static void debug_cluster_shadow_caps(structure_cluster const *cluster, structure_cluster_data const *cluster_data, word const *strip_indices, word strip_index_count);
static void rasterizer_stencilshadow_isq_cluster_shadow_draw_submit_subcluster_internal_edges(rasterizer_light const *light, long cluster_index, long const *cluster_first_subcluster_offsets, unsigned long const *subcluster_visible_bitvector, unsigned long const *subcluster_carmack_bitvector, long first_subcluster_offset, long *front_stitch_index_count, long *back_stitch_index_count);
static long append_stitch_quad_to_list(unsigned long const *facing_bitvector, geometry_explicit_edge const *edge, word *stitch_indices, long *stitch_index_count);
static long append_stitch_quad_to_list_explicit(word vertex_index0, word vertex_index1, bool facing0, bool facing1, word *stitch_indices, long *stitch_index_count);
static void DEBUG_draw_extruded_quad_with_facing(structure_cluster const *cluster, structure_cluster_data const *cluster_data, word const *stitch_indices);
static void rasterizer_stencilshadow_isq_cluster_shadow_draw_submit_subcluster_boundary_edges(rasterizer_light const *light, long cluster_index, long const *cluster_first_subcluster_offsets, unsigned long const *subcluster_visible_bitvector, unsigned long const *subcluster_carmack_bitvector, long first_subcluster_offset, long *front_stitch_index_count, long *back_stitch_index_count);
static void rasterizer_stencilshadow_isq_cluster_shadow_draw_submit_shared_edges(rasterizer_light const *light, long cluster_index, long const *cluster_first_subcluster_offsets, unsigned long const *subcluster_visible_bitvector, unsigned long const *subcluster_carmack_bitvector, long *shared_edge_count, long maximum_shared_edge_count, long *cluster_shared_edge_offsets, unsigned long *shared_edge_visible_bitvector, unsigned long *shared_edge_facing_bitvector, unsigned long *shared_edge_carmack_bitvector, long first_subcluster_offset, long *front_stitch_index_count, long *back_stitch_index_count);
static void DEBUG_draw_extruded_edge(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index0, long vertex_index1, real_argb_color const *color);
static void rasterizer_stencilshadow_build_bitvector_from_rigid_groups(geometry_isq_info const *info, real_plane3d const *soft_planes);
static long append_triangle_to_strip(word *indices, long index_count, bool flipped, word const *triangle);
static void section_skin_from_rigid_point_groups(render_model_definition const *render_model, render_model_section_data const *section_data, s_model_skinning const *skinning);
static long cluster_generate_shadow_strip(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long const *section_bitvector, unsigned long const *facing_bitvector, word *indices, long maximum_index_count);
static void shadow_strip_builder(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part, long first_strip_index, long strip_index_count, long first_shadow_index, void *user_data);

/* ---------- globals */

float const *sse_unit_vector;
float const *sse_short_to_int;
static bool shared_edge_overflow_warning = true;
static bool bad_shadow_volume_warning = true;

/* ---------- public code */

void rasterizer_stencilshadow_isq_cluster_shadow_draw(rasterizer_light const *light, long cluster_index, long const *cluster_first_subcluster_offsets, unsigned long const *subcluster_visible_bitvector, unsigned long const *subcluster_carmack_bitvector, long *shared_edge_count, long maximum_shared_edge_count, long *cluster_shared_edge_offsets, unsigned long *shared_edge_visible_bitvector, unsigned long *shared_edge_facing_bitvector, unsigned long *shared_edge_carmack_bitvector)
{
	structure_bsp *structure = global_structure_bsp_get();
	structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
	structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
	structure_cluster_isq_info const *info = &cluster_data->isq_info;
	long front_stitch_index_count = 0;
	long backward_stitch_index_count = 0;
	long first_subcluster_offset;
	long subcluster_index;
	byte alpha = (byte)(global_rasterizer_state.light.shadow_fade * UNSIGNED_CHAR_MAX);

	match_assert(THIS_FILE, 1253, global_rasterizer_state.light.valid);
	match_assert(THIS_FILE, 1254, cluster_first_subcluster_offsets);
	match_assert(THIS_FILE, 1255, subcluster_visible_bitvector);
	match_assert(THIS_FILE, 1256, subcluster_carmack_bitvector);
	match_assert(THIS_FILE, 1257, light);
	match_assert(THIS_FILE, 1259, shared_edge_count);
	match_assert(THIS_FILE, 1260, (*shared_edge_count >= 0) && (*shared_edge_count <= maximum_shared_edge_count));
	match_assert(THIS_FILE, 1261, cluster_shared_edge_offsets);
	match_assert(THIS_FILE, 1262, shared_edge_visible_bitvector);
	match_assert(THIS_FILE, 1263, shared_edge_facing_bitvector);
	match_assert(THIS_FILE, 1264, shared_edge_carmack_bitvector);

	if (cluster->section_info.shadow_casting_part_count > 0 && alpha > 0)
	{
		rasterizer_stencilshadow_build_bitvector_from_rigid_groups(&info->geometry, NULL);

		first_subcluster_offset = cluster_first_subcluster_offsets[cluster_index];
		match_assert(THIS_FILE, 1273, first_subcluster_offset != NONE);

		if (stencilshadow_control.subcluster_all_visible)
		{
			for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
			{
				BIT_VECTOR_SET_FLAG((unsigned long *)subcluster_visible_bitvector, first_subcluster_offset + subcluster_index, true);
				BIT_VECTOR_SET_FLAG((unsigned long *)subcluster_carmack_bitvector, first_subcluster_offset + subcluster_index, true);
			}
		}

		if (alpha < UNSIGNED_CHAR_MAX)
		{
			rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, TRUE);
			rasterizer_submit_stipple(alpha / 255.0f);
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);
		}

		rasterizer_stencilshadow_isq_cluster_shadow_draw_caps(light, cluster_index, cluster_first_subcluster_offsets, subcluster_visible_bitvector, subcluster_carmack_bitvector, first_subcluster_offset);
		rasterizer_stencilshadow_isq_cluster_shadow_draw_submit_subcluster_internal_edges(light, cluster_index, cluster_first_subcluster_offsets, subcluster_visible_bitvector, subcluster_carmack_bitvector, first_subcluster_offset, &front_stitch_index_count, &backward_stitch_index_count);
		rasterizer_stencilshadow_isq_cluster_shadow_draw_submit_subcluster_boundary_edges(light, cluster_index, cluster_first_subcluster_offsets, subcluster_visible_bitvector, subcluster_carmack_bitvector, first_subcluster_offset, &front_stitch_index_count, &backward_stitch_index_count);
		rasterizer_stencilshadow_isq_cluster_shadow_draw_submit_shared_edges(light, cluster_index, cluster_first_subcluster_offsets, subcluster_visible_bitvector, subcluster_carmack_bitvector,
			shared_edge_count, maximum_shared_edge_count, cluster_shared_edge_offsets, shared_edge_visible_bitvector, shared_edge_facing_bitvector, shared_edge_carmack_bitvector,
			first_subcluster_offset, &front_stitch_index_count, &backward_stitch_index_count);
		rasterizer_cluster_draw_stitches(cluster, cluster_data, isq_globals.front_stitch_indices, (word)front_stitch_index_count, isq_globals.back_stitch_indices, (word)backward_stitch_index_count);
	}
}

/* ---------- private code */

static void rasterizer_stencilshadow_isq_cluster_shadow_draw_caps(rasterizer_light const *light, long cluster_index, long const *cluster_first_subcluster_offsets, unsigned long const *subcluster_visible_bitvector, unsigned long const *subcluster_carmack_bitvector, long first_subcluster_offset)
{
	structure_bsp *structure = global_structure_bsp_get();
	structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
	structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
	long strip_section_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_cluster_strip_sections)];
	long subcluster_index;
	long back_strip_indices_count = 0;

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_shadow);

	csmemset(strip_section_bitvector, 0, BIT_VECTOR_SIZE_IN_LONGS(cluster_data->strip_section_end_indices.count) * sizeof(long));

	for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
	{
		structure_subcluster const *subcluster = TAG_BLOCK_GET_ELEMENT(&cluster->subclusters, subcluster_index, structure_subcluster);

		if (BIT_VECTOR_TEST_FLAG(subcluster_visible_bitvector, first_subcluster_offset + subcluster_index) &&
			BIT_VECTOR_TEST_FLAG(subcluster_carmack_bitvector, first_subcluster_offset + subcluster_index))
		{
			long reference_index;

			for (reference_index = 0; reference_index < subcluster->strip_section_reference_count; reference_index++)
			{
				structure_strip_section_reference const *reference = TAG_BLOCK_GET_ELEMENT(&cluster_data->strip_section_references, subcluster->first_strip_section_reference_index + reference_index, structure_strip_section_reference);

				BIT_VECTOR_SET_FLAG(strip_section_bitvector, reference->strip_section_index, true);
			}
		}
	}

	back_strip_indices_count = cluster_generate_shadow_strip(cluster, cluster_data, strip_section_bitvector, isq_globals.facing_bitvector, isq_globals.back_strip_indices, k_maximum_cluster_strip_indices);
	if (stencilshadow_control.subcluster_debug)
	{
		debug_cluster_shadow_caps(cluster, cluster_data, isq_globals.back_strip_indices, (word)back_strip_indices_count);
	}
	rasterizer_cluster_draw_shadow_caps(cluster, cluster_data, isq_globals.back_strip_indices, (word)back_strip_indices_count);

	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_shadow);
}

static void debug_cluster_shadow_caps(structure_cluster const *cluster, structure_cluster_data const *cluster_data, word const *strip_indices, word strip_index_count)
{
	long triangle_count = strip_index_count - 2;
	long triangle_index;

	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		word indices[3];
		bool flipped = triangle_index & 1;
		bool degenerate;

		TRIANGLE_FROM_STRIP(indices, strip_indices, triangle_index, flipped);
		degenerate = TRIANGLE_IS_DEGENERATE(indices[0], indices[1], indices[2]);
	}
}

static void rasterizer_stencilshadow_isq_cluster_shadow_draw_submit_subcluster_internal_edges(rasterizer_light const *light, long cluster_index, long const *cluster_first_subcluster_offsets, unsigned long const *subcluster_visible_bitvector, unsigned long const *subcluster_carmack_bitvector, long first_subcluster_offset, long *front_stitch_index_count, long *back_stitch_index_count)
{
	structure_bsp *structure = global_structure_bsp_get();
	structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
	structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
	structure_cluster_isq_info const *info = &cluster_data->isq_info;
	long subcluster_index;

	for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
	{
		structure_subcluster const *subcluster = TAG_BLOCK_GET_ELEMENT(&cluster->subclusters, subcluster_index, structure_subcluster);

		if (BIT_VECTOR_TEST_FLAG(subcluster_visible_bitvector, first_subcluster_offset + subcluster_index))
		{
			long edge_index;

			if (BIT_VECTOR_TEST_FLAG(subcluster_carmack_bitvector, first_subcluster_offset + subcluster_index))
			{
				if (stencilshadow_control.shadow_debug_cluster == _shadow_debug_back_subclusters)
				{
					render_debug_draw_subcluster(cluster, cluster_data, subcluster_index, global_real_argb_magenta, false);
				}

				for (edge_index = 0; edge_index < subcluster->shadow_edge_count; edge_index++)
				{
					geometry_explicit_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->geometry.explicit_edges, edge_index + subcluster->first_shadow_edge_index, geometry_explicit_edge);
					long silhouette = append_stitch_quad_to_list(isq_globals.facing_bitvector, edge, isq_globals.back_stitch_indices, back_stitch_index_count);

					if (silhouette && stencilshadow_control.shadow_debug_cluster == _shadow_debug_back_stitches)
					{
						DEBUG_draw_extruded_quad_with_facing(cluster, cluster_data, &isq_globals.back_stitch_indices[*back_stitch_index_count - 4]);
					}
				}
			}
			else
			{
				if (stencilshadow_control.shadow_debug_cluster == _shadow_debug_front_subclusters)
				{
					render_debug_draw_subcluster(cluster, cluster_data, subcluster_index, global_real_argb_cyan, false);
				}

				for (edge_index = 0; edge_index < subcluster->shadow_edge_count; edge_index++)
				{
					geometry_explicit_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->geometry.explicit_edges, edge_index + subcluster->first_shadow_edge_index, geometry_explicit_edge);
					long silhouette = append_stitch_quad_to_list(isq_globals.facing_bitvector, edge, isq_globals.front_stitch_indices, front_stitch_index_count);

					if (silhouette && stencilshadow_control.shadow_debug_cluster == _shadow_debug_front_stitches)
					{
						DEBUG_draw_extruded_quad_with_facing(cluster, cluster_data, &isq_globals.front_stitch_indices[*front_stitch_index_count - 4]);
					}
				}
			}
		}
	}
}

static long append_stitch_quad_to_list(unsigned long const *facing_bitvector, geometry_explicit_edge const *edge, word *stitch_indices, long *stitch_index_count)
{
	bool front_facing0 = BIT_VECTOR_TEST_FLAG(facing_bitvector, edge->triangle_indices[0]);
	bool front_facing1 = BIT_VECTOR_TEST_FLAG(facing_bitvector, edge->triangle_indices[1]);

	return append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], front_facing0, front_facing1, stitch_indices, stitch_index_count);
}

/* Writes a quad without branches, and keeps it if one of the triangles faces the light and the other does not. */
static long append_stitch_quad_to_list_explicit(word vertex_index0, word vertex_index1, bool facing0, bool facing1, word *stitch_indices, long *stitch_index_count)
{
	long facing_mask0 = -(long)facing0;
	long facing_mask1 = -(long)facing1;
	long silhouette = facing0 ^ facing1;

	vertex_index0 = vertex_index0 << 1;
	vertex_index1 = vertex_index1 << 1;
	stitch_indices[*stitch_index_count + 0] = (word)((facing_mask0 & vertex_index1) | (facing_mask1 & (vertex_index0 + 1)));
	stitch_indices[*stitch_index_count + 1] = vertex_index0;
	stitch_indices[*stitch_index_count + 2] = (word)((facing_mask0 & (vertex_index0 + 1)) | (facing_mask1 & vertex_index1));
	stitch_indices[*stitch_index_count + 3] = vertex_index1 + 1;
	*stitch_index_count = *stitch_index_count + silhouette * 4;
	match_assert(THIS_FILE, 120, *stitch_index_count<MAXIMUM_ISQ_STITCH_QUADS-4);

	return silhouette;
}

static void DEBUG_draw_extruded_quad_with_facing(structure_cluster const *cluster, structure_cluster_data const *cluster_data, word const *stitch_indices)
{
	word indices[4];
	real_point3d const *vertices = (real_point3d const *)cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position].base_address;

	if (stitch_indices[0] & 1)
	{
		indices[0] = stitch_indices[1] / 2;
		indices[1] = stitch_indices[2] / 2;
		indices[2] = (stitch_indices[3] & 1) / 2;
		indices[3] = (stitch_indices[0] & 1) / 2;
	}
	else
	{
		indices[0] = stitch_indices[0] / 2;
		indices[1] = stitch_indices[1] / 2;
		indices[2] = (stitch_indices[2] & 1) / 2;
		indices[3] = (stitch_indices[3] & 1) / 2;
	}

	if (render_visible_light.valid)
	{
		real_point3d origin = render_visible_light.projections[0].basis_to_world.position;
		real distance = 50.0f;
		real_vector3d edge0;
		real_vector3d edge1;
		real_point3d far_vertex0;
		real_point3d far_vertex1;
		bool faces_camera;

		vector_from_points3d(&origin, &vertices[indices[0]], &edge0);
		normalize3d(&edge0);
		vector_from_points3d(&origin, &vertices[indices[1]], &edge1);
		normalize3d(&edge1);
		point_from_line3d(&vertices[indices[0]], &edge0, distance, &far_vertex0);
		point_from_line3d(&vertices[indices[1]], &edge1, distance, &far_vertex1);

		{
			real_point3d points[4];
			real_plane3d plane;

			points[0] = vertices[indices[0]];
			points[1] = vertices[indices[1]];
			points[2] = far_vertex1;
			points[3] = far_vertex0;
			plane3d_from_points(&plane, &points[0], &points[1], &points[2]);
			faces_camera = plane3d_distance_to_point(&plane, &render_visibility.projection.basis_to_world.position) > 0.0f;
			OLD_render_debug_polygon(points, NUMBEROF(points), faces_camera ? global_real_argb_orange : global_real_argb_green);
		}
	}
}

static void rasterizer_stencilshadow_isq_cluster_shadow_draw_submit_subcluster_boundary_edges(rasterizer_light const *light, long cluster_index, long const *cluster_first_subcluster_offsets, unsigned long const *subcluster_visible_bitvector, unsigned long const *subcluster_carmack_bitvector, long first_subcluster_offset, long *front_stitch_index_count, long *back_stitch_index_count)
{
	structure_bsp *structure = global_structure_bsp_get();
	structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
	structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
	structure_cluster_isq_info const *info = &cluster_data->isq_info;
	long subcluster_boundary_index;

	for (subcluster_boundary_index = 0; subcluster_boundary_index < info->subcluster_boundaries.count; subcluster_boundary_index++)
	{
		structure_subcluster_boundary const *boundary = TAG_BLOCK_GET_ELEMENT(&info->subcluster_boundaries, subcluster_boundary_index, structure_subcluster_boundary);
		bool lower_visible;
		bool upper_visible;
		bool lower_carmack;
		bool upper_carmack;
		long edge_index;

		match_assert(THIS_FILE, 572, (boundary->lower_subcluster_index >= 0) && (boundary->lower_subcluster_index < cluster->subclusters.count));
		lower_visible = BIT_VECTOR_TEST_FLAG(subcluster_visible_bitvector, first_subcluster_offset + boundary->lower_subcluster_index);
		lower_carmack = BIT_VECTOR_TEST_FLAG(subcluster_carmack_bitvector, first_subcluster_offset + boundary->lower_subcluster_index);
		match_assert(THIS_FILE, 576, (boundary->upper_subcluster_index >= 0) && (boundary->upper_subcluster_index < cluster->subclusters.count));
		upper_visible = BIT_VECTOR_TEST_FLAG(subcluster_visible_bitvector, first_subcluster_offset + boundary->upper_subcluster_index);
		upper_carmack = BIT_VECTOR_TEST_FLAG(subcluster_carmack_bitvector, first_subcluster_offset + boundary->upper_subcluster_index);

		if (!lower_visible && !upper_visible)
		{
			/* no shadow on either side */
		}
		else if (!lower_visible)
		{
			match_assert(THIS_FILE, 587, upper_visible);

			if (upper_carmack)
			{
				for (edge_index = 0; edge_index < boundary->edge_count; edge_index++)
				{
					geometry_explicit_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->geometry.explicit_edges, edge_index + boundary->first_edge_index, geometry_explicit_edge);
					bool upper_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->triangle_indices[1]);
					long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], false, upper_facing, isq_globals.back_stitch_indices, back_stitch_index_count);

					if (silhouette && stencilshadow_control.shadow_debug_cluster == _shadow_debug_back_stitches)
					{
						DEBUG_draw_extruded_quad_with_facing(cluster, cluster_data, &isq_globals.back_stitch_indices[*back_stitch_index_count - 4]);
					}
				}
			}
			else
			{
				for (edge_index = 0; edge_index < boundary->edge_count; edge_index++)
				{
					geometry_explicit_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->geometry.explicit_edges, edge_index + boundary->first_edge_index, geometry_explicit_edge);
					bool upper_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->triangle_indices[1]);
					long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], false, upper_facing, isq_globals.front_stitch_indices, front_stitch_index_count);

					if (silhouette && stencilshadow_control.shadow_debug_cluster == _shadow_debug_front_stitches)
					{
						DEBUG_draw_extruded_quad_with_facing(cluster, cluster_data, &isq_globals.front_stitch_indices[*front_stitch_index_count - 4]);
					}
				}
			}
		}
		else if (!upper_visible)
		{
			match_assert(THIS_FILE, 641, lower_visible);

			if (lower_carmack)
			{
				for (edge_index = 0; edge_index < boundary->edge_count; edge_index++)
				{
					geometry_explicit_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->geometry.explicit_edges, edge_index + boundary->first_edge_index, geometry_explicit_edge);
					bool lower_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->triangle_indices[0]);
					long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], lower_facing, false, isq_globals.back_stitch_indices, back_stitch_index_count);

					if (silhouette && stencilshadow_control.shadow_debug_cluster == _shadow_debug_back_stitches)
					{
						DEBUG_draw_extruded_quad_with_facing(cluster, cluster_data, &isq_globals.back_stitch_indices[*back_stitch_index_count - 4]);
					}
				}
			}
			else
			{
				for (edge_index = 0; edge_index < boundary->edge_count; edge_index++)
				{
					geometry_explicit_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->geometry.explicit_edges, edge_index + boundary->first_edge_index, geometry_explicit_edge);
					bool lower_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->triangle_indices[0]);
					long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], lower_facing, false, isq_globals.front_stitch_indices, front_stitch_index_count);

					if (silhouette && stencilshadow_control.shadow_debug_cluster == _shadow_debug_front_stitches)
					{
						DEBUG_draw_extruded_quad_with_facing(cluster, cluster_data, &isq_globals.front_stitch_indices[*front_stitch_index_count - 4]);
					}
				}
			}
		}
		else
		{
			match_assert(THIS_FILE, 695, lower_visible && upper_visible);

			if (!lower_carmack && !upper_carmack)
			{
				for (edge_index = 0; edge_index < boundary->edge_count; edge_index++)
				{
					geometry_explicit_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->geometry.explicit_edges, edge_index + boundary->first_edge_index, geometry_explicit_edge);
					long silhouette = append_stitch_quad_to_list(isq_globals.facing_bitvector, edge, isq_globals.front_stitch_indices, front_stitch_index_count);

					if (silhouette && stencilshadow_control.shadow_debug_cluster == _shadow_debug_front_stitches)
					{
						DEBUG_draw_extruded_quad_with_facing(cluster, cluster_data, &isq_globals.front_stitch_indices[*front_stitch_index_count - 4]);
					}
				}
			}
			else if (lower_carmack && upper_carmack)
			{
				for (edge_index = 0; edge_index < boundary->edge_count; edge_index++)
				{
					geometry_explicit_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->geometry.explicit_edges, edge_index + boundary->first_edge_index, geometry_explicit_edge);
					long silhouette = append_stitch_quad_to_list(isq_globals.facing_bitvector, edge, isq_globals.back_stitch_indices, back_stitch_index_count);

					if (silhouette && stencilshadow_control.shadow_debug_cluster == _shadow_debug_back_stitches)
					{
						DEBUG_draw_extruded_quad_with_facing(cluster, cluster_data, &isq_globals.back_stitch_indices[*back_stitch_index_count - 4]);
					}
				}
			}
			else if (lower_carmack)
			{
				for (edge_index = 0; edge_index < boundary->edge_count; edge_index++)
				{
					geometry_explicit_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->geometry.explicit_edges, edge_index + boundary->first_edge_index, geometry_explicit_edge);
					bool lower_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->triangle_indices[0]);
					bool upper_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->triangle_indices[1]);
					long silhouette;

					silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], lower_facing, false, isq_globals.back_stitch_indices, back_stitch_index_count);
					if (silhouette && stencilshadow_control.shadow_debug_cluster == _shadow_debug_back_stitches)
					{
						DEBUG_draw_extruded_quad_with_facing(cluster, cluster_data, &isq_globals.back_stitch_indices[*back_stitch_index_count - 4]);
					}

					silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], false, upper_facing, isq_globals.front_stitch_indices, front_stitch_index_count);
					if (silhouette && stencilshadow_control.shadow_debug_cluster == _shadow_debug_front_stitches)
					{
						DEBUG_draw_extruded_quad_with_facing(cluster, cluster_data, &isq_globals.front_stitch_indices[*front_stitch_index_count - 4]);
					}
				}
			}
			else
			{
				for (edge_index = 0; edge_index < boundary->edge_count; edge_index++)
				{
					geometry_explicit_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->geometry.explicit_edges, edge_index + boundary->first_edge_index, geometry_explicit_edge);
					bool lower_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->triangle_indices[0]);
					bool upper_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->triangle_indices[1]);
					long silhouette;

					silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], false, upper_facing, isq_globals.back_stitch_indices, back_stitch_index_count);
					if (silhouette && stencilshadow_control.shadow_debug_cluster == _shadow_debug_back_stitches)
					{
						DEBUG_draw_extruded_quad_with_facing(cluster, cluster_data, &isq_globals.back_stitch_indices[*back_stitch_index_count - 4]);
					}

					silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], lower_facing, false, isq_globals.front_stitch_indices, front_stitch_index_count);
					if (silhouette && stencilshadow_control.shadow_debug_cluster == _shadow_debug_front_stitches)
					{
						DEBUG_draw_extruded_quad_with_facing(cluster, cluster_data, &isq_globals.front_stitch_indices[*front_stitch_index_count - 4]);
					}
				}
			}
		}
	}
}

static void rasterizer_stencilshadow_isq_cluster_shadow_draw_submit_shared_edges(rasterizer_light const *light, long cluster_index, long const *cluster_first_subcluster_offsets, unsigned long const *subcluster_visible_bitvector, unsigned long const *subcluster_carmack_bitvector, long *shared_edge_count, long maximum_shared_edge_count, long *cluster_shared_edge_offsets, unsigned long *shared_edge_visible_bitvector, unsigned long *shared_edge_facing_bitvector, unsigned long *shared_edge_carmack_bitvector, long first_subcluster_offset, long *front_stitch_index_count, long *back_stitch_index_count)
{
	structure_bsp *structure = global_structure_bsp_get();
	structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
	structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
	structure_cluster_isq_info const *info = &cluster_data->isq_info;
	long forward_edge_group_index;
	long backward_group_index;

	if (info->forward_edge_groups.count > 0)
	{
		long shared_edge_base_index = *shared_edge_count;

		if (shared_edge_base_index + info->forward_edges.count < maximum_shared_edge_count)
		{
			match_assert(THIS_FILE, 864, cluster_shared_edge_offsets[cluster_index] == NONE);
			cluster_shared_edge_offsets[cluster_index] = shared_edge_base_index;
			*shared_edge_count += info->forward_edges.count;

			for (forward_edge_group_index = 0; forward_edge_group_index < info->forward_edge_groups.count; forward_edge_group_index++)
			{
				structure_shared_edge_group const *group = TAG_BLOCK_GET_ELEMENT(&info->forward_edge_groups, forward_edge_group_index, structure_shared_edge_group);
				bool lower_visible;
				bool lower_carmack;

				match_assert(THIS_FILE, 875, (group->subcluster_index >= 0) && (group->subcluster_index < cluster->subclusters.count));
				lower_visible = BIT_VECTOR_TEST_FLAG(subcluster_visible_bitvector, first_subcluster_offset + group->subcluster_index);
				lower_carmack = BIT_VECTOR_TEST_FLAG(subcluster_carmack_bitvector, first_subcluster_offset + group->subcluster_index);
				match_assert(THIS_FILE, 879, group->adjacent_cluster_index<structure->clusters.count);

				if (group->adjacent_cluster_index != NONE && cluster_first_subcluster_offsets[group->adjacent_cluster_index] != NONE)
				{
					long group_shared_edge_base_index = shared_edge_base_index + group->first_shared_edge_index;
					long edge_index;

					match_assert(THIS_FILE, 888, (group->first_shared_edge_index >= 0) && (group->first_shared_edge_index + group->shared_edge_count <= info->forward_edges.count));
					match_assert(THIS_FILE, 889, (group_shared_edge_base_index >= 0) && (group_shared_edge_base_index + group->shared_edge_count <= *shared_edge_count));

					for (edge_index = 0; edge_index < group->shared_edge_count; edge_index++)
					{
						structure_shared_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->forward_edges, edge_index + group->first_shared_edge_index, structure_shared_edge);
						long shared_edge_index = group_shared_edge_base_index + edge_index;
						bool lower_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->plane_index);

						BIT_VECTOR_SET_FLAG(shared_edge_visible_bitvector, shared_edge_index, lower_visible);
						BIT_VECTOR_SET_FLAG(shared_edge_facing_bitvector, shared_edge_index, lower_facing);
						BIT_VECTOR_SET_FLAG(shared_edge_carmack_bitvector, shared_edge_index, lower_carmack);
					}
				}
				else if (lower_visible)
				{
					long edge_index;

					if (lower_carmack)
					{
						for (edge_index = 0; edge_index < group->shared_edge_count; edge_index++)
						{
							structure_shared_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->forward_edges, edge_index + group->first_shared_edge_index, structure_shared_edge);
							bool lower_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->plane_index);
							long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], lower_facing, false, isq_globals.back_stitch_indices, back_stitch_index_count);

							if (silhouette)
							{
								DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_pink);
							}
						}
					}
					else
					{
						for (edge_index = 0; edge_index < group->shared_edge_count; edge_index++)
						{
							structure_shared_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->forward_edges, edge_index + group->first_shared_edge_index, structure_shared_edge);
							bool lower_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->plane_index);
							long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], lower_facing, false, isq_globals.front_stitch_indices, front_stitch_index_count);

							if (silhouette)
							{
								DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_pink);
							}
						}
					}
				}
			}
		}
		else if (shared_edge_overflow_warning)
		{
			error(_error_silent, "### overflowed shared edge bitvector in rasterizer_stencilshadow_isq_cluster_shadow_draw!");
			shared_edge_overflow_warning = false;
		}
	}

	for (backward_group_index = 0; backward_group_index < info->backward_edge_groups.count; backward_group_index++)
	{
		structure_shared_edge_group const *group = TAG_BLOCK_GET_ELEMENT(&info->backward_edge_groups, backward_group_index, structure_shared_edge_group);
		bool upper_visible;
		bool upper_carmack;
		long lower_first_subcluster_offset;

		match_assert(THIS_FILE, 972, (group->subcluster_index >= 0) && (group->subcluster_index < cluster->subclusters.count));
		upper_visible = BIT_VECTOR_TEST_FLAG(subcluster_visible_bitvector, first_subcluster_offset + group->subcluster_index);
		upper_carmack = BIT_VECTOR_TEST_FLAG(subcluster_carmack_bitvector, first_subcluster_offset + group->subcluster_index);
		match_assert(THIS_FILE, 976, (group->adjacent_cluster_index >= 0) && (group->adjacent_cluster_index < structure->clusters.count));

		lower_first_subcluster_offset = cluster_first_subcluster_offsets[group->adjacent_cluster_index];
		if (lower_first_subcluster_offset != NONE)
		{
			long lower_shared_edge_offset;
			long edge_index;

			match_assert(THIS_FILE, 985, group->adjacent_cluster_index < cluster_index);
			lower_shared_edge_offset = cluster_shared_edge_offsets[group->adjacent_cluster_index];

			for (edge_index = 0; edge_index < group->shared_edge_count; edge_index++)
			{
				structure_shared_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->backward_edges, edge_index + group->first_shared_edge_index, structure_shared_edge);
				bool upper_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->plane_index);
				bool lower_visible = false;
				bool lower_facing = false;
				bool lower_carmack = false;

				if (lower_shared_edge_offset != NONE)
				{
					long adjacent_shared_edge_index = lower_shared_edge_offset + edge->forward_edge_index;

					match_assert(THIS_FILE, 1002, (adjacent_shared_edge_index >= 0) && (adjacent_shared_edge_index < *shared_edge_count));
					lower_visible = BIT_VECTOR_TEST_FLAG(shared_edge_visible_bitvector, adjacent_shared_edge_index);
					lower_facing = BIT_VECTOR_TEST_FLAG(shared_edge_facing_bitvector, adjacent_shared_edge_index);
					lower_carmack = BIT_VECTOR_TEST_FLAG(shared_edge_carmack_bitvector, adjacent_shared_edge_index);
				}

				if (upper_visible)
				{
					if (!lower_visible)
					{
						if (upper_carmack)
						{
							long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], false, upper_facing, isq_globals.back_stitch_indices, back_stitch_index_count);

							if (silhouette)
							{
								DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_lightblue);
							}
						}
						else
						{
							long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], false, upper_facing, isq_globals.front_stitch_indices, front_stitch_index_count);

							if (silhouette)
							{
								DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_lightblue);
							}
						}
					}
					else if (!lower_carmack && !upper_carmack)
					{
						long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], lower_facing, upper_facing, isq_globals.front_stitch_indices, front_stitch_index_count);

						if (silhouette)
						{
							DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_orange);
						}
					}
					else if (lower_carmack && upper_carmack)
					{
						long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], lower_facing, upper_facing, isq_globals.back_stitch_indices, back_stitch_index_count);

						if (silhouette)
						{
							DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_purple);
						}
					}
					else if (lower_carmack)
					{
						long silhouette;

						silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], lower_facing, false, isq_globals.back_stitch_indices, back_stitch_index_count);
						if (silhouette)
						{
							DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_aqua);
						}

						silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], false, upper_facing, isq_globals.front_stitch_indices, front_stitch_index_count);
						if (silhouette)
						{
							DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_aqua);
						}
					}
					else
					{
						long silhouette;

						silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], false, upper_facing, isq_globals.back_stitch_indices, back_stitch_index_count);
						if (silhouette)
						{
							DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_darkgreen);
						}

						silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], lower_facing, false, isq_globals.front_stitch_indices, front_stitch_index_count);
						if (silhouette)
						{
							DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_darkgreen);
						}
					}
				}
				else if (lower_visible)
				{
					if (lower_carmack)
					{
						long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], lower_facing, false, isq_globals.back_stitch_indices, back_stitch_index_count);

						if (silhouette)
						{
							DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_salmon);
						}
					}
					else
					{
						long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], lower_facing, false, isq_globals.front_stitch_indices, front_stitch_index_count);

						if (silhouette)
						{
							DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_salmon);
						}
					}
				}
			}
		}
		else if (upper_visible)
		{
			long edge_index;

			if (upper_carmack)
			{
				for (edge_index = 0; edge_index < group->shared_edge_count; edge_index++)
				{
					structure_shared_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->backward_edges, edge_index + group->first_shared_edge_index, structure_shared_edge);
					bool upper_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->plane_index);
					long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], false, upper_facing, isq_globals.back_stitch_indices, back_stitch_index_count);

					if (silhouette)
					{
						DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_grey);
					}
				}
			}
			else
			{
				for (edge_index = 0; edge_index < group->shared_edge_count; edge_index++)
				{
					structure_shared_edge const *edge = TAG_BLOCK_GET_ELEMENT(&info->backward_edges, edge_index + group->first_shared_edge_index, structure_shared_edge);
					bool upper_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->plane_index);
					long silhouette = append_stitch_quad_to_list_explicit(edge->vertex_indices[0], edge->vertex_indices[1], false, upper_facing, isq_globals.front_stitch_indices, front_stitch_index_count);

					if (silhouette)
					{
						DEBUG_draw_extruded_edge(cluster, cluster_data, edge->vertex_indices[1], edge->vertex_indices[0], global_real_argb_grey);
					}
				}
			}
		}
	}
}

static void DEBUG_draw_extruded_edge(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long vertex_index0, long vertex_index1, real_argb_color const *color)
{
}

static void rasterizer_stencilshadow_build_bitvector_from_rigid_groups(geometry_isq_info const *info, real_plane3d const *soft_planes)
{
	rasterizer_light const *light = &global_rasterizer_state.light;
	s_model_skinning const *skinning = global_rasterizer_state.model_skinning;
	real_point3d const *light_position = &light->constants.position;
	long total_plane_index = 0;
	long base_soft_plane_index = 0;
	long first_rigid_plane_index = 0;
	unsigned long *output_bits = isq_globals.facing_bitvector;
	byte bit_position = 0;
	long group_index;

	*output_bits = 0;
	for (group_index = 0; group_index < info->rigid_plane_groups.count; group_index++)
	{
		geometry_rigid_plane_group const *group = TAG_BLOCK_GET_ELEMENT(&info->rigid_plane_groups, group_index, geometry_rigid_plane_group);

		if (group->rigid_node_index == UNSIGNED_CHAR_MAX)
		{
			long plane_index;

			match_assert(THIS_FILE, 1424, soft_planes);

			if (global_rasterizer_state.light.type == _light_type_orthogonal)
			{
				for (plane_index = 0; plane_index < group->triangle_count; plane_index++)
				{
					WRITE_FACING_BIT(dot_product3d(&soft_planes[plane_index + base_soft_plane_index].n, (real_vector3d const *)light_position));
				}
			}
			else
			{
				for (plane_index = 0; plane_index < group->triangle_count; plane_index++)
				{
					WRITE_FACING_BIT(plane3d_distance_to_point(&soft_planes[plane_index + base_soft_plane_index], light_position));
				}
			}
			base_soft_plane_index += group->triangle_count;
		}
		else
		{
			bool light_is_parallel = light->type == _light_type_orthogonal ? 1 : 0;
			real_vector4d light_vector;
			long head_count = (total_plane_index & 3) ? MIN(group->triangle_count, 4 - (total_plane_index & 3)) : 0;
			long simd_count = (group->triangle_count - head_count) / 4;
			real_point3d local_light_position;
			long plane_offset;
			long remaining_count;

			if (!TEST_FLAG(info->flags, _geometry_isq_info_swizzled_planes_bit))
			{
				simd_count = 0;
			}
			remaining_count = group->triangle_count - simd_count * 4 - head_count;

			if (light_is_parallel)
			{
				if (skinning)
				{
					model_skinning_inverse_transform_normal(skinning, group->rigid_node_index, (real_vector3d const *)&light->constants.position, (real_vector3d *)&local_light_position);
				}
				else
				{
					local_light_position = light->constants.position;
				}
				light_vector.i = local_light_position.x;
				light_vector.j = local_light_position.y;
				light_vector.k = local_light_position.z;
				light_vector.l = 0.0f;
			}
			else
			{
				if (skinning)
				{
					model_skinning_inverse_transform_point(skinning, group->rigid_node_index, &light->constants.position, &local_light_position);
				}
				else
				{
					local_light_position = light->constants.position;
				}
				light_vector.i = local_light_position.x;
				light_vector.j = local_light_position.y;
				light_vector.k = local_light_position.z;
				light_vector.l = -1.0f;
			}

			for (plane_offset = 0; plane_offset < head_count; plane_offset++)
			{
				real_plane3d const *plane = (real_plane3d const *)info->runtime_plane_data.address + first_rigid_plane_index + plane_offset;

				if (light_is_parallel)
				{
					WRITE_FACING_BIT(dot_product3d(&plane->n, (real_vector3d const *)&local_light_position));
				}
				else
				{
					WRITE_FACING_BIT(plane3d_distance_to_point(plane, &local_light_position));
				}
			}

			if (simd_count > 0)
			{
				real_plane3d *plane_data_alias = (real_plane3d *)info->runtime_plane_data.address + first_rigid_plane_index + head_count;

				match_assert(THIS_FILE, 1569, pointer_is_aligned(plane_data_alias, 4));
				match_assert(THIS_FILE, 1571, bit_position<=28);
				match_assert(THIS_FILE, 1572, (bit_position&3)==0);

				__asm
				{
					mov edx, simd_count
					mov edi, output_bits
					mov esi, plane_data_alias
					mov cl, bit_position
					xor eax, eax

					movss xmm4, light_vector.i
					movss xmm5, light_vector.j
					movss xmm6, light_vector.k
					movss xmm7, light_vector.l
					shufps xmm4, xmm4, 0
					shufps xmm5, xmm5, 0
					shufps xmm6, xmm6, 0
					shufps xmm7, xmm7, 0

				next_four_planes:
					movaps xmm0, [esi]
					movaps xmm1, [esi + 16]
					movaps xmm2, [esi + 32]
					movaps xmm3, [esi + 48]
					mulps xmm0, xmm4
					mulps xmm1, xmm5
					mulps xmm2, xmm6
					mulps xmm3, xmm7
					addps xmm0, xmm1
					addps xmm0, xmm2
					addps xmm0, xmm3
					movmskps ebx, xmm0
					shl ebx, cl
					add cl, 4
					or [edi], ebx
					cmp cl, 32
					jne same_long
					xor cl, cl
					not dword ptr [edi]
					add edi, 4
					mov [edi], eax

				same_long:
					add esi, 64
					dec edx
					jne next_four_planes

					mov bit_position, cl
					mov output_bits, edi
				}
			}

			match_assert(THIS_FILE, 1644, bit_position>=0 && bit_position<32);

			for (plane_offset = 0; plane_offset < remaining_count; plane_offset++)
			{
				real_plane3d const *plane = (real_plane3d const *)info->runtime_plane_data.address + first_rigid_plane_index + simd_count * 4 + head_count + plane_offset;

				if (light_is_parallel)
				{
					WRITE_FACING_BIT(dot_product3d(&plane->n, (real_vector3d const *)&local_light_position));
				}
				else
				{
					WRITE_FACING_BIT(plane3d_distance_to_point(plane, &local_light_position));
				}
			}
			first_rigid_plane_index += group->triangle_count;
		}
		total_plane_index += group->triangle_count;
	}
	*output_bits = ~*output_bits;
}

/* ---------- public code */

void rasterizer_stencilshadow_shadows_model_section_draw(void)
{
	render_model_section const *section = global_rasterizer_state.model_section;
	render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);
	render_model_definition const *definition = render_model_definition_get(global_rasterizer_state.model->render_model_index);
	render_model_shadow_info const *shadow_info = &section_data->shadow_info;
	byte const *region_section_indices = NULL;
	long front_stitch_index_count = 0;
	long backward_stitch_index_count = 0;
	long front_strip_indices_count = 0;
	long back_strip_indices_count = 0;
	long part_index;
	byte alpha = UNSIGNED_CHAR_MAX;

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_shadow);

	{
		s_rasterizer_model const *model = global_rasterizer_state.model;

		alpha = MIN((byte)(global_rasterizer_state.light.shadow_fade * UNSIGNED_CHAR_MAX), model->shadow_alpha);
	}

	match_assert(THIS_FILE, 1717, global_rasterizer_state.light.valid);

	if (alpha)
	{
		if (alpha < UNSIGNED_CHAR_MAX)
		{
			rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, TRUE);
			rasterizer_submit_stipple(alpha / 255.0f);
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);
		}
	}

	if (alpha)
	{
		region_section_indices = global_rasterizer_state.model->region_section_indices;

		if (stencilshadow_control.shadow && section->section_info.shadow_casting_triangle_count > 0)
		{
			void const *skinned_vertices = NULL;

			if (section->section_info.geometry_classification_OLD == _geometry_classification_skinned)
			{
				real_plane3d const *soft_planes = NULL;
				s_rasterizer_model const *model = global_rasterizer_state.model;
				s_rasterizer_model_region const *rasterizer_region = rasterizer_model_get_region_const(model, global_rasterizer_state.model_region_index);
				rasterizer_vertex_buffer *vertex_buffer = rasterizer_memory_get_vertex_buffer(rasterizer_region->vertex_buffer_index);

				soft_planes = (real_plane3d const *)rasterizer_memory_get(rasterizer_region->planes);
				if (vertex_buffer)
				{
					skinned_vertices = vertex_buffer->hardware_format;
				}
				rasterizer_stencilshadow_build_bitvector_from_rigid_groups(shadow_info, soft_planes);
			}
			else
			{
				rasterizer_stencilshadow_build_bitvector_from_rigid_groups(shadow_info, NULL);
			}

			if (global_rasterizer_state.model_first_person)
			{
				unsigned long const *facing_bits = isq_globals.facing_bitvector;
				unsigned long facing_mask = 1;
				for (part_index = 0; part_index < section->section_info.shadow_casting_part_count; part_index++)
				{
					geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
					word const *strip_indices = TAG_BLOCK_GET_ELEMENT(&section_data->geometry.strip_indices, part->strip_start_index, word);
					long triangle_count = part->indices_length - 2;

					if (global_rasterizer_state.model_first_person)
					{
						long triangle_index;

						for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
						{
							bool flipped = (triangle_index & 1) ? true : false;
							word const *indices = &strip_indices[triangle_index];
							bool degenerate = TRIANGLE_IS_DEGENERATE(indices[0], indices[1], indices[2]);

							if (!degenerate)
							{
								if (*facing_bits & facing_mask)
								{
									front_strip_indices_count = append_triangle_to_strip(isq_globals.front_strip_indices, front_strip_indices_count, flipped, &strip_indices[triangle_index]);
								}
								else
								{
									back_strip_indices_count = append_triangle_to_strip(isq_globals.back_strip_indices, back_strip_indices_count, flipped, &strip_indices[triangle_index]);
								}
								facing_mask = _lrotl(facing_mask, 1);
								facing_bits += facing_mask & 1;
							}
						}
					}
				}

				rasterizer_render_model_draw_shadow_caps(isq_globals.front_strip_indices, (word)front_strip_indices_count, isq_globals.back_strip_indices, (word)back_strip_indices_count, section, skinned_vertices);
			}

			{
				long const k_edge_prefetch_distance = 8;
				long const k_triangle_prefetch_distance = 4;
				geometry_explicit_edge const *isq_edge = (geometry_explicit_edge const *)shadow_info->explicit_edges.address;
				geometry_explicit_edge const *edge_prefetch_edge = isq_edge + k_edge_prefetch_distance;
				geometry_explicit_edge const *triangle_prefetch_edge = isq_edge + k_triangle_prefetch_distance;
				geometry_explicit_edge const *end_edge = (geometry_explicit_edge const *)shadow_info->explicit_edges.address + shadow_info->explicit_edges.count;

				match_assert(THIS_FILE, 1888, k_edge_prefetch_distance>0 && k_edge_prefetch_distance>=k_triangle_prefetch_distance);

				if (global_rasterizer_state.model_first_person)
				{
					while (edge_prefetch_edge < end_edge)
					{
						_mm_prefetch((char const *)edge_prefetch_edge, _MM_HINT_T0);
						_mm_prefetch((char const *)isq_globals.facing_bitvector + (triangle_prefetch_edge->triangle_indices[0] >> LONG_BITS_BITS), _MM_HINT_T0);
						_mm_prefetch((char const *)isq_globals.facing_bitvector + (triangle_prefetch_edge->triangle_indices[1] >> LONG_BITS_BITS), _MM_HINT_T0);
						append_stitch_quad_to_list(isq_globals.facing_bitvector, isq_edge, isq_globals.back_stitch_indices, &backward_stitch_index_count);
						edge_prefetch_edge++;
						triangle_prefetch_edge++;
						isq_edge++;
					}
					while (isq_edge < end_edge)
					{
						append_stitch_quad_to_list(isq_globals.facing_bitvector, isq_edge, isq_globals.back_stitch_indices, &backward_stitch_index_count);
						isq_edge++;
					}
				}
				else
				{
					while (edge_prefetch_edge < end_edge)
					{
						_mm_prefetch((char const *)edge_prefetch_edge, _MM_HINT_T0);
						_mm_prefetch((char const *)isq_globals.facing_bitvector + (triangle_prefetch_edge->triangle_indices[0] >> LONG_BITS_BITS), _MM_HINT_T0);
						_mm_prefetch((char const *)isq_globals.facing_bitvector + (triangle_prefetch_edge->triangle_indices[1] >> LONG_BITS_BITS), _MM_HINT_T0);
						append_stitch_quad_to_list(isq_globals.facing_bitvector, isq_edge, isq_globals.front_stitch_indices, &front_stitch_index_count);
						edge_prefetch_edge++;
						triangle_prefetch_edge++;
						isq_edge++;
					}
					while (isq_edge < end_edge)
					{
						append_stitch_quad_to_list(isq_globals.facing_bitvector, isq_edge, isq_globals.front_stitch_indices, &front_stitch_index_count);
						isq_edge++;
					}
				}
			}

			if (shadow_info->forward_shared_edges.count)
			{
				long edge_index;

				for (edge_index = 0; edge_index < shadow_info->forward_shared_edges.count; edge_index++)
				{
					render_model_forward_shared_edge const *edge = TAG_BLOCK_GET_ELEMENT(&shadow_info->forward_shared_edges, edge_index, render_model_forward_shared_edge);
					bool facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->triangle_index);

					BIT_VECTOR_SET_FLAG(isq_globals.region_shared_edge_facing_bitvectors[global_rasterizer_state.model_region_index], edge_index, facing);
				}
			}

			if (shadow_info->backward_shared_edge_groups.count)
			{
				long group_index;

				for (group_index = 0; group_index < shadow_info->backward_shared_edge_groups.count; group_index++)
				{
					render_model_shared_edge_group const *backward_group = TAG_BLOCK_GET_ELEMENT(&shadow_info->backward_shared_edge_groups, group_index, render_model_shared_edge_group);
					long lower_region_index = backward_group->adjacent_region_index;
					render_model_section const *lower_section = TAG_BLOCK_GET_ELEMENT(&definition->sections, region_section_indices[lower_region_index], render_model_section);
					render_model_section_data const *lower_section_data = render_model_section_get_cached_section_data(lower_section);
					render_model_shadow_info const *lower_info = &lower_section_data->shadow_info;
					long lower_shared_edge_offset = NONE;
					long lower_edge_group_index;
					long backward_edge_index;

					for (lower_edge_group_index = 0; lower_edge_group_index < lower_info->forward_shared_edge_groups.count; lower_edge_group_index++)
					{
						render_model_shared_edge_group const *lower_group = TAG_BLOCK_GET_ELEMENT(&lower_info->forward_shared_edge_groups, lower_edge_group_index, render_model_shared_edge_group);

						if (lower_group->adjacent_region_index == global_rasterizer_state.model_region_index)
						{
							lower_shared_edge_offset = lower_group->first_shared_edge_index;
							break;
						}
					}

					if (lower_shared_edge_offset == NONE)
					{
						long upper_section_index = global_rasterizer_state.model_section_index;
						long lower_section_index = region_section_indices[lower_region_index];

						if (!render_model_check_shadow_manifold_by_section_pair(global_rasterizer_state.model->render_model_index, lower_section_index, upper_section_index))
						{
							match_vwarn(THIS_FILE, 2044, false, "filthy hobbitses!!");
						}

						if (bad_shadow_volume_warning)
						{
							bad_shadow_volume_warning = false;
							match_vwarn(THIS_FILE, 2051, false, "bad shadow volumes, object will not shadow correctly");
						}

						profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_shadow);

						return;
					}

					if (global_rasterizer_state.model_first_person)
					{
						for (backward_edge_index = 0; backward_edge_index < backward_group->shared_edge_count; backward_edge_index++)
						{
							render_model_backward_shared_edge const *edge = TAG_BLOCK_GET_ELEMENT(&shadow_info->backward_shared_edges, backward_edge_index + backward_group->first_shared_edge_index, render_model_backward_shared_edge);
							long lower_shared_edge_index = backward_edge_index + lower_shared_edge_offset;
							bool lower_facing = BIT_VECTOR_TEST_FLAG(isq_globals.region_shared_edge_facing_bitvectors[backward_group->adjacent_region_index], lower_shared_edge_index);
							bool upper_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->triangle_index);

							append_stitch_quad_to_list_explicit(edge->vertex_indices[1], edge->vertex_indices[0], lower_facing, upper_facing, isq_globals.back_stitch_indices, &backward_stitch_index_count);
						}
					}
					else
					{
						for (backward_edge_index = 0; backward_edge_index < backward_group->shared_edge_count; backward_edge_index++)
						{
							render_model_backward_shared_edge const *edge = TAG_BLOCK_GET_ELEMENT(&shadow_info->backward_shared_edges, backward_edge_index + backward_group->first_shared_edge_index, render_model_backward_shared_edge);
							long lower_shared_edge_index = backward_edge_index + lower_shared_edge_offset;
							bool lower_facing = BIT_VECTOR_TEST_FLAG(isq_globals.region_shared_edge_facing_bitvectors[backward_group->adjacent_region_index], lower_shared_edge_index);
							bool upper_facing = BIT_VECTOR_TEST_FLAG(isq_globals.facing_bitvector, edge->triangle_index);

							append_stitch_quad_to_list_explicit(edge->vertex_indices[1], edge->vertex_indices[0], lower_facing, upper_facing, isq_globals.front_stitch_indices, &front_stitch_index_count);
						}
					}
				}
			}

			rasterizer_render_model_draw_stitches(
				global_rasterizer_state.model_first_person ? isq_globals.back_stitch_indices : isq_globals.front_stitch_indices,
				(word)(global_rasterizer_state.model_first_person ? backward_stitch_index_count : front_stitch_index_count),
				section,
				skinned_vertices,
				global_rasterizer_state.model_first_person);
		}
	}

	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_shadow);
}

/* ---------- private code */

/* Repeats indices so that the triangle keeps its winding, which depends on whether its first index is even. */
static long append_triangle_to_strip(word *indices, long index_count, bool flipped, word const *triangle)
{
	if (index_count < 3)
	{
		match_assert(THIS_FILE, 186, index_count==0);

		if (flipped)
		{
			indices[index_count + 0] = triangle[0];
			indices[index_count + 1] = triangle[0];
			indices[index_count + 2] = triangle[1];
			indices[index_count + 3] = triangle[2];
			index_count += 4;
		}
		else
		{
			indices[index_count + 0] = triangle[0];
			indices[index_count + 1] = triangle[1];
			indices[index_count + 2] = triangle[2];
			index_count += 3;
		}
	}
	else
	{
		word last_index = indices[index_count - 1];
		word second_last_index = indices[index_count - 2];
		word v1 = triangle[1];
		word v0 = triangle[0];

		flipped ^= index_count & 1;

		if (last_index == v1 && second_last_index == v0 && !flipped)
		{
			indices[index_count++] = triangle[2];
		}
		else if (last_index == v0 && second_last_index == v1 && flipped)
		{
			indices[index_count++] = v1;
			indices[index_count++] = triangle[2];
		}
		else
		{
			if (last_index == v1)
			{
				indices[index_count++] = last_index;
				if (!flipped)
				{
					indices[index_count++] = v0;
				}
			}
			else if (second_last_index == v0)
			{
				indices[index_count++] = v0;
				if (!flipped)
				{
					indices[index_count++] = v0;
				}
			}
			else
			{
				if (last_index != v0)
				{
					indices[index_count++] = last_index;
					indices[index_count++] = v0;
				}
				if (flipped)
				{
					indices[index_count++] = v0;
				}
			}
			indices[index_count++] = v0;
			indices[index_count++] = v1;
			indices[index_count++] = triangle[2];
		}
	}

	return index_count;
}

/* ---------- public code */

void rasterizer_stencilshadow_isq_object_do_skinning_work(long object_index, long region_index)
{
	match_vassert(THIS_FILE, 2691, false, "unexpected rasterizer path taken");
}

void rasterizer_stencilshadow_isq_object_do_skinning_work(s_rasterizer_model *model)
{
	render_model_definition const *render_model = render_model_definition_get(model->render_model_index);
	byte const *region_section_indices = model->region_section_indices;
	long region_index;

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_skinning);

	global_rasterizer_state.model_skinning = rasterizer_model_get_skinning(model);

	for (region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		s_rasterizer_model_region *region = rasterizer_model_get_region(model, region_index);

		if (region)
		{
			long section_index = region_section_indices[region_index];
			render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
			render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);
			real_point3d *skinned_vertices = NULL;

			match_assert(THIS_FILE, 2719, section);
			match_assert(THIS_FILE, 2720, section_data);

			if (region->vertex_buffer_index != NONE)
			{
				word const *vertex_to_point_map = (word const *)section_data->point_data.vertex_point_indices.address;
				word vertex_index;

				match_assert(THIS_FILE, 2727, vertex_to_point_map);

				skinned_vertices = (real_point3d *)rasterizer_memory_get_vertex_buffer_data(region->vertex_buffer_index) + 1;
				section_skin_from_rigid_point_groups(render_model, section_data, global_rasterizer_state.model_skinning);

				for (vertex_index = 0; vertex_index < section->section_info.opaque_vertex_count_OLD; vertex_index++)
				{
					match_assert(THIS_FILE, 2739, vertex_to_point_map[vertex_index]>=0 && vertex_to_point_map[vertex_index]<section->section_info.opaque_point_count_OLD);
					skinned_vertices[vertex_index] = isq_globals.skinned_points[vertex_to_point_map[vertex_index]];
				}
			}

			if (region->planes != NONE)
			{
				real_plane3d *planes = (real_plane3d *)rasterizer_memory_get(region->planes);
				long soft_plane_offset = 0;
				long group_index;

				for (group_index = 0; group_index < section_data->shadow_info.rigid_plane_groups.count; group_index++)
				{
					geometry_rigid_plane_group const *group = TAG_BLOCK_GET_ELEMENT(&section_data->shadow_info.rigid_plane_groups, group_index, geometry_rigid_plane_group);

					if (group->rigid_node_index == UNSIGNED_CHAR_MAX)
					{
						geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, group->part_index, geometry_part);
						word const *strip = TAG_BLOCK_GET_ELEMENT(&section_data->geometry.strip_indices, part->strip_start_index, word);
						long plane_index = 0;
						long strip_index = 0;

						match_assert(THIS_FILE, 2762, skinned_vertices);

						while (plane_index < group->triangle_count)
						{
							bool degenerate = TRIANGLE_IS_DEGENERATE(strip[strip_index + 0], strip[strip_index + 1], strip[strip_index + 2]);

							if (!degenerate)
							{
								word indices[3];
								bool flipped = strip_index & 1;
								real_point3d const *points[3];
								real_vector3d edge0;
								real_vector3d edge1;
								real_vector3d cross_product;

								TRIANGLE_FROM_STRIP(indices, strip, strip_index, flipped);
								points[0] = &skinned_vertices[indices[0]];
								points[1] = &skinned_vertices[indices[1]];
								points[2] = &skinned_vertices[indices[2]];
								vector_from_points3d(points[1], points[0], &edge0);
								vector_from_points3d(points[2], points[0], &edge1);
								cross_product3d(&edge0, &edge1, &cross_product);
								(planes + plane_index + soft_plane_offset)->n = cross_product;
								(planes + plane_index + soft_plane_offset)->d = dot_product3d(&cross_product, (real_vector3d const *)points[0]);
								plane_index++;
							}

							_mm_prefetch((char const *)&skinned_vertices[strip[strip_index + 6]], _MM_HINT_T0);
							strip_index++;
							match_assert(THIS_FILE, 2801, strip_index<=part->strip_start_index+part->indices_length);
						}

						soft_plane_offset += group->triangle_count;
					}
				}
			}
		}
	}

	global_rasterizer_state.model_skinning = NULL;

	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_skinning);
}

/* ---------- private code */

static void section_skin_from_rigid_point_groups(render_model_definition const *render_model, render_model_section_data const *section_data, s_model_skinning const *skinning)
{
	byte const *point_stream = (byte const *)section_data->point_data.runtime_point_data.address;
	real_point3d *skinned_points = isq_globals.skinned_points;
	long node_index;
	long group_index;

	for (node_index = 0; node_index < skinning->base_node_matrix_count; node_index++)
	{
		s_model_skinning_matrix const *skinning_matrix = model_skinning_get_node_matrix(skinning, node_index, NULL);
		real *isq_matrix = &isq_globals.curr_skinning_matrices[node_index * 16];

		match_assert(THIS_FILE, 2123, node_index*16<NUMBEROF(isq_globals.curr_skinning_matrices));

		isq_matrix[0] = skinning_matrix->x.i;
		isq_matrix[1] = skinning_matrix->y.i;
		isq_matrix[2] = skinning_matrix->z.i;
		isq_matrix[3] = 0.0f;
		isq_matrix[4] = skinning_matrix->x.j;
		isq_matrix[5] = skinning_matrix->y.j;
		isq_matrix[6] = skinning_matrix->z.j;
		isq_matrix[7] = 0.0f;
		isq_matrix[8] = skinning_matrix->x.k;
		isq_matrix[9] = skinning_matrix->y.k;
		isq_matrix[10] = skinning_matrix->z.k;
		isq_matrix[11] = 0.0f;
		isq_matrix[12] = skinning_matrix->x.l;
		isq_matrix[13] = skinning_matrix->y.l;
		isq_matrix[14] = skinning_matrix->z.l;
		isq_matrix[15] = 0.0f;
	}

	for (group_index = 0; group_index < section_data->point_data.rigid_point_groups.count; group_index++)
	{
		geometry_rigid_point_group const *group = TAG_BLOCK_GET_ELEMENT(&section_data->point_data.rigid_point_groups, group_index, geometry_rigid_point_group);

		if (group->rigid_node_index == UNSIGNED_CHAR_MAX)
		{
			long point_index;

			switch (group->nodes_per_point)
			{
			case 2:
			{
				real *matrices = isq_globals.curr_skinning_matrices;
				long count = group->point_count;
				real_point3d const *source_point;
				byte const *node_indices;
				real const *node_weights;

				source_point = (real_point3d const *)point_stream;
				point_stream += sizeof(real_point3d);
				node_indices = point_stream;
				point_stream += 4 * sizeof(byte);
				node_weights = (real const *)point_stream;
				point_stream += 2 * sizeof(real);
				point_stream -= sizeof(real_point3d) + 4 * sizeof(byte) + 2 * sizeof(real);

				__asm
				{
					mov esi, point_stream
					mov edi, skinned_points
					mov ecx, count
					mov edx, matrices

				next_point:
					movzx eax, byte ptr [esi + 12]
					shl eax, 6
					movaps xmm4, [edx + eax]
					movaps xmm5, [edx + eax + 16]
					movaps xmm6, [edx + eax + 32]
					movaps xmm7, [edx + eax + 48]
					movss xmm3, [esi + 16]
					shufps xmm3, xmm3, 0
					movss xmm0, [esi]
					shufps xmm0, xmm0, 0
					movss xmm1, [esi + 4]
					shufps xmm1, xmm1, 0
					movss xmm2, [esi + 8]
					shufps xmm2, xmm2, 0
					mulps xmm0, xmm4
					mulps xmm1, xmm5
					mulps xmm2, xmm6
					addps xmm0, xmm1
					addps xmm2, xmm7
					addps xmm0, xmm2
					mulps xmm3, xmm0

					movzx eax, byte ptr [esi + 13]
					shl eax, 6
					movaps xmm4, [edx + eax]
					movaps xmm5, [edx + eax + 16]
					movaps xmm6, [edx + eax + 32]
					movaps xmm7, [edx + eax + 48]
					movss xmm0, [esi]
					shufps xmm0, xmm0, 0
					movss xmm1, [esi + 4]
					shufps xmm1, xmm1, 0
					movss xmm2, [esi + 8]
					shufps xmm2, xmm2, 0
					mulps xmm0, xmm4
					mulps xmm1, xmm5
					mulps xmm2, xmm6
					addps xmm0, xmm1
					addps xmm2, xmm7
					addps xmm0, xmm2
					movss xmm2, [esi + 20]
					shufps xmm2, xmm2, 0
					mulps xmm0, xmm2
					addps xmm0, xmm3
					movups [edi], xmm0

					add esi, 24
					add edi, 12
					dec ecx
					jne next_point
				}

				skinned_points += count;
				point_stream += count * (sizeof(real_point3d) + 4 * sizeof(byte) + 2 * sizeof(real));
				break;
			}

			case 3:
				for (point_index = 0; point_index < group->point_count; point_index++)
				{
					real_point3d const *source_point;
					byte const *node_indices;
					real const *node_weights;
					real_point3d a;
					real_point3d b;
					real_point3d c;

					source_point = (real_point3d const *)point_stream;
					point_stream += sizeof(real_point3d);
					node_indices = point_stream;
					point_stream += 4 * sizeof(byte);
					node_weights = (real const *)point_stream;
					point_stream += 3 * sizeof(real);

					match_assert(THIS_FILE, 2310, node_indices[0]>=0 && node_indices[0]<skinning->base_node_matrix_count);
					match_assert(THIS_FILE, 2311, node_indices[1]>=0 && node_indices[1]<skinning->base_node_matrix_count);
					match_assert(THIS_FILE, 2312, node_indices[2]>=0 && node_indices[2]<skinning->base_node_matrix_count);

					model_skinning_transform_point(skinning, node_indices[0], source_point, &a);
					model_skinning_transform_point(skinning, node_indices[1], source_point, &b);
					model_skinning_transform_point(skinning, node_indices[2], source_point, &c);
					scale_vector3d((real_vector3d *)&a, node_weights[0], (real_vector3d *)&a);
					scale_vector3d((real_vector3d *)&b, node_weights[1], (real_vector3d *)&b);
					scale_vector3d((real_vector3d *)&c, node_weights[2], (real_vector3d *)&c);
					add_vectors3d((real_vector3d *)&a, (real_vector3d *)&b, (real_vector3d *)&a);
					add_vectors3d((real_vector3d *)&a, (real_vector3d *)&c, (real_vector3d *)skinned_points);
					skinned_points++;
				}
				break;

			case 4:
				for (point_index = 0; point_index < group->point_count; point_index++)
				{
					real_point3d const *source_point;
					byte const *node_indices;
					real const *node_weights;
					real_point3d a;
					real_point3d b;
					real_point3d c;
					real_point3d d;

					source_point = (real_point3d const *)point_stream;
					point_stream += sizeof(real_point3d);
					node_indices = point_stream;
					point_stream += 4 * sizeof(byte);
					node_weights = (real const *)point_stream;
					point_stream += 4 * sizeof(real);

					match_assert(THIS_FILE, 2354, node_indices[0]>=0 && node_indices[0]<skinning->base_node_matrix_count);
					match_assert(THIS_FILE, 2355, node_indices[1]>=0 && node_indices[1]<skinning->base_node_matrix_count);
					match_assert(THIS_FILE, 2356, node_indices[2]>=0 && node_indices[2]<skinning->base_node_matrix_count);
					match_assert(THIS_FILE, 2357, node_indices[3]>=0 && node_indices[3]<skinning->base_node_matrix_count);

					model_skinning_transform_point(skinning, node_indices[0], source_point, &a);
					model_skinning_transform_point(skinning, node_indices[1], source_point, &b);
					model_skinning_transform_point(skinning, node_indices[2], source_point, &c);
					model_skinning_transform_point(skinning, node_indices[3], source_point, &d);
					scale_vector3d((real_vector3d *)&a, node_weights[0], (real_vector3d *)&a);
					scale_vector3d((real_vector3d *)&b, node_weights[1], (real_vector3d *)&b);
					scale_vector3d((real_vector3d *)&c, node_weights[2], (real_vector3d *)&c);
					scale_vector3d((real_vector3d *)&d, node_weights[3], (real_vector3d *)&d);
					add_vectors3d((real_vector3d *)&a, (real_vector3d *)&b, (real_vector3d *)&a);
					add_vectors3d((real_vector3d *)&c, (real_vector3d *)&d, (real_vector3d *)&c);
					add_vectors3d((real_vector3d *)&a, (real_vector3d *)&c, (real_vector3d *)skinned_points);
					skinned_points++;
				}
				break;

			default:
				match_unreachable(THIS_FILE, 2392);
				break;
			}
		}
		else
		{
			real *isq_matrix = &isq_globals.curr_skinning_matrices[group->rigid_node_index * 16];
			long pair_count = group->point_count / 2;

			match_assert(THIS_FILE, 2401, group->nodes_per_point==1);

			if (group->point_count & 1)
			{
				model_skinning_transform_point(skinning, group->rigid_node_index, (real_point3d const *)point_stream, skinned_points);
				skinned_points++;
				point_stream += sizeof(real_point3d);
			}

			if (pair_count > 0)
			{
				__asm
				{
					mov esi, point_stream
					mov edi, skinned_points
					mov ecx, pair_count
					mov edx, isq_matrix
					movaps xmm4, [edx]
					movaps xmm5, [edx + 16]
					movaps xmm6, [edx + 32]
					movaps xmm7, [edx + 48]

				next_pair:
					movss xmm1, [esi]
					movss xmm3, [esi + 12]
					shufps xmm1, xmm1, 0
					prefetchnta [edi + 48]
					shufps xmm3, xmm3, 0
					mulps xmm1, xmm4
					prefetchnta [esi + 48]
					mulps xmm3, xmm4
					movss xmm0, [esi + 4]
					movss xmm2, [esi + 16]
					shufps xmm0, xmm0, 0
					shufps xmm2, xmm2, 0
					mulps xmm0, xmm5
					mulps xmm2, xmm5
					addps xmm1, xmm0
					addps xmm3, xmm2
					movss xmm0, [esi + 8]
					movss xmm2, [esi + 20]
					shufps xmm0, xmm0, 0
					shufps xmm2, xmm2, 0
					mulps xmm0, xmm6
					add esi, 24
					mulps xmm2, xmm6
					add edi, 24
					addps xmm1, xmm0
					addps xmm3, xmm2
					addps xmm1, xmm7
					addps xmm3, xmm7
					movups [edi - 24], xmm1
					movups [edi - 12], xmm3
					dec ecx
					jne next_pair
				}

				point_stream += pair_count * 2 * sizeof(real_point3d);
				skinned_points += pair_count * 2;
			}
		}
	}
}

static long cluster_generate_shadow_strip(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long const *section_bitvector, unsigned long const *facing_bitvector, word *indices, long maximum_index_count)
{
	s_cluster_strip_state strip_state;
	long part_index;

	strip_state.index_count = 0;
	strip_state.indices = indices;
	strip_state.maximum_index_count = maximum_index_count;
	strip_state.facing_bitvector = facing_bitvector;

	for (part_index = 0; part_index < cluster_data->geometry.parts.count; part_index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.parts, part_index, geometry_part);

		if (geometry_part_type_is_shadow_casting(part->type))
		{
			structure_material_enumerate_strip_sections(cluster, cluster_data, part, section_bitvector, shadow_strip_builder, &strip_state);
		}
	}

	return strip_state.index_count;
}

static void shadow_strip_builder(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part, long first_strip_index, long strip_index_count, long first_shadow_index, void *user_data)
{
	s_cluster_strip_state *cluster_state = (s_cluster_strip_state *)user_data;
	word const *cluster_strip_indices = (word const *)cluster_data->geometry.strip_indices.address;
	long triangle_count = strip_index_count - 2;
	word const *strip_indices = &cluster_strip_indices[first_strip_index];
	long shadow_plane_index = first_shadow_index;
	long triangle_index;

	_mm_prefetch((char const *)strip_indices, _MM_HINT_T0);

	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		word indices[3];
		bool flipped = ((triangle_index + first_strip_index) & 1) != (part->strip_start_index & 1);
		bool degenerate;

		TRIANGLE_FROM_STRIP(indices, strip_indices, triangle_index, flipped);
		degenerate = TRIANGLE_IS_DEGENERATE(indices[0], indices[1], indices[2]);

		if (!degenerate)
		{
			if (BIT_VECTOR_TEST_FLAG(cluster_state->facing_bitvector, shadow_plane_index))
			{
				if (cluster_state->index_count + 6 > cluster_state->maximum_index_count)
				{
					error(_error_silent, "stencil code blew the maximum strip size");
				}
				else
				{
					cluster_state->index_count = append_triangle_to_strip(cluster_state->indices, cluster_state->index_count, flipped, &strip_indices[triangle_index]);
				}
			}
			shadow_plane_index++;
		}
	}
}
