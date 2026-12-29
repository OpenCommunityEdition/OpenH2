/* ---------- headers */

#include "cseries/cseries.h"
#ifdef OPENH2_NATIVE
/* port: structure diagnostics use the current BSP transfer. */
#include "cache/cache_files.h"
#endif
#include "math/color_math.h"
#include "math/real_math.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_debug_structure.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\render\\render_debug_structure.cpp"

enum
{
	_render_debug_structure_mode_off = 0,
	_render_debug_structure_mode_cluster_visibility,
	_render_debug_structure_mode_cluster_fog,
	_render_debug_structure_mode_fog_plane,
	_render_debug_structure_mode_fog_plane_infinite_extent,
	_render_debug_structure_mode_fog_zone,
	_render_debug_structure_mode_fog_zone_floodfill,
	_render_debug_structure_mode_all_fog_planes,
	_render_debug_structure_mode_all_cluster_errors,
	k_render_debug_structure_mode_count
};

enum
{
	_render_debug_structure_setting_off = 0,
	_render_debug_structure_setting_static,
	_render_debug_structure_setting_continuous,
	k_render_debug_structure_setting_count
};

static bool const k_render_debug_structure_overrides_automatic = true;

/* ---------- types */

struct s_render_debug_structure_color
{
	real_argb_color const *primary;
	real_argb_color const *secondary;
};

struct s_render_debug_structure_draw_info
{
	unsigned long cluster_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	unsigned long fog_plane_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	unsigned long fog_zone_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
};

struct s_render_debug_structure_globals
{
	long mode;
	long setting;
	long static_cluster_index;
	real line_opacity_range[2];
	real line_distance_range[2];
	real text_opacity_range[2];
	real text_distance_range[2];
	bool display_new_info_flag;
	bool non_occluded_fog_planes_flag;
};

/* ---------- prototypes */

static void render_debug_structure_internal(long mode, long setting);
static void render_debug_structure_draw_cluster(long cluster_index, s_render_debug_structure_draw_info *draw_info, s_render_debug_structure_color const *cluster_color, s_render_debug_structure_color const *visible_cluster_color, s_render_debug_structure_color const *cluster_fog_plane_color, s_render_debug_structure_color const *cluster_fog_plane_intersected_cluster_color, s_render_debug_structure_color const *cluster_visible_fog_plane_color, s_render_debug_structure_color const *cluster_visible_fog_plane_omission_cluster_color, bool display_cluster_index, bool display_cluster_error_summary);
static void render_debug_structure_draw_cluster_bbox(long cluster_index, s_render_debug_structure_color const *color);
static void render_debug_structure_draw_fog_plane(long fog_plane_index, s_render_debug_structure_draw_info *draw_info, s_render_debug_structure_color const *fog_plane_color, s_render_debug_structure_color const *fog_plane_intersected_cluster_color, s_render_debug_structure_color const *fog_plane_infinite_extent_color, s_render_debug_structure_color const *fog_plane_infinite_extent_intersected_cluster_color, bool display_fog_plane_index);
static void render_debug_structure_draw_fog_zone(long fog_zone_index, s_render_debug_structure_draw_info *draw_info, s_render_debug_structure_color const *bounding_fog_plane_color, s_render_debug_structure_color const *bounding_fog_plane_intersected_cluster_color, s_render_debug_structure_color const *collision_fog_plane_color, s_render_debug_structure_color const *immersed_cluster_color);
static void render_debug_structure_draw_fog_zone_floodfill(long fog_zone_index, s_render_debug_structure_draw_info *draw_info, s_render_debug_structure_color const *fog_zone_color, s_render_debug_structure_color const *floodfill_color, s_render_debug_structure_color const *cluster_color0, s_render_debug_structure_color const *cluster_color1, s_render_debug_structure_color const *cluster_color2, s_render_debug_structure_color const *portal_color0, s_render_debug_structure_color const *portal_color1, s_render_debug_structure_color const *portal_color2, s_render_debug_structure_color const *portal_color3, s_render_debug_structure_color const *portal_color4, s_render_debug_structure_color const *portal_color5, s_render_debug_structure_color const *portal_color6);
static void render_debug_structure_draw_line(s_structure_debug_info_render_line const *render_line, real_argb_color const *color, real opacity_scale, bool non_occluded);
static void render_debug_structure_draw_text(char const *text, real_point3d const *position, real_argb_color const *color, real opacity_scale);
static void render_debug_structure_display_cluster_info(long cluster_index, bool display_pvs);
static void render_debug_structure_display_fog_plane_info(long fog_plane_index);
static void render_debug_structure_display_fog_zone_info(long fog_zone_index);
static s_structure_debug_info const *render_debug_structure_get_debug_info(void);
static long render_debug_get_current_camera_cluster_index(void);
static long render_debug_get_cluster_index(void);
static char const *render_debug_build_index_string(long *indices, long index_count, char *string_buffer, long string_buffer_size);

/* ---------- globals */

static real const k_render_debug_structure_default_line_opacity = 1.0f;
static real const k_render_debug_structure_default_text_opacity = 1.0f;
static real const k_render_debug_structure_occluded_opacity_scale = 0.25f;

static s_render_debug_structure_globals render_debug_structure_globals;
static s_render_debug_structure_color const k_render_debug_structure_color_grey = { global_real_argb_grey, global_real_argb_grey };
static s_render_debug_structure_color const k_render_debug_structure_color_white = { global_real_argb_white, global_real_argb_white };
static s_render_debug_structure_color const k_render_debug_structure_color_black = { global_real_argb_black, global_real_argb_black };
static s_render_debug_structure_color const k_render_debug_structure_color_yellow = { global_real_argb_yellow, global_real_argb_yellow };
static s_render_debug_structure_color const k_render_debug_structure_color_orange = { global_real_argb_orange, global_real_argb_orange };
static s_render_debug_structure_color const k_render_debug_structure_color_cyan_blue = { global_real_argb_cyan, global_real_argb_blue };
static s_render_debug_structure_color const k_render_debug_structure_color_red_orange = { global_real_argb_red, global_real_argb_orange };
static s_render_debug_structure_color const k_render_debug_structure_color_orange_yellow = { global_real_argb_orange, global_real_argb_yellow };
static s_render_debug_structure_color const k_render_debug_structure_color_aqua = { global_real_argb_aqua, global_real_argb_aqua };
static s_render_debug_structure_color const k_render_debug_structure_color_green = { global_real_argb_green, global_real_argb_green };
static s_render_debug_structure_color const k_render_debug_structure_color_darkgreen = { global_real_argb_darkgreen, global_real_argb_darkgreen };
static s_render_debug_structure_color const k_render_debug_structure_color_white_grey = { global_real_argb_white, global_real_argb_grey };

/* ---------- public code */

#ifdef OPENH2_NATIVE
/* port: check optional debug blocks only when drawing the overlay. */
template<typename T>
static bool render_debug_structure_block_valid(long tag_index, tag_block const &block)
{
	return !block.count || ((unsigned long)block.address % alignof(T) == 0 &&
		cache_file_tag_contains(tag_index, block.address, block.count, sizeof(T)));
}

static bool render_debug_structure_fog_valid(structure_bsp const *structure)
{
	if (!structure->debug_info.count)
		return true;
	if (!global_scenario || !VALID_INDEX(global_structure_bsp_index_get(), global_scenario->structure_bsp_references.count))
		return false;

	long tag_index = global_structure_bsp_tag_index_get();
	if (!render_debug_structure_block_valid<s_structure_debug_info>(tag_index, structure->debug_info))
		return false;

	/* Each distinct index contributes at most once to its corresponding list. */
	s_structure_debug_info const *info = TAG_BLOCK_GET_ELEMENT(&structure->debug_info, 0, s_structure_debug_info const);
	if (info->clusters.count != structure->clusters.count ||
		info->clusters.count > MAXIMUM_CLUSTERS_PER_STRUCTURE ||
		info->fog_planes.count > MAXIMUM_FOG_PLANES_PER_STRUCTURE ||
		info->fog_zones.count > MAXIMUM_FOG_PLANES_PER_STRUCTURE ||
		!render_debug_structure_block_valid<s_structure_cluster_debug_info>(tag_index, info->clusters) ||
		!render_debug_structure_block_valid<s_structure_fog_plane_debug_info>(tag_index, info->fog_planes) ||
		!render_debug_structure_block_valid<s_structure_fog_zone_debug_info>(tag_index, info->fog_zones))
		return false;
	for (long i = 0; i < info->clusters.count; i++)
	{
		s_structure_cluster_debug_info const *cluster = TAG_BLOCK_GET_ELEMENT(&info->clusters, i, s_structure_cluster_debug_info const);
		if (!render_debug_structure_block_valid<long>(tag_index, cluster->containing_fog_zone_indices) ||
			!render_debug_structure_block_valid<long>(tag_index, cluster->fog_plane_indices) ||
			!render_debug_structure_block_valid<long>(tag_index, cluster->visible_fog_plane_indices))
			return false;
	}
	return true;
}
#endif

void render_debug_structure_draw(void)
{
	long mode = render_debug_structure_globals.mode;

	if (global_structure_bsp != NULL && global_structure_bsp->fog_planes.count > 0 && mode != _render_debug_structure_mode_off)
	{
#ifdef OPENH2_NATIVE
		/* port: leave the draw settings untouched when optional data is incomplete. */
		if (!render_debug_structure_fog_valid(global_structure_bsp))
			return;
#endif
		long cluster_index = render_debug_get_cluster_index();
		long cluster_fog_plane_index = NONE;
		long cluster_fog_zone_index = NONE;
		long associated_fog_plane_count = 0;
		unsigned long associated_fog_plane_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_FOG_PLANES_PER_STRUCTURE)];
		long associated_fog_plane_indices[MAXIMUM_FOG_PLANES_PER_STRUCTURE];
		long associated_visible_fog_plane_count = 0;
		unsigned long associated_visible_fog_plane_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_FOG_PLANES_PER_STRUCTURE)];
		long associated_visible_fog_plane_indices[MAXIMUM_FOG_PLANES_PER_STRUCTURE];
		long associated_fog_zone_count = 0;
		unsigned long associated_fog_zone_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_FOG_PLANES_PER_STRUCTURE)];
		long associated_fog_zone_indices[MAXIMUM_FOG_PLANES_PER_STRUCTURE];
		s_render_debug_structure_draw_info draw_info;

		csmemset(&draw_info, 0, sizeof(draw_info));
		csmemset(associated_fog_plane_bit_vector, 0, sizeof(associated_fog_plane_bit_vector));
		csmemset(associated_visible_fog_plane_bit_vector, 0, sizeof(associated_visible_fog_plane_bit_vector));
		csmemset(associated_fog_zone_bit_vector, 0, sizeof(associated_fog_zone_bit_vector));

		if (global_structure_bsp != NULL && cluster_index >= 0 && cluster_index < global_structure_bsp->clusters.count)
		{
			s_structure_debug_info const *debug_info = render_debug_structure_get_debug_info();

			if (debug_info != NULL
				&& cluster_index >= 0
				&& cluster_index < debug_info->clusters.count
				&& global_structure_bsp->clusters.count == debug_info->clusters.count)
			{
				s_structure_cluster_debug_info const *cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&debug_info->clusters, cluster_index, s_structure_cluster_debug_info);

				for (long fog_zone_num = 0; fog_zone_num < cluster_debug_info->containing_fog_zone_indices.count; fog_zone_num++)
				{
					long fog_zone_index = *TAG_BLOCK_GET_ELEMENT(&cluster_debug_info->containing_fog_zone_indices, fog_zone_num, long);

					if (fog_zone_num == 0)
					{
						cluster_fog_zone_index = fog_zone_index;
					}
					if (fog_zone_index >= 0
						&& fog_zone_index < debug_info->fog_zones.count
						&& !BIT_VECTOR_TEST_FLAG(associated_fog_zone_bit_vector, fog_zone_index))
					{
						BIT_VECTOR_SET_FLAG(associated_fog_zone_bit_vector, fog_zone_index, true);
						match_assert(THIS_FILE, 248, associated_fog_zone_count<NUMBEROF(associated_fog_zone_indices));
						associated_fog_zone_indices[associated_fog_zone_count++] = fog_zone_index;
					}
				}
				for (long fog_plane_num = 0; fog_plane_num < cluster_debug_info->fog_plane_indices.count; fog_plane_num++)
				{
					long fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&cluster_debug_info->fog_plane_indices, fog_plane_num, long);
#ifdef OPENH2_NATIVE
					/* port: check the index before consulting the plane or its visibility bit. */
					if (fog_plane_index < 0 || fog_plane_index >= debug_info->fog_planes.count)
						return;
#endif
					s_structure_fog_plane_debug_info const *fog_plane_debug_info = TAG_BLOCK_GET_ELEMENT(&debug_info->fog_planes, fog_plane_index, s_structure_fog_plane_debug_info);

					if (fog_plane_num == 0)
					{
						if (cluster_fog_zone_index == NONE)
						{
							cluster_fog_zone_index = fog_plane_debug_info->fog_zone_index;
						}
						if (cluster_fog_zone_index == fog_plane_debug_info->fog_zone_index)
						{
							cluster_fog_plane_index = fog_plane_index;
						}
					}
					if (!BIT_VECTOR_TEST_FLAG(associated_fog_plane_bit_vector, fog_plane_index))
					{
						BIT_VECTOR_SET_FLAG(associated_fog_plane_bit_vector, fog_plane_index, true);
						match_assert(THIS_FILE, 283, associated_fog_plane_count<NUMBEROF(associated_fog_plane_indices));
						associated_fog_plane_indices[associated_fog_plane_count++] = fog_plane_index;
					}
					if (fog_plane_debug_info->fog_zone_index >= 0
						&& fog_plane_debug_info->fog_zone_index < debug_info->fog_zones.count
						&& !BIT_VECTOR_TEST_FLAG(associated_fog_zone_bit_vector, fog_plane_debug_info->fog_zone_index))
					{
						BIT_VECTOR_SET_FLAG(associated_fog_zone_bit_vector, fog_plane_debug_info->fog_zone_index, true);
						match_assert(THIS_FILE, 292, associated_fog_zone_count<NUMBEROF(associated_fog_zone_indices));
						associated_fog_zone_indices[associated_fog_zone_count++] = fog_plane_debug_info->fog_zone_index;
					}
				}
#ifdef OPENH2_NATIVE
				/* port: the detail display also uses the zone selected by the first plane. */
				if (cluster_fog_zone_index != NONE && !VALID_INDEX(cluster_fog_zone_index, debug_info->fog_zones.count))
					return;
#endif
				for (long visible_fog_plane_num = 0; visible_fog_plane_num < cluster_debug_info->visible_fog_plane_indices.count; visible_fog_plane_num++)
				{
					long fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&cluster_debug_info->visible_fog_plane_indices, visible_fog_plane_num, long);
#ifdef OPENH2_NATIVE
					/* port: check the index before consulting the plane or its visibility bit. */
					if (fog_plane_index < 0 || fog_plane_index >= debug_info->fog_planes.count)
						return;
#endif

					if (!BIT_VECTOR_TEST_FLAG(associated_visible_fog_plane_bit_vector, fog_plane_index))
					{
						BIT_VECTOR_SET_FLAG(associated_visible_fog_plane_bit_vector, fog_plane_index, true);
						match_assert(THIS_FILE, 309, associated_visible_fog_plane_count<NUMBEROF(associated_visible_fog_plane_indices));
						associated_visible_fog_plane_indices[associated_visible_fog_plane_count++] = fog_plane_index;
					}
				}
			}
			else
			{
				cluster_index = NONE;
			}
		}
		else
		{
			cluster_index = NONE;
		}

		if (mode == _render_debug_structure_mode_fog_zone_floodfill && associated_fog_zone_count > 1)
		{
			mode = _render_debug_structure_mode_fog_zone;
		}

		if (render_debug_structure_globals.display_new_info_flag)
		{
			render_debug_structure_globals.display_new_info_flag = false;
			switch (mode)
			{
			case _render_debug_structure_mode_cluster_fog:
				render_debug_structure_display_cluster_info(cluster_index, false);
				break;
			case _render_debug_structure_mode_cluster_visibility:
				render_debug_structure_display_cluster_info(cluster_index, true);
				break;
			case _render_debug_structure_mode_fog_plane:
			case _render_debug_structure_mode_fog_plane_infinite_extent:
				render_debug_structure_display_fog_plane_info(cluster_fog_plane_index);
				break;
			case _render_debug_structure_mode_fog_zone:
			case _render_debug_structure_mode_fog_zone_floodfill:
				render_debug_structure_display_fog_zone_info(cluster_fog_zone_index);
				break;
			}
		}

		switch (mode)
		{
		case _render_debug_structure_mode_cluster_visibility:
		{
			render_debug_structure_draw_cluster(cluster_index, &draw_info, &k_render_debug_structure_color_white, &k_render_debug_structure_color_grey, NULL, NULL, NULL, NULL, true, false);
			break;
		}
		case _render_debug_structure_mode_cluster_fog:
		{
			render_debug_structure_draw_cluster(
				cluster_index,
				&draw_info,
				associated_visible_fog_plane_count > 1 ? &k_render_debug_structure_color_yellow : &k_render_debug_structure_color_white,
				NULL,
				NULL,
				associated_visible_fog_plane_count > 1 ? NULL : &k_render_debug_structure_color_white,
				associated_visible_fog_plane_count > 1 ? &k_render_debug_structure_color_red_orange : &k_render_debug_structure_color_cyan_blue,
				associated_visible_fog_plane_count > 1 ? NULL : &k_render_debug_structure_color_orange,
				true,
				false);
			break;
		}
		case _render_debug_structure_mode_fog_plane:
		case _render_debug_structure_mode_fog_plane_infinite_extent:
		{
			render_debug_structure_draw_cluster(cluster_index, &draw_info, associated_fog_zone_count > 1 ? &k_render_debug_structure_color_yellow : &k_render_debug_structure_color_white, NULL, NULL, NULL, NULL, NULL, false, false);
			for (long fog_plane_num = 0; fog_plane_num < associated_fog_plane_count; fog_plane_num++)
			{
				long fog_plane_index = associated_fog_plane_indices[fog_plane_num];

				if (associated_fog_plane_count == 1)
				{
					fog_plane_index = cluster_fog_plane_index;
				}

				/* an original bug: every pass draws the plane of the cluster instead of fog_plane_index */
				if (mode == _render_debug_structure_mode_fog_plane)
				{
					render_debug_structure_draw_fog_plane(
						cluster_fog_plane_index,
						&draw_info,
						associated_fog_plane_count > 1 ? &k_render_debug_structure_color_red_orange : &k_render_debug_structure_color_cyan_blue,
						associated_fog_plane_count > 1 ? NULL : &k_render_debug_structure_color_white,
						associated_fog_plane_count > 1 ? NULL : &k_render_debug_structure_color_white_grey,
						associated_fog_plane_count > 1 ? NULL : &k_render_debug_structure_color_grey,
						true);
				}
				else if (mode == _render_debug_structure_mode_fog_plane_infinite_extent)
				{
					render_debug_structure_draw_fog_plane(
						cluster_fog_plane_index,
						&draw_info,
						associated_fog_plane_count > 1 ? &k_render_debug_structure_color_red_orange : NULL,
						associated_fog_plane_count > 1 ? NULL : &k_render_debug_structure_color_white,
						associated_fog_plane_count > 1 ? NULL : &k_render_debug_structure_color_cyan_blue,
						associated_fog_plane_count > 1 ? NULL : &k_render_debug_structure_color_grey,
						true);
				}
			}
			break;
		}
		case _render_debug_structure_mode_fog_zone:
		{
			render_debug_structure_draw_cluster(cluster_index, &draw_info, associated_fog_zone_count > 1 ? &k_render_debug_structure_color_yellow : &k_render_debug_structure_color_white, NULL, NULL, NULL, NULL, NULL, false, false);
			for (long fog_zone_num = 0; fog_zone_num < associated_fog_zone_count; fog_zone_num++)
			{
				long fog_zone_index = associated_fog_zone_indices[fog_zone_num];

				if (associated_fog_zone_count == 1)
				{
					fog_zone_index = cluster_fog_zone_index;
				}
				render_debug_structure_draw_fog_zone(
					fog_zone_index,
					&draw_info,
					associated_fog_zone_count > 1 ? &k_render_debug_structure_color_red_orange : &k_render_debug_structure_color_cyan_blue,
					associated_fog_zone_count > 1 ? NULL : &k_render_debug_structure_color_white,
					associated_fog_zone_count > 1 ? NULL : &k_render_debug_structure_color_orange_yellow,
					associated_fog_zone_count > 1 ? NULL : &k_render_debug_structure_color_grey);
			}
			break;
		}
		case _render_debug_structure_mode_fog_zone_floodfill:
		{
			render_debug_structure_draw_fog_zone_floodfill(
				cluster_fog_zone_index,
				&draw_info,
				&k_render_debug_structure_color_cyan_blue,
				&k_render_debug_structure_color_green,
				&k_render_debug_structure_color_black,
				&k_render_debug_structure_color_grey,
				&k_render_debug_structure_color_white,
				&k_render_debug_structure_color_darkgreen,
				&k_render_debug_structure_color_green,
				&k_render_debug_structure_color_aqua,
				&k_render_debug_structure_color_red_orange,
				&k_render_debug_structure_color_red_orange,
				&k_render_debug_structure_color_red_orange,
				&k_render_debug_structure_color_red_orange);
			break;
		}
		case _render_debug_structure_mode_all_fog_planes:
		{
			s_structure_debug_info const *debug_info = render_debug_structure_get_debug_info();

			if (debug_info != NULL)
			{
				for (long fog_plane_index = 0; fog_plane_index < debug_info->fog_planes.count; fog_plane_index++)
				{
					real_argb_color k_super_translucent_argb_color;
					s_render_debug_structure_color super_translucent_color;

					k_super_translucent_argb_color.alpha = 0.25f;
					k_super_translucent_argb_color.red = 1.0f;
					k_super_translucent_argb_color.green = 1.0f;
					k_super_translucent_argb_color.blue = 1.0f;
					super_translucent_color.primary = &k_super_translucent_argb_color;
					super_translucent_color.secondary = &k_super_translucent_argb_color;
					render_debug_structure_draw_fog_plane(fog_plane_index, &draw_info, &k_render_debug_structure_color_cyan_blue, &super_translucent_color, NULL, NULL, true);
				}
			}
			break;
		}
		case _render_debug_structure_mode_all_cluster_errors:
		{
			s_structure_debug_info const *debug_info = render_debug_structure_get_debug_info();

			if (debug_info != NULL)
			{
				for (long cluster_index = 0; cluster_index < debug_info->clusters.count; cluster_index++)
				{
					s_structure_cluster_debug_info const *cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&debug_info->clusters, cluster_index, s_structure_cluster_debug_info);
					s_render_debug_structure_color const *cluster_color = NULL;

					if (cluster_debug_info->error_flags != 0)
					{
						cluster_color = &k_render_debug_structure_color_red_orange;
					}
					else if (cluster_debug_info->warning_flags != 0)
					{
						cluster_color = &k_render_debug_structure_color_yellow;
					}
					if (cluster_color != NULL)
					{
						render_debug_structure_draw_cluster(cluster_index, &draw_info, cluster_color, NULL, NULL, NULL, NULL, NULL, true, true);
					}
				}
			}
			break;
		}
		}
	}
}

void render_debug_structure_cluster_visibility(long setting)
{
	render_debug_structure_internal(_render_debug_structure_mode_cluster_visibility, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_cluster_fog(long setting)
{
	render_debug_structure_internal(_render_debug_structure_mode_cluster_fog, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_fog_plane(long setting)
{
	render_debug_structure_internal(_render_debug_structure_mode_fog_plane, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_fog_plane_infinite_extent(long setting)
{
	render_debug_structure_internal(_render_debug_structure_mode_fog_plane_infinite_extent, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_fog_zone(long setting)
{
	render_debug_structure_internal(_render_debug_structure_mode_fog_zone, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_fog_zone_floodfill(long setting)
{
	render_debug_structure_internal(_render_debug_structure_mode_fog_zone_floodfill, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_all_fog_planes(bool enabled)
{
	long setting = enabled ? _render_debug_structure_setting_static : _render_debug_structure_setting_off;
	render_debug_structure_internal(_render_debug_structure_mode_all_fog_planes, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_all_cluster_errors(bool enabled)
{
	long setting = enabled ? _render_debug_structure_setting_static : _render_debug_structure_setting_off;
	render_debug_structure_internal(_render_debug_structure_mode_all_cluster_errors, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_line_opacity(real min_opacity, real max_opacity, real min_distance, real max_distance)
{
	render_debug_structure_globals.line_opacity_range[0] = CLAMP(min_opacity, 0.0f, 1.0f);
	render_debug_structure_globals.line_opacity_range[1] = CLAMP(max_opacity, 0.0f, 1.0f);
	render_debug_structure_globals.line_distance_range[0] = MAX(min_distance, 0.0f);
	render_debug_structure_globals.line_distance_range[1] = MAX(max_distance, 0.0f);
}

void render_debug_structure_text_opacity(real min_opacity, real max_opacity, real min_distance, real max_distance)
{
	render_debug_structure_globals.text_opacity_range[0] = CLAMP(min_opacity, 0.0f, 1.0f);
	render_debug_structure_globals.text_opacity_range[1] = CLAMP(max_opacity, 0.0f, 1.0f);
	render_debug_structure_globals.text_distance_range[0] = MAX(min_distance, 0.0f);
	render_debug_structure_globals.text_distance_range[1] = MAX(max_distance, 0.0f);
}

void render_debug_structure_opacity(real min_opacity, real max_opacity, real min_distance, real max_distance)
{
	render_debug_structure_line_opacity(min_opacity, max_opacity, min_distance, max_distance);
	render_debug_structure_text_opacity(min_opacity, max_opacity, min_distance, max_distance);
}

void render_debug_structure_non_occluded_fog_planes(bool enabled)
{
	render_debug_structure_globals.non_occluded_fog_planes_flag = enabled;
}

/* ---------- private code */

static void render_debug_structure_internal(long mode, long setting)
{
	if (mode == _render_debug_structure_mode_off || setting == _render_debug_structure_setting_off)
	{
		render_debug_structure_globals.mode = _render_debug_structure_mode_off;
		render_debug_structure_globals.setting = _render_debug_structure_setting_off;
		render_debug_structure_globals.static_cluster_index = NONE;
	}
	else if (setting >= 0 && setting < k_render_debug_structure_setting_count)
	{
		render_debug_structure_globals.mode = mode;
		render_debug_structure_globals.setting = setting;
		if (setting == _render_debug_structure_setting_static)
		{
			long cluster_index = render_debug_get_current_camera_cluster_index();

			render_debug_structure_globals.static_cluster_index = cluster_index;
			render_debug_structure_globals.display_new_info_flag = true;
		}
		else
		{
			render_debug_structure_globals.static_cluster_index = NONE;
		}
	}
	else
	{
		error(_error_silent, "### invalid render debug setting, expected [0,%d]", k_render_debug_structure_setting_count - 1);
	}
}

static void render_debug_structure_draw_cluster(long cluster_index, s_render_debug_structure_draw_info *draw_info, s_render_debug_structure_color const *cluster_color, s_render_debug_structure_color const *visible_cluster_color, s_render_debug_structure_color const *cluster_fog_plane_color, s_render_debug_structure_color const *cluster_fog_plane_intersected_cluster_color, s_render_debug_structure_color const *cluster_visible_fog_plane_color, s_render_debug_structure_color const *cluster_visible_fog_plane_omission_cluster_color, bool display_cluster_index, bool display_cluster_error_summary)
{
	s_structure_debug_info const *debug_info = render_debug_structure_get_debug_info();

	match_assert(THIS_FILE, 868, draw_info);
	if (debug_info != NULL
		&& cluster_index >= 0
		&& cluster_index < debug_info->clusters.count
		&& !BIT_VECTOR_TEST_FLAG(draw_info->cluster_bit_vector, cluster_index))
	{
		s_structure_cluster_debug_info const *cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&debug_info->clusters, cluster_index, s_structure_cluster_debug_info);

		if (cluster_color != NULL)
		{
			BIT_VECTOR_SET_FLAG(draw_info->cluster_bit_vector, cluster_index, true);
			render_debug_structure_draw_cluster_bbox(cluster_index, cluster_color);
			if (display_cluster_index || display_cluster_error_summary)
			{
				char s[512] = "";

				if (display_cluster_index)
				{
					csnzprintf(s, sizeof(s), "cluster %d", cluster_index);
				}
				if (display_cluster_error_summary)
				{
					long flag_index;

					for (flag_index = 0; flag_index < k_structure_cluster_debug_info_error_flag_count; flag_index++)
					{
						if (TEST_BIT(cluster_debug_info->error_flags, flag_index))
						{
							if (s[0] != '\0')
							{
								csstrnzcat(s, "|n", sizeof(s));
							}
							csstrnzcat(s, structure_bsp_cluster_debug_info_get_error_string_const(flag_index), sizeof(s));
						}
					}
					for (flag_index = 0; flag_index < k_structure_cluster_debug_info_warning_flag_count; flag_index++)
					{
						if (TEST_BIT(cluster_debug_info->warning_flags, flag_index))
						{
							if (s[0] != '\0')
							{
								csstrnzcat(s, "|n", sizeof(s));
							}
							csstrnzcat(s, structure_bsp_cluster_debug_info_get_warning_string_const(flag_index), sizeof(s));
						}
					}
				}
				match_assert(THIS_FILE, 932, global_structure_bsp);
				if (s[0] != '\0')
				{
					structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->clusters, cluster_index, structure_cluster);
					real_point3d centroid;

					set_real_point3d(&centroid, (cluster->bounds.x0 + cluster->bounds.x1) * 0.5f, (cluster->bounds.y0 + cluster->bounds.y1) * 0.5f, (cluster->bounds.z0 + cluster->bounds.z1) * 0.5f);
					render_debug_structure_draw_text(s, &centroid, cluster_color->primary, 1.0f);
				}
			}
		}
		if (cluster_visible_fog_plane_omission_cluster_color != NULL)
		{
			for (long cluster_num = 0; cluster_num < cluster_debug_info->visible_fog_plane_omission_cluster_indices.count; cluster_num++)
			{
				long visible_cluster_index = *TAG_BLOCK_GET_ELEMENT(&cluster_debug_info->visible_fog_plane_omission_cluster_indices, cluster_num, long);

				if (!BIT_VECTOR_TEST_FLAG(draw_info->cluster_bit_vector, visible_cluster_index))
				{
					BIT_VECTOR_SET_FLAG(draw_info->cluster_bit_vector, visible_cluster_index, true);
					render_debug_structure_draw_cluster_bbox(visible_cluster_index, cluster_visible_fog_plane_omission_cluster_color);
				}
			}
		}
		if (global_structure_bsp != NULL && visible_cluster_color != NULL)
		{
			unsigned long const *pvs = structure_bsp_get_cluster_pvs(global_structure_bsp, cluster_index);

			for (long visible_cluster_index = 0; visible_cluster_index < global_structure_bsp->clusters.count; visible_cluster_index++)
			{
				if (BIT_VECTOR_TEST_FLAG(pvs, visible_cluster_index)
					&& !BIT_VECTOR_TEST_FLAG(draw_info->cluster_bit_vector, visible_cluster_index))
				{
					BIT_VECTOR_SET_FLAG(draw_info->cluster_bit_vector, visible_cluster_index, true);
					render_debug_structure_draw_cluster_bbox(visible_cluster_index, visible_cluster_color);
				}
			}
		}
		if (cluster_fog_plane_color != NULL || cluster_fog_plane_intersected_cluster_color != NULL)
		{
			for (long fog_plane_num = 0; fog_plane_num < cluster_debug_info->fog_plane_indices.count; fog_plane_num++)
			{
				long fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&cluster_debug_info->fog_plane_indices, fog_plane_num, long);

				render_debug_structure_draw_fog_plane(fog_plane_index, draw_info, cluster_fog_plane_color, cluster_fog_plane_intersected_cluster_color, NULL, NULL, false);
			}
		}
		for (long fog_plane_num = 0; fog_plane_num < cluster_debug_info->visible_fog_plane_indices.count; fog_plane_num++)
		{
			long fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&cluster_debug_info->visible_fog_plane_indices, fog_plane_num, long);

			render_debug_structure_draw_fog_plane(fog_plane_index, draw_info, cluster_visible_fog_plane_color, cluster_visible_fog_plane_omission_cluster_color, NULL, NULL, false);
		}
	}
}

static void render_debug_structure_draw_cluster_bbox(long cluster_index, s_render_debug_structure_color const *color)
{
	if (global_structure_bsp != NULL && cluster_index >= 0 && cluster_index < global_structure_bsp->clusters.count)
	{
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->clusters, cluster_index, structure_cluster);

		if (color != NULL && color->primary != NULL)
		{
			real_argb_color temp_color = *color->primary;
			real opacity = k_render_debug_structure_default_line_opacity;
			real opacity_scale = 1.0f;

			if (render_debug_structure_globals.line_distance_range[0] != render_debug_structure_globals.line_distance_range[1])
			{
				real_point3d centroid;
				real_vector3d radioid;
				real radius;
				real distance;

				centroid.x = (cluster->bounds.x0 + cluster->bounds.x1) * 0.5f;
				centroid.y = (cluster->bounds.y0 + cluster->bounds.y1) * 0.5f;
				centroid.z = (cluster->bounds.z0 + cluster->bounds.z1) * 0.5f;
				radioid.i = (cluster->bounds.x0 - cluster->bounds.x1) * 0.5f;
				radioid.j = (cluster->bounds.y0 - cluster->bounds.y1) * 0.5f;
				radioid.k = (cluster->bounds.z0 - cluster->bounds.z1) * 0.5f;
				radius = magnitude3d(&radioid);
				distance = FLOOR(distance3d(&render.camera.position, &centroid) - radius, 0.0f);
				opacity = CLAMP((distance - render_debug_structure_globals.line_distance_range[1]) / (render_debug_structure_globals.line_distance_range[0] - render_debug_structure_globals.line_distance_range[1]), 0.0f, 1.0f);
				opacity = CLAMP((render_debug_structure_globals.line_opacity_range[1] - render_debug_structure_globals.line_opacity_range[0]) * opacity + render_debug_structure_globals.line_opacity_range[0], 0.0f, 1.0f);
			}
			temp_color.alpha = opacity * opacity_scale * temp_color.alpha;
			temp_color.alpha = CLAMP(temp_color.alpha, 0.0f, 1.0f);
			temp_color.red = CLAMP(temp_color.red, 0.0f, 1.0f);
			temp_color.green = CLAMP(temp_color.green, 0.0f, 1.0f);
			temp_color.blue = CLAMP(temp_color.blue, 0.0f, 1.0f);
			render_debug_box_outline(true, &cluster->bounds, &temp_color);
		}
	}
}

static void render_debug_structure_draw_fog_plane(long fog_plane_index, s_render_debug_structure_draw_info *draw_info, s_render_debug_structure_color const *fog_plane_color, s_render_debug_structure_color const *fog_plane_intersected_cluster_color, s_render_debug_structure_color const *fog_plane_infinite_extent_color, s_render_debug_structure_color const *fog_plane_infinite_extent_intersected_cluster_color, bool display_fog_plane_index)
{
	s_structure_debug_info const *debug_info = render_debug_structure_get_debug_info();

	match_assert(THIS_FILE, 1048, draw_info);
	if (debug_info != NULL
		&& fog_plane_index >= 0
		&& fog_plane_index < debug_info->fog_planes.count
		&& !BIT_VECTOR_TEST_FLAG(draw_info->fog_plane_bit_vector, fog_plane_index))
	{
		s_structure_fog_plane_debug_info const *fog_plane_debug_info = TAG_BLOCK_GET_ELEMENT(&debug_info->fog_planes, fog_plane_index, s_structure_fog_plane_debug_info);

		if (fog_plane_color != NULL || fog_plane_infinite_extent_color != NULL)
		{
			long cluster_index = render_debug_get_cluster_index();
			real_rectangle3d bounds;
			bool bounds_valid = false;

			BIT_VECTOR_SET_FLAG(draw_info->fog_plane_bit_vector, fog_plane_index, true);
			for (long line_index = 0; line_index < fog_plane_debug_info->render_lines.count; line_index++)
			{
				s_structure_debug_info_render_line const *render_line = TAG_BLOCK_GET_ELEMENT(&fog_plane_debug_info->render_lines, line_index, s_structure_debug_info_render_line);
				real_argb_color const *color = NULL;

				if (render_line->code == NONE)
				{
					switch (render_line->type)
					{
					case _structure_debug_info_render_line_type_fog_plane_boundary_edge:
						color = fog_plane_color != NULL ? fog_plane_color->primary : NULL;
						break;
					case _structure_debug_info_render_line_type_fog_plane_internal_edge:
						color = fog_plane_color != NULL ? fog_plane_color->secondary : NULL;
						break;
					}
					if (!bounds_valid)
					{
						bounds_valid = true;
						bounds.x0 = MIN(render_line->points[0].x, render_line->points[1].x);
						bounds.x1 = MAX(render_line->points[0].x, render_line->points[1].x);
						bounds.y0 = MIN(render_line->points[0].y, render_line->points[1].y);
						bounds.y1 = MAX(render_line->points[0].y, render_line->points[1].y);
						bounds.z0 = MIN(render_line->points[0].z, render_line->points[1].z);
						bounds.z1 = MAX(render_line->points[0].z, render_line->points[1].z);
					}
					else
					{
						bounds.x0 = MIN(render_line->points[0].x, MIN(render_line->points[1].x, bounds.x0));
						bounds.x1 = MAX(render_line->points[0].x, MAX(render_line->points[1].x, bounds.x1));
						bounds.y0 = MIN(render_line->points[0].y, MIN(render_line->points[1].y, bounds.y0));
						bounds.y1 = MAX(render_line->points[0].y, MAX(render_line->points[1].y, bounds.y1));
						bounds.z0 = MIN(render_line->points[0].z, MIN(render_line->points[1].z, bounds.z0));
						bounds.z1 = MAX(render_line->points[0].z, MAX(render_line->points[1].z, bounds.z1));
					}
				}
				else if (render_line->code != cluster_index || fog_plane_color == NULL)
				{
					switch (render_line->type)
					{
					case _structure_debug_info_render_line_type_fog_plane_boundary_edge:
						color = fog_plane_infinite_extent_color != NULL ? fog_plane_infinite_extent_color->primary : NULL;
						break;
					case _structure_debug_info_render_line_type_fog_plane_internal_edge:
						color = fog_plane_infinite_extent_color != NULL ? fog_plane_infinite_extent_color->secondary : NULL;
						break;
					}
				}
				render_debug_structure_draw_line(render_line, color, 1.0f, render_debug_structure_globals.non_occluded_fog_planes_flag);
			}
			if (display_fog_plane_index && bounds_valid && fog_plane_color != NULL && fog_plane_color->primary != NULL)
			{
				char s[512] = "";

				csnzprintf(s, sizeof(s), "fog plane %d", fog_plane_index);
				if (s[0] != '\0')
				{
					real_point3d centroid;

					set_real_point3d(&centroid, (bounds.x0 + bounds.x1) * 0.5f, (bounds.y0 + bounds.y1) * 0.5f, (bounds.z0 + bounds.z1) * 0.5f);
					render_debug_structure_draw_text(s, &centroid, fog_plane_color->primary, 1.0f);
				}
			}
		}
		if (fog_plane_intersected_cluster_color != NULL)
		{
			for (long cluster_num = 0; cluster_num < fog_plane_debug_info->intersected_cluster_indices.count; cluster_num++)
			{
				long cluster_index = *TAG_BLOCK_GET_ELEMENT(&fog_plane_debug_info->intersected_cluster_indices, cluster_num, long);

				render_debug_structure_draw_cluster(cluster_index, draw_info, fog_plane_intersected_cluster_color, NULL, NULL, NULL, NULL, NULL, false, false);
			}
		}
		if (fog_plane_infinite_extent_intersected_cluster_color != NULL)
		{
			for (long cluster_num = 0; cluster_num < fog_plane_debug_info->infinite_extent_intersected_cluster_indices.count; cluster_num++)
			{
				long cluster_index = *TAG_BLOCK_GET_ELEMENT(&fog_plane_debug_info->infinite_extent_intersected_cluster_indices, cluster_num, long);

				render_debug_structure_draw_cluster(cluster_index, draw_info, fog_plane_infinite_extent_intersected_cluster_color, NULL, NULL, NULL, NULL, NULL, false, false);
			}
		}
	}
}

static void render_debug_structure_draw_fog_zone(long fog_zone_index, s_render_debug_structure_draw_info *draw_info, s_render_debug_structure_color const *bounding_fog_plane_color, s_render_debug_structure_color const *bounding_fog_plane_intersected_cluster_color, s_render_debug_structure_color const *collision_fog_plane_color, s_render_debug_structure_color const *immersed_cluster_color)
{
	s_structure_debug_info const *debug_info = render_debug_structure_get_debug_info();

	match_assert(THIS_FILE, 1215, draw_info);
	if (debug_info != NULL
		&& fog_zone_index >= 0
		&& fog_zone_index < debug_info->fog_zones.count
		&& !BIT_VECTOR_TEST_FLAG(draw_info->fog_zone_bit_vector, fog_zone_index))
	{
		s_structure_fog_zone_debug_info const *fog_zone_debug_info = TAG_BLOCK_GET_ELEMENT(&debug_info->fog_zones, fog_zone_index, s_structure_fog_zone_debug_info);

		if (bounding_fog_plane_color != NULL || bounding_fog_plane_intersected_cluster_color != NULL)
		{
			BIT_VECTOR_SET_FLAG(draw_info->fog_zone_bit_vector, fog_zone_index, true);
			for (long fog_plane_num = 0; fog_plane_num < fog_zone_debug_info->bounding_fog_plane_indices.count; fog_plane_num++)
			{
				long fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&fog_zone_debug_info->bounding_fog_plane_indices, fog_plane_num, long);

				render_debug_structure_draw_fog_plane(fog_plane_index, draw_info, bounding_fog_plane_color, bounding_fog_plane_intersected_cluster_color, NULL, NULL, true);
			}
		}
		if (collision_fog_plane_color != NULL)
		{
			for (long fog_plane_num = 0; fog_plane_num < fog_zone_debug_info->collision_fog_plane_indices.count; fog_plane_num++)
			{
				long fog_plane_index = *TAG_BLOCK_GET_ELEMENT(&fog_zone_debug_info->collision_fog_plane_indices, fog_plane_num, long);

				render_debug_structure_draw_fog_plane(fog_plane_index, draw_info, collision_fog_plane_color, NULL, NULL, NULL, true);
			}
		}
		if (immersed_cluster_color != NULL)
		{
			for (long cluster_num = 0; cluster_num < fog_zone_debug_info->immersed_cluster_indices.count; cluster_num++)
			{
				long cluster_index = *TAG_BLOCK_GET_ELEMENT(&fog_zone_debug_info->immersed_cluster_indices, cluster_num, long);

				render_debug_structure_draw_cluster(cluster_index, draw_info, immersed_cluster_color, NULL, NULL, NULL, NULL, NULL, false, false);
			}
		}
	}
}

static void render_debug_structure_draw_fog_zone_floodfill(long fog_zone_index, s_render_debug_structure_draw_info *draw_info, s_render_debug_structure_color const *fog_zone_color, s_render_debug_structure_color const *floodfill_color, s_render_debug_structure_color const *cluster_color0, s_render_debug_structure_color const *cluster_color1, s_render_debug_structure_color const *cluster_color2, s_render_debug_structure_color const *portal_color0, s_render_debug_structure_color const *portal_color1, s_render_debug_structure_color const *portal_color2, s_render_debug_structure_color const *portal_color3, s_render_debug_structure_color const *portal_color4, s_render_debug_structure_color const *portal_color5, s_render_debug_structure_color const *portal_color6)
{
	s_structure_debug_info const *debug_info = render_debug_structure_get_debug_info();

	match_assert(THIS_FILE, 1313, draw_info);
	if (debug_info != NULL && fog_zone_index >= 0 && fog_zone_index < debug_info->fog_zones.count)
	{
		s_structure_fog_zone_debug_info const *fog_zone_debug_info = TAG_BLOCK_GET_ELEMENT(&debug_info->fog_zones, fog_zone_index, s_structure_fog_zone_debug_info);

		if (fog_zone_color != NULL)
		{
			render_debug_structure_draw_fog_zone(fog_zone_index, draw_info, fog_zone_color, NULL, NULL, NULL);
		}
		for (long line_index = 0; line_index < fog_zone_debug_info->render_lines.count; line_index++)
		{
			s_structure_debug_info_render_line const *render_line = TAG_BLOCK_GET_ELEMENT(&fog_zone_debug_info->render_lines, line_index, s_structure_debug_info_render_line);
			real_argb_color const *color = NULL;

			switch (render_line->type)
			{
			case _structure_debug_info_render_line_type_fog_zone_floodfill:
				color = floodfill_color != NULL ? floodfill_color->primary : NULL;
				break;
			case _structure_debug_info_render_line_type_fog_zone_cluster_centroid:
				switch (render_line->code)
				{
				case 0:
					color = cluster_color0 != NULL ? cluster_color0->primary : NULL;
					break;
				case 1:
					color = cluster_color1 != NULL ? cluster_color1->primary : NULL;
					break;
				case 2:
					color = cluster_color2 != NULL ? cluster_color2->primary : NULL;
					break;
				}
				break;
			case _structure_debug_info_render_line_type_fog_zone_cluster_geometry:
				switch (render_line->code)
				{
				case 0:
					color = cluster_color0 != NULL ? cluster_color0->secondary : NULL;
					break;
				case 1:
					color = cluster_color1 != NULL ? cluster_color1->secondary : NULL;
					break;
				case 2:
					color = cluster_color2 != NULL ? cluster_color2->secondary : NULL;
					break;
				}
				break;
			case _structure_debug_info_render_line_type_fog_zone_portal_centroid:
				switch (render_line->code)
				{
				case 0:
					color = portal_color0 != NULL ? portal_color0->primary : NULL;
					break;
				case 1:
					color = portal_color1 != NULL ? portal_color1->primary : NULL;
					break;
				case 2:
					color = portal_color2 != NULL ? portal_color2->primary : NULL;
					break;
				case 3:
					color = portal_color3 != NULL ? portal_color3->primary : NULL;
					break;
				case 4:
					color = portal_color4 != NULL ? portal_color4->primary : NULL;
					break;
				case 5:
					color = portal_color5 != NULL ? portal_color5->primary : NULL;
					break;
				case 6:
					color = portal_color6 != NULL ? portal_color6->primary : NULL;
					break;
				}
				break;
			case _structure_debug_info_render_line_type_fog_zone_portal_geometry:
				switch (render_line->code)
				{
				case 0:
					color = portal_color0 != NULL ? portal_color0->secondary : NULL;
					break;
				case 1:
					color = portal_color1 != NULL ? portal_color1->secondary : NULL;
					break;
				case 2:
					color = portal_color2 != NULL ? portal_color2->secondary : NULL;
					break;
				case 3:
					color = portal_color3 != NULL ? portal_color3->secondary : NULL;
					break;
				case 4:
					color = portal_color4 != NULL ? portal_color4->secondary : NULL;
					break;
				case 5:
					color = portal_color5 != NULL ? portal_color5->secondary : NULL;
					break;
				case 6:
					color = portal_color6 != NULL ? portal_color6->secondary : NULL;
					break;
				}
				break;
			}
			render_debug_structure_draw_line(render_line, color, 1.0f, false);
		}
	}
}

static void render_debug_structure_draw_line(s_structure_debug_info_render_line const *render_line, real_argb_color const *color, real opacity_scale, bool non_occluded)
{
	match_assert(THIS_FILE, 1408, render_line);
	if (color != NULL)
	{
		real opacity;
		real_argb_color temp_color;

		temp_color = *color;
		opacity = k_render_debug_structure_default_line_opacity;

		if (render_debug_structure_globals.line_distance_range[0] != render_debug_structure_globals.line_distance_range[1])
		{
			real_vector3d render_line_vector;
			real distance;

			vector_from_points3d(&render_line->points[0], &render_line->points[1], &render_line_vector);
			distance = point_to_line_distance3d(&render.camera.position, &render_line->points[0], &render_line_vector);
			opacity = CLAMP((distance - render_debug_structure_globals.line_distance_range[1]) / (render_debug_structure_globals.line_distance_range[0] - render_debug_structure_globals.line_distance_range[1]), 0.0f, 1.0f);
			opacity = CLAMP((render_debug_structure_globals.line_opacity_range[1] - render_debug_structure_globals.line_opacity_range[0]) * opacity + render_debug_structure_globals.line_opacity_range[0], 0.0f, 1.0f);
		}
		temp_color.alpha = opacity * opacity_scale * temp_color.alpha;
		temp_color.alpha = CLAMP(temp_color.alpha, 0.0f, 1.0f);
		temp_color.red = CLAMP(temp_color.red, 0.0f, 1.0f);
		temp_color.green = CLAMP(temp_color.green, 0.0f, 1.0f);
		temp_color.blue = CLAMP(temp_color.blue, 0.0f, 1.0f);
		if (render_line->pad_thai == 0)
		{
			if (non_occluded)
			{
				render_debug_line(true, &render_line->points[0], &render_line->points[1], &temp_color);
				temp_color.alpha *= k_render_debug_structure_occluded_opacity_scale;
				render_debug_line_non_occluded(true, &render_line->points[0], &render_line->points[1], &temp_color);
			}
			else
			{
				render_debug_line(true, &render_line->points[0], &render_line->points[1], &temp_color);
			}
		}
		else
		{
			real_rectangle3d box;

			box.x0 = render_line->points[0].x;
			box.y0 = render_line->points[0].y;
			box.z0 = render_line->points[0].z;
			box.x1 = render_line->points[1].x;
			box.y1 = render_line->points[1].y;
			box.z1 = render_line->points[1].z;
			render_debug_box_outline(true, &box, &temp_color);
		}
	}
}

static void render_debug_structure_draw_text(char const *text, real_point3d const *position, real_argb_color const *color, real opacity_scale)
{
	match_assert(THIS_FILE, 1500, text);
	match_assert(THIS_FILE, 1501, position);
	if (color != NULL)
	{
		real opacity;
		real_argb_color temp_color;

		temp_color = *color;
		opacity = k_render_debug_structure_default_text_opacity;

		if (render_debug_structure_globals.text_distance_range[0] != render_debug_structure_globals.text_distance_range[1])
		{
			real distance = distance3d(position, &render.camera.position);

			opacity = CLAMP((distance - render_debug_structure_globals.text_distance_range[1]) / (render_debug_structure_globals.text_distance_range[0] - render_debug_structure_globals.text_distance_range[1]), 0.0f, 1.0f);
			opacity = CLAMP((render_debug_structure_globals.text_opacity_range[1] - render_debug_structure_globals.text_opacity_range[0]) * opacity + render_debug_structure_globals.text_opacity_range[0], 0.0f, 1.0f);
		}
		temp_color.alpha = opacity * opacity_scale * temp_color.alpha;
		temp_color.alpha = CLAMP(temp_color.alpha, 0.0f, 1.0f);
		temp_color.red = CLAMP(temp_color.red, 0.0f, 1.0f);
		temp_color.green = CLAMP(temp_color.green, 0.0f, 1.0f);
		temp_color.blue = CLAMP(temp_color.blue, 0.0f, 1.0f);
		render_debug_string_at_point(position, text, &temp_color);
	}
}

static void render_debug_structure_display_cluster_info(long cluster_index, bool display_pvs)
{
	error(_error_log, ">>> cluster index= #%d", cluster_index);
	if (cluster_index != NONE)
	{
		s_structure_debug_info const *debug_info = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->debug_info, 0, s_structure_debug_info);
		s_structure_cluster_debug_info const *cluster_debug_info = TAG_BLOCK_GET_ELEMENT(&debug_info->clusters, cluster_index, s_structure_cluster_debug_info);
		char buffer[256];

		error(_error_log, "    error flags= 0x%04x", cluster_debug_info->error_flags);
		if (cluster_debug_info->fog_plane_indices.count > 0)
		{
			error(_error_log, "    fog planes= {%s}", render_debug_build_index_string((long *)cluster_debug_info->fog_plane_indices.address, cluster_debug_info->fog_plane_indices.count, buffer, sizeof(buffer)));
		}
		if (cluster_debug_info->visible_fog_plane_indices.count > 0)
		{
			error(_error_log, "    visible fog planes= {%s}", render_debug_build_index_string((long *)cluster_debug_info->visible_fog_plane_indices.address, cluster_debug_info->visible_fog_plane_indices.count, buffer, sizeof(buffer)));
		}
		if (cluster_debug_info->visible_fog_plane_omission_cluster_indices.count > 0)
		{
			error(_error_log, "    omissions= {%s}", render_debug_build_index_string((long *)cluster_debug_info->visible_fog_plane_omission_cluster_indices.address, cluster_debug_info->visible_fog_plane_omission_cluster_indices.count, buffer, sizeof(buffer)));
		}
		if (cluster_debug_info->containing_fog_zone_indices.count > 0)
		{
			error(_error_log, "    containing fog zones= {%s}", render_debug_build_index_string((long *)cluster_debug_info->containing_fog_zone_indices.address, cluster_debug_info->containing_fog_zone_indices.count, buffer, sizeof(buffer)));
		}
		if (display_pvs)
		{
			char string[512] = "";
			unsigned long const *pvs = structure_bsp_get_cluster_pvs(global_structure_bsp, cluster_index);
			bool is_first = true;
			long pvs_cluster_index;

			for (pvs_cluster_index = 0; pvs_cluster_index < global_structure_bsp->clusters.count; pvs_cluster_index++)
			{
				if (BIT_VECTOR_TEST_FLAG(pvs, pvs_cluster_index))
				{
					char s2[32] = "";

					csnzprintf(s2, sizeof(s2), "%d", pvs_cluster_index);
					if (!is_first)
					{
						csstrnzcat(string, ",", sizeof(string));
					}
					else
					{
						is_first = false;
					}
					csstrnzcat(string, s2, sizeof(string));
				}
			}
			error(_error_log, "    PVS cluster indices= {%s}", string);
		}
	}
}

static void render_debug_structure_display_fog_plane_info(long fog_plane_index)
{
	error(_error_log, ">>> fog plane index= #%d", fog_plane_index);
	if (fog_plane_index != NONE)
	{
		s_structure_debug_info const *debug_info = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->debug_info, 0, s_structure_debug_info);
		s_structure_fog_plane_debug_info const *fog_plane_debug_info = TAG_BLOCK_GET_ELEMENT(&debug_info->fog_planes, fog_plane_index, s_structure_fog_plane_debug_info);
		char buffer[256];

		error(_error_log, "    fog zone index= #%d", fog_plane_debug_info->fog_zone_index);
		if (fog_plane_debug_info->intersected_cluster_indices.count > 0)
		{
			error(_error_log, "    intersected clusters= {%s}", render_debug_build_index_string((long *)fog_plane_debug_info->intersected_cluster_indices.address, fog_plane_debug_info->intersected_cluster_indices.count, buffer, sizeof(buffer)));
		}
	}
}

static void render_debug_structure_display_fog_zone_info(long fog_zone_index)
{
	error(_error_log, ">>> fog zone index= #%d", fog_zone_index);
	if (fog_zone_index != NONE)
	{
		s_structure_debug_info const *debug_info = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->debug_info, 0, s_structure_debug_info);
		s_structure_fog_zone_debug_info const *fog_zone_debug_info = TAG_BLOCK_GET_ELEMENT(&debug_info->fog_zones, fog_zone_index, s_structure_fog_zone_debug_info);
		char buffer[256];

		error(_error_log, "    media index= #%d", fog_zone_debug_info->media_index);
		if (fog_zone_debug_info->immersed_cluster_indices.count > 0)
		{
			error(_error_log, "    immersed clusters= {%s}", render_debug_build_index_string((long *)fog_zone_debug_info->immersed_cluster_indices.address, fog_zone_debug_info->immersed_cluster_indices.count, buffer, sizeof(buffer)));
		}
		if (fog_zone_debug_info->bounding_fog_plane_indices.count > 0)
		{
			error(_error_log, "    bounding fog planes= {%s}", render_debug_build_index_string((long *)fog_zone_debug_info->bounding_fog_plane_indices.address, fog_zone_debug_info->bounding_fog_plane_indices.count, buffer, sizeof(buffer)));
		}
		if (fog_zone_debug_info->collision_fog_plane_indices.count > 0)
		{
			error(_error_log, "    collision fog planes= {%s}", render_debug_build_index_string((long *)fog_zone_debug_info->collision_fog_plane_indices.address, fog_zone_debug_info->collision_fog_plane_indices.count, buffer, sizeof(buffer)));
		}
	}
}

static s_structure_debug_info const *render_debug_structure_get_debug_info(void)
{
	s_structure_debug_info const *debug_info = NULL;

	if (global_structure_bsp != NULL && global_structure_bsp->debug_info.count > 0)
	{
		debug_info = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->debug_info, 0, s_structure_debug_info);
	}
	return debug_info;
}

static long render_debug_get_current_camera_cluster_index(void)
{
	return render.camera_cluster_index;
}

static long render_debug_get_cluster_index(void)
{
	long cluster_index = NONE;

	if (render_debug_structure_globals.setting == _render_debug_structure_setting_continuous)
	{
		cluster_index = render_debug_get_current_camera_cluster_index();
	}
	else
	{
		cluster_index = render_debug_structure_globals.static_cluster_index;
	}
	return cluster_index;
}

static char const *render_debug_build_index_string(long *indices, long index_count, char *string_buffer, long string_buffer_size)
{
	match_assert(THIS_FILE, 1757, indices);
	match_assert(THIS_FILE, 1758, string_buffer);
	csmemset(string_buffer, 0, string_buffer_size);
	for (long i = 0; i < index_count; i++)
	{
		char s[256];

		csnzprintf(s, sizeof(s), "%d%s", indices[i], i < index_count - 1 ? "," : "");
		csstrnzcat(string_buffer, s, string_buffer_size);
	}
	return string_buffer;
}
