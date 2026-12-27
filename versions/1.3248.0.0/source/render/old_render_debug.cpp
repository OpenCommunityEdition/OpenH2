#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/path_obstacle_avoidance.h"
#include "architect/architect_directories.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_palettes.h"
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "camera/observer.h"
#include "cutscene/recorded_animations.h"
#include "data_mining/data_mining.h"
#include "editor/editor_flags.h"
#include "editor/editor_render_stubs.h"
#include "effects/decals.h"
#include "game/game.h"
#include "game/players.h"
#include "hs/hs_runtime.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "main/console.h"
#include "main/main_render.h"
#include "math/color_math.h"
#include "memory/static_arrays.h"
#include "networking/online/voice_xbox.h"
#include "objects/damage.h"
#include "objects/object_lights.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_debug.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "rasterizer/rasterizer_debug.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "scenario/scenario.h"
#include "simulation/simulation.h"
#include "sound/sound_manager.h"
#ifdef TAG_BUILD
#include "structures/leaf_map.h"
#endif
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_detail_objects.h"
#include "structures/structures.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "text/draw_string.h"
#include "units/bipeds.h"
#include "units/vehicles.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_collection_collection.h"

#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\old_render_debug.cpp"

static real const k_radians_to_degrees = 57.29578f;

#define DEBUG_CAMERA_GROUND_DISTANCE 1000.0f
#define DEBUG_DECAL_SPHERE_RADIUS 0.1f
#define DEBUG_VECTOR_PALETTE_POINT_RADIUS 0.05f

#define DECAL_YAW_SCALE ((2.0f * _pi) / (2 * CHAR_MAX))
#define DECAL_PITCH_SCALE (_pi / (2 * CHAR_MAX))

/* ---------- prototypes */

void render_debug_camera(void);
static void render_debug_player(void);
void render_debug_structure(void);
void render_debug_bsp(void);
static void render_debug_input(void);
void render_debug_structure_decals(void);
void render_debug_vector_palette(void);

/* ---------- globals */

bool debug_structure_automatic = true;
bool debug_instanced_geometry_collision_geometry = true;
long debug_leaf0_index = NONE;
long debug_leaf1_index = NONE;
long debug_leaf_connection_index = NONE;
long debug_cluster_index = NONE;

bool debug_vector_palette = false;
bool debug_permanent_decals = false;
bool debug_input = false;
bool debug_bsp = false;
bool debug_structure_surface_references = false;
bool debug_instanced_geometry_vertex_counts = false;
bool debug_instanced_geometry_names = false;
bool debug_instanced_geometry_bounding_spheres = false;
bool debug_instanced_geometry = false;
bool debug_structure = false;
bool debug_player = false;
bool debug_tangent_space = false;
bool debug_camera = false;

/* ---------- code */

void render_debug_camera(void)
{
	if (debug_render_freeze)
	{
		c_visibility_collection *camera_collection = visibility_collection_get_global_camera_collection();
		s_visibility_region const *camera_region = camera_collection->get_region();
		visibility_volume const *volume = &camera_region->projections[0].volume;

		render_debug_line(true, &volume->world_vertices[_pyramid_top_left], &volume->world_vertices[_pyramid_bottom_left], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_bottom_left], &volume->world_vertices[_pyramid_bottom_right], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_bottom_right], &volume->world_vertices[_pyramid_top_right], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_top_right], &volume->world_vertices[_pyramid_top_left], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_top_left], &volume->world_vertices[_pyramid_tip], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_bottom_left], &volume->world_vertices[_pyramid_tip], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_top_right], &volume->world_vertices[_pyramid_tip], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_bottom_right], &volume->world_vertices[_pyramid_tip], global_real_argb_yellow);
	}

	if (debug_camera || debug_tangent_space)
	{
		collision_result collision;
		real_vector3d collision_vector;
		location camera_location;
		char textstring[2048];

		scenario_location_from_point(&camera_location, &render.camera.position);
		csnzprintf(textstring, sizeof(textstring), "point(%01.2f,%01.2f,%01.2f) leaf(#%d [%d]) cluster(#%d [%d])",
			render.camera.position.x, render.camera.position.y, render.camera.position.z,
			camera_location.leaf_index, render.leaf_index,
			camera_location.cluster_index, render.camera_cluster_index);

		scale_vector3d(global_down3d, DEBUG_CAMERA_GROUND_DISTANCE, &collision_vector);

		if (collision_test_vector(
			FLAG(_collision_test_structure_bit) | FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_front_facing_surfaces_bit),
			&render.camera.position, &collision_vector, NONE, NONE, &collision))
		{
			csnzappendf(textstring, sizeof(textstring),
				"\rground_point(%01.2f,%01.2f,%01.2f) facing(%01.2f, %01.2f) surface(#%d)\rheight(%01.2f)",
				collision.point.x, collision.point.y, collision.point.z,
				arctangent(render.camera.forward.j, render.camera.forward.i) * k_radians_to_degrees,
				arcsine(render.camera.forward.k) * k_radians_to_degrees,
				collision.surface_index,
				render.camera.position.z - collision.point.z);
		}

		if (render.player_window_index == 0)
		{
			status_strings("debug camera", textstring);
		}
		else
		{
			render_debug_string(textstring);
		}
	}
}

bool render_debug_lost_camera(void)
{
	return render.lost_camera;
}

void render_debug_structure(void)
{
	bool lost_camera = render_debug_lost_camera();

	if (debug_structure_surface_references)
	{
		structure_bsp *structure = global_structure_bsp_get();
		long leaf_index;

		for (leaf_index = 0; leaf_index < structure->leaves.count; leaf_index++)
		{
			structure_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 315, structure)->leaves, leaf_index, structure_leaf);
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 316, structure)->clusters, leaf->cluster_index, structure_cluster);

			if (structure_bsp_cluster_data_available(cluster))
			{
				structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);

				for (long surface_reference_index = 0; surface_reference_index < leaf->surface_reference_count; surface_reference_index++)
				{
					structure_surface_reference const *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 325, structure)->surface_references, leaf->first_surface_reference_index + surface_reference_index, structure_surface_reference);
					real_point3d triangle_points[3];
					word const *indices;
					bool triangle_valid;
					long vertex_index;

					match_assert(THIS_FILE, 389, reference);
					indices = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.indices, reference->strip_index, word);
					triangle_valid = false;

					if (cluster_data->section.raw_vertices.count > 0)
					{
						for (vertex_index = 0; vertex_index < 3; vertex_index++)
						{
#ifdef TAG_BUILD
							triangle_points[vertex_index] = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.raw_vertices, indices[vertex_index], geometry_vertex)->point.position;
#else
							triangle_points[vertex_index] = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.raw_vertices, indices[vertex_index], geometry_raw_vertex)->position;
#endif
						}

						triangle_valid = true;
					}
					else
					{
						triangle_valid = true;

						for (vertex_index = 0; vertex_index < 3; vertex_index++)
						{
							triangle_valid = triangle_valid && rasterizer_debug_get_cluster_vertex_position(cluster_data, indices[vertex_index], &triangle_points[vertex_index]);
						}
					}

					if (triangle_valid)
					{
						real_argb_color color_storage;

						render_debug_triangle(true, &triangle_points[0], &triangle_points[1], &triangle_points[2], render_debug_unique_color(leaf_index, &color_storage));
					}
				}
			}
		}
	}

	if (debug_structure || (debug_structure_automatic && lost_camera))
	{
		collision_bsp const *bsp = global_collision_bsp_get();

		for (long edge_index = 0; edge_index < bsp->edges.count; edge_index++)
		{
			collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);
			collision_vertex const *v0 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[0], collision_vertex);
			collision_vertex const *v1 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[1], collision_vertex);

			render_debug_line_unclipped(true, &v0->point, &v1->point, global_real_argb_green);
		}

		render_debug_box_outline(true, &global_structure_bsp_get()->world_bounds, global_real_argb_red);

		for (long surface_index = 0; surface_index < bsp->surfaces.count; surface_index++)
		{
			collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);

			if (TEST_FLAG(surface->flags, _collision_surface_invisible_bit))
			{
				real_argb_color transparent_red = { 0.25f, 1.0f, 0.0f, 0.0f };
				real_point3d points[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
				long point_count = collision_surface_polygon(bsp, surface_index, points);

				render_debug_polygon(points, (short)point_count, &transparent_red);
			}
		}
	}

	if (debug_instanced_geometry)
	{
		structure_bsp const *structure = global_structure_bsp_get();

		for (long instance_index = 0; instance_index < structure->instanced_geometry_instances.count; instance_index++)
		{
			structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance);
			structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);

			if (debug_instanced_geometry_bounding_spheres)
			{
				render_debug_sphere(true, &instanced_geometry_instance->world_bounding_sphere_center, instanced_geometry_instance->world_bounding_sphere_radius, global_real_argb_blue);
			}

			if (debug_instanced_geometry_names)
			{
				c_static_string<128> name_string;

				name_string.print("%s (#%d def #%d)", string_id_get_string_const(instanced_geometry_instance->name), instance_index, instanced_geometry_instance->definition_block_index);
				render_debug_string_at_point(&instanced_geometry_instance->world_bounding_sphere_center, name_string, global_real_argb_blue);
			}

			if (debug_instanced_geometry_vertex_counts)
			{
				match_assert(THIS_FILE, 479, instanced_geometry_definition);

				real_point3d vertex_count_position;
				c_static_string<16> vertex_count_string;

				vertex_count_position = instanced_geometry_instance->world_bounding_sphere_center;
				vertex_count_position.z += instanced_geometry_instance->world_bounding_sphere_radius;
				vertex_count_string.print("v%d", instanced_geometry_definition->section_info.total_vertex_count);
				render_debug_string_at_point(&vertex_count_position, vertex_count_string, global_real_argb_blue);
			}

			if (debug_instanced_geometry_collision_geometry)
			{
				match_assert(THIS_FILE, 491, instanced_geometry_definition);

				for (long edge_index = 0; edge_index < instanced_geometry_definition->bsp.edges.count; edge_index++)
				{
					collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp.edges, edge_index, collision_edge);
					collision_vertex const *v0 = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp.vertices, edge->vertex_indices[0], collision_vertex);
					collision_vertex const *v1 = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp.vertices, edge->vertex_indices[1], collision_vertex);
					real_point3d p0;
					real_point3d p1;

					matrix4x3_transform_point(&instanced_geometry_instance->world_transform, &v0->point, &p0);
					matrix4x3_transform_point(&instanced_geometry_instance->world_transform, &v1->point, &p1);
					render_debug_line_unclipped(true, &p0, &p1, global_real_argb_blue);
				}

				for (long surface_index = 0; surface_index < instanced_geometry_definition->bsp.surfaces.count; surface_index++)
				{
					collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp.surfaces, surface_index, collision_surface);

					if (TEST_FLAG(surface->flags, _collision_surface_invisible_bit))
					{
						real_argb_color transparent_red = { 0.25f, 1.0f, 0.0f, 0.0f };
						real_point3d points[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
						long point_count = collision_surface_polygon(&instanced_geometry_definition->bsp, surface_index, points);

						matrix4x3_transform_points(&instanced_geometry_instance->world_transform, point_count, points, points);
						render_debug_polygon(points, (short)point_count, &transparent_red);
					}
				}
			}
		}
	}

#ifdef TAG_BUILD
	{
		structure_bsp const *structure = global_structure_bsp_get();

		if (debug_leaf0_index >= 0 && debug_leaf0_index < structure->leaf_map.leaves.count &&
			debug_leaf1_index >= 0 && debug_leaf1_index < structure->leaf_map.leaves.count)
		{
			render_debug_leaf_path(&structure->leaf_map, debug_leaf0_index, debug_leaf1_index);
		}
		else if (debug_leaf0_index >= 0 && debug_leaf0_index < structure->leaf_map.leaves.count)
		{
			render_debug_leaf(&structure->leaf_map, debug_leaf0_index, false, false, true, true);
		}
		else if (debug_leaf1_index >= 0 && debug_leaf1_index < structure->leaf_map.leaves.count)
		{
			render_debug_leaf(&structure->leaf_map, debug_leaf1_index, true, true, false, false);
		}

		if (debug_leaf_connection_index >= 0 && debug_leaf_connection_index < structure->leaf_map.connections.count)
		{
			render_debug_leaf_connection(&structure->leaf_map, debug_leaf_connection_index, true, true);
		}

		if (debug_cluster_index >= 0 && debug_cluster_index < structure->clusters.count)
		{
			long leaf_index;

			for (leaf_index = 0; leaf_index < structure->leaf_map.leaves.count; leaf_index++)
			{
				structure_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 493, structure)->leaves, leaf_index, structure_leaf);

				if (leaf->cluster_index == debug_cluster_index)
				{
					render_debug_leaf(&structure->leaf_map, leaf_index, true, false, true, true);
				}
			}
		}
	}
#endif
}

void render_debug_structure_decals(void)
{
	if (debug_permanent_decals)
	{
		structure_bsp *structure = global_structure_bsp_get();
		long structure_decal_index;

		for (structure_decal_index = 0; structure_decal_index < structure->runtime_decals.count; structure_decal_index++)
		{
			collision_result collision;
			structure_runtime_decal const *decal = structure_bsp_get_runtime_decal(structure, structure_decal_index);
			long decal_definition_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 679, global_scenario_get())->decal_palette, decal->palette_index, scenario_decal_palette_entry)->reference.index;
			long cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&decal->position));
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 616, structure)->clusters, cluster_index, structure_cluster);
			real_vector3d direction;

			{
				real_euler_angles2d angles;

				angles.yaw = decal->yaw * DECAL_YAW_SCALE;
				angles.pitch = decal->pitch * DECAL_PITCH_SCALE;
				vector3d_from_euler_angles2d(&direction, &angles);
			}

			if (collision_test_vector(_collision_test_environment_flags, &decal->position, &direction, NONE, NONE, &collision))
			{
				if (cluster->first_runtime_decal_index != NONE && structure_decal_index - cluster->first_runtime_decal_index < cluster->runtime_decal_count)
				{
					render_debug_sphere(true, &collision.point, DEBUG_DECAL_SPHERE_RADIUS, global_real_argb_yellow);
				}
				else
				{
					render_debug_sphere(true, &collision.point, DEBUG_DECAL_SPHERE_RADIUS, global_real_argb_orange);
				}
			}
			else
			{
				render_debug_sphere(true, &decal->position, DEBUG_DECAL_SPHERE_RADIUS, global_real_argb_red);
			}

			render_debug_string_at_point(&decal->position, tag_name_strip_path(tag_get_name(decal_definition_index)), global_real_argb_green);
		}
	}
}

void render_debug_vector_palette(void)
{
	if (debug_vector_palette)
	{
		real_point3d palette_center = *global_origin3d;

		if (render.user_index != NONE)
		{
			long unit_index = player_get_unit_index_from_user_index(render.user_index);

			if (unit_index != NONE)
			{
				unit_datum const *unit = unit_get(unit_index);
				real_point3d player_position;

				object_get_origin(unit_index, &player_position);
				point_from_line3d(&player_position, &unit->object.forward, 1.0f, &palette_center);
			}
		}

		for (long index = 0; index < k_entries_in_palette_count; index++)
		{
			real_argb_color color;
			real_vector3d normal;
			real_point3d endpoint;

			normal.i = 2.0f * (PIXEL32_RED(global_vector_palette[index]) / 255.0f) - 1.0f;
			normal.j = 2.0f * (PIXEL32_GREEN(global_vector_palette[index]) / 255.0f) - 1.0f;
			normal.k = 2.0f * (PIXEL32_BLUE(global_vector_palette[index]) / 255.0f) - 1.0f;
			normalize3d(&normal);

			color.alpha = 1.0f;
			color.red = PIXEL32_RED(global_vector_palette[index]) / 255.0f;
			color.green = PIXEL32_GREEN(global_vector_palette[index]) / 255.0f;
			color.blue = PIXEL32_BLUE(global_vector_palette[index]) / 255.0f;

			point_from_line3d(&palette_center, &normal, 1.0f, &endpoint);
			render_debug_point(true, &endpoint, DEBUG_VECTOR_PALETTE_POINT_RADIUS, &color);
		}
	}
}

void render_debug_clients(void)
{
	geometry_cache_debug_render();
	texture_cache_debug_render();
	sound_cache_debug_render();
	sound_debug_render();
	file_activity_debug_render();

	if (game_in_progress())
	{
		render_debug_camera_projection();
		render_debug_objects();
		render_debug_object_damage();
		render_debug_scripting();
		render_debug_trigger_volumes();
#ifdef DEBUG
		render_debug_recording();
#endif
		render_debug_detail_objects();
#ifndef TAG_BUILD
		render_debug_obstacle_path();
#endif
		render_debug_fog_planes();
		render_debug_decals();
		render_debug_player();
		render_debug_camera();
		render_debug_structure();
		render_debug_bsp();
		render_debug_input();
		render_debug_structure_decals();
		render_debug_vector_palette();
#ifndef TAG_BUILD
		ai_debug_render();
		ai_profile_render();
#endif
		collision_debug_render();
		havok_debug_render();
		collision_log_render();
		game_pvs_debug_render();
		players_debug_render();
#ifndef TAG_BUILD
		simulation_debug_render();
#endif
		object_lights_debug_render();
#ifndef TAG_BUILD
		voice_render();
#endif
		debug_render_observer();
		render_debug_scenario_comments();
	}

	editor_render_debug();
}

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

void render_debug_bsp(void)
{
	if (debug_bsp)
	{
		short plane_count = 0;
		long plane_indices[MAXIMUM_BSP3D_DEPTH];

		{
			bsp3d const *bsp = global_bsp3d_get();
			long child_index = 0;
			char textstring[2048];

			csstrnzcpy(textstring, " node plane\r", sizeof(textstring));

			do
			{
				bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, child_index & k_bsp3d_child_index_mask, bsp3d_node);
				real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->planes, node->plane_index, real_plane3d);
				bool above = plane3d_distance_to_point(plane, &render.camera.position) >= 0.0f;

				match_assert(THIS_FILE, 592, plane_count<MAXIMUM_BSP3D_DEPTH);
				plane_indices[plane_count++] = node->plane_index;
				csnzappendf(textstring, sizeof(textstring), "%5d %5d %c|n", child_index & k_bsp3d_child_index_mask, node->plane_index, above ? '+' : '-');
				child_index = node->get_child_index(above);
			}
			while (!(child_index & k_bsp3d_leaf_flag));

			if (child_index != NONE)
			{
				csnzappendf(textstring, sizeof(textstring), " leaf %5d", child_index & k_bsp3d_child_index_mask);
			}
			else
			{
				csstrnzcat(textstring, "solid", sizeof(textstring));
			}

			render_debug_string(textstring);
		}

		if (input_key_frames_down(_key_b) > 0)
		{
			FILE *file = NULL;
			c_report_directory directory;

			fopen_s(&file, directory.get_path("debug_bsp.txt"), "w");
			if (file)
			{
				fprintf(file, "%d\r", plane_count);

				for (short plane_index = 0; plane_index < plane_count; plane_index++)
				{
					fprintf(file, "%d\r", plane_indices[plane_index]);
				}

				fclose(file);
			}
		}
	}
}

static void render_debug_player(void)
{
	if (debug_player && render.user_index != NONE)
	{
		long unit_index = player_get_unit_index_from_user_index(render.user_index);

		{
			biped_datum *biped = biped_try_and_get(unit_index);

			if (biped && biped->object.parent_object_index != NONE && biped->unit.parent_seat_index != NONE)
			{
				unit_index = biped->object.parent_object_index;
			}
		}

		{
			vehicle_datum *vehicle = vehicle_try_and_get(unit_index);

			if (vehicle)
			{
				char string[1025];

				csnzprintf(string, sizeof(string), "speed %5f\rslide %5f\rturn  %5f", vehicle->vehicle.speed, vehicle->vehicle.slide, vehicle->vehicle.turn);
				render_debug_string(string);
			}
		}
	}
}

static void render_debug_input(void)
{
	if (debug_input)
	{
		char temp[512];
		short tab_stops[] = { 200, 400, 550 };

		draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));
		input_get_raw_data_string(temp, sizeof(temp) - 1);
		render_debug_string(temp);
	}
}

long render_debug_structure_get_surface_count(void)
{
	return global_collision_bsp_get()->surfaces.count;
}

long render_debug_structure_get_surface(long surface_index, real_point3d *points, long maxPointsNmb, bool *visible)
{
	collision_bsp const *bsp = global_collision_bsp_get();

	match_assert(THIS_FILE, 313, surface_index < bsp->surfaces.count);
	match_assert(THIS_FILE, 314, maxPointsNmb >= MAXIMUM_VERTICES_PER_COLLISION_SURFACE);

	collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
	*visible = !TEST_FLAG(surface->flags, _collision_surface_invisible_bit);
	return collision_surface_polygon(bsp, surface_index, points);
}

long render_debug_structure_get_instanced_surface(long instance_index, long surface_index, real_point3d *points, long maxPointsNmb, bool *visible)
{
	match_assert(THIS_FILE, 345, maxPointsNmb >= MAXIMUM_VERTICES_PER_COLLISION_SURFACE);

	structure_bsp const *structure = global_structure_bsp_get();
	structure_instanced_geometry_instance const *instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance);
	structure_instanced_geometry_definition const *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);
	collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&definition->bsp.surfaces, surface_index, collision_surface);

	*visible = !TEST_FLAG(surface->flags, _collision_surface_invisible_bit);
	long point_count = collision_surface_polygon(&definition->bsp, surface_index, points);
	matrix4x3_transform_points(&instance->world_transform, point_count, points, points);

	return point_count;
}
