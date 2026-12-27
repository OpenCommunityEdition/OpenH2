/*
AI_DEBUG.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actions.h"
#include "ai/actor_combat.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_flying_vehicle_obstacle_avoidance.h"
#include "ai/actor_moving_vehicle_directional_ground.h"
#include "ai/actor_moving_vehicle_nondirectional_flying.h"
#include "ai/actor_moving_vehicle_nondirectional_ground.h"
#include "ai/actor_perception.h"
#include "ai/actor_structures.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_orders.h"
#include "ai/ai_profile.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/behavior_misc.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/firing_positions.h"
#include "ai/joint_behavior.h"
#include "ai/path.h"
#include "ai/path_obstacle_avoidance.h"
#include "ai/path_obstacles.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/hs_scenario_definitions.h"
#include "interface/interface.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "render/old_render_debug.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/dialogue_definitions.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

#include <stdio.h>
#include <string.h>

#pragma optimize("", off)

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\ai_debug.cpp"

enum
{
#ifdef _XBOX
	MAXIMUM_PATH_DEBUG_STORAGE = 4
#else
	MAXIMUM_PATH_DEBUG_STORAGE = 1
#endif
};

/* ---------- macros */

#define DEGREES_TO_RADIANS(degrees) ((degrees) * 0.0174532925f)

/* ---------- prototypes */

static void ai_debug_path_storage_update(void);
static void ai_debug_render_all_actors(bool render_inactive);
static void ai_debug_render_squad(long squad_index);
static void ai_debug_render_actor(long actor_index, bool render_exclusive, long *pursuit_history_start_time);
static void ai_debug_render_firing_positions(long actor_index);
static void ai_debug_render_surface(structure_bsp const *structure_bsp, long surface_index, real offset, real_argb_color const *color);
static void ai_debug_highlight_unit(long unit_index, bool render_exclusive, real_argb_color const *color);
static void ai_debug_render_paths_failed(void);
static void ai_debug_render_path_storage(path_debug_storage *path);
static void ai_debug_render_path_line(real_point3d const *start_point, short step_count, path_step *steps, real_argb_color const *color);
static void ai_debug_render_path_nodes(path_state *path_state, bool bsp_access_allowed, bool render_all_nodes, bool render_polygons, bool render_costs, bool render_closest);
static void ai_debug_render_sector(pathfinding_data const *pf_data, long sector_index, real offset, real_argb_color const *color);
static void ai_debug_render_path_node(pathfinding_data const *pf_data, bool bsp_access_allowed, path_state const *state, path_node const *node, path_node const *child_node, real_point3d const *child_point, real_argb_color const *path_color, real_argb_color const *polygon_color, real_argb_color const *cost_color, real_argb_color const *attractor_distance_color, real_argb_color const *attractor_weight_color, real_argb_color const *closest_color);
static short ai_debug_lineofsight_findpoint(real_point3d const *point, short cluster_index);
static long ai_debug_lineofsight_storeray(short p0_index, short p1_index);
static void ai_debug_render_lineoffire(void);
static void ai_debug_render_ballistic_lineoffire(void);
static void ai_debug_render_lineofsight(void);
static void ai_debug_render_path(void);
static void ai_debug_select_this_actor(void);
static void ai_debug_render_aiming_validity(void);
static void ai_debug_speech_update(void);
static void ai_debug_render_speech(void);
static void ai_debug_communication_toggle_bits(long name_count, char const **names, unsigned long *flags, unsigned long vector_size, short (*lookup)(char const *name));
static void ai_debug_render_idle_look(long actor_index);
static void ai_debug_render_spatial_effects(void);
static void ai_debug_render_vehicles_enterable(void);
static void ai_debug_render_clumps(void);
static void ai_debug_render_decisions(void);
static void ai_debug_render_link_specific(void);
static void ai_debug_render_links(void);
static void ai_debug_render_sectors(void);
static void ai_debug_render_sector_bsps(void);
static void ai_debug_render_sector_link_errors(void);
static void ai_debug_render_intersection_links(void);
static void ai_debug_render_non_walkable_sectors(void);
static void ai_debug_render_orders(void);
static void ai_debug_tracking_data(void);
static void ai_debug_perception_data(void);
static void debug_combat_status(void);
static void debug_render_joint_behaviors(void);

/* ---------- globals */

short global_ai_debug_string_position;
real global_ai_debug_drawstack_height;
real_point3d global_ai_debug_drawstack_last_position;
real_point3d global_ai_debug_drawstack_next_position;
ai_debug_state ai_debug;
actor_debug_info *actor_debug_array = NULL;
path_debug_storage *actor_path_debug_array = NULL;
long global_ai_debug_firing_position_color_count = NONE;

static char const *joint_status_names[k_joint_status_count] = { "Pending", "Started", "Finished", "Cancelled" };

static real_argb_color const global_ai_debug_firing_position_colors[] =
{
	{ 1.0f, 1.0f, 0.0f, 1.0f },
	{ 1.0f, 0.0f, 1.0f, 1.0f },
	{ 1.0f, 1.0f, 0.5f, 0.0f },
	{ 1.0f, 0.0f, 1.0f, 0.5f },
	{ 1.0f, 0.5f, 0.0f, 1.0f },
	{ 1.0f, 1.0f, 0.0f, 0.5f },
	{ 1.0f, 0.5f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.5f, 1.0f },
	{ 1.0f, 0.5f, 0.0f, 0.0f },
	{ 1.0f, 0.0f, 0.5f, 0.0f },
	{ 1.0f, 0.0f, 0.0f, 0.5f },
	{ 1.0f, 1.0f, 1.0f, 0.5f },
	{ 1.0f, 1.0f, 0.5f, 1.0f },
	{ 1.0f, 0.5f, 1.0f, 1.0f },
	{ 1.0f, 0.5f, 0.5f, 0.0f },
	{ 1.0f, 0.0f, 0.5f, 0.5f },
	{ 1.0f, 0.5f, 0.0f, 0.5f }
};

static firing_position global_debug_firing_positions[MAXIMUM_FIRING_POSITIONS_PER_ZONE];

/* ---------- code */

#ifdef DEBUG
void ai_debug_initialize(void)
{
	csmemset(&ai_debug, 0, sizeof(ai_debug));
	ai_debug.selected_actor_index = NONE;
	ai_debug.selected_clump_index = NONE;
	ai_debug.selected_squad_index = NONE;
	ai_debug.selected_zone_index = NONE;
	ai_debug.render_link_specific = NONE;
	ai_debug.current_render_id = 1;
	ai_debug.render = true;
	ai_debug.render_sectors_max = NONE;
	ai_debug.render_sectors_min = NONE;

	if (actor_debug_array == NULL)
	{
		actor_debug_array = (actor_debug_info *)match_malloc(THIS_FILE, 197, sizeof(actor_debug_info) * MAXIMUM_ACTORS_PER_MAP);
	}
	if (actor_path_debug_array == NULL)
	{
		actor_path_debug_array = (path_debug_storage *)match_malloc(THIS_FILE, 202, sizeof(path_debug_storage) * MAXIMUM_PATH_DEBUG_STORAGE);
	}

	match_assert(THIS_FILE, 205, actor_debug_array && actor_path_debug_array);
}
#endif

#ifdef DEBUG
void ai_debug_dispose(void)
{
	if (actor_debug_array != NULL)
	{
		match_free(THIS_FILE, 215, actor_debug_array);
		actor_debug_array = NULL;
	}
	if (actor_path_debug_array != NULL)
	{
		match_free(THIS_FILE, 221, actor_path_debug_array);
		actor_path_debug_array = NULL;
	}
}
#endif

void ai_debug_initialize_for_new_map(void)
{
	long squad_index = squad_get_by_name(ai_debug.selected_squad_name);
	ai_debug_clear_storage();
	ai_debug_select_actor(squad_index, NONE);
}

#ifdef DEBUG
void ai_debug_dispose_from_old_map(void)
{
	scenario *scenario = global_scenario_try_and_get();
	if (scenario == NULL || ai_debug.selected_squad_index == NONE)
	{
		strcpy(ai_debug.selected_squad_name, "");
	}
	else
	{
		squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_squad_index), struct squad_definition);
		strncpy(ai_debug.selected_squad_name, squad_definition->name, sizeof(ai_debug.selected_squad_name));
		ai_debug.selected_squad_name[sizeof(ai_debug.selected_squad_name) - 1] = '\0';
	}
}
#endif

void ai_debug_clear_storage(void)
{
	match_assert(THIS_FILE, 261, actor_debug_array);
	csmemset(actor_debug_array, 0, sizeof(actor_debug_info) * MAXIMUM_ACTORS_PER_MAP);
	match_assert(THIS_FILE, 264, actor_path_debug_array);
	csmemset(actor_path_debug_array, 0, sizeof(path_debug_storage) * MAXIMUM_PATH_DEBUG_STORAGE);
}

#ifdef DEBUG
void ai_debug_actor_deleted(long actor_index)
{
	for (short path_index = 0; path_index < MAXIMUM_PATH_DEBUG_STORAGE; path_index++)
	{
		path_debug_storage *path = &actor_path_debug_array[path_index];
		if (path->valid && path->actor_index == actor_index)
		{
			path->valid = false;
		}
	}
}
#endif

path_debug_storage *ai_debug_get_last_path(long actor_index)
{
	short found_path_index = NONE;
	long found_path_time = NONE;

	for (short path_index = 0; path_index < MAXIMUM_PATH_DEBUG_STORAGE; path_index++)
	{
		path_debug_storage *path = &actor_path_debug_array[path_index];
		if (path->valid && path->actor_index == actor_index && path->path_time > found_path_time)
		{
			found_path_index = path_index;
			found_path_time = path->path_time;
		}
	}

	return found_path_index == NONE ? NULL : &actor_path_debug_array[found_path_index];
}

#ifdef DEBUG
path_debug_storage *ai_debug_get_path_storage(long actor_index)
{
	short path_index;
	path_debug_storage *found_path = NULL;
	short found_path_index = NONE;

	for (path_index = 0; path_index < MAXIMUM_PATH_DEBUG_STORAGE; path_index++)
	{
		path_debug_storage const *path = &actor_path_debug_array[path_index];
		if (path->actor_index == actor_index && !path->failure)
		{
			found_path_index = path_index;
			break;
		}
		if (found_path_index == NONE && !path->valid)
		{
			found_path_index = path_index;
		}
	}

	if (found_path_index == NONE)
	{
		short best_path_index = NONE;
		long best_path_time = LONG_MAX;

		for (path_index = 0; path_index < MAXIMUM_PATH_DEBUG_STORAGE; path_index++)
		{
			path_debug_storage const *path = &actor_path_debug_array[path_index];
			match_assert(THIS_FILE, 344, path->valid);
			if (path->path_time < best_path_time)
			{
				best_path_time = path->path_time;
				best_path_index = path_index;
			}
		}

		found_path_index = best_path_index;
	}

	if (found_path_index != NONE)
	{
		found_path = &actor_path_debug_array[found_path_index];
		csmemset(found_path, 0, sizeof(path_debug_storage));
		found_path->valid = true;
		found_path->actor_index = actor_index;
		found_path->path_time = game_time_get();
	}

	return found_path;
}
#endif

#ifdef DEBUG
void ai_debug_update(void)
{
	if (ai_debug.render_lineofsight)
	{
		ai_debug_lineofsight_reset();
	}

	if (ai_debug.path_enable)
	{
		if (!ai_debug.path_start_freeze)
		{
			long unit_index = player_control_get_unit_index(0);
			if (unit_index != NONE)
			{
				biped_datum *biped = biped_try_and_get(unit_index);
				if (biped != NULL)
				{
					long start_surface_index;
					long start_sector_index;
					real_point3d start_point;
					biped_find_pathfinding_location(unit_index, &start_surface_index, &start_sector_index, &start_point);
					if (start_surface_index != NONE)
					{
						ai_debug.path_start_surface_index = start_surface_index;
						ai_debug.path_start_sector_index = start_sector_index;
						ai_debug.path_start_point = start_point;
						ai_debug.path_start_unit_index = unit_index;
						ai_debug.path_start_valid = true;
					}
				}
			}
		}

		if (!ai_debug.path_end_freeze)
		{
			observer_result const *camera = observer_get_camera(0);
			if (camera != NULL)
			{
				collision_result collision;
				real_vector3d collision_vector;
				ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
				scale_vector3d(global_down3d, 1000.0f, &collision_vector);
				unsigned long flags =
					FLAG(_collision_test_front_facing_surfaces_bit) |
					FLAG(_collision_test_structure_bit) |
					FLAG(_collision_test_objects_bit) |
					FLAG(_collision_test_ignore_nonpathfindable_objects_bit);
				collision.object_index = NONE;
				if (collision_test_vector(flags, &camera->position, &collision_vector, NONE, &collision))
				{
					ai_debug.path_destination_valid = true;
					ai_debug.path_destination.point = collision.point;
					match_assert(THIS_FILE, 486, (collision.type != _collision_result_structure) || (collision.object_index==NONE));
					ai_debug.path_destination.sector_index = collision_surface_get_sector(collision.surface_index, collision.object_index, collision.bsp_reference, &ai_debug.path_destination.point);
					ai_debug.path_destination.target_radius = 0.0f;
				}
			}
		}

		if (ai_debug.path_start_valid)
		{
			path_input input;
			path_input_new(&input, 0.2f, false, ai_debug.path_start_unit_index);
			path_input_set_start(&input, &ai_debug.path_start_point, ai_debug.path_start_sector_index);

			if (ai_debug.path_maximum_radius > 0.0f)
			{
				path_input_set_search_bounds(&input, ai_debug.path_maximum_radius);
			}

			if (ai_debug.path_attractor)
			{
				long unit_index = player_control_get_unit_index(0);
				if (unit_index != NONE)
				{
					real_point3d origin;
					object_get_origin(unit_index, &origin);
					path_input_set_attractor(&input, &origin,
						ai_debug.path_attractor_radius == 0.0f ? 8.0f : ai_debug.path_attractor_radius, NONE,
						ai_debug.path_attractor_weight == 0.0f ? 20.0f : ai_debug.path_attractor_weight);
				}
			}

			path_state_new(&input, &ai_debug.path_state, &ai_debug.path_debug);

			if (ai_debug.path_destination_valid && !ai_debug.path_flood)
			{
				path_state_destination(&ai_debug.path_state, &ai_debug.path_destination.point, ai_debug.path_destination.sector_index, ai_debug.path_accept_radius);
			}

			path_state_find(&ai_debug.path_state);

			if (ai_debug.path_destination_valid && ai_debug.path_flood)
			{
				path_state_destination(&ai_debug.path_state, &ai_debug.path_destination.point, ai_debug.path_destination.sector_index, ai_debug.path_accept_radius);
			}

			path_state_build_path(NONE, &ai_debug.path_state, &ai_debug.path);
			ai_debug.path_state_valid = true;
			ai_debug.path_debug.valid = true;
			ai_debug.path_debug.path_time = game_time_get();
			ai_debug.path_debug.actor_index = NONE;
		}
	}

	if (ai_debug.fix_defending_guard_firing_positions && game_in_editor())
	{
		long count = 0;
		console_printf("updated all %d squads' guard positions. glory!", count);
		ai_debug.fix_defending_guard_firing_positions = false;
	}

	if (ai_debug.fix_actor_variants && game_in_editor())
	{
		scenario *scenario = global_scenario_get();
		long count = 0;

		for (short squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
		{
			squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_definition);
			for (short location_index = 0; location_index < squad->starting_locations.count; location_index++)
			{
				actor_starting_location_definition *location = TAG_BLOCK_GET_ELEMENT(&squad->starting_locations, location_index, actor_starting_location_definition);
				location->character_palette_index = NONE;
				count++;
			}
		}

		console_printf("reset the actor variant in all %d starting locations. glory!", count);
		ai_debug.fix_actor_variants = false;
	}

	ai_debug_speech_update();
	ai_debug_path_storage_update();
}
#endif

static void ai_debug_path_storage_update(void)
{
	for (short path_index = 0; path_index < MAXIMUM_PATH_DEBUG_STORAGE; path_index++)
	{
		path_debug_storage *path = &actor_path_debug_array[path_index];
		if (path->valid && path->failure)
		{
			for (short other_path_index = path_index + 1; other_path_index < MAXIMUM_PATH_DEBUG_STORAGE; other_path_index++)
			{
				path_debug_storage *other_path = &actor_path_debug_array[other_path_index];
				if (other_path->valid && other_path->failure)
				{
					if (other_path->actor_index == path->actor_index
						&& distance_squared3d(&path->path_state.input.start_point, &other_path->path_state.input.start_point) < 0.09f
						&& path->path_state.destination_valid == other_path->path_state.destination_valid
						&& (!path->path_state.destination_valid || distance_squared3d(&path->path_state.destination.point, &other_path->path_state.destination.point) < 0.09f))
					{
						if (path->path_time < other_path->path_time)
						{
							path->valid = false;
							break;
						}
						else
						{
							other_path->valid = false;
						}
					}
				}
			}
		}
	}
}

void ai_debug_render(void)
{
	if (ai_globals->ai_initialized_for_map)
	{
		rectangle2d bounds;
		rasterizer_get_screen_bounds(&bounds);
		global_ai_debug_string_position = bounds.y1 - 20;
		ai_debug.current_render_id = (ai_debug.current_render_id + 1) % 1000;

		if (ai_debug.selected_actor_index != NONE)
		{
			actor_datum *actor = actor_get(ai_debug.selected_actor_index);
			ai_debug.selected_squad_index = actor->meta.squad_index;
		}

		if (ai_debug.select_this_actor)
		{
			ai_debug_select_this_actor();
		}

		if (ai_debug.render)
		{
			if (ai_debug.render_lineoffire)
			{
				ai_debug_render_lineoffire();
			}
			if (ai_debug.render_lineofsight)
			{
				ai_debug_render_lineofsight();
			}
			if (ai_debug.render_ballistic_lineoffire)
			{
				ai_debug_render_ballistic_lineoffire();
			}
			if (ai_debug.selected_squad_index != NONE && (ai_debug.selected_actor_index == NONE || ai_debug.render_all_actors))
			{
				ai_debug_render_squad(ai_debug.selected_squad_index);
			}
			if (ai_debug.selected_actor_index != NONE && !ai_debug.render_all_actors)
			{
				ai_debug_render_actor(ai_debug.selected_actor_index, true, NULL);
			}
			if (ai_debug.path_enable)
			{
				ai_debug_render_path();
			}
			if (ai_debug.render_paths_failed)
			{
				ai_debug_render_paths_failed();
			}
			if (ai_debug.render_aiming_validity)
			{
				ai_debug_render_aiming_validity();
			}
			if (ai_debug.render_all_actors)
			{
				ai_debug_render_all_actors(ai_debug.render_inactive_actors);
			}
			if (ai_debug.render_speech || ai_debug.print_speech || ai_debug.render_dialogue_variants)
			{
				ai_debug_render_speech();
			}
			if (ai_debug.render_spatial_effects)
			{
				ai_debug_render_spatial_effects();
			}
			if (ai_debug.render_vehicles_enterable)
			{
				ai_debug_render_vehicles_enterable();
			}
			if (ai_debug.render_clumps || ai_debug.render_clump_props)
			{
				ai_debug_render_clumps();
			}
			if (ai_debug.render_decisions)
			{
				ai_debug_render_decisions();
			}
			if (ai_debug.render_sectors)
			{
				ai_debug_render_sectors();
			}
			if (ai_debug.render_sector_geometry_errors)
			{
				ai_render_sector_geometry_errors();
			}
			if (ai_debug.render_link_specific != NONE)
			{
				ai_debug_render_link_specific();
			}
			if (ai_debug.render_links)
			{
				ai_debug_render_links();
			}
			if (ai_debug.render_sector_bsps)
			{
				ai_debug_render_sector_bsps();
			}
			if (ai_debug.render_sector_link_errors)
			{
				ai_debug_render_sector_link_errors();
			}
			if (ai_debug.render_intersection_links)
			{
				ai_debug_render_intersection_links();
			}
			if (ai_debug.render_non_walkable_sectors)
			{
				ai_debug_render_non_walkable_sectors();
			}
			if (ai_debug.render_orders)
			{
				ai_debug_render_orders();
			}
			if (ai_debug.debug_tracking_data)
			{
				ai_debug_tracking_data();
			}
			if (ai_debug.debug_perception_data)
			{
				ai_debug_perception_data();
			}
			if (ai_debug.debug_combat_status)
			{
				debug_combat_status();
			}
			if (ai_debug.render_joint_behaviors)
			{
				debug_render_joint_behaviors();
			}
			if (ai_debug.render_command_scripts)
			{
				render_command_scripts();
			}
			if (!ai_debug.hide_actor_errors)
			{
				debug_render_actor_errors();
			}
		}
	}
}

void ai_debug_change_selected_squad(bool search_forwards)
{
	long squad_index = search_forwards
		? data_next_index(squad_data, ai_debug.selected_squad_index)
		: data_previous_index(squad_data, ai_debug.selected_squad_index);
	squad_datum *squad = (squad_datum *)datum_try_and_get(squad_data, squad_index);

	if (squad == NULL)
	{
		console_printf("no more squads");
		ai_debug_select_squad(NONE);
	}
	else
	{
		squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
		char bsp_label[256];
		if (TEST_FLAG(squad_definition->flags, _squad_3d_firing_positions_bit))
		{
			strcpy(bsp_label, "3d-positions");
		}
		else
		{
			char bsp_index_string[256];
			if (squad_get_runtime_structure_bsp_reference_index(squad_index) == NONE)
			{
				strcpy(bsp_index_string, "NONE");
			}
			else
			{
				sprintf(bsp_index_string, "%d", squad_get_runtime_structure_bsp_reference_index(squad_index));
			}
			sprintf(bsp_label, "bsp %s", bsp_index_string);
		}

		console_printf("squad %s [%s %s] (%d actors)", squad_definition->name, squad->active ? "active" : "inactive", bsp_label, squad->current_count);
		ai_debug_select_squad(squad_index);
	}
}

void ai_debug_change_selected_actor(bool search_forwards)
{
	squad_datum *squad = (squad_datum *)datum_try_and_get(squad_data, ai_debug.selected_squad_index);
	if (squad == NULL)
	{
		console_printf("no squad selected (use F2/F3)");
		ai_debug_select_actor(NONE, NONE);
	}
	else
	{
		squad_actor_iterator iterator;
		actor_datum *actor; /* an original bug: not set when searching backwards, so the test below reads an uninitialized pointer */
		short index_in_squad = 0;
		squad_actor_iterator_new(&iterator, ai_debug.selected_squad_index);

		if (ai_debug.selected_actor_index != NONE)
		{
			while (squad_actor_iterator_next(&iterator) != NULL && iterator.index != ai_debug.selected_actor_index)
			{
				index_in_squad++;
			}
		}

		if (search_forwards)
		{
			actor = squad_actor_iterator_next(&iterator);
			index_in_squad++;
		}

		if (actor != NULL)
		{
			ai_debug_describe_actor(iterator.index, NONE, true, temporary, sizeof(temporary));
			console_printf("actor %d/%d: %s", index_in_squad + 1, squad->current_count, temporary);
			ai_debug_select_actor(ai_debug.selected_squad_index, iterator.index);
		}
		else
		{
			console_printf("no more actors");
			ai_debug_select_actor(ai_debug.selected_squad_index, NONE);
		}
	}
}

void ai_debug_teleport_to(char const *encounter_name)
{
}

void ai_debug_select_squad(long squad_index)
{
	if (ai_debug.selected_squad_index != squad_index)
	{
		ai_debug.selected_squad_index = squad_index;
		ai_debug_select_actor(squad_index, NONE);
	}
}

void ai_debug_select_zone(long zone_index)
{
	if (ai_debug.selected_zone_index != zone_index)
	{
		ai_debug.selected_zone_index = zone_index;
	}
}

void ai_debug_select_actor(long squad_index, long actor_index)
{
	if (ai_debug.selected_squad_index != squad_index || ai_debug.selected_actor_index != actor_index)
	{
		ai_debug_select_squad(squad_index);
		ai_debug_select_zone(NONE);
		ai_debug.selected_actor_index = actor_index;
		ai_debug.selected_clump_index = NONE;

		if (actor_index != NONE)
		{
			actor_datum *actor = actor_try_and_get(actor_index);
			if (actor != NULL)
			{
				ai_debug.selected_clump_index = actor->meta.clump_index;
			}
		}

		ai_debug.refreshed_prop_index = NONE;
		ai_debug.firing_position_context_valid = false;
		for (short firing_position_index = 0; firing_position_index < MAXIMUM_FIRING_POSITIONS_PER_ZONE; firing_position_index++)
		{
			ai_debug.firing_positions[firing_position_index].evaluated = false;
		}

		ai_debug_idle_look_clear(actor_index);
	}
}

#ifdef DEBUG
void ai_debug_sound_point_set(void)
{
}
#endif

static void ai_debug_render_all_actors(bool render_inactive)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, !render_inactive);

	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		ai_debug_render_actor(iterator.index, iterator.index == ai_debug.selected_actor_index, NULL);
	}
}

static void ai_debug_render_squad(long squad_index)
{
	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, squad_index);

	while (squad_actor_iterator_next(&iterator) != NULL)
	{
		ai_debug_render_actor(iterator.index, false, NULL);
	}
}

void ai_debug_drawstack_setup(real_point3d const *drawstack_base)
{
	observer_result const *camera = observer_get_camera(0);
	global_ai_debug_drawstack_last_position = *drawstack_base;
	global_ai_debug_drawstack_next_position = global_ai_debug_drawstack_last_position;

	if (camera != NULL)
	{
		real_vector3d vector_to_stack;
		vector_from_points3d(&global_ai_debug_drawstack_last_position, &camera->position, &vector_to_stack);
		global_ai_debug_drawstack_height = magnitude3d(&vector_to_stack) / 40.0f;
	}
	else
	{
		global_ai_debug_drawstack_height = 0.05f;
	}
}

real_point3d *ai_debug_drawstack(void)
{
	global_ai_debug_drawstack_last_position = global_ai_debug_drawstack_next_position;
	point_from_line3d(&global_ai_debug_drawstack_last_position, global_up3d, global_ai_debug_drawstack_height, &global_ai_debug_drawstack_next_position);
	return &global_ai_debug_drawstack_last_position;
}

real_point3d *ai_debug_drawstack_offset(real height)
{
	global_ai_debug_drawstack_last_position = global_ai_debug_drawstack_next_position;
	global_ai_debug_drawstack_next_position.z += height;
	return &global_ai_debug_drawstack_last_position;
}

void ai_debug_string(char const *string, short tab_count, short const *tabs, real_argb_color const *color)
{
	rectangle2d bounds;
	point2d cursor;
	bounds.x0 = 0;
	bounds.y0 = global_ai_debug_string_position;
	bounds.x1 = SHRT_MAX;
	bounds.y1 = SHRT_MAX;

	if (color == NULL)
	{
		color = global_real_argb_white;
	}

	interface_set_bitmap_text_draw_mode(0, _text_style_plain, _text_justification_left, 0, 5, 0);
	draw_string_set_color(color);
	draw_string_set_tab_stops(tabs, tab_count);
	rasterizer_draw_string(&bounds, NULL, &cursor, 0, string);
	draw_string_set_tab_stops(NULL, 0);
	global_ai_debug_string_position -= (cursor.y - bounds.y0);
}

static void ai_debug_render_actor(long actor_index, bool render_exclusive, long *pursuit_history_start_time)
{
	actor_datum *actor = actor_get(actor_index);
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

	if (actor->meta.clump_index != NONE)
	{
		ai_debug.selected_clump_index = actor->meta.clump_index;
	}

	if (actor_debug->last_render_id != ai_debug.current_render_id)
	{
		ai_debug_render_firing_positions(actor_index);

		path_debug_storage *path = ai_debug_get_last_path(actor_index);
		unit_datum *unit = NULL;
		unit_definition *unit_definition = NULL;

		if (actor->meta.unit_index != NONE)
		{
			unit = unit_get(actor->meta.unit_index);
			unit_definition = (struct unit_definition *)tag_get(UNIT_DEFINITION_TAG, unit->definition_index);
		}

		actor_debug->last_render_id = ai_debug.current_render_id;

		if (pursuit_history_start_time != NULL && actor->state.combat_status >= _actor_combat_status_active && actor->target.target_prop_index != NONE)
		{
			prop_ref_datum *target_prop = prop_ref_get(actor->target.target_prop_index);
			prop_view *view = prop_view_get(target_prop);
			if (*pursuit_history_start_time == NONE || (view != NULL && view->last_perceived_time < *pursuit_history_start_time))
			{
				*pursuit_history_start_time = view->last_perceived_time;
			}
		}

		{
			real_point3d stack_base;
			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &stack_base);
			ai_debug_drawstack_setup(&stack_base);
		}

		if (actor->meta.swarm)
		{
			if (actor->meta.swarm_cache_index != NONE)
			{
				swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
				for (short unit_num = 0; unit_num < swarm->unit_count; unit_num++)
				{
					ai_debug_highlight_unit(swarm->unit_indices[unit_num], render_exclusive, actor_action_debug_color(actor_index));
				}
			}
		}
		else
		{
			ai_debug_highlight_unit(actor->meta.unit_index, render_exclusive, actor_action_debug_color(actor_index));
		}

		if (ai_debug.render_player_aiming_blocked)
		{
			short player_obstruction = _actor_aiming_clear;
			bool found_player = false;
			actor_prop_ref_iterator iterator;
			actor_prop_ref_iterator_new(&iterator, actor_index);
			prop_ref_datum *pref;
			while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
			{
				prop_state *state = prop_state_get(pref);
				prop_datum *cprop = prop_get(pref->prop_index);
				if (prop_acknowledged(pref) && !cprop->enemy && cprop->player)
				{
					found_player = true;
					real_vector3d aiming_vector;
					unit_get_aiming_vector(pref->object_index, &aiming_vector);
					short obstruction = actor_perception_aiming_vector_test_blockage(&state->body_position, &aiming_vector, &actor->input.position.body_position, NULL);
					player_obstruction = player_obstruction > obstruction ? player_obstruction : obstruction;
				}
			}

			if (found_player)
			{
				switch (player_obstruction)
				{
				case _actor_aiming_clear:
					OLD_render_debug_string_at_point(ai_debug_drawstack(), "not-occluding-player", global_real_argb_green);
					break;
				case _actor_aiming_occluded:
					OLD_render_debug_string_at_point(ai_debug_drawstack(), "occluding-player", global_real_argb_blue);
					break;
				case _actor_aiming_blocked:
					OLD_render_debug_string_at_point(ai_debug_drawstack(), "blocking-player", global_real_argb_red);
					break;
				default:
					OLD_render_debug_string_at_point(ai_debug_drawstack(), "aiming occlusion error", global_real_argb_pink);
					break;
				}
			}
		}

		if (ai_debug.render_vector_avoidance
			&& ai_debug.vector_avoidance.actor_index == actor_index
			&& ai_debug.vector_avoidance.time != NONE
			&& ai_debug.vector_avoidance.time + TICKS_PER_SECOND > game_time_get())
		{
			if (ai_debug.render_vector_avoidance_rays)
			{
				for (short ray_index = 0; ray_index < VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS; ray_index++)
				{
					real_argb_color const *color = global_real_argb_white;
					switch (ai_debug.vector_avoidance.sense_ray_result[ray_index])
					{
					case _actor_vector_avoidance_obstructed_object:
						color = global_real_argb_magenta;
						break;
					case _actor_vector_avoidance_obstructed_structure:
						color = global_real_argb_red;
						break;
					}

					if (ai_debug.vector_avoidance.sense_ray_result[ray_index] > _actor_vector_avoidance_clear)
					{
						real_point3d hit_point;
						real_point3d end_point;
						point_from_line3d(&ai_debug.vector_avoidance.sense_ray_origin[ray_index], &ai_debug.vector_avoidance.sense_ray_direction[ray_index], (ai_debug.vector_avoidance.sense_ray_t[ray_index]), &hit_point);
						point_from_line3d(&ai_debug.vector_avoidance.sense_ray_origin[ray_index], &ai_debug.vector_avoidance.sense_ray_direction[ray_index], 1.0f, &end_point);
						OLD_render_debug_line(true, &ai_debug.vector_avoidance.sense_ray_origin[ray_index], &hit_point, global_real_argb_white);
						OLD_render_debug_point(true, &hit_point, 0.2f, color);
						OLD_render_debug_line(true, &hit_point, &end_point, color);

						if (ai_debug.render_vector_avoidance_sense_t)
						{
							point_from_line3d(&hit_point, global_up3d, 0.25f, &hit_point);
							OLD_render_debug_string_at_point(&hit_point, csprintf(temporary, "%.3f", ai_debug.vector_avoidance.sense_ray_t[ray_index]), color);
						}
					}
					else
					{
						OLD_render_debug_vector(true, &ai_debug.vector_avoidance.sense_ray_origin[ray_index], &ai_debug.vector_avoidance.sense_ray_direction[ray_index], 1.0f, global_real_argb_white);
					}
				}
			}

			for (short direction_index = 0; direction_index < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS; direction_index++)
			{
				for (short ray_index = 0; ray_index < VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS; ray_index++)
				{
					if (ai_debug.render_vector_avoidance_rays)
					{
						real_argb_color const *color = global_real_argb_white;
						switch (ai_debug.vector_avoidance.avoid_ray_result[direction_index][ray_index])
						{
						case _actor_vector_avoidance_obstructed_object:
							color = global_real_argb_aqua;
							break;
						case _actor_vector_avoidance_obstructed_structure:
							color = global_real_argb_yellow;
							break;
						}

						if (ai_debug.vector_avoidance.avoid_ray_result[direction_index][ray_index] > _actor_vector_avoidance_clear)
						{
							real_point3d hit_point;
							real_point3d end_point;
							point_from_line3d(&ai_debug.vector_avoidance.avoid_ray_origin[direction_index][ray_index], &ai_debug.vector_avoidance.avoid_ray_direction[direction_index][ray_index], (ai_debug.vector_avoidance.avoid_ray_t[direction_index][ray_index]), &hit_point);
							point_from_line3d(&ai_debug.vector_avoidance.avoid_ray_origin[direction_index][ray_index], &ai_debug.vector_avoidance.avoid_ray_direction[direction_index][ray_index], 1.0f, &end_point);
							OLD_render_debug_line(true, &ai_debug.vector_avoidance.avoid_ray_origin[direction_index][ray_index], &hit_point, global_real_argb_blue);
							OLD_render_debug_point(true, &hit_point, 0.2f, color);
							OLD_render_debug_line(true, &hit_point, &end_point, color);

							if (ai_debug.render_vector_avoidance_avoid_t)
							{
								point_from_line3d(&hit_point, global_up3d, 0.25f, &hit_point);
								OLD_render_debug_string_at_point(&hit_point, csprintf(temporary, "%.3f", ai_debug.vector_avoidance.avoid_ray_t[direction_index][ray_index]), color);
							}
						}
						else
						{
							OLD_render_debug_vector(true, &ai_debug.vector_avoidance.avoid_ray_origin[direction_index][ray_index], &ai_debug.vector_avoidance.avoid_ray_direction[direction_index][ray_index], 1.0f, global_real_argb_blue);
							if (ai_debug.render_vector_avoidance_clear_time)
							{
								real_point3d string_point;
								point_from_line3d(&ai_debug.vector_avoidance.avoid_ray_origin[direction_index][ray_index], &ai_debug.vector_avoidance.avoid_ray_direction[direction_index][ray_index], 0.1f, &string_point);
								point_from_line3d(&string_point, global_up3d, 0.15f, &string_point);
								OLD_render_debug_string_at_point(&string_point, csprintf(temporary, "c%d", actor->control.vector_avoidance_clear_times[direction_index][ray_index]), global_real_argb_white);
							}
						}
					}

					if (ai_debug.render_vector_avoidance_weights && ray_index == 1)
					{
						real_point3d string_point;
						point_from_line3d(&ai_debug.vector_avoidance.avoid_ray_origin[direction_index][ray_index], &ai_debug.vector_avoidance.avoid_ray_direction[direction_index][ray_index], 0.25f, &string_point);
						point_from_line3d(&string_point, global_up3d, 0.15f, &string_point);
						OLD_render_debug_string_at_point(&string_point, csprintf(temporary, "%d: w%.2f", direction_index, ai_debug.vector_avoidance.avoidance_weights[direction_index]), global_real_argb_green);
					}
				}
			}

			if (ai_debug.render_vector_avoidance_intermediate)
			{
				real_argb_color const *best_color = ai_debug.vector_avoidance.sharp_turn ? global_real_argb_magenta : global_real_argb_cyan;
				OLD_render_debug_vector(true, &ai_debug.vector_avoidance.avoidance_data.origin, &ai_debug.vector_avoidance.forward, 5.0f, global_real_argb_yellow);
				OLD_render_debug_vector(true, &ai_debug.vector_avoidance.avoidance_data.origin, &ai_debug.vector_avoidance.movement_direction, 1.0f, global_real_argb_purple);

				real_vector3d avoidance_direction;
				actor_move_get_avoidance_direction(&ai_debug.vector_avoidance.avoidance_data, (real)ai_debug.vector_avoidance.best_avoidance_direction, &avoidance_direction);
				OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "best %.2f at %d", ai_debug.vector_avoidance.best_avoidance_weight, ai_debug.vector_avoidance.best_avoidance_direction), best_color);
				OLD_render_debug_vector(true, &ai_debug.vector_avoidance.avoidance_data.origin, &avoidance_direction, 2.0f, best_color);

				actor_move_get_avoidance_direction(&ai_debug.vector_avoidance.avoidance_data, ai_debug.vector_avoidance.movement_direction_approximation, &avoidance_direction);
				OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "curr ~%.2f at %.2f", ai_debug.vector_avoidance.movement_avoidance_weight_approximation, ai_debug.vector_avoidance.movement_direction_approximation), global_real_argb_green);
				OLD_render_debug_vector(true, &ai_debug.vector_avoidance.avoidance_data.origin, &avoidance_direction, 2.0f, global_real_argb_green);

				OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "danger %.2f turncos %.2f", ai_debug.vector_avoidance.avoidance_weight_difference, ai_debug.vector_avoidance.forward_projection), global_real_argb_yellow);

				if (ai_debug.vector_avoidance.turn_valid)
				{
					actor_move_transform_avoidance_vector(&ai_debug.vector_avoidance.avoidance_data, &ai_debug.vector_avoidance.turn_direction, &avoidance_direction);
					OLD_render_debug_vector(true, &ai_debug.vector_avoidance.avoidance_data.origin, &avoidance_direction, 2.0f, global_real_argb_darkgreen);
					OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "turn angvel %.2f danger %.2f bonus %.2f", ai_debug.vector_avoidance.turn_speed, ai_debug.vector_avoidance.turn_avoidance_weight_approximation, ai_debug.vector_avoidance.turn_weight), global_real_argb_darkgreen);
				}
			}

			if (ai_debug.render_vector_avoidance_objects)
			{
				for (short avoidance_object_index = 0; avoidance_object_index < ai_debug.vector_avoidance.avoidance_data.avoidance_object_count; avoidance_object_index++)
				{
					vehicle_avoidance_cylinder *avoidance_object = &ai_debug.vector_avoidance.avoidance_data.avoidance_objects[avoidance_object_index];
					real_vector3d height;
					set_real_vector3d(&height, 0.0f, 0.0f, avoidance_object->height);
					OLD_render_debug_pill(true, &avoidance_object->base, &height, avoidance_object->width, global_real_argb_aqua);
				}
			}

			{
				bool show_emergency = false;
				switch (ai_debug.vector_avoidance.decision)
				{
				case _vector_avoidance_decision_clear:
					sprintf(temporary, "clear");
					break;
				case _vector_avoidance_decision_sensed:
					sprintf(temporary, "sensed at %f, turn %f", ai_debug.vector_avoidance.maximum_obstruction, ai_debug.vector_avoidance.turn_rotation_angle);
					show_emergency = true;
					break;
				case _vector_avoidance_decision_sign_no_danger:
					sprintf(temporary, "sign no-danger %f < %f", ai_debug.vector_avoidance.avoidance_weight_difference, 1.3f);
					break;
				case _vector_avoidance_decision_sign_too_far:
					sprintf(temporary, "sign too-far cosangle %f < %f", ai_debug.vector_avoidance.direction_cosangle, 0.5);
					break;
				case _vector_avoidance_decision_sign_rotated:
					sprintf(temporary, "sign rotated %f", ai_debug.vector_avoidance.rotation_angle);
					show_emergency = true;
					break;
				case _vector_avoidance_decision_sharp_new_turn:
					sprintf(temporary, "sharp new-turn");
					show_emergency = true;
					break;
				case _vector_avoidance_decision_sharp_change_direction:
					sprintf(temporary, "sharp change-dir");
					show_emergency = true;
					break;
				case _vector_avoidance_decision_sharp_continue:
					sprintf(temporary, "sharp continue");
					show_emergency = true;
					break;
				default:
					sprintf(temporary, "<error>");
					break;
				}
				OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_orange);

				if (show_emergency)
				{
					OLD_render_debug_vector(true, &ai_debug.vector_avoidance.avoidance_data.origin, &ai_debug.vector_avoidance.avoidance_rotation, 4.0f, global_real_argb_pink);
					OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "move emergency %.2f", ai_debug.vector_avoidance.emergency_amount), global_real_argb_pink);
				}
			}
		}

		if (ai_debug.render_activation)
		{
			{
				char squadbuf[256];
				real_argb_color const *color;
				if (actor->meta.squad_index != NONE)
				{
					squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), struct squad_definition);
					squad_datum *squad = DATUM_GET(squad_data, actor->meta.squad_index, squad_datum);
					bool outside_bsp = false;

					if (squad_get_runtime_structure_bsp_reference_index(actor->meta.squad_index) == NONE)
					{
						color = global_real_argb_green;
						sprintf(squadbuf, "%s (no-bsp)", squad_definition->name);
					}
					else
					{
						outside_bsp = squad_get_runtime_structure_bsp_reference_index(actor->meta.squad_index) != global_structure_bsp_index;
						sprintf(squadbuf, "%s (bsp %d)", squad_definition->name, squad_get_runtime_structure_bsp_reference_index(actor->meta.squad_index));
					}

					color = squad->active
						? global_real_argb_green
						: (outside_bsp ? global_real_argb_red : global_real_argb_purple);
				}
				else
				{
					color = global_real_argb_blue;
					sprintf(squadbuf, "squadless");
				}

				OLD_render_debug_string_at_point(ai_debug_drawstack(), squadbuf, color);
			}

			{
				real_argb_color const *actor_color = actor_activation_debug_color(actor_index);
				actor_color = actor_color;
				long unit_index = actor->meta.unit_index;
				short swarm_index = 0;
				swarm_datum *swarm = NULL;
				observer_result const *camera = observer_get_camera(0);
				unsigned long const *combined_pvs = players_get_combined_pvs();

				if (actor->meta.swarm && actor->meta.swarm_cache_index != NONE)
				{
					swarm = swarm_get(actor->meta.swarm_cache_index);
				}

				while (true)
				{
					if (unit_index != NONE)
					{
						real_point3d base_point;
						unit_get_head_position(unit_index, &base_point);
						point_from_line3d(&base_point, global_up3d, 0.2f, &base_point);

						real_vector3d offset_vector;
						if (camera == NULL)
						{
							offset_vector = *global_forward3d;
						}
						else
						{
							cross_product3d(&camera->forward, global_up3d, &offset_vector);
							if (normalize3d(&offset_vector) == 0.0f)
							{
								offset_vector = *global_forward3d;
							}
						}

						short cluster_index = object_get(object_get_ultimate_parent(unit_index))->object.location.cluster_index;

						if (cluster_index == NONE)
						{
							real_point3d p0, p1, p2, p3;
							point_from_line3d(&base_point, &offset_vector, 0.1f, &p0);
							point_from_line3d(&base_point, &offset_vector, -0.1f, &p3);
							point_from_line3d(&p0, global_up3d, 0.2f, &p1);
							point_from_line3d(&p3, global_up3d, 0.2f, &p2);
							OLD_render_debug_line(true, &p0, &p1, actor_color);
							OLD_render_debug_line(true, &p1, &p2, actor_color);
							OLD_render_debug_line(true, &p2, &p3, actor_color);
							OLD_render_debug_line(true, &p3, &p0, actor_color);
						}
						else if (BIT_VECTOR_TEST_FLAG(combined_pvs, cluster_index))
						{
							real_point3d mid_point;
							real_point3d p1, p2, p3;
							real_point3d p0 = base_point;
							point_from_line3d(&base_point, global_up3d, 0.2f, &p2);
							point_from_line3d(&base_point, global_up3d, 0.1f, &mid_point);
							point_from_line3d(&mid_point, &offset_vector, 0.1f, &p1);
							point_from_line3d(&mid_point, &offset_vector, -0.1f, &p3);
							OLD_render_debug_line(true, &p0, &p1, actor_color);
							OLD_render_debug_line(true, &p1, &p2, actor_color);
							OLD_render_debug_line(true, &p2, &p3, actor_color);
							OLD_render_debug_line(true, &p3, &p0, actor_color);
						}
						else
						{
							real_point3d p0, p1, p2, p3;
							point_from_line3d(&base_point, &offset_vector, 0.1f, &p0);
							point_from_line3d(&base_point, &offset_vector, -0.1f, &p3);
							point_from_line3d(&p0, global_up3d, 0.2f, &p1);
							point_from_line3d(&p3, global_up3d, 0.2f, &p2);
							OLD_render_debug_line(true, &p0, &p2, actor_color);
							OLD_render_debug_line(true, &p1, &p3, actor_color);
						}
					}

					if (swarm != NULL && swarm_index < swarm->unit_count)
					{
						unit_index = swarm->unit_indices[swarm_index++];
					}
					else
					{
						break;
					}
				}
			}
		}

		if (ai_debug.render_support_surfaces)
		{
			swarm_datum *swarm = NULL;
			long unit_index = NONE;
			short swarm_unit_index = 0;

			if (actor->meta.swarm && actor->meta.swarm_cache_index != NONE)
			{
				swarm = swarm_get(actor->meta.swarm_cache_index);
				if (swarm->unit_count > 0)
				{
					unit_index = swarm->unit_indices[0];
				}
			}
			else
			{
				unit_index = actor->meta.unit_index;
			}

			while (unit_index != NONE)
			{
				biped_datum *biped = biped_try_and_get(unit_index);
				if (biped == NULL || biped->biped.support_surface_index == NONE)
				{
					real_point3d origin;
					object_get_origin(unit_index, &origin);
					OLD_render_debug_sphere(true, &origin, 0.3f, global_real_argb_pink);
					if (!actor->meta.swarm)
					{
						if (actor->input.pathfinding_surface_index == NONE)
						{
							OLD_render_debug_sphere(true, &actor->input.position.body_position, 0.4f, global_real_argb_red);
						}
						else
						{
							OLD_render_debug_sphere(true, &actor->input.pathfinding_point, 0.4f, global_real_argb_orange);
							ai_debug_render_surface(global_structure_bsp_get(), actor->input.pathfinding_surface_index, 0.0f, global_real_argb_orange);
						}
					}
				}
				else
				{
					ai_debug_render_surface(global_structure_bsp_get(), biped->biped.support_surface_index, 0.0f, global_real_argb_pink);
				}

				swarm_unit_index += 1;
				unit_index = NONE;
				if (swarm != NULL && swarm_unit_index < swarm->unit_count)
				{
					unit_index = swarm->unit_indices[swarm_unit_index];
				}
			}
		}

		if (ai_debug.render_vitality)
		{
			if (actor->input.body_vitality > 0.0f)
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "body %3.2f", actor->input.body_vitality), global_real_argb_red);
			}
			if (actor->input.shield_vitality > 0.0f)
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "shld %3.2f", actor->input.shield_vitality), global_real_argb_blue);
			}
		}

		if (ai_debug.render_recent_damage)
		{
			if (actor->input.recent_body_damage > 0.0f)
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "b/dmg %3.2f", actor->input.recent_body_damage), global_real_argb_yellow);
			}
			if (actor->input.recent_shield_damage > 0.0f)
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "s/dmg %3.2f", actor->input.recent_shield_damage), global_real_argb_green);
			}
		}

		if (ai_debug.render_active_cover_seeking && actor_debug->active_cover_valid)
		{
			char const *decision_names[NUMBER_OF_ACTOR_DEBUG_ACTIVE_COVER_DECISIONS] = {
				"wrongaction",
				"visibletarget",
				"repeattimer",
				"visibletimer",
				"shielded",
				"unavailable",
				"success",
				"panic"
			};
			OLD_render_debug_string_at_point(
				ai_debug_drawstack(),
				csprintf(temporary, "%s %d %.2f", decision_names[actor_debug->active_cover_decision], actor_debug->active_cover_target_visible_ticks, actor_debug->active_cover_shield_vitality),
				global_real_argb_yellow);
		}

		if (ai_debug.render_threats && actor->situation.known_enemies != 0)
		{
			OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "enemy %d", actor->situation.known_enemies), global_real_argb_red);
		}

		if (ai_debug.render_emotions)
		{
			OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "dngr %3.2f/%3.2f", actor->emotions.instantaneous_danger, actor->emotions.perceived_danger), global_real_argb_yellow);
			if (actor->emotions.unopposable_retreat_timer > 0)
			{
				prop_ref_datum *pref = prop_ref_get(actor->emotions.unopposable_retreat_prop_index);
				prop_state *state = prop_state_get(pref);
				real_point3d p0;
				point_from_line3d(&actor->input.position.head_position, global_up3d, 0.05f, &p0);
				OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "retreat t%d", actor->emotions.unopposable_retreat_timer), global_real_argb_red);
				OLD_render_debug_line(true, &p0, &state->head_position, global_real_argb_red);
			}
		}

		if (ai_debug.render_teams)
		{
			char const *team_names[NUMBER_OF_CAMPAIGN_TEAMS] =
			{
				"default",
				"player",
				"human",
				"covenant",
				"flood",
				"sentinel",
				"unused6",
				"unused7",
				"unused8",
				"unused9"
			};
			OLD_render_debug_string_at_point(ai_debug_drawstack(), actor->meta.team_index == NONE ? "none" : team_names[actor->meta.team_index], global_real_argb_green);
		}

		if (ai_debug.render_player_ratings && actor->meta.unit_index != NONE)
		{
			real rating = ai_communication_get_player_rating(actor->meta.unit_index, true, NULL, NULL);
			OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "%.1f", rating), rating == 0.0f ? global_real_argb_blue : global_real_argb_white);
		}

		if (ai_debug.render_audibility && actor_debug->audibility_valid)
		{
			char const *aud_type;
			real_argb_color const *color;
			if (actor_debug->audibility_result == _actor_perception_none)
			{
				color = global_real_argb_red;
				aud_type = "none";
			}
			else if (actor_debug->audibility_result == _actor_perception_partial)
			{
				color = global_real_argb_blue;
				aud_type = "part";
			}
			else
			{
				color = global_real_argb_green;
				aud_type = "full";
			}

			char textstring[512];
			sprintf(textstring, "aud/%s %.1fp/%.1fd", aud_type, actor_debug->audibility_perception_distance, actor_debug->audibility_straight_distance);
			if (actor_debug->audibility_propagation_distance != -1.0f)
			{
				strcat(textstring, csprintf(temporary, "/%.1fs/%.1ff", actor_debug->audibility_propagation_distance, actor_debug->audibility_final_distance));
			}
			OLD_render_debug_string_at_point(ai_debug_drawstack(), textstring, color);
		}

		if (ai_debug.render_props || ai_debug.render_props_web)
		{
			actor_prop_ref_iterator iterator;
			prop_ref_datum *pref;
			real_point3d prop_start_point;

			short dead_count = 0;
			short friend_count = 0;
			short enemy_count = 0;
			short orphan_count = 0;
			short total_count = 0;

			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.2f, &prop_start_point);

			actor_prop_ref_iterator_new(&iterator, actor_index);
			while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
			{
				prop_state *state = prop_state_get(pref);
				prop_view *view = prop_view_get(pref);
				prop_datum *cprop = prop_get(pref->prop_index);

				total_count++;
				if (state->dead)
				{
					dead_count++;
				}
				else if (pref->status >= _prop_status_orphan)

				{
					match_assert(THIS_FILE, 2389, cprop->enemy);
					orphan_count++;
				}
				else if (cprop->enemy)
				{
					enemy_count++;
				}
				else
				{
					friend_count++;
				}

				if ((render_exclusive || ai_debug.render_props_web) && (cprop->enemy || !ai_debug.render_props_no_friends))
				{
					real_point3d string_point;
					point_from_line3d(&state->head_position, global_up3d, 0.2f, &string_point);

					switch (pref->status)
					{
					case _prop_status_acknowledged:
					case _prop_status_becoming_orphaned:
						OLD_render_debug_line(true, &prop_start_point, &state->head_position, global_real_argb_yellow);
						break;
					case _prop_status_becoming_acknowledged:
						{
							real_point3d origin;
							set_real_point3d(
								&origin,
								(1.0f - pref->awareness) * prop_start_point.x + pref->awareness * state->head_position.x,
								(1.0f - pref->awareness) * prop_start_point.y + pref->awareness * state->head_position.y,
								(1.0f - pref->awareness) * prop_start_point.z + pref->awareness * state->head_position.z);
							OLD_render_debug_line(true, &prop_start_point, &origin, global_real_argb_yellow);
							OLD_render_debug_line(true, &origin, &state->head_position, global_real_argb_black);
						}
						break;
					case _prop_status_unacknowledged:
						OLD_render_debug_line(true, &prop_start_point, &state->head_position, global_real_argb_black);
						break;
					case _prop_status_orphan:
						{
							real_argb_color const *color;
							real_vector3d hint_vector;
							real_argb_color const *orphan_color;

							match_assert(THIS_FILE, 2433, view);
							color = view->orphan_inspected ? global_real_argb_purple : global_real_argb_blue;
							OLD_render_debug_line(true, &prop_start_point, &state->head_position, color);
							orphan_color = uninspected_orphan(pref) ? global_real_argb_yellow : global_real_argb_blue;
							set_real_vector3d(&hint_vector, view->orphan_hint_vector.i, view->orphan_hint_vector.j, 0.0f);
							OLD_render_debug_sphere(true, &state->head_position, 0.2f, orphan_color);
							OLD_render_debug_vector(true, &state->head_position, &hint_vector, 1.0f, orphan_color);
						}
						break;
					}

					point_from_line3d(&prop_start_point, global_up3d, 0.03f, &prop_start_point);

					if (pref->status >= _prop_status_orphan)
					{
						strcpy(temporary, "");
						if (pref->status >= _prop_status_orphan)
						{
							char buffer[256];
							strcpy(buffer, temporary);
							sprintf(temporary, "%so%d ", buffer, view->orphan_lifespan_ticks);
						}
						if (uninspected_orphan(pref))
						{
							char buffer[256];
							strcpy(buffer, temporary);
							sprintf(temporary, "%si%d ", buffer, view->orphan_inspection_ticks);
						}
						OLD_render_debug_string_at_point(&string_point, temporary, global_real_argb_pink);
						point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
					}

					if (ai_debug.render_props_target_weight)
					{
						real w = 0.0f;
						if (view != NULL)
						{
							w = view->target_weight;
						}
						OLD_render_debug_string_at_point(
							&string_point,
							csprintf(temporary, "%.2f", w),
							cprop->ignore ? global_real_argb_blue : (state->preferred_target ? global_real_argb_pink : global_real_argb_red));
						point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
						if (iterator.index == actor->target.target_prop_index)
						{
							OLD_render_debug_string_at_point(&string_point, "target", global_real_argb_white);
							point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
						}
					}

					if (ai_debug.render_props_unreachable && view != NULL && view->unreachable_ticks > 0)
					{
						OLD_render_debug_string_at_point(
							&string_point,
							csprintf(temporary, "unr %d %d", view->unreachable_ticks, view->last_unreachable_time == NONE ? NONE : game_time_get() - view->last_unreachable_time),
							global_real_argb_darkgreen);
						point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
					}

					if (ai_debug.render_props_unopposable && view != NULL && view->unopposable_enemy)
					{
						sprintf(temporary, "unopp c%d(%d) t%d", view->unopposable_casualties_inflicted, view->unopposable_casualty_decay_timer, view->unopposable_trigger_timer);
						if (view->unopposable_trigger_timer > 0)
						{
							char buffer[256];
							sprintf(buffer, "/%d h%d", view->unopposable_trigger_threshold, view->unopposable_trigger_hysteresis);
							strcat(temporary, buffer);
						}
						OLD_render_debug_string_at_point(&string_point, temporary, global_real_argb_pink);
						point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
						OLD_render_debug_line(true, &prop_start_point, &state->head_position, global_real_argb_pink);
						point_from_line3d(&prop_start_point, global_up3d, 0.03f, &prop_start_point);
					}
				}
			}

			if (ai_debug.render_props_unopposable && actor->emotions.unopposable_retreat_timer > 0)
			{
				prop_ref_datum *unopposable_pref = prop_ref_get(actor->emotions.unopposable_retreat_prop_index);
				prop_state *enemy_state = prop_state_get(unopposable_pref);
				real_point3d head;
				point_from_line3d(&actor->input.position.head_position, global_up3d, 0.03f, &head);
				OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "retreat t%d", actor->emotions.unopposable_retreat_timer), global_real_argb_red);
				OLD_render_debug_line(true, &head, &enemy_state->head_position, global_real_argb_red);
			}

			if (render_exclusive || ai_debug.render_props_web)
			{
				sprintf(temporary, "d%d o%d e%d f%d", dead_count, orphan_count, enemy_count, friend_count);
			}
			else
			{
				sprintf(temporary, "%d", total_count);
			}
			OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_green);
		}

		if (ai_debug.render_pursuit)
		{
			pursuit_location *pursuit_location = actor_get_pursuit_location(actor_index);
			if (pursuit_location != NULL)
			{
				if (pursuit_location->type == _pursuit_location_target && actor->target.target_prop_index != NONE)
				{
					prop_state *state = prop_state_get(actor->target.target_prop_index);
					OLD_render_debug_line(true, &actor->input.position.head_position, &state->body_position, actor_action_debug_color(actor_index));
				}
				else if (pursuit_location->type == _pursuit_location_position)
				{
					OLD_render_debug_line(true, &actor->input.position.head_position, &pursuit_location->position, actor_action_debug_color(actor_index));
				}
			}
		}

		if (ai_debug.render_idle_look)
		{
			ai_debug_render_idle_look(actor_index);
		}

		if (ai_debug.render_aiming_vectors && actor->meta.unit_index != NONE)
		{
			real_point3d p0;
			real_point3d p1;
			real_vector3d facing_vector;
			real_vector3d planar_left;

			if (actor->input.vehicle_index == NONE)
			{
				p0 = actor->input.position.head_position;
			}
			else
			{
				object_get_origin(actor->input.vehicle_index, &p0);
			}

			point_from_line3d(&p0, &actor->control.desired_facing_vector, 1.5f * unit->object.bounding_sphere_radius, &p1);
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_orange);
			OLD_render_debug_string_at_point(&p1, "facing", global_real_argb_orange);

			point_from_line3d(&p0, &actor->control.desired_aiming_vector, 1.4f * unit->object.bounding_sphere_radius, &p1);
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_green);
			OLD_render_debug_string_at_point(&p1, "aiming", global_real_argb_green);

			point_from_line3d(&p0, &actor->control.desired_looking_vector, 1.3f * unit->object.bounding_sphere_radius, &p1);
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_cyan);
			OLD_render_debug_string_at_point(&p1, "looking", global_real_argb_cyan);

			point_from_line3d(&p0, &actor->control.moving_towards_vector, 1.0f, &p1);
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);
			OLD_render_debug_string_at_point(&p1, "destination", global_real_argb_blue);

			point_from_line3d(&p0, global_up3d, -0.04f, &p0);
			unit_get_facing_vector(actor->meta.unit_index, &facing_vector);
			OLD_render_debug_vector(true, &p0, &facing_vector, 1.0f * unit->object.bounding_sphere_radius, global_real_argb_red);
			OLD_render_debug_vector(true, &p0, &unit->unit.aiming_vector, 1.0f * unit->object.bounding_sphere_radius, global_real_argb_darkgreen);
			OLD_render_debug_vector(true, &p0, &unit->unit.looking_vector, 1.0f * unit->object.bounding_sphere_radius, global_real_argb_blue);

			if (actor->control.moving_facing_direction == _actor_facing_forward)
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), "facing forward", global_real_argb_blue);
			}
			else if (actor->control.moving_facing_direction == _actor_facing_backward)
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), "facing backward", global_real_argb_blue);
			}
			else if (actor->control.moving_facing_direction == _actor_facing_left)
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), "facing left", global_real_argb_blue);
			}
			else if (actor->control.moving_facing_direction == _actor_facing_right)
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), "facing right", global_real_argb_blue);
			}
			else if (actor->control.moving_facing_direction == _actor_facing_free)
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), "facing free", global_real_argb_blue);
			}

			if (unit->object.type == _object_type_biped && unit->object.parent_object_index == NONE)
			{
				biped_definition *biped = biped_definition_get(unit->definition_index);
				real_vector3d throttle_vector;

				unit_get_facing_vector(actor->meta.unit_index, &facing_vector);
				if (TEST_FLAG(biped->biped.flags, _biped_flying_bit))
				{
					real_vector3d left_vector, up_vector;
					biped_build_flying_axes(&facing_vector, &left_vector, &up_vector);
					scale_vector3d(&facing_vector, actor->output.throttle.i, &throttle_vector);
					point_from_line3d((real_point3d *)&throttle_vector, &left_vector, (actor->output.throttle.j), (real_point3d *)&throttle_vector);
					point_from_line3d((real_point3d *)&throttle_vector, &up_vector, (actor->output.throttle.k), (real_point3d *)&throttle_vector);
				}
				else
				{
					set_real_vector3d(&planar_left, -facing_vector.j, facing_vector.i, 0.0f);
					scale_vector3d(&facing_vector, actor->output.throttle.i, &throttle_vector);
					point_from_line3d((real_point3d *)&throttle_vector, &planar_left, (actor->output.throttle.j), (real_point3d *)&throttle_vector);
				}

				point_from_line3d(&actor->input.position.body_position, global_up3d, 0.1f, &p0);
				OLD_render_debug_vector(true, &p0, &throttle_vector, 1.6f, global_real_argb_pink);
				OLD_render_debug_string_at_point(&p1, "throttle", global_real_argb_pink);
			}
		}

		if (ai_debug.render_gun_positions && actor->meta.unit_index != NONE)
		{
			real_vector3d *gun_offset = NULL;
			real_argb_color const *color = global_real_argb_red;
			character_weapon_properties *weapon_properties;
			real_vector3d aiming_facing = actor->input.aiming_vector;

			if (normalize2d((real_vector2d *)&aiming_facing) > 0.0f)
			{
				aiming_facing.k = 0.0f;
			}
			else
			{
				aiming_facing = actor->input.facing_vector;
			}

			weapon_properties = actor_weapon_properties_get(actor_index);
			if (weapon_properties != NULL)
			{
				if (actor->control.crouching)
				{
					if (magnitude_squared3d(&weapon_properties->gun_offset_crouch) > 0.0001f)
					{
						gun_offset = &weapon_properties->gun_offset_crouch;
						color = global_real_argb_magenta;
					}
				}
				else if (magnitude_squared3d(&weapon_properties->gun_offset_stand) > 0.0001f)
				{
					gun_offset = &weapon_properties->gun_offset_stand;
					color = global_real_argb_magenta;
				}
			}

			real_point3d gun_point;
			if (gun_offset == NULL)
			{
				gun_point = actor->input.position.head_position;
			}
			else
			{
				unit_estimate_position(actor->meta.unit_index, _unit_estimate_gun_position, &actor->input.position.body_position, &aiming_facing, gun_offset, &gun_point);
			}
			OLD_render_debug_vector(true, &gun_point, &actor->input.aiming_vector, 1.0f, color);
		}

		if ((ai_debug.render_targets || ai_debug.render_targets_last_visible) && actor->target.target_prop_index != NONE)
		{
			real_point3d p0;
			real_point3d p1;
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			real_argb_color const *target_color = global_real_argb_white;

			switch (target_get_prop_class(actor))
			{
			case _prop_class_partial_enemy: target_color = global_real_argb_grey; break;
			case _prop_class_dead_enemy: target_color = global_real_argb_green; break;
			case _prop_class_disregarded_orphan: target_color = global_real_argb_salmon; break;
			case _prop_class_inspected_orphan: target_color = global_real_argb_blue; break;
			case _prop_class_uninspected_orphan: target_color = global_real_argb_lightblue; break;
			case _prop_class_certain_orphan: target_color = global_real_argb_cyan; break;
			case _prop_class_visible_enemy: target_color = global_real_argb_yellow; break;
			case _prop_class_potentially_dangerous_enemy: target_color = global_real_argb_orange; break;
			case _prop_class_dangerous_enemy: target_color = global_real_argb_red; break;
			case _prop_class_damaging_enemy: target_color = global_real_argb_magenta; break;
			default: target_color = global_real_argb_black; break;
			}

			prop_state *state = prop_state_get(pref);
			prop_view *view = prop_view_get(pref);
			point_from_line3d(&actor->input.position.head_position, global_down3d, 0.01f, &p0);
			point_from_line3d(&state->head_position, global_down3d, 0.01f, &p1);
			OLD_render_debug_line(true, &p0, &p1, target_color);

			if (ai_debug.render_targets_last_visible && view != NULL && view->last_visible_time != NONE)
			{
				OLD_render_debug_sphere(true, &state->head_position, 0.2f, target_color);
			}

			if (view != NULL && view->unreachable_ticks > 0 && (!ai_debug.render_props || !ai_debug.render_props_unreachable))
			{
				OLD_render_debug_string_at_point(
					ai_debug_drawstack(),
					csprintf(temporary, "unr %d %d", view->unreachable_ticks, view->last_unreachable_time == NONE ? NONE : game_time_get() - view->last_unreachable_time),
					global_real_argb_darkgreen);
			}
		}

		if (ai_debug.render_states)
		{
			observer_result const *camera = observer_get_camera(0);
			if (camera != NULL)
			{
				real_point3d from_point;
				point_from_line3d(&camera->position, &camera->forward, 0.05f, &from_point);
				OLD_render_debug_line(true, &from_point, &actor->input.position.head_position, actor_action_debug_color(actor_index));
			}
		}

		if (ai_debug.render_current_state)
		{
			OLD_render_debug_string_at_point(ai_debug_drawstack(), "AI_RENDER_STATE is DEPRECATED", global_real_argb_purple);
		}

		if (ai_debug.render_shooting)
		{
			if (actor_debug->firing_decision != _firing_decision_no_target)
			{
				OLD_render_debug_string_at_point(
					ai_debug_drawstack(),
					csprintf(temporary, "%srof %.1f err %.1f dmg %.1f blk %d",
						actor_move_animation_busy(actor_index) ? "busy " : "",
						actor_debug->shooting_rof,
						actor->control.burst_error,
						actor->control.burst_damage_modifier,
						actor->control.blocked_timer),
					global_real_argb_white);

				if (actor->emotions.berserk)
				{
					OLD_render_debug_string_at_point(ai_debug_drawstack(), "berserk", global_real_argb_yellow);
				}
				else if (actor->control.firing_at_new_target)
				{
					/* nothing to say */
				}
				else if (actor->control.firing_while_moving)
				{
					OLD_render_debug_string_at_point(ai_debug_drawstack(), "moving", global_real_argb_green);
				}

				switch (actor->control.fire_state)
				{
				case _actor_fire_state_none:
					OLD_render_debug_string_at_point(ai_debug_drawstack(), "none", global_real_argb_red);
					break;
				case _actor_fire_state_holding:
					OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "delay %d", actor->control.fire_state_timer), global_real_argb_red);
					break;
				case _actor_fire_state_bursting:
					OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "burst %d", actor->control.fire_state_timer), global_real_argb_red);
					break;
				case _actor_fire_state_pausing:
					OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "pause %d", actor->control.fire_state_timer), global_real_argb_red);
					break;
				case _actor_fire_state_wild:
					OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "wildfire %d", actor->control.fire_state_timer), global_real_argb_red);
					break;
				default:
					match_halt(THIS_FILE, 3312);
					break;
				}
			}

			if (actor_debug->firing_decision >= 0 && actor_debug->firing_decision < NUMBER_OF_FIRING_DECISIONS)
			{
				char const *firing_decision_names[NUMBER_OF_FIRING_DECISIONS] =
				{
					"firing disabled",
					"animation busy",
					"wrong target",
					"no target",
					"outside active region",
					"not visible",
					"outside range",
					"blocked",
					"first burst align",
					"first burst delay",
					"burst pause align",
					"burst pause",
					"firing wildly",
					"bursting",
					"in midair",
					"not crouching",
					"not standing",
					"not stationary",
					"underwater",
					"minimum range"
				};
				OLD_render_debug_string_at_point(ai_debug_drawstack(), firing_decision_names[actor_debug->firing_decision], global_real_argb_blue);
			}
		}

		if (ai_debug.render_grenades)
		{
			if (actor_debug->grenade_eval_time != NONE && actor_debug->grenade_eval_time + TICKS_PER_SECOND / 4 >= game_time_get())
			{
				switch (actor_debug->grenade_decision)
				{
				case _grenade_vehicle: strcpy(temporary, "in vehicle"); break;
				case _grenade_unit_busy: strcpy(temporary, "unit busy"); break;
				case _grenade_being_hurt: sprintf(temporary, "dmg %.2f", actor_debug->grenade_current_damage); break;
				case _grenade_no_grenades: strcpy(temporary, "no grenades"); break;
				case _grenade_random_failed: sprintf(temporary, "random %.2f > %.2f", actor_debug->grenade_random_value, actor_debug->grenade_random_chance); break;
				case _grenade_encounter_timeout: sprintf(temporary, "encounter time %d", actor_debug->grenade_encounter_timeout_ticks); break;
				case _grenade_target_failed: strcpy(temporary, "no target"); break;
				case _grenade_not_enough_enemies: sprintf(temporary, "not enough enemy %d < %d", actor_debug->grenade_enemy_count, actor_debug->grenade_required_enemy_count); break;
				case _grenade_collateral_damage: strcpy(temporary, "collateral dmg"); break;
				case _grenade_trajectory_failed: strcpy(temporary, "no trajectory"); break;
				case _grenade_success: strcpy(temporary, "success"); break;
				default: strcpy(temporary, "<unknown>"); break;
				}
				OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_pink);
			}

			if (actor->control.grenade_trying_to_throw)
			{
				OLD_render_debug_string_at_point(
					ai_debug_drawstack(),
					csprintf(temporary, "trying: %sbusy dmg %.1f",
						(actor->meta.unit_index != NONE && unit_is_busy(actor->meta.unit_index)) ? "" : "not-",
						unit == NULL ? 0.0f : unit->object.current_body_damage),
					global_real_argb_pink);
				OLD_render_debug_sphere(true, &actor->control.grenade_current_target, 0.3f, global_real_argb_red);
				OLD_render_debug_string_at_point(&actor->control.grenade_current_target, "grenade target", global_real_argb_red);
			}
			else if (actor_debug->grenade_attempt_valid)
			{
				OLD_render_debug_sphere(true, &actor_debug->last_grenade_attempt, 0.3f, global_real_argb_orange);
				OLD_render_debug_string_at_point(&actor_debug->last_grenade_attempt, "grenade attempt", global_real_argb_orange);
			}
		}

		if (ai_debug.render_danger_zones && actor->danger_zone.danger_type > _actor_danger_zone_none)
		{
			real_argb_color const *color = actor->danger_zone.currently_perceived
				? (actor->danger_zone.acknowledgement_timer > 0 ? global_real_argb_white : (actor->danger_zone.noticed_danger ? global_real_argb_yellow : global_real_argb_blue))
				: global_real_argb_darkgreen;
			OLD_render_debug_line(true, &actor->input.position.head_position, &actor->danger_zone.position, color);
			OLD_render_debug_sphere(true, &actor->danger_zone.position, actor->danger_zone.danger_radius, global_real_argb_red);
			OLD_render_debug_line(true, &actor->danger_zone.position, &actor->danger_zone.predict_danger_position, global_real_argb_red);
			OLD_render_debug_sphere(true, &actor->danger_zone.bounding_sphere_center, actor->danger_zone.bounding_sphere_radius, global_real_argb_orange);

			if (actor->danger_zone.danger_type == _actor_danger_zone_projectile)
			{
				OLD_render_debug_string_at_point(
					&actor->danger_zone.position,
					actor->danger_zone.time_until_explosion == NONE ? "NONE" : csprintf(temporary, "%d", actor->danger_zone.time_until_explosion),
					color);
			}
			if (actor->danger_zone.danger_type == _actor_danger_zone_suicide)
			{
				OLD_render_debug_string_at_point(
					&actor->danger_zone.position,
					actor->danger_zone.time_until_explosion == NONE ? "NONE" : csprintf(temporary, "%d", actor->danger_zone.time_until_explosion),
					color);
			}

			if (actor_debug->danger_avoidance_time != NONE && actor_debug->danger_avoidance_time + TICKS_PER_SECOND / 2 >= game_time_get())
			{
				if (actor_debug->danger_abandoned_path)
				{
					OLD_render_debug_string_at_point(ai_debug_drawstack(), "discarded fp", global_real_argb_magenta);
				}

				bool render_decision = true;
				switch (actor_debug->danger_decision)
				{
				case _danger_avoidance_none: render_decision = false; break;
				case _danger_avoidance_unnoticed: strcpy(temporary, "unnoticed"); break;
				case _danger_avoidance_animation_busy: strcpy(temporary, "animation busy"); break;
				case _danger_avoidance_vehicle: strcpy(temporary, "in vehicle"); break;
				case _danger_avoidance_far_away: sprintf(temporary, "far away (%.1f > %.1f)", actor_debug->danger_far_dist, actor_debug->danger_far_radius); break;
				case _danger_avoidance_outside_zone: sprintf(temporary, "outside (%.1f > %.1f)", actor_debug->danger_zone_dist, actor_debug->danger_zone_radius); break;
				case _danger_avoidance_evasion_disallowed: strcpy(temporary, "evasion not allowed"); break;
				case _danger_avoidance_no_safe_direction: strcpy(temporary, "no safe direction"); break;
				case _danger_avoidance_no_desire:
					if (actor_debug->danger_intersect_time == REAL_MAX)
					{
						strcpy(temporary, "no desire (no int'n)");
					}
					else
					{
						sprintf(temporary, "no desire (int'n %.1f)", actor_debug->danger_intersect_time);
					}
					break;
				case _danger_avoidance_can_avoid: strcpy(temporary, "can avoid"); break;
				case _danger_avoidance_imminent_explosion: strcpy(temporary, "imminent explosion"); break;
				case _danger_avoidance_imminent_impact: strcpy(temporary, "imminent impact"); break;
				case _danger_avoidance_no_animation: strcpy(temporary, "no animation"); break;
				case _danger_avoidance_attached_to_us: strcpy(temporary, "attached to us"); break;
				default: strcpy(temporary, "<error>"); break;
				}

				if (render_decision)
				{
					OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_magenta);
				}
			}

			if (actor_debug->dive_decision_time != NONE && actor_debug->dive_decision_time + TICKS_PER_SECOND / 2 >= game_time_get())
			{
				switch (actor_debug->dive_decision)
				{
				case _dive_not_attempted: strcpy(temporary, "not attempted"); break;
				case _dive_cannot_move: strcpy(temporary, "cannot move"); break;
				case _dive_no_animation: strcpy(temporary, "animation unavailable"); break;
				case _dive_animation_failure: strcpy(temporary, "animation failed"); break;
				case _dive_success: strcpy(temporary, "success"); break;
				default: strcpy(temporary, "<error>"); break;
				}
				OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_purple);
			}
		}

		if (ai_debug.render_trigger && TEST_BIT(actor->output.control_flags, _unit_control_weapon_primary_trigger_bit))
		{
			OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "trigger %.1f", actor->output.analog_primary_trigger), global_real_argb_yellow);
		}

		if (ai_debug.render_control && actor->meta.unit_index != NONE)
		{
			char const *control_flag_names[k_unit_control_flags_count] =
			{
				"crouch",
				"jump",
				"light",
				"exactfacing",
				"action",
				"equipment",
				"melee",
				"leanleft",
				"leanright",
				"lunge",
				"reload",
				"trigger",
				"trigger2",
				"grenade",
				"swapweapons",
				"jetpack"
			};
			short num_flags = 0;
			short i;

			strcpy(temporary, "");
			for (i = 0; i < k_unit_control_flags_count; i++)
			{
				if (TEST_FLAG(actor->output.control_flags, i))
				{
					if (num_flags > 0)
					{
						strcat(temporary, " ");
					}
					if (i < NUMBEROF(control_flag_names))
					{
						strcat(temporary, control_flag_names[i]);
					}
					else
					{
						char buffer[80];
						sprintf(buffer, "<unknown %d>", i);
						strcat(temporary, buffer);
					}
					num_flags++;
				}
			}
			if (num_flags > 0)
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_yellow);
			}

			num_flags = 0;
			strcpy(temporary, "");
			for (i = 0; i < k_unit_control_flags_count; i++)
			{
				if (TEST_FLAG(actor->output.persistent_control_flags, i))
				{
					if (num_flags > 0)
					{
						strcat(temporary, " ");
					}
					if (i < NUMBEROF(control_flag_names))
					{
						strcat(temporary, control_flag_names[i]);
					}
					else
					{
						char buffer[80];
						sprintf(buffer, "<unknown %d>", i);
						strcat(temporary, buffer);
					}
					num_flags++;
				}
			}
			if (num_flags > 0)
			{
				char buffer[80];
				sprintf(buffer, ": persistent %d", actor->output.persistent_control_ticks);
				strcat(temporary, buffer);
				OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_orange);
			}

			{
				char const *movement_names[6] = { "noncombat", "asleep", "combat", "flee" };
				char const *aiming_speed_names[k_unit_aiming_speeds_count] = { "alert", "casual" };
				OLD_render_debug_string_at_point(
					ai_debug_drawstack(),
					csprintf(temporary, "m-%s a-%s",
						movement_names[actor->output.movement_type],
						aiming_speed_names[actor->output.aiming_speed]),
					global_real_argb_magenta);
			}

			if (TEST_BIT(actor->output.control_flags, _unit_control_weapon_primary_trigger_bit))
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "analog %.2f", actor->output.analog_primary_trigger), global_real_argb_cyan);
			}

			if (actor->output.animation.impulse != NONE)
			{
				real_point3d base_point;
				point_from_line3d(&actor->input.position.body_position, global_up3d, 0.2f, &base_point);
				real_vector3d alignment_vector_3d;
				*(real_vector2d *)&alignment_vector_3d = actor->output.animation.alignment_vector;
				alignment_vector_3d.k = 0.0f;
				OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "animation %d", actor->output.animation.impulse), global_real_argb_pink);
				OLD_render_debug_vector(true, &base_point, &alignment_vector_3d, 1.0f, global_real_argb_pink);
			}

			{
				real_point3d p1, p0;
				point_from_line3d(&actor->input.position.head_position, global_up3d, 0.01f, &p0);
				point_from_line3d(&actor->input.position.head_position, &actor->output.facing_vector, 1.3f, &p1);
				point_from_line3d(&p1, global_up3d, 0.01f, &p1);
				OLD_render_debug_line(true, &p0, &p1, global_real_argb_red);

				point_from_line3d(&actor->input.position.head_position, &actor->output.aiming_vector, 1.2f, &p1);
				point_from_line3d(&p1, global_up3d, 0.02f, &p1);
				OLD_render_debug_line(true, &p0, &p1, global_real_argb_green);

				point_from_line3d(&actor->input.position.head_position, &actor->output.looking_vector, 1.1f, &p1);
				point_from_line3d(&p1, global_up3d, 0.03f, &p1);
				OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);

				if (unit->object.type == _object_type_biped && unit->object.parent_object_index == NONE)
				{
					biped_definition *biped = biped_definition_get(unit->definition_index);
					real_vector3d facing_vector;
					real_vector3d planar_left, throttle_vector;

					unit_get_facing_vector(actor->meta.unit_index, &facing_vector);
					if (TEST_FLAG(biped->biped.flags, _biped_flying_bit))
					{
						real_vector3d left_vector, up_vector;
						biped_build_flying_axes(&facing_vector, &left_vector, &up_vector);
						scale_vector3d(&facing_vector, actor->output.throttle.i, &throttle_vector);
						point_from_line3d((real_point3d *)&throttle_vector, &left_vector, (actor->output.throttle.j), (real_point3d *)&throttle_vector);
						point_from_line3d((real_point3d *)&throttle_vector, &up_vector, (actor->output.throttle.k), (real_point3d *)&throttle_vector);
					}
					else
					{
						set_real_vector3d(&planar_left, -facing_vector.j, facing_vector.i, 0.0f);
						scale_vector3d(&facing_vector, actor->output.throttle.i, &throttle_vector);
						point_from_line3d((real_point3d *)&throttle_vector, &planar_left, (actor->output.throttle.j), (real_point3d *)&throttle_vector);
					}

					point_from_line3d(&actor->input.position.body_position, global_up3d, 0.1f, &p0);
					OLD_render_debug_vector(true, &p0, &throttle_vector, 1.0f, global_real_argb_purple);
				}
			}
		}

		if (ai_debug.render_charge_decisions
			&& actor_debug->charge_last_time != NONE
			&& actor_debug->charge_last_time + TICKS_PER_SECOND >= game_time_get())
		{
			switch (actor_debug->charge_decision)
			{
			case _charge_vehicle_success: strcpy(temporary, "vehicle-success"); break;
			case _charge_vehicle_not_driver: strcpy(temporary, "vehicle-notdriver"); break;
			case _charge_melee_swarm_cant: strcpy(temporary, "melee-swarmcan't"); break;
			case _charge_melee_inhibited: strcpy(temporary, "melee-inhibited"); break;
			case _charge_melee_notarget: strcpy(temporary, "melee-notarget"); break;
			case _charge_melee_no_animation: sprintf(temporary, "melee-noanimation (%sairborne)", actor_debug->charge_leaping ? "" : "not-"); break;
			case _charge_melee_cannot_move: sprintf(temporary, "melee-cannotmove (%f)", actor_debug->charge_accept_radius); break;
			case _charge_melee_success: sprintf(temporary, "melee-success (%sairborne)", actor_debug->charge_leaping ? "" : "not-"); break;
			case _charge_stalking_success: strcpy(temporary, "stalking-success"); break;
			case _charge_close_success: strcpy(temporary, "close-success"); break;
			default: sprintf(temporary, "<unknown charge-setup decision %d>", actor_debug->charge_decision); break;
			}
			OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_red);
		}

		if (ai_debug.render_melee_check
			&& actor_debug->last_melee_time != NONE
			&& actor_debug->last_melee_time + TICKS_PER_SECOND >= game_time_get())
		{
			OLD_render_debug_vector(true, &actor_debug->melee_origin, &actor_debug->melee_facing_vector, 1.5f, global_real_argb_red);
			OLD_render_debug_point(true, &actor_debug->melee_target_position, 0.2f, global_real_argb_red);
			if (!actor_debug->melee_point_blank)
			{
				OLD_render_debug_line(true, &actor_debug->melee_target_position, &actor_debug->melee_estimated_target_position, global_real_argb_purple);
				OLD_render_debug_sphere(true, &actor_debug->melee_estimated_target_position, 0.2f, global_real_argb_purple);

				real_point3d p0, p1, center;
				point_from_line3d(&actor_debug->melee_origin, &actor_debug->melee_vector_to_target, (actor_debug->melee_maximum_range), &p0);
				OLD_render_debug_line(true, &actor_debug->melee_origin, &p0, global_real_argb_green);
				point_from_line3d(&actor_debug->melee_origin, &actor_debug->melee_vector_to_target, (actor_debug->melee_minimum_range), &center);
				real_vector3d perp;
				perpendicular3d(&actor_debug->melee_vector_to_target, &perp);
				point_from_line3d(&center, &perp, 0.3f, &p0);
				point_from_line3d(&center, &perp, -0.3f, &p1);
				OLD_render_debug_line(true, &p0, &p1, global_real_argb_green);
			}
			OLD_render_debug_vector(true, &actor_debug->melee_origin, &actor_debug->melee_vector_to_target, 2.0f,
				actor_debug->melee_attack
					? (actor_debug->melee_point_blank ? global_real_argb_yellow : global_real_argb_purple)
					: global_real_argb_white);
		}

		if (ai_debug.render_vehicle_avoidance
			&& actor_debug->vehicle_avoidance_time != NONE
			&& actor_debug->vehicle_avoidance_time + TICKS_PER_SECOND >= game_time_get())
		{
			OLD_render_debug_line(true, &actor_debug->vehicle_avoidance_point, &actor_debug->vehicle_intended_entry_point, global_real_argb_green);
			OLD_render_debug_sphere(true, &actor_debug->vehicle_center, actor_debug->vehicle_radius, global_real_argb_yellow);

			real_point3d p0, p1;
			p0 = p1 = actor_debug->vehicle_intended_entry_point;
			p0.x -= 0.2f; p1.x += 0.2f;
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_red);
			p0.x += 0.2f; p1.x -= 0.2f;
			p0.y -= 0.2f; p1.y += 0.2f;
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_red);
			p0.y += 0.2f; p1.y -= 0.2f;
			p0.z -= 0.2f; p1.z += 0.2f;
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_red);

			real_vector3d vector;
			vector_from_points3d(&actor_debug->vehicle_avoidance_point, &actor_debug->vehicle_intended_entry_point, &vector);
			real_point3d hit_point;
			point_from_line3d(&actor_debug->vehicle_avoidance_point, &vector, (actor_debug->vehicle_intersect_t), &hit_point);
			p0 = p1 = hit_point;
			p0.x -= 0.2f; p1.x += 0.2f;
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);
			p0.x += 0.2f; p1.x -= 0.2f;
			p0.y -= 0.2f; p1.y += 0.2f;
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);
			p0.y += 0.2f; p1.y -= 0.2f;
			p0.z -= 0.2f; p1.z += 0.2f;
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);

			if (actor_debug->vehicle_modified)
			{
				OLD_render_debug_line(true, &actor_debug->vehicle_center, &actor_debug->vehicle_modified_point, global_real_argb_yellow);
				OLD_render_debug_line(true, &actor_debug->vehicle_avoidance_point, &actor_debug->vehicle_modified_point, global_real_argb_red);
				real_point3d p0, p1;
				p0 = p1 = actor_debug->vehicle_modified_point;
				p0.x -= 0.2f; p1.x += 0.2f;
				OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);
				p0.x += 0.2f; p1.x -= 0.2f;
				p0.y -= 0.2f; p1.y += 0.2f;
				OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);
				p0.y += 0.2f; p1.y -= 0.2f;
				p0.z -= 0.2f; p1.z += 0.2f;
				OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);
			}
		}

		if (ai_debug.render_projectile_aiming
			&& actor_debug->aim_last_time != NONE
			&& actor_debug->aim_last_time + TICKS_PER_SECOND / 2 >= game_time_get())
		{
			real_point3d p0, p1;
			p0 = p1 = actor_debug->aim_last_origin;
			p0.x -= 0.2f; p1.x += 0.2f;
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);
			p0.x += 0.2f; p1.x -= 0.2f;
			p0.y -= 0.2f; p1.y += 0.2f;
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);
			p0.y += 0.2f; p1.y -= 0.2f;
			p0.z -= 0.2f; p1.z += 0.2f;
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);

			OLD_render_debug_vector(true, &actor_debug->aim_last_origin, &actor_debug->aim_last_vector, 2.0f, actor_debug->aim_last_by_vector ? global_real_argb_blue : global_real_argb_red);
			if (!actor_debug->aim_last_by_vector)
			{
				OLD_render_debug_sphere(true, &actor_debug->aim_last_target, 0.2f, global_real_argb_red);
			}
			if (actor_debug->aim_last_rotated)
			{
				OLD_render_debug_vector(true, &actor->input.position.head_position, &actor_debug->aim_last_rotated_original_vector, 1.0f, global_real_argb_white);
				OLD_render_debug_vector(true, &actor_debug->aim_last_origin, &actor_debug->aim_last_rotated_vector, 2.0f, global_real_argb_purple);
			}
		}

		if (ai_debug.render_burst_geometry && actor->control.fire_state == _actor_fire_state_bursting)
		{
			OLD_render_debug_line(true, &actor->control.burst_initial_position, &actor_debug->burst_last_known_position, global_real_argb_green);
			if (magnitude_squared3d(&actor_debug->burst_lead_vector) > 0.0001f)
			{
				OLD_render_debug_vector(true, &actor_debug->burst_tracked_position, &actor_debug->burst_lead_vector, 1.0f, global_real_argb_purple);
			}

			real_point3d p1 = actor->control.burst_origin;
			real_point3d p0 = p1;
			p0.x -= 0.2f;
			p1.x += 0.2f;
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);
			p0.x += 0.2f;
			p1.x -= 0.2f;
			p0.y -= 0.2f;
			p1.y += 0.2f;
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);
			p0.y += 0.2f;
			p1.y -= 0.2f;
			p0.z -= 0.2f;
			p1.z += 0.2f;
			OLD_render_debug_line(true, &p0, &p1, global_real_argb_blue);

			OLD_render_debug_sphere(true, &actor->control.burst_target, 0.1f, global_real_argb_red);
			OLD_render_debug_vector(true, &actor->control.burst_target, &actor->control.burst_adjustment, 5.0f, global_real_argb_red);
		}

		if (render_exclusive && ai_debug.render_vision_cones)
		{
			real max_distance;
			real perception_factor;
			real_point3d last_points[2][2][2];
			real const angle_step = DEGREES_TO_RADIANS(5.0f);
			real_argb_color const *const *colors[2] = { &global_real_argb_red, &global_real_argb_blue };
			real angle_itr;
			character_perception_properties *perception_properties = character_definition_perception_properties_get(actor->meta.character_definition_index);
			if (actor_debug->vision_last_time != NONE && actor_debug->vision_last_time + TICKS_PER_SECOND / 2 >= game_time_get())
			{
				max_distance = actor_debug->vision_last_maximum_distance;
				perception_factor = actor_debug->vision_last_perception_factor;
			}
			else
			{
				max_distance = perception_properties->maximum_vision_distance;
				perception_factor = 1.0f;
			}

			OLD_render_debug_vector(true, &actor->input.position.head_position, &actor->input.looking_vector, max_distance * perception_factor, global_real_argb_yellow);

			for (angle_itr = 0.0f; angle_itr < perception_properties->peripheral_vision_angle + angle_step; angle_itr += angle_step)
			{
				real_point3d current_points[2][2][2];
				real distances[2];
				real_vector3d direction_vector[2][2];
				short ring_index;
				short side_index;
				short height_index;
				real actual_angle = MIN(angle_itr, perception_properties->peripheral_vision_angle);

				{
					real cosine_vertical_angle[2];
					real cosine_horizontal_angle = cosine(actual_angle);
					real sine_horizontal_angle = sine(actual_angle);
					real sine_vertical_angle[2];

					cosine_vertical_angle[0] = cosine(DEGREES_TO_RADIANS(30.0f));
					sine_vertical_angle[0] = sine(DEGREES_TO_RADIANS(30.0f));
					cosine_vertical_angle[1] = cosine(DEGREES_TO_RADIANS(45.0f));
					sine_vertical_angle[1] = -sine(DEGREES_TO_RADIANS(45.0f));

					for (side_index = 0; side_index < 2; side_index++)
					{
						for (height_index = 0; height_index < 2; height_index++)
						{
							real_vector3d headspace_vector;
							headspace_vector.i = cosine_horizontal_angle * cosine_vertical_angle[height_index];
							headspace_vector.j = (real)(side_index == 0 ? 1 : -1) * sine_horizontal_angle * cosine_vertical_angle[height_index];
							headspace_vector.k = sine_vertical_angle[height_index];

							direction_vector[side_index][height_index] = *global_zero_vector3d;
							point_from_line3d(
								(real_point3d *)&direction_vector[side_index][height_index],
								&actor->input.looking_vector,
								headspace_vector.i,
								(real_point3d *)&direction_vector[side_index][height_index]);
							point_from_line3d(
								(real_point3d *)&direction_vector[side_index][height_index],
								&actor->input.looking_left_vector,
								headspace_vector.j,
								(real_point3d *)&direction_vector[side_index][height_index]);
							point_from_line3d(
								(real_point3d *)&direction_vector[side_index][height_index],
								&actor->input.looking_up_vector,
								headspace_vector.k,
								(real_point3d *)&direction_vector[side_index][height_index]);
						}
					}
				}

				actor_get_vision_distances(actor_index, max_distance, perception_factor, actual_angle, &distances[0], &distances[1]);

				for (ring_index = 0; ring_index < 2; ring_index++)
				{
					for (side_index = 0; side_index < 2; side_index++)
					{
						for (height_index = 0; height_index < 2; height_index++)
						{
							point_from_line3d(
								&actor->input.position.head_position,
								&direction_vector[side_index][height_index],
								(distances[ring_index]),
								&current_points[ring_index][side_index][height_index]);
							if (angle_itr > 0.0f || side_index == 0)
							{
								OLD_render_debug_line(true, &current_points[ring_index][side_index][height_index], &actor->input.position.head_position, *colors[ring_index]);
							}
							if (angle_itr > 0.0f)
							{
								OLD_render_debug_line(
									true,
									&last_points[ring_index][side_index][height_index],
									&current_points[ring_index][side_index][height_index],
									*colors[ring_index]);
							}
						}
						if (angle_itr > 0.0f || side_index == 0)
						{
							OLD_render_debug_line(true, &current_points[ring_index][side_index][0], &current_points[ring_index][side_index][1], *colors[ring_index]);
						}
					}
				}
				csmemcpy(last_points, current_points, sizeof(last_points));
			}
		}

		if (render_exclusive && ai_debug.render_detailed_state)
		{
			short tabs[] = { 100, 175, 250, 325, 400, 475, 550 };
			char detail_buffer[1024];
			sprintf(detail_buffer, "|n|n|n|n");

			if (actor->meta.unit_index != NONE)
			{
				sprintf(detail_buffer + strlen(detail_buffer), "body|t%3.2f|t[0.0,%3.2f]|nshield|t%3.2f|t[0.0,%3.2f]|n|n",
					object_get_actual_body_vitality(actor->meta.unit_index, false),
					object_get_maximum_body_vitality(actor->meta.unit_index, false),
					object_get_actual_shield_vitality(actor->meta.unit_index, false),
					object_get_maximum_shield_vitality(actor->meta.unit_index, false));
			}

			sprintf(detail_buffer + strlen(detail_buffer), "|ntype|tstate|tvis|taud|tlos|ttarget|tlook|n");

			actor_prop_ref_iterator iterator;
			actor_prop_ref_iterator_new(&iterator, actor_index);
			prop_ref_datum *pref;
			while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
			{
				prop_state *state = prop_state_get(pref);
				prop_view *view = prop_view_get(pref);
				if (view != NULL)
				{
					char const *states[NUMBER_OF_PROP_STATES] = { "-----", "->ack", "ack->", " ack ", "orph" };
					char const *perceptions[NUMBER_OF_ACTOR_PERCEPTION_TYPES] = { "", "part", "full" };
					char const *los[NUMBER_OF_AI_LINE_OF_SIGHTS] = { "clear", "occl", "f/cvr", "to/cvr", "obstr" };
					char const *light_levels[NUMBER_OF_PROP_LIGHTING_STATES] = { " (dark)", " (dim)", "" };

					sprintf(detail_buffer + strlen(detail_buffer), "%s|t%s|t%s%s|t%s|t%s|t%3.2f|t%3.2f|n",
						tag_get_name(object_get(pref->object_index)->definition_index),
						states[pref->status],
						perceptions[view->visibility],
						light_levels[state->lighting],
						perceptions[view->audibility],
						los[view->line_of_sight],
						view->target_weight,
						view->look_interest);
				}
			}

			draw_string_set_tab_stops(tabs, NUMBEROF(tabs));
			draw_string_set_color(global_real_argb_white);
			rasterizer_draw_string(NULL, NULL, NULL, 0, detail_buffer);
			draw_string_set_tab_stops(NULL, 0);
		}

		if (ai_debug.render_paths && (!ai_debug.render_paths_selected_only || render_exclusive))
		{
			if (ai_debug.render_paths_current && actor_path_has_path(actor_index))
			{
				real_argb_color const *color = actor->control.path.at_destination
					? global_real_argb_yellow
					: (actor->control.path.path.steps_finish_path ? global_real_argb_pink : global_real_argb_purple);
				short first_index = actor->control.path.path.step_index;
				real_point3d offset_point;

				OLD_render_debug_line_offset(true, &actor->input.position.body_position, &actor->control.path.path.steps[first_index].point, color, 0.1f);
				for (short index = first_index; index < actor->control.path.path.step_count; index++)
				{
					if (index > first_index)
					{
						OLD_render_debug_line_offset(
							true,
							&actor->control.path.path.steps[index - 1].point,
							&actor->control.path.path.steps[index].point,
							color,
							0.1f);
					}
					point_from_line3d(&actor->control.path.path.steps[index].point, global_up3d, 0.1f, &offset_point);
					OLD_render_debug_tick(true, &offset_point, global_up3d, 0.02f, color);
				}

				point_from_line3d(&actor->control.path.path.endpoint.point, global_up3d, 0.1f, &offset_point);
				OLD_render_debug_sphere(true, &offset_point, 0.15f, color);
			}

			if (actor_path_has_path(actor_index))
			{
				sprintf(temporary, "following path (%d/%d%s)",
					actor->control.path.path.step_index,
					actor->control.path.path.step_count,
					actor_path_at_destination(actor_index) ? " (at destination)" : "");
			}
			else
			{
				strcpy(temporary, "no current path");
			}

			if (actor->emotions.ignorant_of_broken_surfaces)
			{
				strcat(temporary, " [ignorant]");
			}
			OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_orange);

			if (actor_debug->last_path_refresh == NONE || actor_debug->last_path_refresh + 5 * TICKS_PER_SECOND < game_time_get())
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), "not refreshing path", global_real_argb_blue);
			}
			else
			{
				OLD_render_debug_string_at_point(
					ai_debug_drawstack(),
					csprintf(temporary, "path refreshed (%d)", game_time_get() - actor_debug->last_path_refresh),
					global_real_argb_blue);

				if (path == NULL || !path->valid)
				{
					OLD_render_debug_string_at_point(ai_debug_drawstack(), "path debugging not available", global_real_argb_red);
				}
				else
				{
					ai_debug_render_path_storage(path);
				}
			}
		}

		if (ai_debug.render_postcombat)
		{
			/* the postcombat display was removed, but its script flag remains */
		}

		if (ai_debug.render_behavior_stack)
		{
			for (short layer = 0; layer <= actor->state.leaf_layer; layer++)
			{
				short bindex = actor->state.behavior_states[layer].behavior_index;
				OLD_render_debug_string_at_point(ai_debug_drawstack(), behavior_names[bindex], global_real_argb_green);
			}
		}

		if (ai_debug.render_combat_status)
		{
			OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Combat status: %i", actor->state.combat_status), global_real_argb_red);
		}

		if (ai_debug.render_vehicle_turns)
		{
			if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_ground && ai_debug.valid_turn_info)
			{
				debug_warthog_turn_info(actor_index);
			}
			else if (actor->input.vehicle_driver_type == _actor_vehicle_driver_nondirectional_flying)
			{
				debug_nondirectional_flying_turn_info(actor_index);
			}
			else if (actor->input.vehicle_driver_type == _actor_vehicle_driver_nondirectional_ground)
			{
				debug_nondirectional_ground_turn_info(actor_index);
			}
		}

		if (ai_debug.debug_prop_refresh && ai_debug.refreshed_prop_index != NONE)
		{
			prop_ref_datum *pref = PROP_REF_TRY_AND_GET(ai_debug.refreshed_prop_index);
			if (pref != NULL)
			{
				object_datum *object = object_try_and_get(pref->object_index);
				if (object != NULL)
				{
					real_point3d object_position;
					object_get_origin(pref->object_index, &object_position);
					OLD_render_debug_line(true, &actor->input.position.head_position, &object_position, global_real_argb_yellow);
					ai_debug.refreshed_prop_index = NONE;
				}
			}
		}

		if (ai_debug.render_tracked_props)
		{
			actor_prop_ref_iterator iterator;
			actor_prop_ref_iterator_new(&iterator, actor_index);
			prop_ref_datum *pref;
			while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
			{
				prop_view *view = prop_view_get(pref);
				if (view != NULL)
				{
					prop_datum *cprop = prop_get(pref->prop_index);
					real_point3d object_position;
					object_get_origin(cprop->object_index, &object_position);
					real_point3d head;
					point_from_line3d(&object_position, global_up3d, 0.5f, &head);
					ai_debug_drawstack_setup(&head);
					OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Awareness: %.4f", view->awareness_of_me), global_real_argb_green);
					OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Scariness: %.4f", view->scariness), global_real_argb_green);
					if (cprop != NULL)
					{
						OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Damage sustained: %.4f", cprop->damage_sustained), global_real_argb_green);
						OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Damage inflicted: %.4f", cprop->damage_inflicted), global_real_argb_green);
					}
					OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Target weight: %.4f", view->target_weight), global_real_argb_green);
					OLD_render_debug_line(true, &actor->input.position.head_position, &object_position, global_real_argb_green);
				}
			}
		}
	}
}

static void ai_debug_render_firing_positions(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.squad_index == NONE)
	{
		return;
	}

	real width = 0.25f;

	if (global_ai_debug_firing_position_color_count == NONE)
	{
		global_ai_debug_firing_position_color_count = NUMBEROF(global_ai_debug_firing_position_colors);
	}

	if (ai_debug.render_discarded_firing_positions)
	{
		for (short index = 0; index < NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR; index++)
		{
			if (!fp_ref_equals(actor->firing_positions.discarded_firing_positions[index].index, FP_REF_NONE))
			{
				firing_position_definition *firing_position = firing_position_ref_get_definition(actor->firing_positions.discarded_firing_positions[index].index);
				real_point3d points[4];
				points[0].z = points[1].z = points[2].z = points[3].z = firing_position->position.z + 0.05f;
				points[0].x = points[3].x = firing_position->position.x - width;
				points[1].x = points[2].x = firing_position->position.x + width;
				points[0].y = points[1].y = firing_position->position.y - width;
				points[2].y = points[3].y = firing_position->position.y + width;
				OLD_render_debug_polygon(points, 4, global_real_argb_red);
			}
		}
	}

	if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
	{
		firing_position_definition *firing_position = firing_position_ref_get_definition(actor->firing_positions.current_position_index);
		real_point3d points[4];
		points[0].z = points[1].z = points[2].z = points[3].z = firing_position->position.z + 0.05f;
		points[0].x = points[3].x = firing_position->position.x - width;
		points[1].x = points[2].x = firing_position->position.x + width;
		points[0].y = points[1].y = firing_position->position.y - width;
		points[2].y = points[3].y = firing_position->position.y + width;
		OLD_render_debug_polygon(points, 4, global_real_argb_white);
	}

	{
		short num_firing_positions = actor_get_available_firing_positions(actor_index, global_debug_firing_positions, MAXIMUM_FIRING_POSITIONS_PER_ZONE, NULL);
		for (short index = 0; index < num_firing_positions; index++)
		{
			firing_position *firing_position = &global_debug_firing_positions[index];
			firing_position = firing_position;
			firing_position_definition *definition = firing_position->definition;
			real_point3d points[4];
			points[0].z = points[1].z = points[2].z = points[3].z = definition->position.z + 0.05f;
			points[0].x = points[3].x = definition->position.x - width;
			points[1].x = points[2].x = definition->position.x + width;
			points[0].y = points[1].y = definition->position.y - width;
			points[2].y = points[3].y = definition->position.y + width;
			OLD_render_debug_polygon_edges(points, 4, &global_ai_debug_firing_position_colors[definition->area_index % global_ai_debug_firing_position_color_count]);
		}
	}
}

static void ai_debug_render_surface(structure_bsp const *structure_bsp, long surface_index, real offset, real_argb_color const *color)
{
	collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, collision_bsp);
	small_collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface);
	long edge_index = surface->first_edge_index;

	do
	{
		small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
		bool edge_reversed = edge->surface_indices[1] == surface_index;
		small_collision_vertex const *point0 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[0], small_collision_vertex);
		small_collision_vertex const *point1 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[1], small_collision_vertex);
		OLD_render_debug_line_offset(true, &point0->point, &point1->point, color, 0.015f + offset);
		edge_index = edge->edge_indices[edge_reversed];
	}
	while (edge_index != surface->first_edge_index);
}

static void ai_debug_highlight_unit(long unit_index, bool render_exclusive, real_argb_color const *color)
{
	biped_datum *biped = biped_try_and_get(unit_index);
	if (biped != NULL)
	{
		real_point3d base;
		real pill_height;
		real radius;
		unit_datum *parent_unit = unit_try_and_get(biped->object.parent_object_index);
		if (parent_unit != NULL && parent_unit->unit.driver_object_index == unit_index)
		{
			object_get_bounding_sphere(biped->object.parent_object_index, &base, &radius);
			pill_height = 0.0f;
		}
		else
		{
			biped_get_physics_pill(unit_index, &base, &pill_height, &radius);
		}

		if (render_exclusive && pill_height > 0.0f)
		{
			real_vector3d directedheight;
			set_real_vector3d(&directedheight, 0.0f, 0.0f, pill_height);
			OLD_render_debug_pill(true, &base, &directedheight, radius, color);
		}
		else
		{
			OLD_render_debug_sphere(true, &base, 0.75f * radius, color);
		}

		if (render_exclusive)
		{
			OLD_render_debug_point(true, &base, 1.8f * radius, color);
		}
	}
}

static void ai_debug_render_paths_failed(void)
{
	short path_index;

	for (path_index = 0; path_index < MAXIMUM_PATH_DEBUG_STORAGE; path_index++)
	{
		path_debug_storage *path = &actor_path_debug_array[path_index];
		if (path->valid && path->failure)
		{
			real_point3d drawstack_base;
			char aibuf[256];

			point_from_line3d(&path->path_state.input.start_point, global_up3d, 1.0f, &drawstack_base);
			ai_debug_drawstack_setup(&drawstack_base);
			ai_debug_describe_actor(path->actor_index, NONE, true, aibuf, sizeof(aibuf));
			OLD_render_debug_string_at_point(ai_debug_drawstack(), aibuf, global_real_argb_red);
			ai_debug_render_path_storage(path);
		}
	}
}

static void ai_debug_render_path_storage(path_debug_storage *path)
{
	if (path != NULL && path->valid && path->last_render_id != ai_debug.current_render_id)
	{
		char const *traverse_strings[NUMBER_OF_PATH_TRAVERSE_RESULTS] =
		{
			"none",
			"invalid start",
			"not close enough",
			"exhausted search",
			"overflowed nodes",
			"success"
		};
		char const *build_strings[NUMBER_OF_PATH_BUILD_RESULTS] =
		{
			"none",
			"no destination",
			"cached node missing",
			"not close enough",
			"obstacles blocked",
			"success"
		};

		bool valid_bsp = path->structure_bsp_index == global_structure_bsp_index_get();

		match_assert(THIS_FILE, 4290, NUMBEROF(traverse_strings) == NUMBER_OF_PATH_TRAVERSE_RESULTS);
		match_assert(THIS_FILE, 4291, NUMBEROF(build_strings) == NUMBER_OF_PATH_BUILD_RESULTS);
		match_assert(THIS_FILE, 4293, (path->path_traverse_result >= 0) && (path->path_traverse_result < NUMBER_OF_PATH_TRAVERSE_RESULTS));
		match_assert(THIS_FILE, 4294, (path->path_build_result >= 0) && (path->path_build_result < NUMBER_OF_PATH_BUILD_RESULTS));

		OLD_render_debug_string_at_point(
			ai_debug_drawstack(),
			csprintf(temporary, "%s / %s (%d)",
				traverse_strings[path->path_traverse_result],
				build_strings[path->path_build_result],
				game_time_get() - path->path_time),
			(path->path_traverse_result == _path_traverse_result_success && path->path_build_result == _path_build_result_success)
				? global_real_argb_green
				: global_real_argb_red);

		if (ai_debug.render_paths_destination)
		{
			if (path->path_state.destination_valid)
			{
				OLD_render_debug_line_offset(true, &path->path_state.input.start_point, &path->path_state.destination.point, global_real_argb_pink, 0.1f);
				OLD_render_debug_point(true, &path->path_state.destination.point, 0.3f, global_real_argb_green);
				if (path->path_state.destination.target_radius > 0.0f)
				{
					OLD_render_debug_sphere(true, &path->path_state.destination.point, path->path_state.destination.target_radius, global_real_argb_green);
				}
				if (path->path_state.destination.sector_index != NONE && valid_bsp)
				{
					ai_debug_render_sector(path->path_state.pf_data, path->path_state.destination.sector_index, 0.05f, global_real_argb_green);
				}
			}
			else
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), "undirected", global_real_argb_green);
			}
		}

		if (ai_debug.render_paths_raw)
		{
			ai_debug_render_path_line(&path->path_state.input.start_point, path->raw_step_count, path->raw_steps, global_real_argb_red);
		}
		if (ai_debug.render_paths_smoothed)
		{
			ai_debug_render_path_line(&path->path_state.input.start_point, path->smoothed_step_count, path->smoothed_steps, global_real_argb_green);
		}
		if (ai_debug.render_paths_avoided)
		{
			ai_debug_render_path_line(&path->path_state.input.start_point, path->avoided_step_count, path->avoided_steps, global_real_argb_blue);
		}

		if (ai_debug.render_paths_avoidance_segment >= 0 && ai_debug.render_paths_avoidance_segment < path->stored_obstacle_step_count)
		{
			if (ai_debug.render_paths_avoidance_obstacles)
			{
				render_debug_obstacles(&path->path_obstacles[ai_debug.render_paths_avoidance_segment], path->path_obstacle_paths[ai_debug.render_paths_avoidance_segment].radius);
			}
			if (ai_debug.render_paths_avoidance_search && valid_bsp)
			{
				render_debug_path(&path->path_obstacle_paths[ai_debug.render_paths_avoidance_segment]);
			}
		}

		if (ai_debug.render_paths_nodes)
		{
			ai_debug_render_path_nodes(
				&path->path_state,
				valid_bsp,
				ai_debug.render_paths_nodes_all,
				ai_debug.render_paths_nodes_polygons,
				ai_debug.render_paths_nodes_costs,
				ai_debug.render_paths_nodes_closest);
		}

		path->last_render_id = ai_debug.current_render_id;
	}
}

static void ai_debug_render_path_line(real_point3d const *start_point, short step_count, path_step *steps, real_argb_color const *color)
{
	short index;

	if (step_count > 0)
	{
		OLD_render_debug_line_offset(true, start_point, &steps[0].point, color, 0.1f);
	}

	for (index = 0; index < step_count; index++)
	{
		if (index > 0)
		{
			OLD_render_debug_line_offset(true, &steps[index - 1].point, &steps[index].point, color, 0.1f);
		}

		OLD_render_debug_tick(true, &steps[index].point, global_up3d, 0.02f, color);
	}
}

static void ai_debug_render_path_nodes(path_state *path_state, bool bsp_access_allowed, bool render_all_nodes, bool render_polygons, bool render_costs, bool render_closest)
{
	real_argb_color const *polygon_color = render_polygons ? global_real_argb_purple : NULL;
	real_argb_color const *cost_color = render_costs ? global_real_argb_white : NULL;
	real_argb_color const *attractor_distance_color = render_costs ? global_real_argb_yellow : NULL;
	real_argb_color const *attractor_weight_color = render_costs ? global_real_argb_red : NULL;
	real_argb_color const *closest_color = render_closest ? global_real_argb_yellow : NULL;
	static short current_traverse_index = 0;

	current_traverse_index++;

	if (path_state->destination_valid)
	{
		path_node *node;
		path_node const *previous_node = NULL;
		short node_index = path_node_from_hash_table(path_state, path_state->destination.sector_index);
		while (node_index != NONE)
		{
			node = path_get_node(path_state, node_index);

			ai_debug_render_path_node(
				path_state->pf_data,
				bsp_access_allowed,
				path_state,
				node,
				previous_node,
				previous_node == NULL ? &path_state->destination.point : &previous_node->entry_point,
				global_real_argb_red,
				polygon_color,
				cost_color,
				attractor_distance_color,
				attractor_weight_color,
				closest_color);
			node->debug_render_traverse_index = current_traverse_index;
			previous_node = node;
			node_index = node->parent_node_index;
		}
	}

	if (render_all_nodes)
	{
		for (short node_iterator_index = path_state->node_count - 1; node_iterator_index >= 0; node_iterator_index--)
		{
			path_node *node;
			path_node const *previous_node = NULL;
			short node_index = node_iterator_index;
			while (node_index != NONE)
			{
				node = path_get_node(path_state, node_index);
				if (node->debug_render_traverse_index == current_traverse_index)
				{
					if (previous_node != NULL)
					{
						OLD_render_debug_line_offset(true, &previous_node->entry_point, &node->entry_point, global_real_argb_blue, 0.1f);
					}
					break;
				}

				real_point3d midpoint = *global_origin3d;
				if (previous_node == NULL)
				{
					if (bsp_access_allowed)
					{
						pathfinding_data const *pf_data = path_state->pf_data;
						struct sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, node->sector_index, struct sector);
						long link_index = sect->first_link_index;
						short num_links = 0;
						/* an original bug: link_index never advances, so one vertex is added */
						do
						{
							sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
							bool rev = link->sectors[1] == node->sector_index;
							long vindex;
							if (rev)
							{
								vindex = link->index;
							}
							else
							{
								vindex = link->index2;
							}
							real_vector3d *vertex0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, vindex, real_vector3d);
							num_links++;
							add_vectors3d(vertex0, (real_vector3d *)&midpoint, (real_vector3d *)&midpoint);
						}
						while (link_index != sect->first_link_index);
						scale_vector3d((real_vector3d *)&midpoint, 1.0f / (real)num_links, (real_vector3d *)&midpoint);
					}
					else
					{
#ifdef DEBUG
						midpoint = node->closest_point;
#endif
					}
				}

				/* an original bug: the child point is node's own entry point instead of previous_node's, so its line has no length */
				ai_debug_render_path_node(
					path_state->pf_data,
					bsp_access_allowed,
					path_state,
					node,
					previous_node,
					previous_node == NULL ? &midpoint : &node->entry_point,
					global_real_argb_blue,
					polygon_color,
					cost_color,
					attractor_distance_color,
					attractor_weight_color,
					closest_color);
				node->debug_render_traverse_index = current_traverse_index;
				previous_node = node;
				node_index = node->parent_node_index;
			}
		}
	}
}

static void ai_debug_render_sector(pathfinding_data const *pf_data, long sector_index, real offset, real_argb_color const *color)
{
	sector *sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, struct sector);
	long link_index = sector->first_link_index;

	do
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		bool edge_reversed = link->sectors[1] == sector_index;
		real_point3d *point0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, real_point3d);
		real_point3d *point1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, real_point3d);
		OLD_render_debug_line_offset(true, point0, point1, color, 0.015f + offset);
		link_index = link->links[edge_reversed];
	}
	while (link_index != sector->first_link_index);
}

static void ai_debug_render_path_node(
	pathfinding_data const *pf_data,
	bool bsp_access_allowed,
	path_state const *state,
	path_node const *node,
	path_node const *child_node,
	real_point3d const *child_point,
	real_argb_color const *path_color,
	real_argb_color const *polygon_color,
	real_argb_color const *cost_color,
	real_argb_color const *attractor_distance_color,
	real_argb_color const *attractor_weight_color,
	real_argb_color const *closest_color)
{
	observer_result const *camera = observer_get_camera(0);
	real_point3d text_point;
	real text_increment_height;

	midpoint3d(&node->entry_point, child_point, &text_point);
	point_from_line3d(&text_point, global_up3d, 0.1f, &text_point);

	if (camera != NULL)
	{
		real_vector3d camera_vector;
		vector_from_points3d(&text_point, &camera->position, &camera_vector);
		text_increment_height = magnitude3d(&camera_vector) / 40.0f;
	}
	else
	{
		text_increment_height = 0.05f;
	}

	if (path_color != NULL)
	{
		OLD_render_debug_line_offset(true, &node->entry_point, child_point, path_color, 0.03f);
		OLD_render_debug_tick(true, &node->entry_point, global_up3d, 0.02f, path_color);
		if (child_node == NULL)
		{
			OLD_render_debug_tick(true, child_point, global_up3d, 0.02f, path_color);
		}
	}

	if (polygon_color != NULL && bsp_access_allowed)
	{
		sector_render_debug(node->sector_index, pf_data, polygon_color);
	}

	if (cost_color != NULL)
	{
		OLD_render_debug_string_at_point(&text_point, csprintf(temporary, "%.1f", node->linear_distance_to_entry_point), cost_color);
		point_from_line3d(&text_point, global_up3d, text_increment_height, &text_point);
	}

#ifdef DEBUG
	if (closest_color != NULL && node->closest_distance < REAL_MAX)
	{
		real_point3d closest_text_point = node->closest_point;
		real closest_text_increment_height;
		if (camera != NULL)
		{
			real_vector3d camera_vector;
			vector_from_points3d(&closest_text_point, &camera->position, &camera_vector);
			closest_text_increment_height = magnitude3d(&camera_vector) / 40.0f;
		}
		else
		{
			closest_text_increment_height = 0.05f;
		}

		OLD_render_debug_point(true, &node->closest_point, 0.15f, closest_color);
		point_from_line3d(&closest_text_point, global_up3d, 0.15f + closest_text_increment_height, &closest_text_point);
		OLD_render_debug_string_at_point(&closest_text_point, csprintf(temporary, "%.1f", node->closest_distance), closest_color);
	}
#endif

	if (state != NULL && state->input.attractor_valid)
	{
		real attractor_distance = REAL_MAX;
		real attractor_weight = path_attractor_weight(state, &node->entry_point, child_point, &attractor_distance);

		if (attractor_distance_color != NULL)
		{
			OLD_render_debug_string_at_point(&text_point, csprintf(temporary, "%.1f", attractor_distance), global_real_argb_yellow);
			point_from_line3d(&text_point, global_up3d, text_increment_height, &text_point);
		}
		if (attractor_weight_color != NULL && attractor_weight > 0.0f)
		{
			OLD_render_debug_string_at_point(&text_point, csprintf(temporary, "%.1f", state->input.attractor_weight), global_real_argb_red);
			if (attractor_distance_color != NULL)
			{
				point_from_line3d(&text_point, global_up3d, text_increment_height, &text_point);
			}
		}
	}
}

#ifdef DEBUG
void ai_debug_lineoffire_new(real_point3d *origin, real_vector3d *vector)
{
	ai_debug.lineoffire_valid = true;
	ai_debug.lineoffire_success = false;
	ai_debug.lineoffire_origin = *origin;
	ai_debug.lineoffire_vector = *vector;
	ai_debug.lineoffire_numpills = 0;
}
#endif

#ifdef DEBUG
void ai_debug_lineoffire_addpill(real_point3d *base, real_vector3d *directedheight, real width, bool hit)
{
	match_assert(THIS_FILE, 4387, ai_debug.lineoffire_valid);
	if (ai_debug.lineoffire_numpills < MAXIMUM_LINEOFFIRE_PILLS)
	{
		ai_debug.lineoffire_pillhit[ai_debug.lineoffire_numpills] = hit;
		ai_debug.lineoffire_pillbase[ai_debug.lineoffire_numpills] = *base;
		ai_debug.lineoffire_pilldirectedheight[ai_debug.lineoffire_numpills] = *directedheight;
		ai_debug.lineoffire_pillwidth[ai_debug.lineoffire_numpills] = width;
		ai_debug.lineoffire_numpills++;
	}
}
#endif

#ifdef DEBUG
void ai_debug_lineoffire_success(bool success)
{
	ai_debug.lineoffire_success = success;
}
#endif

static void ai_debug_render_lineoffire(void)
{
	if (ai_debug.lineoffire_valid)
	{
		real_point3d endpt;
		long itr;

		point_from_line3d(&ai_debug.lineoffire_origin, &ai_debug.lineoffire_vector, 1.0f, &endpt);
		OLD_render_debug_line(true, &ai_debug.lineoffire_origin, &endpt, ai_debug.lineoffire_success ? global_real_argb_green : global_real_argb_red);

		for (itr = 0; itr < ai_debug.lineoffire_numpills; itr++)
		{
			OLD_render_debug_pill(true, &ai_debug.lineoffire_pillbase[itr], &ai_debug.lineoffire_pilldirectedheight[itr], ai_debug.lineoffire_pillwidth[itr],
				ai_debug.lineoffire_pillhit[itr] ? global_real_argb_red : global_real_argb_blue);
		}
	}
}

static void ai_debug_render_ballistic_lineoffire(void)
{
	if (ai_debug.ballistic_valid)
	{
		short itr;

		OLD_render_debug_point(true, &ai_debug.ballistic_origin, 0.1f, global_real_argb_yellow);
		OLD_render_debug_vector(true, &ai_debug.ballistic_origin, &ai_debug.ballistic_initial_velocity, 1.0f, global_real_argb_yellow);

		for (itr = 0; itr < ai_debug.ballistic_numpills; itr++)
		{
			OLD_render_debug_pill(true, &ai_debug.ballistic_pillbase[itr], &ai_debug.ballistic_pilldirectedheight[itr], ai_debug.ballistic_pillwidth[itr], global_real_argb_blue);
		}

		for (itr = 0; itr < ai_debug.ballistic_numpoints - 1; itr++)
		{
			real_argb_color const *color = ai_debug.ballistic_success
				? global_real_argb_green
				: (itr == ai_debug.ballistic_numpoints - 2 ? global_real_argb_orange : global_real_argb_red);
			OLD_render_debug_line(true, &ai_debug.ballistic_points[itr], &ai_debug.ballistic_points[itr + 1], color);
		}
	}
}

bool ai_debug_highlight_cluster(short index, real_argb_color const **highlight_color)
{
	bool result = false;
	return result;
}

void ai_debug_lineofsight_reset(void)
{
	ai_debug.lineofsight_numpoints = 0;
	ai_debug.lineofsight_numrays = 0;
}

#ifdef DEBUG
void ai_debug_lineofsight(real_point3d const *p0, short p0_cluster_index, real_point3d const *p1, short p1_cluster_index)
{
	ai_debug_lineofsight_storeray(
		ai_debug_lineofsight_findpoint(p0, p0_cluster_index),
		ai_debug_lineofsight_findpoint(p1, p1_cluster_index));
}
#endif

static short ai_debug_lineofsight_findpoint(real_point3d const *point, short cluster_index)
{
	long index;
	for (index = 0; index < ai_debug.lineofsight_numpoints; index++)
	{
		if (ai_debug.lineofsight_pointclusters[index] == cluster_index
			&& distance_squared3d(point, &ai_debug.lineofsight_points[index]) < 0.001f * 0.001f)
		{
			break;
		}
	}

	if (index >= ai_debug.lineofsight_numpoints)
	{
		if (ai_debug.lineofsight_numpoints < MAXIMUM_LINEOFSIGHT_POINTS)
		{
			index = ai_debug.lineofsight_numpoints++;
			ai_debug.lineofsight_points[index] = *point;
			ai_debug.lineofsight_pointcounts[index] = 0;
			ai_debug.lineofsight_pointclusters[index] = cluster_index;
		}
		else
		{
			index = NONE;
			if (!ai_debug.lineofsight_overflow)
			{
				error(_error_silent, "ai_debug_lineofsight: overflowed point buffer (%d) with %d rays and counting", MAXIMUM_LINEOFSIGHT_POINTS, ai_debug.lineofsight_numrays);
				ai_debug.lineofsight_overflow = true;
			}
		}
	}

	if (index != NONE)
	{
		match_assert(THIS_FILE, 4583, index <= SHORT_MAX);
		ai_debug.lineofsight_pointcounts[index] += 1;
	}

	return (short)index;
}

static long ai_debug_lineofsight_storeray(short p0_index, short p1_index)
{
	long index = NONE;
	if (p0_index != NONE && p1_index != NONE)
	{
		for (index = 0; index < ai_debug.lineofsight_numrays; index++)
		{
			if (ai_debug.lineofsight_rays[index][0] == p0_index && ai_debug.lineofsight_rays[index][1] == p1_index)
			{
				break;
			}
		}

		if (index >= ai_debug.lineofsight_numrays)
		{
			if (ai_debug.lineofsight_numrays < MAXIMUM_LINEOFSIGHT_RAYS)
			{
				index = ai_debug.lineofsight_numrays++;
				ai_debug.lineofsight_rays[index][0] = p0_index;
				ai_debug.lineofsight_rays[index][1] = p1_index;
				ai_debug.lineofsight_rays[index][2] = 0;
			}
			else
			{
				index = NONE;
				if (!ai_debug.lineofsight_overflow)
				{
					error(_error_silent, "ai_debug_lineofsight: overflowed ray buffer (%d) with %d points and counting", MAXIMUM_LINEOFSIGHT_RAYS, ai_debug.lineofsight_numpoints);
					ai_debug.lineofsight_overflow = true;
				}
			}
		}

		if (index != NONE)
		{
			ai_debug.lineofsight_rays[index][2] += 1;
		}
	}

	return index;
}

static void ai_debug_render_lineofsight(void)
{
	long index;
	long const max_lineofsight_colors = 13;
	real_argb_color const *const *lineofsight_colors[max_lineofsight_colors] =
	{
		&global_real_argb_black,
		&global_real_argb_blue,
		&global_real_argb_lightblue,
		&global_real_argb_cyan,
		&global_real_argb_green,
		&global_real_argb_purple,
		&global_real_argb_salmon,
		&global_real_argb_pink,
		&global_real_argb_magenta,
		&global_real_argb_red,
		&global_real_argb_orange,
		&global_real_argb_yellow,
		&global_real_argb_white
	};

	for (index = 0; index < ai_debug.lineofsight_numpoints; index++)
	{
		sprintf(temporary, "%d", ai_debug.lineofsight_pointcounts[index]);
		OLD_render_debug_string_at_point(&ai_debug.lineofsight_points[index], temporary,
			*lineofsight_colors[MIN(ai_debug.lineofsight_pointcounts[index], max_lineofsight_colors - 1)]);
	}

	for (index = 0; index < ai_debug.lineofsight_numrays; index++)
	{
		OLD_render_debug_line(true,
			&ai_debug.lineofsight_points[ai_debug.lineofsight_rays[index][0]],
			&ai_debug.lineofsight_points[ai_debug.lineofsight_rays[index][1]],
			*lineofsight_colors[MIN(ai_debug.lineofsight_rays[index][2], max_lineofsight_colors - 1)]);
	}
}

static void ai_debug_render_path(void)
{
	if (ai_debug.path_start_valid && ai_debug.path_destination_valid && !ai_debug.path.valid)
	{
		real_argb_color const *color;
		if (!ai_debug.path_flood && !ai_debug.path_state.destination_valid)
		{
			color = global_real_argb_blue;
		}
		else if (ai_debug.path_state.node_count == 0)
		{
			color = global_real_argb_green;
		}
		else if (ai_debug.path_state.node_count >= PATH_NODE_LIST_SIZE)
		{
			color = global_real_argb_yellow;
		}
		else
		{
			color = global_real_argb_pink;
		}

		OLD_render_debug_line(true, &ai_debug.path_start_point, &ai_debug.path_destination.point, color);
	}

	if (ai_debug.path_debug.valid)
	{
		ai_debug_drawstack_setup(&ai_debug.path_debug.path_state.input.start_point);
		ai_debug_render_path_storage(&ai_debug.path_debug);
	}
}

char *ai_debug_describe_actor(long actor_index, long unit_index, bool include_squad, char *buffer, long bufsize)
{
	char const *tag_name;
	char object_name[256];
	char actor_string[256];

	strcpy(actor_string, "");
	if (include_squad && actor_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);
		unit_index = actor->meta.unit_index;
		if (actor->meta.squad_index == NONE)
		{
			strcpy(actor_string, "squadless ");
		}
		else
		{
			squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), struct squad_definition);
			sprintf(actor_string, "%s ", squad_definition->name);
		}
	}

	tag_name = "";
	strcpy(object_name, "");
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		tag_name = tag_name_strip_path(unit_definition->object.model.name);
		if (unit->object.name_index != NONE)
		{
			scenario_object_name *scenario_object_name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, unit->object.name_index, struct scenario_object_name);
			sprintf(object_name, " (%s)", scenario_object_name->name);
		}
	}

	_snprintf(buffer, bufsize, "%s%s%s", actor_string, tag_name, object_name);
	return buffer;
}

static void ai_debug_select_this_actor(void)
{
	long actor_index = ai_debug_get_this_actor();
	if (actor_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);
		ai_debug_describe_actor(actor_index, NONE, true, temporary, sizeof(temporary));
		console_printf("selected %s", temporary);
		ai_debug_select_actor(actor->meta.squad_index, actor_index);
	}
	else
	{
		ai_debug_select_actor(NONE, NONE);
	}

	ai_debug.select_this_actor = false;
}

long ai_debug_get_this_actor(void)
{
	long actor_index = NONE;
	long user_index = players_first_active_user();

	if (user_index != NONE)
	{
		long ignore_object_index = NONE;
		long object_index = NONE;
		collision_result collision;
		real_vector3d v;
		observer_result const *camera = observer_get_camera(user_index);
		match_assert(THIS_FILE, 4847, camera != NULL);

		if (director_get_perspective(user_index) == _director_perspective_first_person)
		{
			ignore_object_index = USER_GET_UNIT_INDEX(user_index);
		}

		scale_vector3d(&camera->forward, 50.0f, &v);
		if (collision_test_vector(FLAG(_collision_test_objects_bit) | FLAG(_collision_test_front_facing_surfaces_bit), &camera->position, &v, ignore_object_index, &collision)
			&& collision.type == _collision_result_object)
		{
			object_index = collision.object_index;
		}

		if (object_index != NONE)
		{
			unit_datum *unit = unit_try_and_get(object_index);
			if (unit != NULL)
			{
				actor_index = unit->unit.swarm_actor_index != NONE ? unit->unit.swarm_actor_index : unit->unit.actor_index;
				if (actor_index == NONE && unit->unit.driver_object_index != NONE)
				{
					unit_datum *driver_unit = unit_get(unit->unit.driver_object_index);
					actor_index = driver_unit->unit.swarm_actor_index != NONE ? driver_unit->unit.swarm_actor_index : driver_unit->unit.actor_index;
				}
			}
		}
	}

	return actor_index;
}

static void ai_debug_render_aiming_validity(void)
{
	if (ai_debug.aiming_validity_actor_index != ai_debug.selected_actor_index)
	{
		ai_debug.aiming_validity_actor_index = ai_debug.selected_actor_index;
		ai_debug.aiming_validity_aiming_stored = false;
		ai_debug.aiming_validity_looking_stored = false;
	}

	if (ai_debug.aiming_validity_actor_index != NONE)
	{
		actor_datum *actor = actor_get(ai_debug.aiming_validity_actor_index);
		observer_result const *camera = observer_get_camera(0);

		if (camera != NULL)
		{
			real_vector3d to_camera;
			vector_from_points3d(&actor->input.position.head_position, &camera->position, &to_camera);
			if (normalize3d(&to_camera) > 0.0f)
			{
				bool looking_valid;
				bool aiming_valid;
				actor_looking_test_validity(ai_debug.aiming_validity_actor_index, &to_camera, &aiming_valid, &looking_valid);
				if (aiming_valid)
				{
					ai_debug.aiming_validity_aiming_stored = true;
					ai_debug.aiming_validity_aiming_stored_vector = to_camera;
				}
				if (looking_valid)
				{
					ai_debug.aiming_validity_looking_stored = true;
					ai_debug.aiming_validity_looking_stored_vector = to_camera;
				}

				OLD_render_debug_vector(true, &actor->input.position.head_position, &to_camera, 1.0f, global_real_argb_white);
				OLD_render_debug_vector(true, &actor->input.position.head_position, &actor->input.facing_vector, 1.0f, global_real_argb_red);
			}
		}

		if (ai_debug.aiming_validity_aiming_stored)
		{
			real_point3d pos;
			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.05f, &pos);
			OLD_render_debug_vector(true, &pos, &ai_debug.aiming_validity_aiming_stored_vector, 1.0f, global_real_argb_green);
		}

		if (ai_debug.aiming_validity_looking_stored)
		{
			real_point3d pos;
			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.05f, &pos);
			OLD_render_debug_vector(true, &pos, &ai_debug.aiming_validity_looking_stored_vector, 1.0f, global_real_argb_blue);
		}
	}
}

void ai_debug_vocalize(char const *speech_priority_name, char const *vocalization_type_name)
{
	if (ai_debug.selected_actor_index != NONE)
	{
		actor_datum *actor = actor_get(ai_debug.selected_actor_index);
		ai_debug.render_speech = true;
		if (actor->meta.unit_index != NONE)
		{
			short speech_priority = unit_get_speech_priority_by_name(speech_priority_name);
			short vocalization_type = dialogue_get_vocalization_type_by_name(vocalization_type_name);
			if (speech_priority > _unit_speech_none && vocalization_type != NONE)
			{
				short play_type;
				long sound_definition_index_reference = NONE;
				play_type = unit_test_speech(actor->meta.unit_index, speech_priority, true, true, NULL, &vocalization_type, &sound_definition_index_reference);
				if (play_type != _unit_play_speech_none)
				{
					unit_speech_item speech_item;
					csmemset(&speech_item, 0, sizeof(speech_item));
					speech_item.priority = speech_priority;
					speech_item.vocalization_type = vocalization_type;
					speech_item.sound_definition_index = sound_definition_index_reference;
					ai_communication_packet_new(&speech_item.ai);
					unit_speak(actor->meta.unit_index, play_type, &speech_item);
				}
			}
		}
	}
}

static void ai_debug_speech_update(void)
{
	if (ai_debug.speak_active && ai_debug.speaking_unit_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(ai_debug.speaking_unit_index);
		if (unit == NULL || TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		{
			ai_debug.speak_active = false;
		}
		else if (unit->unit.speech.current.priority == _unit_speech_none)
		{
			if (ai_debug.speak_delay_timer > 0)
			{
				ai_debug.speak_delay_timer -= 1;
			}

			if (ai_debug.speak_delay_timer == 0)
			{
				if (ai_debug.vocalization_type >= 0 && ai_debug.vocalization_type < NUMBER_OF_VOCALIZATION_TYPES)
				{
					short vocalization_type = ai_debug.vocalization_type;
					long sound_definition_index = NONE;
					bool spoken = false;
					short play_type = unit_test_speech(ai_debug.speaking_unit_index, _unit_speech_talk, false, false, NULL, &vocalization_type, &sound_definition_index);
					if (play_type >= _unit_play_speech_immediate)
					{
						unit_speech_item speech_item;
						csmemset(&speech_item, 0, sizeof(speech_item));
						speech_item.vocalization_type = vocalization_type;
						speech_item.sound_definition_index = sound_definition_index;
						speech_item.priority = _unit_speech_communicate;
						speech_item.pause_time = 15;
						ai_communication_packet_new(&speech_item.ai);
						unit_speak(ai_debug.speaking_unit_index, play_type, &speech_item);
						spoken = true;
					}

					{
						char const *sound_name;
						if (spoken && sound_definition_index != NONE)
						{
							char const *conditional;
							sound_name = tag_get_name(sound_definition_index);
							conditional = strstr(sound_name, "conditional");
							if (conditional != NULL)
							{
								conditional = strchr(conditional, '\\');
								if (conditional != NULL)
								{
									conditional++;
								}
							}
							if (conditional != NULL)
							{
								sound_name = conditional;
							}
						}
						else
						{
							sound_name = "<none>";
						}

						console_printf("%s: %s", dialogue_get_vocalization_name(ai_debug.vocalization_type, false), sound_name);
					}

					if (ai_debug.speak_list)
					{
						ai_debug.speak_delay_timer = 15;
						do
						{
							ai_debug.vocalization_type++;
							if (strcmp(dialogue_get_vocalization_name(ai_debug.vocalization_type, false), "unused") == 0)
							{
								if (ai_debug.speak_list_skip_unused)
								{
									/* go on with the next one */
								}
								else
								{
									ai_debug.vocalization_type = NONE;
									break;
								}
							}
							else
							{
								break;
							}
						}
						while (ai_debug.vocalization_type < NUMBER_OF_VOCALIZATION_TYPES);
					}
					else
					{
						ai_debug.vocalization_type = NONE;
					}
				}

				if (ai_debug.vocalization_type < 0 || ai_debug.vocalization_type >= NUMBER_OF_VOCALIZATION_TYPES)
				{
					console_printf("speech done");
					ai_debug.speak_active = false;
				}
			}
		}
	}
}

void ai_debug_speak(char const *vocalization_type_name)
{
	if (ai_debug.selected_actor_index != NONE)
	{
		actor_datum *actor = actor_get(ai_debug.selected_actor_index);
		short vocalization_type = dialogue_get_vocalization_type_by_name(vocalization_type_name);
		if (actor->meta.unit_index != NONE && vocalization_type != NONE)
		{
			ai_debug.render_speech = true;
			ai_debug.speak_active = true;
			ai_debug.speak_delay_timer = 0;
			ai_debug.speak_list = false;
			ai_debug.speaking_unit_index = actor->meta.unit_index;
			ai_debug.vocalization_type = vocalization_type;
		}
	}
}

void ai_debug_speak_list(char const *name)
{
	if (ai_debug.selected_actor_index != NONE)
	{
		struct speak_list
		{
			char const *name;
			short vocalization_type;
			bool skip_unused;
		};
		speak_list lists[] =
		{
			{ "all", _vocalization_idle_noncombat, true },
			{ "idle", _vocalization_idle_noncombat, false },
			{ "involuntary", _vocalization_pain_body, false },
			{ "hurting people", _vocalization_shot_friend, false },
			{ "being hurt", _vocalization_hurt_friend, false },
			{ "killing people", _vocalization_killed_friend, false },
			{ "player kill comments", _vocalization_player_kill_comment, false },
			{ "friends dying", _vocalization_friend_died, false },
			{ "shouting", _vocalization_sighted_enemy_new, false },
			{ "group communication", _vocalization_sighted_enemy_near_reply, false },
			{ "actions", _vocalization_sighted_friend_player, false },
			{ "exclamations", _vocalization_surprise, false },
			{ "post-combat actions", _vocalization_celebrate, false },
			{ "post-combat chatter", _vocalization_postcombat_alone, false },
			{ NULL, NONE, false }
		};
		speak_list *entry;
		actor_datum *actor = actor_get(ai_debug.selected_actor_index);

		for (entry = lists; entry->name != NULL; entry++)
		{
			if (stricmp(entry->name, name) == 0)
			{
				break;
			}
		}

		if (entry->name == NULL)
		{
			console_printf("ai_speak_list: couldn't find the list '%s'... here are the known lists:", name);
			for (entry = lists; entry->name != NULL; entry++)
			{
				console_printf("    %s", entry->name);
			}
		}
		else if (actor->meta.unit_index != NONE && entry->vocalization_type != NONE)
		{
			ai_debug.render_speech = true;
			ai_debug.speak_active = true;
			ai_debug.speak_delay_timer = 0;
			ai_debug.speak_list = true;
			ai_debug.speak_list_skip_unused = entry->skip_unused;
			ai_debug.speaking_unit_index = actor->meta.unit_index;
			ai_debug.vocalization_type = entry->vocalization_type;
		}
	}
}

static void ai_debug_render_speech(void)
{
	c_object_iterator<unit_datum> iterator;
	iterator.begin(_object_mask_unit, 0);

	while (iterator.next())
	{
		unit_datum *unit = iterator.get_datum();

		{
			real_point3d head_position;
			real_point3d stack_base;

			unit_get_head_position(iterator.get_index(), &head_position);
			point_from_line3d(&head_position, global_up3d, 0.1f, &stack_base);
			ai_debug_drawstack_setup(&stack_base);
		}

		if (ai_debug.render_dialogue_variants)
		{
			unit_definition *unit_definition = unit_definition_get(unit->definition_index);
			if (unit_definition->unit.dialogue_variants.count > 0)
			{
				char const *name = "<none>";
				short variant_number = NONE;
				for (short variant_index = 0; variant_index < unit_definition->unit.dialogue_variants.count; variant_index++)
				{
					dialogue_variant_definition *variant = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.dialogue_variants, variant_index, dialogue_variant_definition);
					if (variant->dialogue_variant.index == unit->unit.dialogue_index)
					{
						variant_number = variant->variant_number;
						break;
					}
				}

				if (unit->unit.dialogue_index != NONE)
				{
					name = tag_name_strip_path(tag_get_name(unit->unit.dialogue_index));
				}

				OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "dialogue %d %s", variant_number, name), global_real_argb_pink);
			}
		}

		if (ai_debug.render_speech)
		{
			if (unit->unit.speech.current.priority > _unit_speech_none)
			{
				OLD_render_debug_string_at_point(
					ai_debug_drawstack(),
					csprintf(temporary, "%s %s %s (%d %d)",
						unit_get_speech_priority_name(unit->unit.speech.current.priority),
						unit->unit.speech.current.vocalization_type == NONE ? "NONE" : dialogue_get_vocalization_name(unit->unit.speech.current.vocalization_type, false),
						unit->unit.speech.current.sound_definition_index == NONE ? "NONE" : tag_name_strip_path(tag_get_name(unit->unit.speech.current.sound_definition_index)),
						unit->unit.speech.sound_timer,
						unit->unit.speech.post_delay_timer),
					global_real_argb_white);
			}
			if (unit->unit.speech.queued.priority > _unit_speech_none)
			{
				OLD_render_debug_string_at_point(
					ai_debug_drawstack(),
					csprintf(temporary, "%s %s %s",
						unit_get_speech_priority_name(unit->unit.speech.queued.priority),
						unit->unit.speech.queued.vocalization_type == NONE ? "NONE" : dialogue_get_vocalization_name(unit->unit.speech.queued.vocalization_type, false),
						unit->unit.speech.queued.sound_definition_index == NONE ? "NONE" : tag_name_strip_path(tag_get_name(unit->unit.speech.queued.sound_definition_index))),
					global_real_argb_yellow);
			}
		}

		if (ai_debug.print_speech && !ai_debug.render_speech && unit->unit.speech.current.priority > _unit_speech_none)
		{
			char speechbuf[512];
			real_argb_color const *color;
			switch (unit->unit.speech.current.priority)
			{
			case _unit_speech_pain:
			case _unit_speech_involuntary:
			case _unit_speech_death:
				color = global_real_argb_red;
				break;
			case _unit_speech_scripted:
				color = global_real_argb_blue;
				break;
			default:
				color = global_real_argb_white;
				break;
			}

			OLD_render_debug_string_at_point(ai_debug_drawstack(), unit_describe_speech(iterator.get_index(), false, sizeof(speechbuf), speechbuf), color);
		}
	}
}

void ai_debug_communication_suppress(long name_count, char const **names)
{
	ai_debug_communication_toggle_bits(name_count, names, ai_debug.communication_suppress_flags, NUMBER_OF_AI_COMMUNICATION_TYPES, ai_communication_get_type_by_name);
}

static void ai_debug_communication_toggle_bits(long name_count, char const **names, unsigned long *flags, unsigned long vector_size, short (*lookup)(char const *name))
{
	unsigned long temp_vector[BIT_VECTOR_SIZE_IN_LONGS(2048)];
	long index;
	short num_clear = 0;
	short num_set = 0;

	match_assert(THIS_FILE, 5320, lookup);
	match_assert(THIS_FILE, 5321, vector_size <= 2048);

	csmemset(temp_vector, 0, BIT_VECTOR_SIZE_IN_LONGS(vector_size) * sizeof(long));
	for (index = 0; index < name_count; index++)
	{
		short comm_type = lookup(names[index]);
		if (comm_type != NONE)
		{
			match_assert(THIS_FILE, 5330, (comm_type >= 0) && (comm_type < vector_size));
			BIT_VECTOR_SET_FLAG(temp_vector, comm_type, true);
		}
		else if (strcmp(names[index], "all") == 0)
		{
			csmemset(temp_vector, -1, BIT_VECTOR_SIZE_IN_LONGS(vector_size) * sizeof(long));
		}
	}

	for (index = 0; index < vector_size; index++)
	{
		if (BIT_VECTOR_TEST_FLAG(temp_vector, index))
		{
			if (BIT_VECTOR_TEST_FLAG(flags, index))
			{
				num_clear++;
			}
			else
			{
				num_set++;
			}
		}
	}

	if (num_set != 0)
	{
		bit_vector_or(vector_size, temp_vector, flags, flags);
		console_printf("set %d flags", num_set);
	}
	else if (num_clear != 0)
	{
		bit_vector_not(vector_size, temp_vector, temp_vector);
		bit_vector_and(vector_size, temp_vector, flags, flags);
		console_printf("cleared %d flags", num_clear);
	}
}

void ai_debug_communication_ignore(long name_count, char const **names)
{
	ai_debug_communication_toggle_bits(name_count, names, ai_debug.communication_ignore_flags, NUMBER_OF_AI_COMMUNICATION_TYPES, ai_communication_get_type_by_name);
}

void ai_debug_communication_focus(long name_count, char const **names)
{
	ai_debug_communication_toggle_bits(name_count, names, ai_debug.vocalization_focus_flags, NUMBER_OF_VOCALIZATION_TYPES, dialogue_get_vocalization_type_by_name);
}

void ai_debug_idle_look_clear(long actor_index)
{
	ai_debug.idle_look_valid = actor_index != NONE;
	ai_debug.prop_idle_actor_index = actor_index;
	ai_debug.prop_idle_look_count = 0;
}

void ai_debug_idle_look_addprop(long prop_index, real distance)
{
	match_assert(THIS_FILE, 5414, ai_debug.idle_look_valid);
	if (ai_debug.prop_idle_look_count < MAXIMUM_IDLE_LOOK_PROPS)
	{
		ai_debug.prop_idle_look_indices[ai_debug.prop_idle_look_count] = prop_index;
		ai_debug.prop_idle_look_distances[ai_debug.prop_idle_look_count] = distance;
		ai_debug.prop_idle_look_count++;
	}
}

static void ai_debug_render_idle_look(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->control.idle_major_timer > 0)
	{
		real_vector3d direction;
		if (actor_look_decode_direction(actor_index, &actor->control.idle_major_direction, &direction))
		{
			real_point3d end_point;
			point_from_line3d(&actor->input.position.head_position, &direction, 0.5f, &end_point);
			OLD_render_debug_line(true, &actor->input.position.head_position, &end_point, global_real_argb_blue);
			OLD_render_debug_string_at_point(&end_point, "Major direction", global_real_argb_blue);
		}
		else
		{
			OLD_render_debug_string_at_point(ai_debug_drawstack(), "Invalid major idle look axis", global_real_argb_red);
		}
	}

	if (actor->control.idle_minor_timer > 0)
	{
		real_vector3d direction;
		if (actor_look_decode_direction(actor_index, &actor->control.idle_minor_direction, &direction))
		{
			real_point3d end_point;
			point_from_line3d(&actor->input.position.head_position, &direction, 0.5f, &end_point);
			OLD_render_debug_line(true, &actor->input.position.head_position, &end_point, global_real_argb_green);
			OLD_render_debug_string_at_point(&end_point, "Minor direction", global_real_argb_green);
		}
		else
		{
			OLD_render_debug_string_at_point(ai_debug_drawstack(), "Invalid minor idle look axis", global_real_argb_red);
		}
	}
}

static void ai_debug_render_spatial_effects(void)
{
	long current_time = game_time_get();

	for (short effect_index = ai_globals->spatial_effects_first_index; effect_index != ai_globals->spatial_effects_last_index; effect_index = NEXT_SPATIAL_EFFECT_INDEX(effect_index))
	{
		ai_sound_data *spatial_effect = &ai_globals->spatial_effects[effect_index];
		if (spatial_effect->type != NONE)
		{
			real_argb_color const *const *colors[NUMBER_OF_SOUND_TYPES] = {
				&global_real_argb_darkgreen,
				&global_real_argb_lightblue,
				&global_real_argb_green,
				&global_real_argb_blue,
				&global_real_argb_yellow,
				&global_real_argb_red
			};
			real_argb_color const *color = global_real_argb_white;
			if (spatial_effect->type >= 0 && spatial_effect->type < NUMBER_OF_SOUND_TYPES)
			{
				color = *colors[spatial_effect->type];
			}

			OLD_render_debug_sphere(true, &spatial_effect->spatial.position, 0.2f, color);
			real_point3d string_point;
			point_from_line3d(&spatial_effect->spatial.position, global_up3d, 0.3f, &string_point);
			OLD_render_debug_string_at_point(&string_point, csprintf(temporary, "c%d t%d", spatial_effect->spatial.count, current_time - spatial_effect->spatial.last_tick), color);
		}
	}
}

static void ai_debug_render_vehicles_enterable(void)
{
	short index;

	for (index = 0; index < ai_globals->enterable_vehicle_count; index++)
	{
		ai_vehicle_enterable *vehicle_enterable = &ai_globals->enterable_vehicles[index];
		unit_datum *vehicle = unit_try_and_get(vehicle_enterable->vehicle_index);
		if (vehicle != NULL)
		{
			real_point3d position;
			object_get_origin(vehicle_enterable->vehicle_index, &position);
			point_from_line3d(&position, global_up3d, 0.5f, &position);
			ai_debug_drawstack_setup(&position);
			OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "enterable: dist %.1f", vehicle_enterable->radius), global_real_argb_pink);

			if (vehicle_enterable->team_bitmask != 0)
			{
				char const *team_names[NUMBER_OF_CAMPAIGN_TEAMS] =
				{
					"default",
					"player",
					"human",
					"covenant",
					"flood",
					"sentinel",
					"unused6",
					"unused7",
					"unused8",
					"unused9"
				};

				match_assert(THIS_FILE, 5575, NUMBEROF(team_names) == NUMBER_OF_CAMPAIGN_TEAMS);
				sprintf(temporary, "teams:");
				for (index = 0; index < NUMBER_OF_CAMPAIGN_TEAMS; index++)
				{
					if (TEST_FLAG(vehicle_enterable->team_bitmask, index))
					{
						strcat(temporary, " ");
						strcat(temporary, team_names[index]);
					}
				}
				OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_pink);
			}

			if (vehicle_enterable->actor_type_bitmask != 0)
			{
				char const *actor_type_names[NUMBER_OF_ACTOR_TYPES] =
				{
					"elite",
					"jackal",
					"grunt",
					"hunter",
					"engineer",
					"assassin",
					"player",
					"marine",
					"crew",
					"combat form",
					"infection form",
					"carrier form",
					"monitor",
					"sentinel",
					"none",
					"mounted weapon"
				};

				match_assert(THIS_FILE, 5592, NUMBEROF(actor_type_names) == NUMBER_OF_ACTOR_TYPES);
				sprintf(temporary, "actor types:");
				for (index = 0; index < NUMBER_OF_ACTOR_TYPES; index++)
				{
					if (TEST_FLAG(vehicle_enterable->actor_type_bitmask, index))
					{
						strcat(temporary, " ");
						strcat(temporary, actor_type_names[index]);
					}
				}
				OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_pink);
			}

			if (vehicle_enterable->ai_indices_count > 0)
			{
				sprintf(temporary, "actors:");
				for (index = 0; index < vehicle_enterable->ai_indices_count; index++)
				{
					char ai_string[256];
					ai_index_to_string(vehicle_enterable->ai_indices[index], global_scenario_get(), ai_string, sizeof(ai_string));
					strcat(temporary, " ");
					strcat(temporary, ai_string);
				}
				OLD_render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_pink);
			}
		}
	}
}

static void ai_debug_render_clumps(void)
{
	actor_iterator iterator;
	actor_datum *actor;
	clump_iterator c_iterator;
	clump_datum *clump;
	real_argb_color const *cur_color;
	real_point3d stack_base;
	real_argb_color const *color_table[8] = {
		global_real_argb_red,
		global_real_argb_orange,
		global_real_argb_green,
		global_real_argb_blue,
		global_real_argb_lightblue,
		global_real_argb_green,
		global_real_argb_aqua,
		global_real_argb_darkgreen
	};

	actor_iterator_new(&iterator, true);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.clump_index != NONE)
		{
			clump = clump_get(actor->meta.clump_index);
			if (ai_debug.render_clump_props)
			{
				if (ai_debug.selected_clump_index != NONE && DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_clump_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.clump_index))
				{
					cur_color = global_real_argb_darkgreen;
				}
				else
				{
					continue;
				}
			}
			else
			{
				cur_color = color_table[clump->behavior_state % 8];
			}

			OLD_render_debug_line(true, &clump->position, &actor->input.position.head_position, cur_color);
		}
	}

	clump_iterator_new(&c_iterator);
	while ((clump = clump_iterator_next(&c_iterator)) != NULL)
	{
		if (ai_debug.render_clump_props)
		{
			if (ai_debug.selected_clump_index != NONE && DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_clump_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(c_iterator.index))
			{
				cur_color = global_real_argb_darkgreen;
			}
			else
			{
				continue;
			}
		}
		else
		{
			cur_color = color_table[clump->behavior_state % 8];
		}

		OLD_render_debug_sphere(true, &clump->position, 0.5f, cur_color);
		point_from_line3d(&clump->position, global_up3d, 0.1f, &stack_base);
		ai_debug_drawstack_setup(&stack_base);

		OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "State: %s", clump_state_names[clump->behavior_state]), cur_color);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Props: %i", clump_num_props(c_iterator.index)), cur_color);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Members: %i", clump->num_members), cur_color);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Clump %i", c_iterator.index), cur_color);

		if (ai_debug.render_clump_props && ai_debug.selected_clump_index != NONE && DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_clump_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(c_iterator.index))
		{
			clump_prop_iterator cp_iterator;
			clump_prop_iterator_new(&cp_iterator, c_iterator.index);
			prop_datum *prop;
			while ((prop = clump_prop_iterator_next(&cp_iterator)) != NULL)
			{
				object_datum *object = object_try_and_get(prop->object_index);
				if (object != NULL)
				{
					real_point3d origin;
					object_get_origin(prop->object_index, &origin);
					OLD_render_debug_line(true, &clump->position, &origin, color_table[prop->status % 7]);
				}
			}
		}
	}
}

static void ai_debug_render_decisions(void)
{
	real_point3d drawstack_position;
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &drawstack_position);
		ai_debug_drawstack_setup(&drawstack_position);
		actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index)];
		OLD_render_debug_string_at_point(ai_debug_drawstack(), actor_debug->actor_decisions, global_real_argb_green);
	}
}

static void ai_debug_render_link_specific(void)
{
	scenario *scenario = global_scenario_get();
	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);
	if (ai_debug.render_link_specific < pf_data->sector_links.count)
	{
		sector_link_render_debug(ai_debug.render_link_specific, pf_data);
	}
}

static void ai_debug_render_links(void)
{
	scenario *scenario = global_scenario_get();
	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);
	sector_render_links(pf_data);
}

static void ai_debug_render_sectors(void)
{
	scenario *scenario = global_scenario_get();
	if (global_structure_bsp_index >= scenario->ai_pathfinding_data.count)
	{
		return;
	}

	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);

	long max = ai_debug.render_sectors_max;
	if (max == NONE)
	{
		max = pf_data->sectors.count;
	}

	long min = ai_debug.render_sectors_min;
	if (min == NONE)
	{
		min = 0;
	}

	long link_index;
	for (link_index = 0; link_index < pf_data->sector_links.count; link_index++)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		if ((link->sectors[0] >= min && link->sectors[0] <= max)
			|| (link->sectors[1] >= min && link->sectors[1] <= max))
		{
			match_assert(THIS_FILE, 5810, link->index != NONE);
			real_point3d *v0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, real_point3d);
			real_point3d *v1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, real_point3d);
			OLD_render_debug_line(true, v0, v1, global_real_argb_red);
		}
	}
}

static void ai_debug_render_sector_bsps(void)
{
	sector_bsps_debug();
}

static void ai_debug_render_sector_link_errors(void)
{
	short num = 0;
	real_point3d *ref_array[100];
	sector_link *link_array[100];
	scenario *scenario = global_scenario_get();
	if (global_structure_bsp_index >= scenario->ai_pathfinding_data.count)
	{
		return;
	}

	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);
	long link_index;
	for (link_index = 0; link_index < pf_data->sector_links.count && num < 100; link_index++)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		if (TEST_BIT(link->flags, _sector_link_bsp2d_creation_error)
			|| TEST_BIT(link->flags, _sector_link_topology_error)
			|| TEST_BIT(link->flags, _sector_link_chain_error))
		{
			real_point3d *v0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, real_point3d);
			ref_array[num] = v0;
			link_array[num] = link;
			num++;
		}
	}

	for (link_index = 0; link_index < pf_data->sector_links.count && num < 100; link_index++)
	{
		bool rend = false;
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		real_point3d *p0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, real_point3d);
		real_point3d *p1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, real_point3d);

		for (short bbb = 0; bbb < num; bbb++)
		{
			if (link != link_array[bbb] && (distance3d(p0, ref_array[bbb]) < 20.0 || distance3d(p1, ref_array[bbb]) < 20.0))
			{
				rend = true;
				break;
			}
		}

		if (rend)
		{
			OLD_render_debug_line(true, p0, p1, global_real_argb_blue);
		}
	}

	for (short error_index = 0; error_index < num; error_index++)
	{
		sector_link *link = link_array[error_index];
		real_point3d *p0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, real_point3d);
		real_point3d *p1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, real_point3d);
		real_argb_color const *color;
		char const *error_name;

		if (TEST_BIT(link->flags, _sector_link_bsp2d_creation_error))
		{
			color = global_real_argb_red;
			error_name = "sector link bsp2d creation error";
		}
		else if (TEST_BIT(link->flags, _sector_link_topology_error))
		{
			color = global_real_argb_orange;
			error_name = "sector link topology error";
		}
		else if (TEST_BIT(link->flags, _sector_link_chain_error))
		{
			color = global_real_argb_green;
			error_name = "sector link chain error";
		}
		else
		{
			match_assert(THIS_FILE, 5918, FALSE);
		}

		OLD_render_debug_line(true, p0, p1, color);
		OLD_render_debug_string_at_point(p0, error_name, color);
	}
}

static void ai_debug_render_intersection_links(void)
{
	scenario *scenario = global_scenario_get();
	if (global_structure_bsp_index >= scenario->ai_pathfinding_data.count)
	{
		return;
	}

	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);

	for (long link_index = 0; link_index < pf_data->sector_links.count; link_index++)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		if (TEST_BIT(link->flags, _sector_link_intersection_edge))
		{
			real_point3d *p0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, real_point3d);
			real_point3d *p1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, real_point3d);
			real_point3d midpoint;
			add_vectors3d((real_vector3d *)p0, (real_vector3d *)p1, (real_vector3d *)&midpoint);
			scale_vector3d((real_vector3d *)&midpoint, 0.5f, (real_vector3d *)&midpoint);
			OLD_render_debug_line(true, p0, p1, global_real_argb_yellow);
			OLD_render_debug_sphere(true, &midpoint, 0.01f, global_real_argb_yellow);
		}
	}
}

static void ai_debug_render_non_walkable_sectors(void)
{
	scenario *scenario = global_scenario_get();
	if (global_structure_bsp_index >= scenario->ai_pathfinding_data.count)
	{
		return;
	}

	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);

	for (long sector_index = 0; sector_index < pf_data->sectors.count; sector_index++)
	{
		sector *sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, struct sector);
		if (TEST_BIT(sector->flags, _sector_floor) && !TEST_BIT(sector->flags, _sector_walkable))
		{
			sector_render_debug(sector_index, pf_data, global_real_argb_red);
		}
	}
}

static void ai_debug_render_orders(void)
{
	real_point3d drawstack_position;
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);

	real_argb_color const *color_table[8] = {
		global_real_argb_red,
		global_real_argb_orange,
		global_real_argb_green,
		global_real_argb_blue,
		global_real_argb_lightblue,
		global_real_argb_green,
		global_real_argb_aqua,
		global_real_argb_darkgreen
	};
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &drawstack_position);
		ai_debug_drawstack_setup(&drawstack_position);

		if (actor->meta.squad_index != NONE)
		{
			squad_datum *squad = DATUM_GET(squad_data, actor->meta.squad_index, squad_datum);
			squad_definition *def = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_definition);

			if (squad->orders_index != NONE)
			{
				orders_definition *order = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, squad->orders_index, orders_definition);
				OLD_render_debug_string_at_point(ai_debug_drawstack(), order->name, color_table[actor->meta.squad_index % 8]);
			}
			else
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), "NONE", color_table[actor->meta.squad_index % 8]);
			}

			OLD_render_debug_string_at_point(ai_debug_drawstack(), def->name, color_table[actor->meta.squad_index % 8]);
		}
		else
		{
			OLD_render_debug_string_at_point(ai_debug_drawstack(), "NONE", color_table[actor->meta.squad_index % 8]);
			OLD_render_debug_string_at_point(ai_debug_drawstack(), "NONE", color_table[actor->meta.squad_index % 8]);
		}
	}
}

static void ai_debug_tracking_data(void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	short total = 0;
	char buff[50];
	real_point3d stack_base;
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &stack_base);
		ai_debug_drawstack_setup(&stack_base);

		short track_count = 0;
		for (short track_index = 0; track_index < MAXIMUM_TRACKED_PROPS_PER_ACTOR; track_index++)
		{
			if (actor->meta.tracks[track_index] != NONE)
			{
				prop_ref_datum *pref = PROP_REF_TRY_AND_GET(actor->meta.tracks[track_index]);
				if (pref != NULL)
				{
					tracking_datum *tracking = (tracking_datum *)datum_try_and_get(tracking_data, pref->tracking_index);
					if (tracking != NULL)
					{
						track_count++;
					}
				}
			}
		}

		csprintf(buff, "Tracking data: %i", track_count);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), buff, global_real_argb_green);
		total += track_count;
	}

	csprintf(buff, "Total tracking data: %i", total);
	ai_debug_string(buff, 0, NULL, global_real_argb_green);
}

static void ai_debug_perception_data(void)
{
	char buffer[500];
	csprintf(
		buffer,
		"Total clumps: %i/%i|nTotal clump props: %i/%i|n, Total prop-refs: %i/%i|nTotal tracks:%i/%i",
		clump_data->actual_count,
		20,
		prop_data->actual_count,
		256,
		prop_ref_data->actual_count,
		1024,
		tracking_data->actual_count,
		100);
	rasterizer_draw_string(NULL, NULL, NULL, 0, buffer);
}

static void debug_combat_status(void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;
	real_point3d stack_base;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &stack_base);
		ai_debug_drawstack_setup(&stack_base);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Combat status: %i", actor->state.combat_status), global_real_argb_green);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), csprintf(temporary, "Highest prop class: %i", actor->situation.highest_prop_class), global_real_argb_green);
	}
}

static void debug_render_joint_behaviors(void)
{
	joint_state_iterator iterator;
	joint_state_iterator_new(&iterator);
	joint_state_datum *joint;

	while ((joint = joint_state_iterator_next(&iterator)) != NULL)
	{
		actor_datum *actor = actor_try_and_get(joint->participants[0].actor_index);
		if (actor != NULL)
		{
			real_point3d leader_origin;
			real_point3d position;
			short index;
			short current_behavior = NONE;
			for (index = 0; index <= actor->state.leaf_layer; index++)
			{
				behavior_state *bstate = &actor->state.behavior_states[index];
				if (bstate->behavior_index != NONE && bstate->joint.jindex == iterator.index)
				{
					current_behavior = bstate->behavior_index;
					break;
				}
			}

			object_get_origin(actor->meta.unit_index, &leader_origin);
			point_from_line3d(&leader_origin, global_up3d, 0.4f, &leader_origin);
			OLD_render_debug_sphere(true, &leader_origin, 0.5f, global_real_argb_green);

			point_from_line3d(&leader_origin, global_up3d, 0.2f, &position);
			ai_debug_drawstack_setup(&position);
			OLD_render_debug_string_at_point(ai_debug_drawstack(), joint_status_names[joint->status], global_real_argb_green);
			if (current_behavior != NONE)
			{
				OLD_render_debug_string_at_point(ai_debug_drawstack(), behavior_names[current_behavior], global_real_argb_green);
			}

			for (index = 1; index < MAX_JOINT_PARTICIPANTS; index++)
			{
				if (joint->participants[index].actor_index != NONE)
				{
					actor = actor_try_and_get(joint->participants[index].actor_index);
					if (actor != NULL)
					{
						object_get_origin(actor->meta.unit_index, &position);
						switch (joint->participants[index].status)
						{
						case _joint_actor_refused:
							OLD_render_debug_line(true, &leader_origin, &position, global_real_argb_black);
							break;
						case _joint_actor_undecided:
							OLD_render_debug_line(true, &leader_origin, &position, global_real_argb_darkgreen);
							break;
						case _joint_actor_accepted:
							OLD_render_debug_line(true, &leader_origin, &position, global_real_argb_green);
							break;
						}
					}
				}
			}
		}
	}
}

void render_command_scripts_helper(actor_datum *actor, long cs_index)
{
	command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
	if (cs->next_cs != NONE)
	{
		render_command_scripts_helper(actor, cs->next_cs);
	}

	if (cs->thread_index != NONE)
	{
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, cs->script_index, hs_script);
		real_argb_color const *color;
		if (cs_index == actor->commands.active_list)
		{
			color = global_real_argb_white;
		}
		else
		{
			color = global_real_argb_grey;
		}

		char atom_buffer[202];
		if (cs->status == _cs_status_sleeping)
		{
			strcpy(atom_buffer, "(SLEEPING)");
		}
		else if (cs->status == _cs_status_finished)
		{
			strcpy(atom_buffer, "(FINISHED)");
		}
		else if (cs->status == _cs_status_failed)
		{
			strcpy(atom_buffer, "(FAILED)");
		}
		else
		{
			atom_buffer[0] = '(';
			cs_atom_string(cs_index, atom_buffer + 1, sizeof(atom_buffer) - 2);
			strcat(atom_buffer, ")");
		}

		OLD_render_debug_string_at_point(ai_debug_drawstack(), atom_buffer, color);
		OLD_render_debug_string_at_point(ai_debug_drawstack(), script->name, color);
	}
}

void render_command_scripts(void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, false);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->commands.first_command_script_index != NONE)
		{
			real_point3d stack_base;
			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &stack_base);
			ai_debug_drawstack_setup(&stack_base);
			render_command_scripts_helper(actor, actor->commands.first_command_script_index);
		}
	}
}

void debug_render_actor_errors(void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index)];
		if (actor_debug->action_selection_failed)
		{
			real_vector3d offset;
			real rotation = (real)(game_time_get() * 2 % 360) * _pi / 180.0f;
			real_point3d point0;
			real_point3d point1;
			real_point3d point2;

			set_real_vector3d(&offset, 0.2f, 0.0f, 0.0f);
			rotate_vector_about_axis(&offset, global_up3d, sine(rotation), cosine(rotation));
			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.2f, &point0);
			point_from_line3d(&point0, global_up3d, 0.2f, &point1);
			point_from_line3d(&point1, &offset, 1.0f, &point1);
			scale_vector3d(&offset, -2.0f, &offset);
			point_from_line3d(&point1, &offset, 1.0f, &point2);
			render_debug_triangle(&point0, &point1, &point2, global_real_argb_red);
			render_debug_triangle(&point0, &point2, &point1, global_real_argb_red);
		}

		if (actor_debug->no_firing_positions)
		{
			real_vector3d offset;
			real rotation = (real)((game_time_get() * 2 + 180) % 360) * _pi / 180.0f;
			real_point3d point0;
			real_point3d point1;
			real_point3d point2;

			set_real_vector3d(&offset, 0.2f, 0.0f, 0.0f);
			rotate_vector_about_axis(&offset, global_up3d, sine(rotation), cosine(rotation));
			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.2f, &point0);
			point_from_line3d(&point0, global_up3d, 0.2f, &point1);
			point_from_line3d(&point1, &offset, 1.0f, &point1);
			scale_vector3d(&offset, -2.0f, &offset);
			point_from_line3d(&point1, &offset, 1.0f, &point2);
			render_debug_triangle(&point0, &point1, &point2, global_real_argb_green);
			render_debug_triangle(&point0, &point2, &point1, global_real_argb_green);
		}
	}
}
