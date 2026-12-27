#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "cache/geometry_cache.h"
#include "cache/predicted_resources.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "main/console.h"
#include "math/real_math.h"
#include "physics/havok_memory.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_objects.h"
#include "render/render_section_visibility.h"
#include "render/render_visibility.h"
#include "render/render_visibility_collection.h"
#include "render/render_visible_geometry.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_portal_traversal.h"

#include <float.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_visibility_collection.cpp"

/* ---------- types */

struct s_render_visibility_collection_globals
{
	unsigned long visible_clusters_bitvector_frame[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
};

/* ---------- prototypes */

static bool render_visibility_get_projection_depth_regions(real *separation, visibility_projection const *projection);

/* ---------- globals */

s_render_visibility_collection_globals render_visibility_collection_globals;

bool cache_file_suppresses_weather_callback(void);
extern void (*g_render_visibility_camera_callback)(long);
extern bool (*g_h2a2_is_classic)(void);

/* ---------- public code */

void render_visibility_camera_collection_compute(render_camera const *camera, long camera_cluster_index, render_projection const *projection, long forced_object_index, long callback_index)
{
	bool depth_of_field_on = false;
	real depth_of_field_region_separation_distance = 0.0f;
	bool use_full_pvs = false;

	use_full_pvs = debug_pvs_render_all;

	{
		long const k_number_projections = 1;
		long flags = 0;
		c_visibility_collection *camera_collection;
		visibility_projection visibility_projection;

		render_visibility_build_projection(camera, projection, camera_cluster_index, &visibility_projection);
		depth_of_field_on = render_visibility_get_projection_depth_regions(&depth_of_field_region_separation_distance, &visibility_projection);
		match_assert(THIS_FILE, 74, !_isnan(depth_of_field_region_separation_distance));
		flags |= use_full_pvs ? FLAG(_visibility_collection_use_pvs_visibility_bit) : 0;
		render_objects_cache_first_person_models();

		camera_collection = c_visibility_collection::compute(
			_visibility_collection_type_camera,
			flags,
			&visibility_projection,
			k_number_projections,
			&visibility_projection.basis_to_world.position,
			1024.0f,
			NULL,
			depth_of_field_on,
			depth_of_field_region_separation_distance,
			render.camera_cluster_index);

		if (forced_object_index != NONE)
		{
			bool found = false;
			c_index_collection *objects = camera_collection->get_objects();

			for (long item_index = 0; item_index < objects->get_count() && !found; item_index++)
			{
				found = objects->get_item(item_index) == forced_object_index;
			}

			if (!found)
			{
				objects->add_to_collection(forced_object_index, 0, NULL, NONE);
			}
		}

		if (g_render_visibility_camera_callback && !cache_file_suppresses_weather_callback())
		{
			g_render_visibility_camera_callback(callback_index);
		}

		if (!g_h2a2_is_classic || g_h2a2_is_classic())
		{
			render_visible_geometry_create_sections_from_visibility(true);
			render_section_visibility_compute();
		}
	}

}

unsigned long *render_visibility_get_visible_clusters_bitvector_frame(void)
{
	return render_visibility_collection_globals.visible_clusters_bitvector_frame;
}

bool render_visibility_location_visible_in_frame(location const *location)
{
	match_assert(THIS_FILE, 133, location!=NULL);

	unsigned long *visible_clusters = render_visibility_get_visible_clusters_bitvector_frame();

	return BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 122, visible_clusters), location->cluster_index);
}

void render_visibility_reset_visible_clusters_for_frame(void)
{
	unsigned long *visible_clusters = render_visibility_get_visible_clusters_bitvector_frame();

	memset(visible_clusters, 0, sizeof(render_visibility_collection_globals.visible_clusters_bitvector_frame));
}

void render_visibility_add_current_visible_clusters_to_frame_visible_clusters(void)
{
	c_visibility_collection *collection = visibility_collection_get_global_camera_collection();
	s_visibility_region const *region = collection->get_region();
	unsigned long *visible_clusters = render_visibility_get_visible_clusters_bitvector_frame();

	for (long cluster_index = 0; cluster_index < region->cluster_count; cluster_index++)
	{
		visibility_cluster const *cluster = visibility_region_get_cluster(region, cluster_index);

		match_assert(THIS_FILE, 158, cluster->cluster_index>=0 && cluster->cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 146, visible_clusters), cluster->cluster_index, true);
	}
}

void render_visibility_predict_resources_for_pvs(long camera_cluster_index)
{
	if (camera_cluster_index != NONE)
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 170, structure_bsp)->clusters, camera_cluster_index, structure_cluster);
		unsigned long *pvs = structure_bsp_get_cluster_pvs(structure_bsp, camera_cluster_index);
		long cluster_index;

		if (geometry_cache_debug_options.block_warning)
		{
			real_point3d center;

			rectangle3d_center(&cluster->bounds, &center);
			console_printf("pvs predict %.2f, %.2f, %.2f", center.x, center.y, center.z);
		}

		predicted_resources_precache_all(&cluster->predicted_resources);

		for (cluster_index = 0; cluster_index < structure_bsp->clusters.count; cluster_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 193, pvs), cluster_index))
			{
				cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 183, structure_bsp)->clusters, cluster_index, structure_cluster);
				predicted_resources_precache_all(&cluster->predicted_resources);
			}
		}
	}
}

void render_visibility_predict_resources_for_cluster(long camera_cluster_index)
{
	if (camera_cluster_index != NONE)
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 209, structure_bsp)->clusters, camera_cluster_index, structure_cluster);
		unsigned long *pvs = structure_bsp_get_cluster_pvs(structure_bsp, camera_cluster_index);
		long cluster_index;

		if (geometry_cache_debug_options.block_warning)
		{
			real_point3d center;

			rectangle3d_center(&cluster->bounds, &center);
			console_printf("cluster predict %.2f, %.2f, %.2f", center.x, center.y, center.z);
		}

		predicted_resources_precache_low(&cluster->predicted_resources);

		for (cluster_index = 0; cluster_index < structure_bsp->clusters.count; cluster_index++)
		{
			unsigned long *visible_clusters = render_visibility_get_visible_clusters_bitvector_frame();

			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 223, visible_clusters), cluster_index))
			{
				cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 228, structure_bsp)->clusters, cluster_index, structure_cluster);

				for (long cluster_portal_index = 0; cluster_portal_index < cluster->portal_indices.count; cluster_portal_index++)
				{
					long portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 234, cluster)->portal_indices, cluster_portal_index, short);
					cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 235, structure_bsp)->cluster_portals, portal_index, cluster_portal);
					short other_cluster_index = portal->cluster_indices[0] == cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

					if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 250, pvs), other_cluster_index) && !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 241, visible_clusters), other_cluster_index))
					{
						cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 243, structure_bsp)->clusters, other_cluster_index, structure_cluster);
						predicted_resources_precache_low(&cluster->predicted_resources);
					}
				}
			}
		}
	}
}

void render_visibility_predict_resources_for_view(real_matrix4x3 const *view)
{
	bool havok_update_memory_was_initialized = is_havok_update_memory_initialized();
	long size;
	s_visibility_region *region;
	render_camera fake_camera;
	s_observer_result observer;
	render_projection fake_render_projection;
	real_rectangle2d frustum_bounds;
	visibility_projection projection;

	if (havok_update_memory_was_initialized)
	{
		havok_memory_update_dispose();
	}

	size = 0;
	region = (s_visibility_region *)visibility_collection_borrow_region_memory(&size);

	observer_build_result_from_point_and_vectors(&observer, &view->position, &view->forward, &view->up);
	render_camera_build(&fake_camera, &observer, NULL, NULL);

	fake_camera.viewport_bounds.x0 = 0;
	fake_camera.viewport_bounds.y0 = 0;
	fake_camera.viewport_bounds.x1 = RASTERIZER_TARGET_WIDTH;
	fake_camera.viewport_bounds.y1 = RASTERIZER_TARGET_HEIGHT;
	fake_camera.window_bounds = fake_camera.viewport_bounds;
	fake_camera.window_bounds.x0 += 48.0f;
	fake_camera.window_bounds.y0 += 48.0f;
	fake_camera.window_bounds.x1 -= 48.0f;
	fake_camera.window_bounds.y1 -= 48.0f;
	fake_camera.enlarge_view = false;
	fake_camera.enlarge_center.x = fake_camera.enlarge_center.y = 0.0f;
	fake_camera.jitter_view = false;
	fake_camera.jitter_offset.i = fake_camera.jitter_offset.j = 0.0f;

	{
		structure_bsp *structure;

		render_camera_build_viewport_frustum_bounds(&fake_camera, &frustum_bounds);
		render_camera_build_projection(&fake_camera, &frustum_bounds, &fake_render_projection);
		render_visibility_build_projection(&fake_camera, &fake_render_projection, observer.location.cluster_index, &projection);
		visibility_build_region_from_projections(1, &projection, observer.location.cluster_index, false, false, region);

		structure = global_structure_bsp_get();

		for (long region_cluster_index = 0; region_cluster_index < region->cluster_count; region_cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 319, structure)->clusters, region->clusters[region_cluster_index].cluster_index, structure_cluster);

			predicted_resources_precache_all(&cluster->predicted_resources);
		}
	}

	visibility_collection_return_region_memory();

	if (havok_update_memory_was_initialized)
	{
		havok_memory_update_initialize();
	}
}

/* ---------- private code */

static bool render_visibility_get_projection_depth_regions(real *separation, visibility_projection const *projection)
{
	match_assert(THIS_FILE, 326, separation);
	match_assert(THIS_FILE, 327, projection);

	rasterizer_screen_effect_parameters_OLD const *parameters = NULL;

	parameters = rasterizer_screen_effect_get_cinematic_parameters(parameters);
	bool depth_of_field_on = parameters && parameters->depth_of_field_enabled;

	if (depth_of_field_on)
	{
		*separation = parameters->depth_of_field_separation_distance - projection->near_distance;
	}

	return depth_of_field_on;
}
