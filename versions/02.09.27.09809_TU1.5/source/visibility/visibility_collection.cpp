/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "items/weapon_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "render/render_lod_new.h"
#include "render/render_sky.h"
#include "render/render_visibility.h"
#include "render/render_visible_geometry.h"
#include "render/shader_extern_info.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_portal_traversal.h"
#include "visibility/visibility_projections_and_volumes.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\visibility\\visibility_collection.cpp"

enum
{
	k_maximum_first_person_lights_per_window = 4
};

static real const k_mimimum_use_frustum_visibility_traversal_size = 3.0f;
static real const k_maximum_always_fully_contained_radius = 2.5f;

/* ---------- types */

/* What the sections of an object are made from. */
struct s_object_section_creation_data
{
	long object_index;
	render_lod_info info;
	real_point3d object_center;
	real object_radius;
	long unknown1A4;
	bool sky;
	/* what the item's flags and what the pass add to the flags of the sections */
	long item_section_flags;
	long section_flags;
	real screen_pixels;
	real lod_distance;
	byte model_alpha;
	short region_cluster_memory;
	/* sections with an effect that reads the frame buffer are drawn together, one group for an object and all it carries */
	long model_group_index;
	long model_group_type;
	long *next_model_group_index;
	bool model_group_allocated;
	long effect_shader_index;
	bool effect_is_active_camouflage;
	real active_camouflage_amount;
	real effect_amount;
	real zsort_key;
};

/* ---------- prototypes */

static bool compare_region_cluster_indices(long cluster_a_index, long cluster_b_index, s_visibility_region const *region);
static bool object_is_multiplayer_weapon(long object_index);

/* ---------- globals */

bool g_region_memory_being_borrowed = false;
c_visibility_collection camera_visibility;
c_visibility_collection light_visibility;

static s_visibility_region *g_region_memory = NULL;

static profile_section profile_section_collect_objects_and_lights = { "visibility_collect_object_and_lights", NONE, true };
static profile_section profile_section_visibility_intersection = { "visibility_intersection", NONE, true };

bool visibility_debug_dof = false;

/* ---------- code */

c_visibility_collection *visibility_collection_get_global_camera_collection(void)
{
	match_assert(THIS_FILE, 44, !g_region_memory_being_borrowed);

	return &camera_visibility;
}

c_visibility_collection *visibility_collection_get_global_light_collection(void)
{
	match_assert(THIS_FILE, 45, !g_region_memory_being_borrowed);

	return &light_visibility;
}

void visibility_collection_initialize(void)
{
	collection_maximums camera_maximums = { 1, MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION, 64, 256, 384, 0 };
	collection_maximums light_maximums = { MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION, 64, 1, 128, 96, 256 };

	g_region_memory = (s_visibility_region *)match_malloc(THIS_FILE, 66, 2 * sizeof(s_visibility_region));

	camera_visibility.allocate_collection(&camera_maximums, &g_region_memory[0]);
	light_visibility.allocate_collection(&light_maximums, &g_region_memory[1]);
}

void visibility_collection_dispose(void)
{
	camera_visibility.deallocate_collection();
	light_visibility.deallocate_collection();

	if (g_region_memory != NULL)
	{
		match_free(THIS_FILE, 79, g_region_memory);
		g_region_memory = NULL;
	}
}

bool visibility_collection_is_available(void)
{
	return !g_region_memory_being_borrowed;
}

void *visibility_collection_borrow_region_memory(long *region_memory_size)
{
	match_assert(THIS_FILE, 93, !g_region_memory_being_borrowed);
	match_assert(THIS_FILE, 94, g_region_memory!=NULL);

	*region_memory_size = 2 * sizeof(s_visibility_region);
	g_region_memory_being_borrowed = true;

	return g_region_memory;
}

void visibility_collection_return_region_memory(void)
{
	match_assert(THIS_FILE, 105, g_region_memory_being_borrowed);

	g_region_memory_being_borrowed = false;
}

c_visibility_collection *c_visibility_collection::compute(e_collection_type collection_type, long flags, visibility_projection const *projections, long projection_count, real_point3d const *sphere_center, real sphere_radius, c_visibility_collection *intersection_collection, bool depth_of_field, real focus_distance, long initial_cluster_reference)
{
	c_visibility_collection *collection;

	if (collection_type == _visibility_collection_type_camera)
	{
		collection = visibility_collection_get_global_camera_collection();
	}
	else
	{
		collection = visibility_collection_get_global_light_collection();
	}

	if (!collection->m_reusable)
	{
		collection->m_valid = false;
	}

	if (collection->m_valid)
	{
		return collection;
	}

	e_collection_shape collection_shape = collection->prepare_collection_for_build(flags, collection_type, projections, projection_count, initial_cluster_reference, intersection_collection, sphere_center, sphere_radius, depth_of_field, focus_distance);

	render_visible_geometry_visibility_frame_begin(collection);
	collection->region_collection_begin();

	switch (collection_shape)
	{
	case _visibility_collection_shape_projections:
		collection->setup_projections_region(projections, projection_count);
		break;
	case _visibility_collection_shape_sphere:
		collection->setup_sphere_region();
		break;
	case _visibility_collection_shape_pvs:
		collection->setup_pvs_region(projections, initial_cluster_reference);
		break;
	default:
		match_halt(THIS_FILE, 159);
		break;
	}

	structure_instanced_geometry_marker_begin();
	collection->collect_structure_elements_from_regions();
	structure_instanced_geometry_marker_end();

	object_marker_begin();
	light_marker_begin();
	collection->collect_objects_and_lights_from_regions();
	object_marker_end();
	light_marker_end();

	collection->region_collection_end();

	return collection;
}

void c_visibility_collection::create_render_visible_sections_from_items(bool render_attached_objects)
{
	bool render_clusters = true;
	bool render_objects = true;
	bool render_instances = true;

	render_clusters = render_environment_enabled;
	render_objects = render_objects_enabled;
	render_instances = render_instanced_geometry_enabled;

	render_visible_geometry_sections_reset();

	if (render_clusters)
	{
		create_render_visible_sections_from_clusters();
	}

	if (render_instances)
	{
		create_render_visible_sections_from_instances();
	}

	if (render_objects)
	{
		create_render_visible_sections_from_objects(render_attached_objects);
	}
}

bool c_visibility_collection::get_cluster_visible(long index)
{
	match_assert(THIS_FILE, 211, index>=0 && index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	return BIT_VECTOR_TEST_FLAG(m_items.visible_cluster_bitvector, index);
}

short c_visibility_collection::get_region_cluster_index_from_cluster_index(short cluster_index)
{
	return m_cluster_to_region_cluster_table[cluster_index];
}

void c_visibility_collection::collect_objects_and_lights_from_regions()
{
	short sky_owner_cluster_index = NONE;

	profile_enter(profile_section_collect_objects_and_lights);

	for (long region_cluster_index = 0; region_cluster_index < m_region->cluster_count; region_cluster_index++)
	{
		long state;
		long index;
		visibility_cluster const *cluster = visibility_region_get_cluster(m_region, region_cluster_index);
		bool planar_fog = structure_bsp_cluster_has_planar_fog(cluster->cluster_index, render.fog.planar_fog_definition_index);

		if (!TEST_BIT(m_flags, _visibility_collection_ignore_objects_bit))
		{
			for (index = cluster_get_first_collideable_object(&state, cluster->cluster_index); index != NONE; index = cluster_get_next_collideable_object(&state))
			{
				object_datum const *object = object_get(index);

				/* This filter keeps machines from the collideable list. */
				if (!TEST_BIT(m_flags, _visibility_collection_only_parent_bipeds_bit)
					|| object->object.object_identifier.get_type() == _object_type_machine)
				{
					object_try_and_add_to_collection(index, region_cluster_index, planar_fog, false);
				}
			}

			for (index = cluster_get_first_noncollideable_object(&state, cluster->cluster_index); index != NONE; index = cluster_get_next_noncollideable_object(&state))
			{
				object_try_and_add_to_collection(index, region_cluster_index, planar_fog, false);
			}
		}

		if (get_collection_type() == _visibility_collection_type_camera && !TEST_BIT(m_flags, _visibility_collection_ignore_lights_bit))
		{
			for (index = cluster_get_first_light(&state, cluster->cluster_index); index != NONE; index = cluster_get_next_light(&state))
			{
				light_try_and_add_to_collection(index, region_cluster_index, false);
			}
		}

		if (sky_owner_cluster_index == NONE && get_collection_type() == _visibility_collection_type_camera && render_sky_visible())
		{
			if (global_structure_bsp_index_get() != NONE && global_structure_bsp_get()->structure_sky_to_owner_cluster_lookup.count > 0)
			{
				sky_owner_cluster_index = *TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->structure_sky_to_owner_cluster_lookup, render.visible_sky_index, short);
			}
		}
	}

	if (get_collection_type() == _visibility_collection_type_camera && !TEST_BIT(m_flags, _visibility_collection_ignore_lights_bit) && m_location.cluster_index != NONE)
	{
		long first_person_light_indices[k_maximum_first_person_lights_per_window];
		long light_count = lights_get_first_person_light_indices_for_window(render.player_window_index, first_person_light_indices, NUMBEROF(first_person_light_indices));

		for (long i = 0; i < light_count; i++)
		{
			long datum_index = first_person_light_indices[i];
			light_datum *light = DATUM_GET(light_data, datum_index, light_datum);

			if (light->location.cluster_index == NONE)
			{
				long light_region_cluster_index = get_region_cluster_index_from_cluster_index(m_location.cluster_index);

				light_try_and_add_to_collection(datum_index, light_region_cluster_index, true);
			}
		}
	}

	if (sky_owner_cluster_index != NONE && !TEST_BIT(m_flags, _visibility_collection_ignore_objects_bit))
	{
		long state;

		for (long object_index = cluster_get_first_collideable_object(&state, sky_owner_cluster_index); object_index != NONE; object_index = cluster_get_next_collideable_object(&state))
		{
			object_try_and_add_to_collection(object_index, NONE, false, true);
		}

		for (long object_index = cluster_get_first_noncollideable_object(&state, sky_owner_cluster_index); object_index != NONE; object_index = cluster_get_next_noncollideable_object(&state))
		{
			object_try_and_add_to_collection(object_index, NONE, false, true);
		}
	}

	profile_exit(profile_section_collect_objects_and_lights);
}

bool new_visibility_compute_volume_intersections(s_visibility_region *region_one, s_visibility_region *region_two, long region_one_visibility_cluster_index, long region_two_visibility_cluster_index, long region_one_projection_index, long region_two_projection_index, s_visibility_projections_region_volume_intersections *projections_intersection, long k_maximum_region_volume_intersections)
{
	visibility_cluster const *region_one_visibility_cluster = visibility_region_get_cluster(region_one, region_one->cluster_remap_table[region_one_visibility_cluster_index]);
	visibility_cluster const *region_two_visibility_cluster = visibility_region_get_cluster(region_two, region_two->cluster_remap_table[region_two_visibility_cluster_index]);
	bool any_volumes_intersect = false;

	match_assert(THIS_FILE, 369, region_one_projection_index>=0 && region_one_projection_index<region_one->projection_count && region_one_projection_index<MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);
	match_assert(THIS_FILE, 370, region_two_projection_index>=0 && region_two_projection_index<region_two->projection_count && region_two_projection_index<MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);

	for (long region_two_volume_index = 0; region_two_volume_index < region_two_visibility_cluster->volume_counts[region_two_projection_index]; region_two_volume_index++)
	{
		visibility_volume const *region_two_volume = visibility_region_get_cluster_volume(region_two, region_two_visibility_cluster, region_two_projection_index, region_two_volume_index);

		for (long region_one_volume_index = 0; region_one_volume_index < region_one_visibility_cluster->volume_counts[region_one_projection_index]; region_one_volume_index++)
		{
			visibility_volume const *region_one_volume = visibility_region_get_cluster_volume(region_one, region_one_visibility_cluster, 0, region_one_volume_index);

			if (projections_intersection->m_intersection_count < k_maximum_region_volume_intersections)
			{
				match_assert(THIS_FILE, 382, projections_intersection->m_intersection_count>=0);

				visibility_volume_intersection *intersection = &projections_intersection->m_traversal_intersection_storage[projections_intersection->m_intersection_count];

				match_assert(THIS_FILE, 386, region_two_volume->projection_index>= 0 && region_two_volume->projection_index<MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);

				bool volumes_intersect = visibility_volumes_intersect(&region_two->projections[region_two_volume->projection_index], region_two_volume, &region_one->projections[region_one_volume->projection_index], region_one_volume, intersection, false);

				if (volumes_intersect)
				{
					long intersection_index = projections_intersection->m_intersection_count++;

					match_assert(THIS_FILE, 398, region_two_projection_index>= 0 && region_two_projection_index<MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);

					intersection->light_volume_index = region_two_visibility_cluster->first_volume_indices[region_two_projection_index] + region_two_volume_index;
					intersection->light_projection_index = region_two_projection_index;

					if (projections_intersection->m_first_intersection_indices[region_two_projection_index] == NONE)
					{
						projections_intersection->m_first_intersection_indices[region_two_projection_index] = intersection_index;
					}

					projections_intersection->m_intersection_counts[region_two_projection_index]++;

					any_volumes_intersect = true;
				}
			}
			else
			{
				match_vwarn(THIS_FILE, 414, false, "exceeded MAXIMUM_INTERSECTIONS_PER_VISIBILITY_REGION");

				return false;
			}
		}
	}

	return any_volumes_intersect;
}

void c_visibility_collection::intersect_light_region_with_camera_region(s_visibility_region *light_region, s_visibility_region *camera_region, s_visibility_projections_region_volume_intersections *intersections)
{
	match_assert(THIS_FILE, 430, light_region && camera_region && intersections);

	long light_cluster_remap_array_index = 0;
	long camera_cluster_remap_array_index = 0;
	bool any_volumes_intersect = false;

	while (light_cluster_remap_array_index < light_region->cluster_count && camera_cluster_remap_array_index < camera_region->cluster_count)
	{
		match_assert(THIS_FILE, 439, light_cluster_remap_array_index>=0 && light_cluster_remap_array_index<MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION);
		match_assert(THIS_FILE, 440, camera_cluster_remap_array_index>=0 && camera_cluster_remap_array_index<MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION);

		visibility_cluster const *light_visibility_cluster = visibility_region_get_cluster(light_region, light_region->cluster_remap_table[light_cluster_remap_array_index]);
		visibility_cluster const *camera_visibility_cluster = visibility_region_get_cluster(camera_region, camera_region->cluster_remap_table[camera_cluster_remap_array_index]);

		if (light_visibility_cluster->cluster_index < camera_visibility_cluster->cluster_index)
		{
			light_cluster_remap_array_index++;
		}
		else if (camera_visibility_cluster->cluster_index < light_visibility_cluster->cluster_index)
		{
			camera_cluster_remap_array_index++;
		}
		else
		{
			if (camera_visibility_cluster->volume_counts[0] > 0)
			{
				for (long projection_index = 0; projection_index < light_region->projection_count; projection_index++)
				{
					match_assert(THIS_FILE, 460, projection_index>=0 && projection_index<MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);

					if (light_visibility_cluster->volume_counts[projection_index] > 0)
					{
						any_volumes_intersect |= new_visibility_compute_volume_intersections(camera_region, light_region, camera_cluster_remap_array_index, light_cluster_remap_array_index, 0, projection_index, &m_intersections, m_maximums.k_collection_maximum_region_volume_intersections);
					}
				}
			}

			light_cluster_remap_array_index++;
			camera_cluster_remap_array_index++;
		}
	}
}

bool rectangle_encompasses_rectangle3d(real_rectangle3d *encompasser, real_rectangle3d *encompassee)
{
	match_assert(THIS_FILE, 479, encompasser && encompassee);

	if (encompasser->x0 <= encompassee->x0 &&
		encompasser->x1 >= encompassee->x1 &&
		encompasser->y0 <= encompassee->y0 &&
		encompasser->y1 >= encompassee->y1 &&
		encompasser->z0 <= encompassee->z0 &&
		encompasser->z1 >= encompassee->z1)
	{
		return true;
	}

	return false;
}

bool c_visibility_collection::project_sphere_and_try_intersection(real_point3d *center, real radius, bool *lit, bool *shadow_casting, bool *fully_contained)
{
	bool visible = true;

	match_assert(THIS_FILE, 500, center && lit && shadow_casting && fully_contained);

	profile_enter(profile_section_visibility_intersection);

	bool any_lit = false;
	bool any_shadow_casting = false;
	*fully_contained = false;

	if (radius > 0.0f)
	{
		match_assert(THIS_FILE, 511, m_intersections.m_traversal_intersection_storage);

		for (long projection_index = 0; projection_index < m_region->projection_count; projection_index++)
		{
			real_rectangle3d lit_projected_bounds;
			bool found = false;

			match_assert(THIS_FILE, 519, projection_index>=0 && projection_index<MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);

			visibility_project_sphere(&m_region->projections[projection_index], center, radius, &lit_projected_bounds);

			real_rectangle3d shadow_casting_projected_bounds = lit_projected_bounds;
			shadow_casting_projected_bounds.z0 = -k_real_max;

			for (long intersection_index = m_intersections.m_first_intersection_indices[projection_index];
				intersection_index < m_intersections.m_first_intersection_indices[projection_index] + m_intersections.m_intersection_counts[projection_index] && !found;
				intersection_index++)
			{
				match_assert(THIS_FILE, 530, intersection_index>=0 && intersection_index<m_maximums.k_collection_maximum_region_volume_intersections);

				any_lit |= rectangle_intersects_rectangle3d(&lit_projected_bounds, &m_intersections.m_traversal_intersection_storage[intersection_index].intersection_bounds);

				if (!*fully_contained)
				{
					*fully_contained = rectangle_encompasses_rectangle3d(&m_intersections.m_traversal_intersection_storage[intersection_index].intersection_bounds, &lit_projected_bounds);
				}

				if (!any_shadow_casting && !any_lit)
				{
					any_shadow_casting |= rectangle_intersects_rectangle3d(&shadow_casting_projected_bounds, &m_intersections.m_traversal_intersection_storage[intersection_index].intersection_bounds);
				}

				found = any_lit && *fully_contained;
			}
		}

		any_shadow_casting |= any_lit;
		visible = any_lit || any_shadow_casting;
	}

	*lit = any_lit;
	*shadow_casting = any_shadow_casting;

	profile_exit(profile_section_visibility_intersection);

	return visible;
}

void c_visibility_collection::light_try_and_add_to_collection(long light_index, long region_cluster_index, bool force_visible)
{
	if (light_potentially_visible(light_index) && light_unmarked(light_index))
	{
		bool sphere_visible = true;

		if (!force_visible)
		{
			real_point3d center;
			real radius;
			bool fully_contained = false;

			light_get_bounding_sphere(light_index, &center, &radius);

			if (m_collection_shape == _visibility_collection_shape_projections)
			{
				sphere_visible = visibility_region_test_sphere(m_region, region_cluster_index, &center, radius, &fully_contained);
			}
			else if (m_collection_shape == _visibility_collection_shape_sphere)
			{
				sphere_visible = point_in_sphere(&m_sphere_center, &center, m_sphere_radius + radius);
			}
			else
			{
				match_assert(THIS_FILE, 589, m_collection_shape==_visibility_collection_shape_pvs);
			}
		}

		if (sphere_visible || TEST_BIT(m_flags, _visibility_collection_use_pvs_visibility_bit))
		{
			if (m_lights->add_to_collection(light_index, get_collection_flags(false, false, false, false, false, false, false), NULL, NONE))
			{
				light_mark(light_index);
			}
		}
	}
}

unsigned short c_visibility_collection::get_collection_flags(bool lit, bool shadow_casting, bool in_planar_fog, bool sky, bool fully_contained, bool in_near, bool in_far)
{
	short flags = 0;

	flags |= lit ? FLAG(_visible_item_lit_bit) : 0;
	flags |= shadow_casting ? FLAG(_visible_item_shadow_casting_bit) : 0;
	flags |= in_planar_fog ? FLAG(_visible_item_in_planar_fog_bit) : 0;
	flags |= fully_contained ? FLAG(_visible_item_fully_visible_bit) : 0;
	flags |= sky ? FLAG(_visible_item_sky_bit) : 0;
	flags |= in_near ? FLAG(_visible_item_in_near_bit) : 0;
	flags |= in_far ? FLAG(_visible_item_in_far_bit) : 0;

	return flags;
}

e_collection_shape c_visibility_collection::prepare_collection_for_build(long flags, e_collection_type collection_type, visibility_projection const *projections, long projection_count, long initial_cluster_reference, c_visibility_collection *intersection_collection, real_point3d const *sphere_center, real sphere_radius, bool depth_of_field, real focus_distance)
{
	match_assert(THIS_FILE, 637, sphere_center);

	scenario_location_from_cluster(&m_location, initial_cluster_reference);

	m_collection_type = collection_type;
	m_flags = flags;
	m_projection_count = (short)projection_count;
	m_sphere_center = *sphere_center;
	m_sphere_radius = sphere_radius;
	m_focus_distance = focus_distance;
	SET_FLAG(m_flags, _visibility_collection_depth_of_field_bit, depth_of_field);

	if (depth_of_field)
	{
		m_focus_plane = projections->near_plane;
		m_focus_plane.d += m_focus_distance;
	}

	if (projections != m_region->projections)
	{
		csmemcpy(m_region->projections, projections, projection_count * sizeof(visibility_projection));
	}

	m_region->projection_count = (short)projection_count;

	if (initial_cluster_reference == NONE)
	{
		scenario_location_from_point(&m_location, sphere_center);
	}

	m_intersection_collection = intersection_collection;

	if (m_intersection_collection)
	{
		SET_FLAG(m_flags, _visibility_collection_using_region_intersection_bit, true);
		m_intersections.m_intersection_count = 0;
		m_intersections.m_intersection_counts.set_all(0);
		/* an original bug: new_visibility_compute_volume_intersections looks for NONE to set the first index, so it stays 0 and
		   every projection but the first tests the wrong intersections */
		m_intersections.m_first_intersection_indices.set_all(0);
	}

	bool force_use_pvs = false;
	force_use_pvs = debug_pvs;

	if (m_collection_type == _visibility_collection_type_camera && (TEST_BIT(m_flags, _visibility_collection_use_pvs_visibility_bit) || force_use_pvs))
	{
		m_collection_shape = _visibility_collection_shape_pvs;
	}
	else if (projection_count == 0 || (sphere_radius < k_mimimum_use_frustum_visibility_traversal_size && !TEST_BIT(m_flags, _visibility_collection_force_frustum_visibility_bit)))
	{
		m_collection_shape = _visibility_collection_shape_sphere;
	}
	else
	{
		m_collection_shape = _visibility_collection_shape_projections;
	}

	return m_collection_shape;
}

void c_visibility_collection::setup_projections_region(visibility_projection const *projections, long projection_count)
{
	match_assert(THIS_FILE, 708, projections);
	match_assert(THIS_FILE, 709, projection_count>0 && projection_count<=m_maximums.k_collection_number_of_projections);

	visibility_build_region_from_projections(projection_count, projections, m_location.cluster_index, TEST_BIT(m_flags, _visibility_collection_ignore_portal_volumes_bit), m_collection_type == _visibility_collection_type_camera, m_region);

	if (m_intersection_collection)
	{
		intersect_light_region_with_camera_region(m_region, m_intersection_collection->get_region(), &m_intersections);
	}
}

void c_visibility_collection::setup_sphere_region()
{
	c_static_array<short, MAXIMUM_CLUSTERS_PER_STRUCTURE> sphere_cluster_indices;

	m_region->cluster_count = structure_clusters_in_sphere(m_location.cluster_index, &m_sphere_center, m_sphere_radius, (short)sphere_cluster_indices.get_count(), sphere_cluster_indices.get_elements(), NULL);

	for (long cluster_index = 0; cluster_index < m_region->cluster_count; cluster_index++)
	{
		struct visibility_cluster *visibility_cluster = (struct visibility_cluster *)visibility_region_get_cluster(m_region, cluster_index);

		visibility_cluster->cluster_index = sphere_cluster_indices[cluster_index];
		visibility_cluster->volume_counts[0] = 0;

		match_assert(THIS_FILE, 747, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION);

		m_region->cluster_remap_table[cluster_index] = cluster_index;
	}

	qsort_4byte(m_region->cluster_remap_table, m_region->cluster_count, (sort_4byte_compare_function)compare_region_cluster_indices, m_region);
}

void c_visibility_collection::setup_pvs_region(visibility_projection const *useless_projection, long initial_cluster_reference)
{
	match_assert(THIS_FILE, 760, useless_projection);

	visibility_build_region_from_pvs(useless_projection, initial_cluster_reference, m_region);
}

bool c_visibility_collection::sphere_is_visible(real_point3d *center, real radius, c_index_collection *intersection_items, long item_index, short region_cluster_index, bool force_visible, bool *fully_contained, bool *lit, bool *shadow_casting)
{
	bool sphere_visible = true;

	match_assert(THIS_FILE, 777, center && fully_contained && lit && shadow_casting);

	*lit = true;
	*shadow_casting = true;
	*fully_contained = false;

	if (m_collection_shape == _visibility_collection_shape_projections)
	{
		if (!force_visible)
		{
			sphere_visible = visibility_region_test_sphere(m_region, region_cluster_index, center, radius, fully_contained);
		}
		else
		{
			sphere_visible = true;
		}

		if (sphere_visible && !*fully_contained && get_collection_type() == _visibility_collection_type_camera && radius <= k_maximum_always_fully_contained_radius)
		{
			*fully_contained = true;
		}
	}
	else if (m_collection_shape == _visibility_collection_shape_sphere)
	{
		sphere_visible = point_in_sphere(&m_sphere_center, center, m_sphere_radius + radius);

		if (sphere_visible)
		{
			real dist = distance3d(center, &m_sphere_center);

			*fully_contained = dist + radius <= m_sphere_radius;
		}
	}

	if (sphere_visible && lit && intersection_items && TEST_BIT(m_flags, _visibility_collection_using_region_intersection_bit))
	{
		long intersection_item_index = intersection_items->contains_index(item_index);

		*shadow_casting = intersection_item_index != NONE;
		*lit = *shadow_casting;
	}

	return sphere_visible;
}

void c_visibility_collection::sphere_determine_depth_of_field_intersection(real_point3d *center, real radius, bool *in_near, bool *in_far)
{
	match_assert(THIS_FILE, 840, center && in_near && in_far);

	if (TEST_BIT(m_flags, _visibility_collection_depth_of_field_bit))
	{
		real distance = plane3d_distance_to_point(&m_focus_plane, center);

		*in_far = false;
		*in_near = false;

		if (distance < 0.0f)
		{
			*in_near = true;
		}

		if (distance > 0.0f)
		{
			*in_far = true;
		}

		if (fabs(distance) <= radius)
		{
			*in_far = true;
			*in_near = true;

			if (visibility_debug_dof)
			{
				render_debug_sphere(true, center, radius, global_real_argb_red);
			}
		}
		else if (visibility_debug_dof)
		{
			if (*in_near)
			{
				render_debug_sphere(true, center, radius, global_real_argb_yellow);
			}
			else
			{
				render_debug_sphere(true, center, radius, global_real_argb_green);
			}
		}
	}
	else
	{
		*in_far = true;
		*in_near = true;
	}
}

void c_visibility_collection::object_try_and_add_to_collection(long object_index, long region_cluster_index, bool in_planar_fog, bool sky)
{
	if (object_unmarked(object_index))
	{
		bool visible = false;
		bool lit = true;
		bool shadow_casting = true;
		bool fully_contained = true;
		object_datum *object = object_get(object_index);
		c_index_collection *intersection_objects = m_intersection_collection == NULL ? NULL : m_intersection_collection->m_objects;
		real_point3d *center;
		real radius;

		if (get_collection_type() == _visibility_collection_type_camera)
		{
			center = &object->object.bounding_sphere_center;
			radius = object->object.bounding_sphere_radius;
		}
		else
		{
			center = &object->object.dynamic_light_bounding_sphere_center;
			radius = object->object.dynamic_light_bounding_sphere_radius;
		}

		visible = sphere_is_visible(center, radius, intersection_objects, object_index, (short)region_cluster_index, sky, &fully_contained, &lit, &shadow_casting)
			|| TEST_BIT(m_flags, _visibility_collection_use_pvs_visibility_bit);

		if (get_collection_type() != _visibility_collection_type_camera && shadow_casting)
		{
			shadow_casting = !object->object.flags.test(_object_shadowless_bit);
		}

		if (visible)
		{
			bool in_near;
			bool in_far;

			sphere_determine_depth_of_field_intersection(center, radius, &in_near, &in_far);

			unsigned short flags = get_collection_flags(lit, shadow_casting, in_planar_fog, sky, fully_contained, in_near, in_far);
			long region_cluster_memory = NONE;
			if (!TEST_BIT(flags, _visible_item_fully_visible_bit) && object->object.flags.test(_object_is_prt_and_lightmapped_bit))
			{
				region_cluster_memory = region_cluster_memory_new((short)region_cluster_index);
			}

			if (m_objects->add_to_collection(object_index, flags, NULL, (short)region_cluster_memory))
			{
				object_mark(object_index);
			}
		}
	}
	else
	{
		long root_object_visibility_index = NONE;
		bool found = false;

		for (long index = 0; index < m_objects->get_count() && !found; index++)
		{
			found = m_objects->get_item((short)index) == object_index;
			root_object_visibility_index = index;
		}

		match_assert(THIS_FILE, 971, found);

		if (!TEST_BIT(m_objects->get_flags((short)root_object_visibility_index), _visible_item_fully_visible_bit))
		{
			short region_cluster_memory = NONE;

			region_cluster_memory = m_objects->get_region_cluster_memory_index((short)root_object_visibility_index);

			if (region_cluster_memory != NONE)
			{
				region_cluster_bitvector_add_index(region_cluster_memory, (short)region_cluster_index);
			}
		}

		if (in_planar_fog)
		{
			add_item_flag(m_objects, object_index, FLAG(_visible_item_in_planar_fog_bit));
		}

		if (sky)
		{
			add_item_flag(m_objects, object_index, FLAG(_visible_item_sky_bit));
		}
	}
}

void c_visibility_collection::add_item_flag(c_index_collection *collection, long item, long flag)
{
	for (long index = 0; index < collection->get_count(); index++)
	{
		if (collection->get_item((short)index) == item)
		{
			unsigned short flags = collection->get_flags((short)index);

			collection->set_flags((short)index, (short)(flags | flag));
			break;
		}
	}
}

unsigned long *c_visibility_collection::get_subpart_bitvector_space(long subpart_count)
{
	unsigned long *bitvector = NULL;

	if (subpart_count > 0)
	{
		bitvector = m_items.visible_subpart_bitvector;

		long max_long_size = NUMBEROF(m_items.visible_subpart_bitvector);
#ifdef OPENH2_NATIVE
		/* port: TU reserves the last word. Let the caller show the whole section if it cannot fit. */
		if (subpart_count > (max_long_size - 1) * LONG_BITS)
			return NULL;
#endif
		long subpart_long_size = BIT_VECTOR_SIZE_IN_LONGS(subpart_count);

		if (m_items.visible_subpart_bitvector_count + subpart_long_size < max_long_size)
		{
			bitvector = &m_items.visible_subpart_bitvector[m_items.visible_subpart_bitvector_count];
			m_items.visible_subpart_bitvector_count = (unsigned short)(m_items.visible_subpart_bitvector_count + subpart_long_size);
		}
		else
		{
			static bool overflowed = false;

			if (!overflowed)
			{
				error(_error_silent, "overflowed subpart bitvector space");
				overflowed = true;
			}

			match_assert(THIS_FILE, 1037, subpart_long_size<max_long_size);

			csmemset(bitvector, 0xff, subpart_long_size * sizeof(unsigned long));
		}
	}

	return bitvector;
}

long c_visibility_collection::item_flags_to_section_visibility_flags(unsigned short item_flags) const
{
	long section_flags =
		(TEST_BIT(item_flags, _visible_item_lit_bit) ? FLAG(_render_visible_section_lit_bit) : 0) |
		(TEST_BIT(item_flags, _visible_item_shadow_casting_bit) ? FLAG(_render_visible_section_shadow_casting_bit) : 0) |
		(TEST_BIT(item_flags, _visible_item_in_far_bit) ? FLAG(_render_visible_section_first_pass_bit) : 0) |
		(TEST_BIT(item_flags, _visible_item_in_near_bit) ? FLAG(_render_visible_section_second_pass_bit) : 0) |
		(TEST_BIT(item_flags, _visible_item_sky_bit) ? FLAG(_render_visible_section_sky_bit) : 0);

	if (TEST_BIT(m_flags, _visibility_collection_use_pvs_visibility_bit))
	{
		section_flags |= FLAG(_render_visible_section_visible_bit);
	}

	if (render.fog.mode == _render_fog_mode_planar)
	{
		if (render.fog.planar_fog_definition_index != NONE)
		{
			s_planar_fog_definition const *planar_fog_definition = (s_planar_fog_definition const *)tag_get(PLANAR_FOG_DEFINITION_TAG, render.fog.planar_fog_definition_index);

			if (render.fog.planar_eye_density == 0.0f &&
				!TEST_BIT(item_flags, _visible_item_in_planar_fog_bit) &&
				!TEST_BIT(planar_fog_definition->flags, _planar_fog_extend_infinitely_while_visible_bit))
			{
				SET_BIT(section_flags, _render_visible_section_no_planar_fog_bit, true);
			}
		}

		if (!render.fog.planar_separate_mode || TEST_BIT(item_flags, _visible_item_in_planar_fog_bit))
		{
			SET_BIT(section_flags, _render_visible_section_planar_fog_bit, true);
		}
	}

	return section_flags;
}

void c_visibility_collection::create_render_visible_sections_from_clusters()
{
	for (long index = 0; index < m_clusters->get_count(); index++)
	{
		long visibility_flags = item_flags_to_section_visibility_flags(m_clusters->get_flags(index));
		long cluster_index = m_clusters->get_item(index);
		short region_cluster_index = get_region_cluster_index_from_cluster_index(cluster_index);
		real_point3d center;
		real radius;
		real size_in_pixels;

		match_assert(THIS_FILE, 1101, region_cluster_index>=0 && region_cluster_index<m_region->cluster_count);

		structure_cluster_get_bounding_sphere(cluster_index, &center, &radius);
		size_in_pixels = render_projection_sphere_diameter_in_pixels(&render.projection, &center, radius);
		visibility_flags |= FLAG(_render_visible_section_has_subpart_visibilty_bit);

		render_visible_geometry_add_section(
			visibility_flags,
			NONE,
			cluster_index,
			NONE,
			0,
			NONE,
			0,
			NULL,
			region_cluster_index,
			UNSIGNED_CHAR_MAX,
			NULL,
			NONE,
			size_in_pixels,
			NONE,
			NONE,
			false,
			false,
			false,
			0.0f,
			0.0f,
			0.0f,
			0,
			global_origin3d,
			0.0f);
	}
}

void c_visibility_collection::create_render_visible_sections_from_instances()
{
	structure_bsp *structure_bsp = global_structure_bsp_get();

	for (long index = 0; index < m_instanced_geometries->get_count(); index++)
	{
		short instanced_geometry_index = m_instanced_geometries->get_item(index);
		structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, instanced_geometry_index, structure_instanced_geometry_instance);
		long visibility_flags = item_flags_to_section_visibility_flags(m_instanced_geometries->get_flags(index));
		real size_in_pixels = render_projection_sphere_diameter_in_pixels(&render.projection, &instance->world_bounding_sphere_center, instance->world_bounding_sphere_radius);
		short region_cluster_memory_index = m_instanced_geometries->get_region_cluster_memory_index(index);
		byte alpha = UNSIGNED_CHAR_MAX;

		if (instance->world_bounding_sphere_radius < 0.13f)
		{
			size_in_pixels *= 1.75f;
		}

		{
			real const start_pixels = 25.0f;
			real const end_pixels = 32.0f;
			real instance_alpha = PIN((size_in_pixels - start_pixels) / (end_pixels - start_pixels), 0.0f, 1.0f);

			alpha = (byte)(instance_alpha * 255.0f);
		}

		if (!TEST_BIT(m_instanced_geometries->get_flags(index), _visible_item_fully_visible_bit))
		{
			visibility_flags |= FLAG(_render_visible_section_has_subpart_visibilty_bit);
		}
		else
		{
			visibility_flags |= FLAG(_render_visible_section_visible_bit);
		}

		visibility_flags |= FLAG(_render_visible_section_has_region_cluster_memory_bit);
		visibility_flags |= FLAG(_render_visible_section_instanced_geometry_bit);

		if (alpha > 0)
		{
			render_visible_geometry_add_section(
				visibility_flags,
				NONE,
				0,
				NONE,
				0,
				instanced_geometry_index,
				0,
				NULL,
				region_cluster_memory_index,
				alpha,
				&instance->world_transform,
				NONE,
				size_in_pixels,
				NONE,
				NONE,
				false,
				false,
				false,
				0.0f,
				0.0f,
				0.0f,
				0,
				&instance->world_bounding_sphere_center,
				instance->world_bounding_sphere_radius);
		}
		else
		{
			m_instanced_geometries->set_flags(index, m_instanced_geometries->get_flags(index) | FLAG(_visible_item_not_rendered_bit));
		}
	}
}

void c_visibility_collection::create_render_visible_sections_from_objects(bool render_attached_objects)
{
	sort_prt_objects_to_front_of_the_list();

	bool first_person_shadow = false;
	long model_group_count = 0;

	for (long index = 0; index < m_objects->get_count(); index++)
	{
		bool first_person = create_render_visible_sections_from_object(index, first_person_shadow, &model_group_count, NONE, render_attached_objects);

		first_person_shadow = false;

		/* a light sees the first person object a second time, as the others see it */
		if (first_person && get_collection_type() == _visibility_collection_type_light)
		{
			first_person_shadow = true;
			index--;
		}
	}
}

bool c_visibility_collection::create_render_visible_sections_from_object(long index, bool first_person_shadow, long *next_model_group_index, long model_group_index, bool render_attached_objects)
{
	bool ignore_first_person = get_collection_type() == _visibility_collection_type_lightmap_shadow || first_person_shadow;
	s_object_section_creation_data creation_data;

	creation_data.object_index = m_objects->get_item(index);
	object_get_bounding_sphere(creation_data.object_index, &creation_data.object_center, &creation_data.object_radius);
	creation_data.screen_pixels = render_projection_sphere_diameter_in_pixels(&render.projection, &creation_data.object_center, creation_data.object_radius);
	creation_data.screen_pixels *= render.split_screen_lod.object_screen_pixels_scale;
	creation_data.lod_distance = distance3d(&render.camera.position, &creation_data.object_center);
	creation_data.lod_distance *= render.camera.field_of_view_scale;
	{
		byte shadow_alpha;

		render_lod_new_compute_alpha_and_shadow_alpha(creation_data.object_index, creation_data.lod_distance, &creation_data.model_alpha, &shadow_alpha);
	}
	creation_data.item_section_flags = item_flags_to_section_visibility_flags(m_objects->get_flags(index));
	creation_data.sky = TEST_BIT(m_objects->get_flags(index), _visible_item_sky_bit);
	creation_data.zsort_key = 0.0f;
	creation_data.model_group_allocated = false;
	creation_data.next_model_group_index = next_model_group_index;
	creation_data.model_group_index = model_group_index;
	creation_data.effect_shader_index = NONE;
	creation_data.effect_is_active_camouflage = false;
	creation_data.active_camouflage_amount = 0.0f;
	creation_data.effect_amount = 0.0f;
	creation_data.unknown1A4 = 0;
	creation_data.region_cluster_memory = NONE;

	if (!TEST_BIT(m_objects->get_flags(index), _visible_item_fully_visible_bit) && m_objects->get_region_cluster_memory_index(index) != NONE)
	{
		creation_data.section_flags = FLAG(_render_visible_section_has_subpart_visibilty_bit);
		creation_data.region_cluster_memory = m_objects->get_region_cluster_memory_index(index);
	}
	else
	{
		creation_data.section_flags = FLAG(_render_visible_section_visible_bit);
	}

	render_lod_new_get_model_info(creation_data.object_index, get_collection_type(), creation_data.lod_distance, creation_data.screen_pixels, &creation_data.info, &creation_data.object_center, ignore_first_person, creation_data.sky);

	creation_data.section_flags |= FLAG(_render_visible_section_has_region_cluster_memory_bit);
	creation_data.section_flags |= FLAG(_render_visible_section_object_bit);

	if (first_person_shadow)
	{
		creation_data.info.first_person = false;
		SET_BIT(creation_data.item_section_flags, _render_visible_section_lit_bit, false);
		SET_BIT(creation_data.item_section_flags, _render_visible_section_shadow_casting_bit, true);
	}
	else if (creation_data.info.first_person && get_collection_type() == _visibility_collection_type_light)
	{
		SET_BIT(creation_data.item_section_flags, _render_visible_section_shadow_casting_bit, false);
	}

	if (creation_data.model_alpha > 0)
	{
		if (!TEST_BIT(creation_data.info.effect_flags, _render_object_effect_active_camouflage_bit) || get_collection_type() == _visibility_collection_type_camera)
		{
			create_render_visible_sections_for_attached_objects(&creation_data, render_attached_objects, false, ignore_first_person);
		}
	}
	else
	{
		m_objects->set_flags(index, m_objects->get_flags(index) | FLAG(_visible_item_not_rendered_bit));
	}

	return creation_data.info.first_person;
}

void c_visibility_collection::create_render_visible_sections_for_attached_objects(s_object_section_creation_data *data, bool render_attached_objects, bool effect_pass, bool ignore_first_person)
{
	match_assert(THIS_FILE, 1347, data);

	if (data->info.render_model_count > 0)
	{
		bool active_camouflage = false;

		if (!effect_pass)
		{
			if (TEST_BIT(data->info.effect_flags, _render_object_effect_hologram_bit))
			{
				real_vector3d camera_to_object;
				s_object_section_creation_data hologram_data;

				vector_from_points3d(&m_sphere_center, &data->object_center, &camera_to_object);
				data->zsort_key = dot_product3d(&render.camera.forward, &camera_to_object);
				match_assert(THIS_FILE, 1364, valid_real(data->zsort_key));
				match_assert(THIS_FILE, 1365, valid_real_point3d(&data->object_center));

				active_camouflage = false;

				if (!data->model_group_allocated)
				{
					data->model_group_allocated = true;
					data->model_group_index = *data->next_model_group_index;
					*data->next_model_group_index = (*data->next_model_group_index)++;
					data->model_group_type = _model_group_type_hologram;
				}

				hologram_data = *data;
				hologram_data.item_section_flags = hologram_data.section_flags;
				hologram_data.section_flags = 0;
				hologram_data.effect_shader_index = hologram_data.info.effect_shader_indices[_render_object_effect_shader_hologram];
				hologram_data.effect_amount = hologram_data.info.effect_amounts[_render_object_effect_shader_hologram];
				create_render_visible_sections_for_attached_objects(&hologram_data, true, true, ignore_first_person);
			}

			if (TEST_BIT(data->info.effect_flags, _render_object_effect_active_camouflage_bit))
			{
				real_vector3d camera_to_object;
				real zsort_key;
				s_object_section_creation_data camouflage_data;

				vector_from_points3d(&m_sphere_center, &data->object_center, &camera_to_object);
				zsort_key = dot_product3d(&render.camera.forward, &camera_to_object);
				match_assert(THIS_FILE, 1397, valid_real(data->zsort_key));
				match_assert(THIS_FILE, 1398, valid_real_point3d(&data->object_center));

				active_camouflage = true;

				if (!data->model_group_allocated)
				{
					data->model_group_allocated = true;
					data->model_group_index = *data->next_model_group_index;
					*data->next_model_group_index = (*data->next_model_group_index)++;
					data->model_group_type = _model_group_type_active_camouflage;
				}

				camouflage_data = *data;
				camouflage_data.item_section_flags = data->section_flags;
				camouflage_data.section_flags = 0;
				camouflage_data.effect_shader_index = camouflage_data.info.effect_shader_indices[_render_object_effect_shader_active_camouflage];
				camouflage_data.effect_is_active_camouflage = true;
				camouflage_data.active_camouflage_amount = camouflage_data.info.effect_amounts[_render_object_effect_shader_active_camouflage];
				camouflage_data.zsort_key = zsort_key;
				create_render_visible_sections_for_attached_objects(&camouflage_data, true, true, ignore_first_person);
			}

			if (TEST_BIT(data->info.effect_flags, _render_object_effect_shield_damage_bit))
			{
				s_object_section_creation_data effect_data = *data;

				match_assert(THIS_FILE, 1431, !(TEST_BIT(effect_data.info.effect_flags, _render_object_effect_prt_bit)));

				data->info.effect_flags &= ~FLAG(_render_object_effect_shield_damage_bit);
				SET_BIT(effect_data.item_section_flags, _render_visible_section_sort_as_transparent_bit, true);
				effect_data.effect_shader_index = effect_data.info.effect_shader_indices[_render_object_effect_shader_shield_damage];
				effect_data.effect_amount = effect_data.info.effect_amounts[_render_object_effect_shader_shield_damage];
				active_camouflage = TEST_BIT(data->info.effect_flags, _render_object_effect_active_camouflage_bit);
				create_render_visible_sections_for_attached_objects(&effect_data, false, true, ignore_first_person);
			}

			if (TEST_BIT(data->info.effect_flags, _render_object_effect_overshield_bit))
			{
				s_object_section_creation_data effect_data = *data;

				data->info.effect_flags &= ~FLAG(_render_object_effect_overshield_bit);
				SET_BIT(effect_data.item_section_flags, _render_visible_section_sort_as_transparent_bit, true);
				effect_data.effect_shader_index = effect_data.info.effect_shader_indices[_render_object_effect_shader_overshield];
				effect_data.effect_amount = effect_data.info.effect_amounts[_render_object_effect_shader_overshield];
				active_camouflage = TEST_BIT(data->info.effect_flags, _render_object_effect_active_camouflage_bit);
				create_render_visible_sections_for_attached_objects(&effect_data, false, true, ignore_first_person);
			}
		}

		if (!active_camouflage)
		{
			add_object_geometry_sections_to_be_rendered(data, !render_attached_objects);
		}
	}

	if (render_attached_objects && !data->info.first_person)
	{
		s_object_section_creation_data child_data;
		object_datum *object = object_get(data->object_index);
		long child_object_index = object->object.first_child_object_index;

		while (child_object_index != NONE)
		{
			child_data = *data;
			child_data.object_index = child_object_index;

			if (child_data.model_group_type == _model_group_type_active_camouflage && object_is_multiplayer_weapon(child_object_index))
			{
				child_data.model_group_allocated = false;
				child_data.model_group_index = k_render_visible_section_model_group_none;
				child_data.model_group_type = NONE;
				child_data.effect_shader_index = NONE;
				child_data.effect_is_active_camouflage = false;
				child_data.active_camouflage_amount = 0.0f;
			}

			child_data.section_flags |= FLAG(_render_visible_section_visible_bit);
			child_data.section_flags &= ~FLAG(_render_visible_section_has_subpart_visibilty_bit);
			child_data.region_cluster_memory = NONE;

			render_lod_new_get_model_info(child_data.object_index, get_collection_type(), child_data.lod_distance, child_data.screen_pixels, &child_data.info, &child_data.object_center, ignore_first_person, child_data.sky);
			create_render_visible_sections_for_attached_objects(&child_data, true, effect_pass, ignore_first_person);

			object = object_get(child_object_index);
			child_object_index = object->object.next_object_index;
		}
	}
}

void c_visibility_collection::add_object_geometry_sections_to_be_rendered(s_object_section_creation_data *data, bool only_this_object)
{
	match_assert(THIS_FILE, 1526, data);
	match_assert(THIS_FILE, 1527, data->info.render_model_count>=0 && data->info.render_model_count<MAXIMUM_RENDER_MODELS_PER_OBJECT);

	s_object_section_creation_data temp_data;
	s_object_section_creation_data *source_data = data;

	for (long render_model_index_index = 0; render_model_index_index < data->info.render_model_count; render_model_index_index++)
	{
		data = source_data;

		if (render_model_index_index > 0 && only_this_object && data->info.render_info[render_model_index_index]->context != data->info.render_info[0]->context)
		{
			continue;
		}

		/* what is carried in multiplayer has to stay visible */
		if (data->model_group_type == _model_group_type_active_camouflage && object_is_multiplayer_weapon(data->info.render_info[render_model_index_index]->context))
		{
			temp_data = *data;
			temp_data.model_group_allocated = false;
			temp_data.model_group_index = k_render_visible_section_model_group_none;
			temp_data.model_group_type = NONE;
			temp_data.effect_shader_index = NONE;
			temp_data.effect_is_active_camouflage = false;
			temp_data.active_camouflage_amount = 0.0f;
			data = &temp_data;
		}

		long model_flags =
			(data->info.first_person_scale_hack[render_model_index_index] ? FLAG(_render_visible_section_first_person_scale_hack_bit) : 0) |
			(data->info.first_person ? FLAG(_render_visible_section_first_person_bit) : 0) |
			(TEST_BIT(data->info.effect_flags, _render_object_effect_prt_bit) ? FLAG(_render_visible_section_prt_bit) : 0) |
			(TEST_BIT(data->info.effect_flags, _render_object_effect_sort_as_transparent_bit) ? FLAG(_render_visible_section_sort_as_transparent_bit) : 0);
		long visibility_flags = data->item_section_flags | data->section_flags | model_flags;

		match_assert(THIS_FILE, 1561, data->info.first_person || !data->info.first_person_scale_hack[render_model_index_index]);
		match_assert(THIS_FILE, 1562, data->info.region_count[render_model_index_index]>=0 && data->info.region_count[render_model_index_index]<=MAXIMUM_REGIONS_PER_MODEL);

		for (long region_index = 0; region_index < data->info.region_count[render_model_index_index]; region_index++)
		{
			long section_index = data->info.region_section_indices[render_model_index_index][region_index] != UNSIGNED_CHAR_MAX ? data->info.region_section_indices[render_model_index_index][region_index] : NONE;
			bool model_group_merge_nothing = false;
			bool model_group_merge_everything = false;

			if (TEST_BIT(data->info.effect_flags, _render_object_effect_active_camouflage_bit))
			{
				model_group_merge_nothing = TEST_BIT(data->info.effect_flags, _render_object_effect_merge_nothing_bit);
				model_group_merge_everything = TEST_BIT(data->info.effect_flags, _render_object_effect_merge_everything_bit);
			}

			render_visible_geometry_add_section(
				visibility_flags,
				data->info.render_model_index[render_model_index_index],
				section_index,
				data->info.skinning_memory_index[render_model_index_index],
				data->info.skinning_matrix_count[render_model_index_index],
				data->info.lightmap_object_index,
				region_index,
				data->info.render_info[render_model_index_index],
				data->region_cluster_memory,
				data->model_alpha,
				NULL,
				data->effect_shader_index,
				data->screen_pixels,
				data->model_group_index,
				data->model_group_type,
				model_group_merge_nothing,
				model_group_merge_everything,
				data->effect_is_active_camouflage,
				data->active_camouflage_amount,
				data->effect_amount,
				data->zsort_key,
				data->info.region_zsort_offset_enums[render_model_index_index][region_index],
				&data->object_center,
				data->object_radius);
		}
	}
}

void c_visibility_collection::sort_prt_objects_to_front_of_the_list()
{
	long prt_object_count = 0;

	for (long index = 0; index < m_objects->get_count(); index++)
	{
		long object_index = m_objects->get_item(index);

		if (object_index != NONE)
		{
			object_datum *object = object_get(object_index);

			if (object && object->definition_index != NONE)
			{
				object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

				if (object_definition && object_definition->object.model.index != NONE)
				{
					s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

					if (model_definition && model_definition->render_model.index != NONE)
					{
						long render_model_index = model_definition->render_model.index;

						if (render_model_index != NONE)
						{
							render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);

							if (render_model->prt_info.count > 0)
							{
								if (index != prt_object_count)
								{
									m_objects->swap_item(index, prt_object_count);
								}

								prt_object_count++;
							}
						}
					}
				}
			}
		}
	}
}

void c_visibility_collection::region_cluster_bitvector_add_index(short array_index, short region_cluster_index)
{
	match_assert(THIS_FILE, 1648, array_index>=0 && array_index<k_maximum_region_memory_items);
	match_assert(THIS_FILE, 1649, region_cluster_index>=0 && region_cluster_index<MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION);

	BIT_VECTOR_SET_FLAG(m_items.visiblity_region_cluster_memory[array_index], region_cluster_index, true);
}

unsigned long *c_visibility_collection::render_visible_geometry_region_cluster_bitvector_get(short array_index)
{
	match_assert(THIS_FILE, 1657, array_index>=0 && array_index<m_items.visiblity_region_cluster_memory_count && array_index<k_maximum_region_memory_items);

	return m_items.visiblity_region_cluster_memory[array_index];
}

long c_visibility_collection::region_cluster_memory_new(short region_cluster_index)
{
	long array_index = m_items.visiblity_region_cluster_memory_count++;

	if (array_index >= 0 && array_index < k_maximum_region_memory_items)
	{
		m_items.visiblity_region_cluster_memory[array_index][0] =
			m_items.visiblity_region_cluster_memory[array_index][1] =
			m_items.visiblity_region_cluster_memory[array_index][2] =
			m_items.visiblity_region_cluster_memory[array_index][3] = 0;
		region_cluster_bitvector_add_index(array_index, region_cluster_index);
	}
	else
	{
		static bool warned = false;

		if (!warned)
		{
			error(_error_silent, "overflowed render visible geometry region cluster array memory");
			warned = true;
		}
		m_items.visiblity_region_cluster_memory_count = k_maximum_region_memory_items;
		array_index = 0;
	}

	match_assert(THIS_FILE, 1692, array_index>=0 && array_index<k_maximum_region_memory_items);

	return array_index;
}

void c_visibility_collection::collect_structure_elements_from_regions()
{
	static profile_section profile_section_visibility_collect_structure = { "visibility_collect_structure", NONE, true };

	profile_enter(profile_section_visibility_collect_structure);

	if (!TEST_BIT(m_flags, _visibility_collection_ignore_structure_bit))
	{
		for (short region_cluster_index = 0; region_cluster_index < m_region->cluster_count; region_cluster_index++)
		{
			visibility_cluster const *visible_cluster = visibility_region_get_cluster(m_region, region_cluster_index);
			structure_bsp *structure = global_structure_bsp_get();
			structure_cluster *cluster_definition = TAG_BLOCK_GET_ELEMENT(&structure->clusters, visible_cluster->cluster_index, structure_cluster);

			match_assert(THIS_FILE, 1712, visible_cluster->cluster_index>=0 && visible_cluster->cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

			BIT_VECTOR_SET_FLAG(m_items.visible_cluster_bitvector, visible_cluster->cluster_index, true);
			m_cluster_to_region_cluster_table[visible_cluster->cluster_index] = (char)region_cluster_index;

			match_assert(THIS_FILE, 1717, get_region_cluster_index_from_cluster_index(visible_cluster->cluster_index)!=NONE);

			if (cluster_definition->section_info.total_subpart_count > 0)
			{
				real_point3d center;
				real radius;
				word flags;
				bool lit = true;
				bool shadow_casting = true;
				bool in_near;
				bool in_far;

				structure_cluster_get_bounding_sphere(visible_cluster->cluster_index, &center, &radius);
				sphere_determine_depth_of_field_intersection(&center, radius, &in_near, &in_far);

				if (m_intersection_collection
					&& TEST_BIT(m_flags, _visibility_collection_using_region_intersection_bit)
					&& m_intersection_collection->get_clusters()->contains_index(visible_cluster->cluster_index) == NONE)
				{
					continue;
				}

				flags = get_collection_flags(
					lit,
					shadow_casting,
					structure_bsp_cluster_has_planar_fog(visible_cluster->cluster_index, render.fog.planar_fog_definition_index),
					false,
					false,
					in_near,
					in_far);
				m_clusters->add_to_collection(visible_cluster->cluster_index, flags, NULL, NONE);
			}

			for (long instance_index = 0; instance_index < cluster_definition->instanced_geometry_indices.count; instance_index++)
			{
				word structure_instance_index = *TAG_BLOCK_GET_ELEMENT(&cluster_definition->instanced_geometry_indices, instance_index, word);
				structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, structure_instance_index, structure_instanced_geometry_instance);
				structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

				if (structure_instanced_geometry_unmarked(structure_instance_index))
				{
					bool fully_contained;
					bool lit;
					bool shadow_casting;
					c_index_collection *intersection_items = m_intersection_collection == NULL ? NULL : m_intersection_collection->m_instanced_geometries;

					if (definition->section_info.total_subpart_count > 0)
					{
						if (sphere_is_visible(&instance->world_bounding_sphere_center, instance->world_bounding_sphere_radius, intersection_items, structure_instance_index, region_cluster_index, false, &fully_contained, &lit, &shadow_casting)
							|| TEST_BIT(m_flags, _visibility_collection_use_pvs_visibility_bit))
						{
							short region_cluster_memory = NONE;
							bool in_near;
							bool in_far;
							word flags;

							sphere_determine_depth_of_field_intersection(&instance->world_bounding_sphere_center, instance->world_bounding_sphere_radius, &in_near, &in_far);
							flags = get_collection_flags(
								lit,
								shadow_casting,
								structure_bsp_cluster_has_planar_fog(visible_cluster->cluster_index, render.fog.planar_fog_definition_index),
								false,
								fully_contained,
								in_near,
								in_far);

							if (!TEST_BIT(flags, _visible_item_fully_visible_bit))
							{
								region_cluster_memory = region_cluster_memory_new(region_cluster_index);
							}

							if (m_instanced_geometries->add_to_collection(structure_instance_index, flags, NULL, region_cluster_memory))
							{
								structure_instanced_geometry_mark(structure_instance_index);
							}
						}
					}
				}
				else
				{
					long found_index = NONE;
					bool found = false;

					for (long visibility_instanced_geometry_index = 0; visibility_instanced_geometry_index < m_instanced_geometries->get_count() && !found; visibility_instanced_geometry_index++)
					{
						found = m_instanced_geometries->get_item(visibility_instanced_geometry_index) == structure_instance_index;
						found_index = visibility_instanced_geometry_index;
					}

					match_assert(THIS_FILE, 1793, found);

					if (!TEST_BIT(m_instanced_geometries->get_flags(found_index), _visible_item_fully_visible_bit))
					{
						short region_cluster_memory = NONE;

						region_cluster_memory = m_instanced_geometries->get_region_cluster_memory_index(found_index);
						region_cluster_bitvector_add_index(region_cluster_memory, region_cluster_index);
					}

					if (structure_bsp_cluster_has_planar_fog(visible_cluster->cluster_index, render.fog.planar_fog_definition_index))
					{
						word flags = m_instanced_geometries->get_flags(found_index);

						m_instanced_geometries->set_flags(found_index, flags | FLAG(_visible_item_in_planar_fog_bit));
					}
				}
			}
		}
	}

	profile_exit(profile_section_visibility_collect_structure);
}

void c_visibility_collection::region_collection_begin()
{
	if (m_valid)
	{
		return;
	}

	m_valid = false;
	m_clusters->clear_collection();
	m_lights->clear_collection();
	m_objects->clear_collection();
	m_instanced_geometries->clear_collection();
	csmemset(m_items.visible_cluster_bitvector, 0, sizeof(m_items.visible_cluster_bitvector));

	match_assert(THIS_FILE, 1838, m_items.visible_subpart_bitvector_count>=0 && m_items.visible_subpart_bitvector_count<BIT_VECTOR_SIZE_IN_LONGS(k_subpart_bitvector_size_in_bits));

	csmemset(m_items.visible_subpart_bitvector, 0, m_items.visible_subpart_bitvector_count * sizeof(unsigned long));
	m_items.visible_subpart_bitvector_count = 0;
	m_items.visiblity_region_cluster_memory_count = 0;
	m_cluster_to_region_cluster_table.set_all(NONE);
}

void c_visibility_collection::region_collection_end()
{
	if (m_reusable)
	{
		m_valid = true;
	}
}

static bool compare_region_cluster_indices(long cluster_a_index, long cluster_b_index, s_visibility_region const *region)
{
	visibility_cluster const *cluster_a = visibility_region_get_cluster(region, cluster_a_index);
	visibility_cluster const *cluster_b = visibility_region_get_cluster(region, cluster_b_index);

	return cluster_a->cluster_index > cluster_b->cluster_index;
}

void c_visibility_collection::allocate_collection(collection_maximums *maximums, s_visibility_region *region)
{
	m_region = region;
	m_maximums = *maximums;

	match_assert(THIS_FILE, 1903, m_maximums.k_collection_maximum_clusters>=0 && m_maximums.k_collection_maximum_clusters<=CHAR_MAX+1);

	m_clusters = new c_index_collection(m_maximums.k_collection_maximum_clusters);
	m_objects = new c_index_collection(m_maximums.k_collection_maximum_objects);
	m_instanced_geometries = new c_index_collection(m_maximums.k_collection_maximum_geometry_instances);
	m_lights = NULL;
	if (m_maximums.k_collection_maximum_lights)
	{
		m_lights = new c_index_collection(m_maximums.k_collection_maximum_lights);
	}

	m_items.visible_subpart_bitvector_count = 0;
	m_items.visiblity_region_cluster_memory_count = 0;
	m_reusable = false;
	m_valid = false;

	m_intersections.m_traversal_intersection_storage = NULL;
	if (m_maximums.k_collection_maximum_region_volume_intersections)
	{
		m_intersections.m_traversal_intersection_storage = new visibility_volume_intersection[m_maximums.k_collection_maximum_region_volume_intersections];
	}
}

void c_visibility_collection::deallocate_collection()
{
	delete m_clusters;
	m_clusters = NULL;
	delete m_lights;
	m_lights = NULL;
	delete m_objects;
	m_objects = NULL;
	delete m_instanced_geometries;
	m_instanced_geometries = NULL;
	delete[] m_intersections.m_traversal_intersection_storage;
	m_intersections.m_traversal_intersection_storage = NULL;
}

static bool object_is_multiplayer_weapon(long object_index)
{
	bool result = false;
	object_datum *object = object_get(object_index);

	if (object->object.object_identifier.get_type() == _object_type_weapon)
	{
		weapon_definition *weapon_def = weapon_definition_get(object->definition_index);

		result = weapon_def->weapon.multiplayer_weapon_type != _weapon_multiplayer_type_none;
	}

	return result;
}
