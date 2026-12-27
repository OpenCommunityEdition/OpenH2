/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/players.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_debug.h"
#include "physics/collision_features.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok_debug.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\physics\\collision_debug.cpp"

enum
{
	COLLISION_DEBUG_SPRAY_ROWS = 30,
	COLLISION_DEBUG_SPRAY_COLUMNS = 40,
	COLLISION_DEBUG_SPRAY_COUNT = COLLISION_DEBUG_SPRAY_ROWS * COLLISION_DEBUG_SPRAY_COLUMNS,

	MAXIMUM_COLLISION_DEBUG_MOVE_COLLISIONS = 14,

	NUMBER_OF_COLLISION_DEBUG_CUBE_VERTICES = 8
};

enum e_collision_debug_status_lines
{
	_collision_debug_status_line_type = 0,
	_collision_debug_status_line_material_name,
	_collision_debug_status_line_plane,
	_collision_debug_status_line_surface,
	_collision_debug_status_line_collision_point,
	_collision_debug_status_line_collision_plane,
	_collision_debug_status_line_collision_slope,
	_collision_debug_status_line_collision_steepest_slope,
	_collision_debug_status_line_collision_distance,
	k_collision_debug_status_lines_count
};

/* ---------- globals */

bool collision_debug_flag_structure = true;
bool collision_debug_flag_media = true;
bool collision_debug_flag_instanced_geometry = true;
bool collision_debug_flag_objects = true;
bool collision_debug_flag_front_facing_surfaces = true;
bool collision_debug_flag_ignore_invisible_surfaces = true;
real collision_debug_length = 100.0f;
long collision_debug_ignore_object_index = NONE;

real_vector3d collision_debug_vector = { 0.0f, 0.0f, 0.0f };
real_point3d collision_debug_point = { 0.0f, 0.0f, 0.0f };
bool collision_debug_repeat = false;
bool collision_debug_flag_try_to_keep_location_valid = false;
bool collision_debug_flag_allow_early_out = false;
bool collision_debug_flag_ignore_breakable_surfaces = false;
bool collision_debug_flag_ignore_two_sided_surfaces = false;
bool collision_debug_flag_back_facing_surfaces = false;
bool collision_debug_flag_ignore_passthrough_bipeds = false;
bool collision_debug_flag_ignore_dead_bipeds = false;
bool collision_debug_flag_ignore_cinematic_objects = false;
bool collision_debug_flag_ignore_nonpathfindable_objects = false;
bool collision_debug_flag_ignore_child_objects = false;
bool collision_debug_flag_objects_creatures = false;
bool collision_debug_flag_objects_crates = false;
bool collision_debug_flag_objects_sound_scenery = false;
bool collision_debug_flag_objects_light_fixtures = false;
bool collision_debug_flag_objects_controls = false;
bool collision_debug_flag_objects_machines = false;
bool collision_debug_flag_objects_scenery = false;
bool collision_debug_flag_objects_projectiles = false;
bool collision_debug_flag_objects_garbage = false;
bool collision_debug_flag_objects_equipment = false;
bool collision_debug_flag_objects_weapons = false;
bool collision_debug_flag_objects_vehicles = false;
bool collision_debug_flag_objects_bipeds = false;
long collision_debug_flags = 0;
bool collision_debug_phantom_bsp = false;
bool collision_debug_features = false;
bool collision_debug_spray = false;
bool collision_debug = false;
real collision_debug_width = 0.0f;
real collision_debug_height = 0.0f;
bool g_collision_debug_status_lines_render = false;
s_status_line g_collision_debug_status_lines[k_collision_debug_status_lines_count];

static real const k_degrees_per_radian = 57.29578f;

static real_point3d collision_debug_phantom_bsp_point;
static bool collision_debug_phantom_bsp_found;

/* ---------- public code */

void collision_debug_initialize(void)
{
	status_lines_initialize(g_collision_debug_status_lines, &g_collision_debug_status_lines_render, NUMBEROF(g_collision_debug_status_lines));
	status_lines_set_flags(g_collision_debug_status_lines, _status_line_left_justify_bit, true, NUMBEROF(g_collision_debug_status_lines));
}

void collision_debug_dispose(void)
{
}

void collision_debug_render(void)
{
	unsigned long flags;
	long ignore_object_index;
	real_point3d point;
	real_vector3d vector;

	collision_log_begin_user(THIS_FILE, 127, _collision_user_debugging);

	g_collision_debug_status_lines_render = false;

	if (collision_debug || collision_debug_spray || collision_debug_features || collision_debug_phantom_bsp)
	{
		if (collision_debug_flags)
		{
			flags = collision_debug_flags;
		}
		else
		{
			flags = 0;
			SET_BIT(flags, _collision_test_structure_bit, collision_debug_flag_structure);
			SET_BIT(flags, _collision_test_media_bit, collision_debug_flag_media);
			SET_BIT(flags, _collision_test_instanced_geometry_bit, collision_debug_flag_instanced_geometry);
			SET_BIT(flags, _collision_test_objects_bit, collision_debug_flag_objects);
			SET_BIT(flags, _collision_test_objects_bipeds_bit, collision_debug_flag_objects_bipeds);
			SET_BIT(flags, _collision_test_objects_vehicles_bit, collision_debug_flag_objects_vehicles);
			SET_BIT(flags, _collision_test_objects_weapons_bit, collision_debug_flag_objects_weapons);
			SET_BIT(flags, _collision_test_objects_equipment_bit, collision_debug_flag_objects_equipment);
			SET_BIT(flags, _collision_test_objects_garbage_bit, collision_debug_flag_objects_garbage);
			SET_BIT(flags, _collision_test_objects_projectiles_bit, collision_debug_flag_objects_projectiles);
			SET_BIT(flags, _collision_test_objects_scenery_bit, collision_debug_flag_objects_scenery);
			SET_BIT(flags, _collision_test_objects_machines_bit, collision_debug_flag_objects_machines);
			SET_BIT(flags, _collision_test_objects_controls_bit, collision_debug_flag_objects_controls);
			SET_BIT(flags, _collision_test_objects_light_fixtures_bit, collision_debug_flag_objects_light_fixtures);
			SET_BIT(flags, _collision_test_objects_sound_scenery_bit, collision_debug_flag_objects_sound_scenery);
			SET_BIT(flags, _collision_test_objects_crates_bit, collision_debug_flag_objects_crates);
			SET_BIT(flags, _collision_test_objects_creatures_bit, collision_debug_flag_objects_creatures);
			SET_BIT(flags, _collision_test_ignore_child_objects_bit, collision_debug_flag_ignore_child_objects);
			SET_BIT(flags, _collision_test_ignore_nonpathfindable_objects_bit, collision_debug_flag_ignore_nonpathfindable_objects);
			SET_BIT(flags, _collision_test_ignore_cinematic_objects_bit, collision_debug_flag_ignore_cinematic_objects);
			SET_BIT(flags, _collision_test_ignore_dead_bipeds_bit, collision_debug_flag_ignore_dead_bipeds);
			SET_BIT(flags, _collision_test_ignore_passthrough_bipeds_bit, collision_debug_flag_ignore_passthrough_bipeds);
			SET_BIT(flags, _collision_test_front_facing_surfaces_bit, collision_debug_flag_front_facing_surfaces);
			SET_BIT(flags, _collision_test_back_facing_surfaces_bit, collision_debug_flag_back_facing_surfaces);
			SET_BIT(flags, _collision_test_ignore_two_sided_surfaces_bit, collision_debug_flag_ignore_two_sided_surfaces);
			SET_BIT(flags, _collision_test_ignore_invisible_surfaces_bit, collision_debug_flag_ignore_invisible_surfaces);
			SET_BIT(flags, _collision_test_ignore_breakable_surfaces_bit, collision_debug_flag_ignore_breakable_surfaces);
			SET_BIT(flags, _collision_test_allow_early_out_bit, collision_debug_flag_allow_early_out);
			SET_BIT(flags, _collision_test_try_to_keep_location_valid_bit, collision_debug_flag_try_to_keep_location_valid);

			if (!TEST_BIT(flags, _collision_test_structure_bit) &&
				!TEST_BIT(flags, _collision_test_media_bit) &&
				!TEST_BIT(flags, _collision_test_instanced_geometry_bit) &&
				!TEST_BIT(flags, _collision_test_objects_bit))
			{
				SET_BIT(flags, _collision_test_structure_bit, true);
			}
		}

		if (!collision_debug_repeat)
		{
			collision_debug_ignore_object_index = NONE;
			if (render.user_index != NONE && director_get_perspective(render.user_index) == _director_perspective_first_person)
			{
				collision_debug_ignore_object_index = players_user_is_active(render.user_index) ?
					player_get(player_index_from_user_index(render.user_index))->unit_index : NONE;
			}
			collision_debug_point = render.camera.position;
			collision_debug_vector = render.camera.forward;
		}

		point = collision_debug_point;
		vector = collision_debug_vector;
		scale_vector3d(&vector, fabs(collision_debug_length), &vector);
		ignore_object_index = collision_debug_ignore_object_index;
	}

	if (collision_debug)
	{
		if (collision_debug_length <= 0.0f)
		{
			add_vectors3d((real_vector3d *)&point, &vector, (real_vector3d *)&point);
			if (collision_debug_width <= 0.0f)
			{
				if (collision_test_point(flags, &point, ignore_object_index, NONE))
				{
					render_debug_point(true, &point, 0.1f, global_real_argb_red);
				}
				else
				{
					render_debug_point(true, &point, 0.1f, global_real_argb_green);
				}
			}
			else
			{
				if (collision_test_sphere(flags, &point, collision_debug_width, ignore_object_index, NONE))
				{
					render_debug_sphere(true, &point, collision_debug_width, global_real_argb_red);
				}
				else
				{
					render_debug_sphere(true, &point, collision_debug_width, global_real_argb_green);
				}
			}
		}
		else if (collision_debug_width <= 0.0f)
		{
			collision_result collision;

			if (collision_test_vector(flags, &point, &vector, ignore_object_index, NONE, &collision))
			{
				collision_bsp const *bsp = NULL;
				real_matrix4x3 const *matrix = NULL;

				if (collision.type == _collision_result_structure)
				{
					bsp = global_collision_bsp_get();
				}
				else if (collision.type == _collision_result_instanced_geometry)
				{
					structure_bsp *structure = global_structure_bsp_get();
					structure_instanced_geometry_instance *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, collision.instanced_geometry_instance_index, structure_instanced_geometry_instance);
					structure_instanced_geometry_definition *geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);

					bsp = &geometry_definition->bsp;
					matrix = &instanced_geometry_instance->world_transform;
				}
				else if (collision.type == _collision_result_object)
				{
					collision_model_instance instance;

					if (collision_model_instance_new(&instance, collision.object_index))
					{
						long node_index = collision_model_get_bsp_node_index(&instance, collision.bsp_reference);

						bsp = collision_model_get_bsp(&instance, collision.bsp_reference);
						matrix = &instance.matrices[node_index];
					}
				}

				render_debug_vector(true, &point, &vector, collision.t, global_real_argb_red);
				render_debug_point(true, &collision.point, 0.125f, global_real_argb_red);
				render_debug_vector(true, &collision.point, &collision.plane.n, 0.25f, global_real_argb_red);

				if (bsp)
				{
					render_debug_collision_surface(bsp, collision.surface_index, matrix, global_real_argb_red);
				}

				if (collision.type == _collision_result_structure && TEST_BIT(collision.flags, _collision_surface_conveyor_bit))
				{
					structure_bsp *structure = global_structure_bsp_get();
					structure_collision_material *material = TAG_BLOCK_GET_ELEMENT(&structure->collision_materials, collision.material_index, structure_collision_material);
					structure_conveyor_surface *conveyor = TAG_BLOCK_GET_ELEMENT(&structure->conveyor_surfaces, material->conveyor_surface_index, structure_conveyor_surface);

					render_debug_vector(true, &collision.point, &conveyor->u, 1.0f, global_real_argb_green);
					render_debug_vector(true, &collision.point, &conveyor->v, 1.0f, global_real_argb_blue);
				}

				g_collision_debug_status_lines_render = true;

				switch (collision.type)
				{
				case _collision_result_structure:
					g_collision_debug_status_lines[_collision_debug_status_line_type].text.print("structure");
					break;
				case _collision_result_media:
					g_collision_debug_status_lines[_collision_debug_status_line_type].text.print("media plane #%d", collision.fog_plane_index);
					break;
				case _collision_result_instanced_geometry:
					g_collision_debug_status_lines[_collision_debug_status_line_type].text.print("instanced geometry #%d", collision.instanced_geometry_instance_index);
					break;
				case _collision_result_object:
					g_collision_debug_status_lines[_collision_debug_status_line_type].text.print("object #%d", collision.object_index);
					break;
				default:
					g_collision_debug_status_lines[_collision_debug_status_line_type].text.print("unknown (wtf?)");
					break;
				}

				{
					s_global_material_definition *global_material = global_get_material(collision.global_material_type);
					char material_name[128];

					csstrnzcpy(material_name, "unknown", NUMBEROF(material_name));
					if (global_material)
					{
						string_id_get_string(global_material->material_name, material_name);
					}
					g_collision_debug_status_lines[_collision_debug_status_line_material_name].text.print("%s", material_name);
				}

				if (bsp)
				{
					collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, collision.surface_index, collision_surface);

					g_collision_debug_status_lines[_collision_debug_status_line_plane].text.print("plane #%d%s",
						surface->plane_designator & k_bsp3d_plane_designator_index_mask,
						(surface->plane_designator & k_bsp3d_plane_designator_back_flag) ? " negated" : "");
					g_collision_debug_status_lines[_collision_debug_status_line_surface].text.print("surface #%d%s%s%s%s",
						collision.surface_index,
						TEST_BIT(collision.flags, _collision_surface_two_sided_bit) ? " two-sided" : "",
						TEST_BIT(collision.flags, _collision_surface_invisible_bit) ? " invisible" : "",
						TEST_BIT(collision.flags, _collision_surface_climbable_bit) ? " climbable" : "",
						TEST_BIT(collision.flags, _collision_surface_breakable_bit) ? " breakable" : "");
				}
				else
				{
					g_collision_debug_status_lines[_collision_debug_status_line_plane].text.clear();
					g_collision_debug_status_lines[_collision_debug_status_line_surface].text.clear();
				}

				g_collision_debug_status_lines[_collision_debug_status_line_collision_point].text.print("%f %f %f", collision.point.x, collision.point.y, collision.point.z);
				g_collision_debug_status_lines[_collision_debug_status_line_collision_plane].text.print("%f %f %f", collision.plane.n.i, collision.plane.n.j, collision.plane.n.k);
				g_collision_debug_status_lines[_collision_debug_status_line_collision_slope].text.print("%.0f", arccosine(MIN(collision.plane.n.k, 1.0f)) * k_degrees_per_radian);

				{
					real steepest_k = MAX(fabs(collision.plane.n.i), MAX(fabs(collision.plane.n.j), fabs(collision.plane.n.k)));

					g_collision_debug_status_lines[_collision_debug_status_line_collision_steepest_slope].text.print("%.0f", arccosine(MIN(steepest_k, 1.0f)) * k_degrees_per_radian);
				}

				g_collision_debug_status_lines[_collision_debug_status_line_collision_distance].text.print("distance %f", magnitude3d(&vector) * collision.t);
			}
			else
			{
				render_debug_line(true, &point, &collision.point, global_real_argb_green);
				render_debug_point(true, &collision.point, 0.125f, global_real_argb_green);
			}
		}
		else
		{
			real_vector3d velocity;
			real_vector3d new_velocity;
			real_point3d new_position;
			collision_plane collisions[MAXIMUM_COLLISION_DEBUG_MOVE_COLLISIONS + 2];
			real_point3d position;
			short count;

			position = point;
			velocity = vector;
			count = collision_debug_height <= 0.0f ?
				collision_move_sphere(flags, &position, &velocity, collision_debug_width, ignore_object_index, NONE, &new_position, &new_velocity, MAXIMUM_COLLISION_DEBUG_MOVE_COLLISIONS, collisions) :
				collision_move_pill(flags, &position, &velocity, collision_debug_height, collision_debug_width, ignore_object_index, NONE, &new_position, &new_velocity, MAXIMUM_COLLISION_DEBUG_MOVE_COLLISIONS, collisions);

			render_debug_vector(true, &position, &velocity, 1.0f, global_real_argb_blue);
			match_assert(THIS_FILE, 372, count<=14);

			memmove_guarded(collisions + 1, collisions, sizeof(*collisions) * count, collisions, sizeof(collisions));
			collisions[0].point = position;
			csmemset(&collisions[0].plane, 0, sizeof(collisions[0].plane));
			count += 1;
			collisions[count].point = new_position;
			csmemset(&collisions[count].plane, 0, sizeof(collisions[count].plane));
			count += 1;

			for (short index = 0; index < count; index++)
			{
				render_debug_point(true, &collisions[index].point, 0.0625f, global_real_argb_red);
				if (index > 0)
				{
					render_debug_line(true, &collisions[index - 1].point, &collisions[index].point, global_real_argb_red);
				}
				render_debug_vector(true, &collisions[index].point, &collisions[index].plane.n, 0.125f, global_real_argb_red);
			}

			render_debug_vector(true, &new_position, &new_velocity, 1.0f, global_real_argb_green);
		}
	}

	if (collision_debug_spray)
	{
		if (collision_debug_length <= 0.0f)
		{
			real const range = 0.125f;
			real const delta = 0.0625f;
			real_point3d o;
			real_point3d p;

			point_from_line3d(&render.camera.position, &render.camera.forward, 2.0f, &o);
			for (p.z = o.z - range; p.z <= o.z + range; p.z += delta)
			{
				for (p.y = o.y - range; p.y <= o.y + range; p.y += delta)
				{
					for (p.x = o.x - range; p.x <= o.x + range; p.x += delta)
					{
						render_debug_point(true, &p, delta,
							collision_test_point(flags, &p, NONE, NONE) ? global_real_argb_red : global_real_argb_green);
					}
				}
			}
		}
		else
		{
			static real_vector3d saved_normals[COLLISION_DEBUG_SPRAY_ROWS][COLLISION_DEBUG_SPRAY_COLUMNS] = { 0 };
			static real_point3d saved_points[COLLISION_DEBUG_SPRAY_ROWS][COLLISION_DEBUG_SPRAY_COLUMNS] = { 0 };
			static unsigned long saved_flags[BIT_VECTOR_SIZE_IN_LONGS(COLLISION_DEBUG_SPRAY_COUNT)] = { 0 };

			if (!collision_debug_repeat)
			{
				real_vector3d i;
				real_vector3d row_step;
				real_vector3d k;
				real_rectangle2d frustum_bounds = render.projection.projection_bounds;

				set_real_vector3d(&i, (frustum_bounds.x1 - frustum_bounds.x0) * collision_debug_length / COLLISION_DEBUG_SPRAY_COLUMNS, 0.0f, 0.0f);
				set_real_vector3d(&row_step, 0.0f, (frustum_bounds.y1 - frustum_bounds.y0) * collision_debug_length / COLLISION_DEBUG_SPRAY_ROWS, 0.0f);
				set_real_vector3d(&k, collision_debug_length * frustum_bounds.x0, collision_debug_length * frustum_bounds.y0, -collision_debug_length);

				matrix4x3_transform_vector(&render.projection.view_to_world, &i, &i);
				matrix4x3_transform_vector(&render.projection.view_to_world, &row_step, &row_step);
				matrix4x3_transform_vector(&render.projection.view_to_world, &k, &k);

				for (short y = 0; y < COLLISION_DEBUG_SPRAY_ROWS; y++)
				{
					for (short x = 0; x < COLLISION_DEBUG_SPRAY_COLUMNS; x++)
					{
						collision_result collision;
						real_vector3d v;

						v.i = x * i.i + k.i + y * row_step.i;
						v.j = x * i.j + k.j + y * row_step.j;
						v.k = x * i.k + k.k + y * row_step.k;
						if (collision_test_vector(flags, &render.camera.position, &v, ignore_object_index, NONE, &collision))
						{
							BIT_VECTOR_SET_FLAG(saved_flags, y * COLLISION_DEBUG_SPRAY_COLUMNS + x, true);
							saved_points[y][x] = collision.point;
							saved_normals[y][x] = collision.plane.n;
						}
						else
						{
							BIT_VECTOR_SET_FLAG(saved_flags, y * COLLISION_DEBUG_SPRAY_COLUMNS + x, false);
						}
					}
				}
			}

			for (short y = 0; y < COLLISION_DEBUG_SPRAY_ROWS; y++)
			{
				for (short x = 0; x < COLLISION_DEBUG_SPRAY_COLUMNS; x++)
				{
					if (BIT_VECTOR_TEST_FLAG(saved_flags, y * COLLISION_DEBUG_SPRAY_COLUMNS + x))
					{
						render_debug_point(true, &saved_points[y][x], 0.03125f, global_real_argb_red);
						render_debug_vector(true, &saved_points[y][x], &saved_normals[y][x], 0.0625f, global_real_argb_red);
					}
				}
			}
		}
	}

	if (collision_debug_features)
	{
		collision_feature_list features;
		real_point3d test_center;
		real test_radius;

		point_from_line3d(&collision_debug_point, &collision_debug_vector, 0.5f, &test_center);
		test_center.z += 0.5f * collision_debug_height;
		test_radius = 0.5f * collision_debug_length + 0.5f * collision_debug_height + collision_debug_width;
		if (collision_get_features_in_sphere(flags, &test_center, test_radius, collision_debug_height, collision_debug_width, collision_debug_ignore_object_index, NONE, &features))
		{
			render_debug_collision_features(&features);
		}
	}

	if (collision_debug_phantom_bsp)
	{
		collision_bsp_test_vector_result result;

		if (collision_bsp_test_vector(flags, global_collision_bsp_get(), k_maximum_breakable_surfaces_per_structure_bsp, breakable_surface_flags_get(NONE), &point, &vector, 1.0f, &result))
		{
			real_point3d collision_point;
			collision_feature_list features;

			point_from_line3d(&point, &vector, result.t, &collision_point);
			if (!collision_get_features_in_sphere(flags, &collision_point, 0.01f, 0.0f, 0.01f, ignore_object_index, NONE, &features))
			{
				collision_debug_phantom_bsp_found = true;
				collision_debug_phantom_bsp_point = collision_point;
			}
		}

		if (collision_debug_phantom_bsp_found)
		{
			real theta = fmod(game_ticks_to_seconds(game_time_get()) * _pi, 2.0f * _pi);
			real phi = fmod(game_ticks_to_seconds(game_time_get()) * (_pi * -0.7f), 2.0f * _pi);
			real_point3d rotated_points[NUMBER_OF_COLLISION_DEBUG_CUBE_VERTICES];
			real rho = fmod(game_ticks_to_seconds(game_time_get()) * (_pi * 1.4f), 2.0f * _pi);
			real_matrix4x3 rotation_matrix;
			static real_vector3d const cube_vectors[NUMBER_OF_COLLISION_DEBUG_CUBE_VERTICES] =
			{
				{ -1.0f, -1.0f, -1.0f },
				{ -1.0f, -1.0f, 1.0f },
				{ -1.0f, 1.0f, -1.0f },
				{ -1.0f, 1.0f, 1.0f },
				{ 1.0f, -1.0f, -1.0f },
				{ 1.0f, -1.0f, 1.0f },
				{ 1.0f, 1.0f, -1.0f },
				{ 1.0f, 1.0f, 1.0f }
			};
			short index;

			render_debug_string_at_point(&collision_debug_phantom_bsp_point, "phantom bsp", global_real_argb_pink);
			matrix4x3_rotation_from_angles(&rotation_matrix, theta, phi, rho);

			for (index = 0; index < NUMBER_OF_COLLISION_DEBUG_CUBE_VERTICES; index++)
			{
				real_vector3d cube_vector;

				matrix4x3_transform_vector(&rotation_matrix, &cube_vectors[index], &cube_vector);
				point_from_line3d(&collision_debug_phantom_bsp_point, &cube_vector, 0.15f, &rotated_points[index]);
			}

			render_debug_line(true, &rotated_points[0], &rotated_points[1], global_real_argb_pink);
			render_debug_line(true, &rotated_points[1], &rotated_points[3], global_real_argb_pink);
			render_debug_line(true, &rotated_points[3], &rotated_points[2], global_real_argb_pink);
			render_debug_line(true, &rotated_points[2], &rotated_points[0], global_real_argb_pink);
			render_debug_line(true, &rotated_points[4], &rotated_points[5], global_real_argb_pink);
			render_debug_line(true, &rotated_points[5], &rotated_points[7], global_real_argb_pink);
			render_debug_line(true, &rotated_points[7], &rotated_points[6], global_real_argb_pink);
			render_debug_line(true, &rotated_points[6], &rotated_points[4], global_real_argb_pink);
			render_debug_line(true, &rotated_points[0], &rotated_points[4], global_real_argb_pink);
			render_debug_line(true, &rotated_points[1], &rotated_points[5], global_real_argb_pink);
			render_debug_line(true, &rotated_points[2], &rotated_points[6], global_real_argb_pink);
			render_debug_line(true, &rotated_points[3], &rotated_points[7], global_real_argb_pink);
		}
	}

	collision_log_end_user(THIS_FILE, 579);
}
