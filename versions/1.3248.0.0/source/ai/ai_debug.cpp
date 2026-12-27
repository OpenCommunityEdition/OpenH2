#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/ai_dialogue.h"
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
#include "ai/ai_debug.h"
#include "ai/ai_hint_constants.h"
#include "ai/ai_mission_dialogue.h"
#include "ai/ai_dialogue_queue.h"
#include "ai/ai_flocks.h"
#include "ai/ai_hint_definitions.h"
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
#include "ai/sector_analysis.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "ai/ai_creatures.h"
#include "ai/zone.h"
#include "cache/cache_file_dynamic.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "creatures/creatures.h"
#include "cseries/async.h"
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

/* the original is compiled without optimizations */
#pragma optimize("", off)

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_debug.cpp"

enum
{
	MAXIMUM_PATH_DEBUG_STORAGE = 1
};

/* ---------- prototypes */

void ai_debug_path_storage_update(void);
void ai_debug_clear_storage(void);
void ai_debug_select_zone(long zone_index);
real_point3d *ai_debug_drawstack_offset(real height);
void ai_debug_lineofsight_reset(void);
void ai_debug_idle_look_clear(long actor_index);
long ai_debug_lineofsight_storeray(short p0_index, short p1_index);
void ai_debug_render_lineoffire(void);
void ai_debug_render_ballistic_lineoffire(void);
void ai_debug_render_sector_bsps(void);
void ai_debug_render_lineofsight(void);
short ai_debug_lineofsight_findpoint(real_point3d const *point, short cluster_index);

void ai_debug_render_firing_position(firing_position_ref firing_position_index, real_argb_color const *color, bool fill, bool diagonal, bool corner);
void ai_debug_render_zone_firing_positions(void);
void ai_debug_render_failed_link(path_step_source *source, real_argb_color const *color);
long ai_debug_actor_get_squad(long actor_index);
void ai_debug_render_dynamic_firing_set(long actor_index);
void ai_debug_render_behavior_stacks(void);
void ai_debug_render_link_specific(void);
void ai_debug_render_links(void);
void ai_debug_render_intersection_links(void);
void ai_debug_render_non_walkable_sectors(void);
void ai_debug_render_threshold_links(void);
void ai_debug_render_suppress_combat(void);
void ai_debug_perception_data(void);
void ai_debug_tracking_data(void);
void ai_debug_render_dialogue_variants(void);
void ai_debug_render_action_selection_failure(void);
void ai_debug_select_and_describe_actor(long actor_index);
void ai_debug_render_speech(void);
path_debug_storage *ai_debug_get_last_path(long actor_index);
void ai_debug_string(char const *string, short tab_count, short const *tabs, real_argb_color const *color);
void ai_debug_render_sector(pathfinding_data const *pf_data, long sector_index, real offset, real_argb_color const *color);
void ai_debug_render_aiming_validity(void);
void ai_debug_idle_look_addprop(long prop_index, real distance);
void ai_debug_render_decisions(void);
void debug_combat_status(void);
void render_command_scripts_helper(actor_datum *actor, long cs_index);
void render_command_scripts(void);

long ai_debug_get_this_actor(void);

void ai_debug_highlight_unit(long object_index, bool highlight_exclusive, real_argb_color const *color);
void ai_debug_render_path_line(real_point3d const *start_point, short step_count, path_step *steps, real_argb_color const *color);
void ai_debug_render_path_node(pathfinding_data const *pf_data, bool bsp_access_allowed, path_state const *state, path_node const *node, path_node const *child_node, real_point3d const *child_point, real_argb_color const *path_color, real_argb_color const *polygon_color, real_argb_color const *cost_color, real_argb_color const *attractor_distance_color, real_argb_color const *attractor_weight_color, real_argb_color const *closest_color);
void ai_debug_render_path_nodes(path_state *path_state, bool bsp_access_allowed, bool render_all_nodes, bool render_polygons, bool render_costs, bool render_closest);
void ai_debug_render_path_storage(path_debug_storage *path);
void ai_debug_render_path(void);
void ai_debug_render_paths_failed(void);
void ai_debug_render_idle_look(long actor_index);

void ai_debug_render_firing_position_with_info(firing_position_ref firing_position_index, bool fill);
void ai_debug_render_firing_positions(long actor_index);
void ai_debug_render_sectors(void);
void ai_debug_render_unit_speech(void);

void ai_debug_render_scenes(void);
void ai_debug_render_actor(long actor_index, bool render_exclusive, long *pursuit_history_start_time);

/* ---------- globals */

real global_ai_debug_drawstack_height;
real_point3d global_ai_debug_drawstack_last_position;
real_point3d global_ai_debug_drawstack_next_position;
ai_debug_state ai_debug;
actor_debug_info *actor_debug_array = NULL;
path_debug_storage *actor_path_debug_array = NULL;

#define DEGREES_TO_RADIANS(degrees) ((degrees) * 0.0174532925f)
short global_ai_debug_string_position;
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

/* its name is ours */
inline bool sector_index_is_none(word sector_index)
{
	return sector_index == static_cast<unsigned short>(NONE) || sector_index == UNSIGNED_SHORT_MAX;
}

void ai_debug_initialize_for_new_map(long game_state_proc_flags)
{
	long squad_index = squad_get_by_name(ai_debug.selected_squad_name);
	ai_debug_clear_storage();
	ai_debug_select_actor(squad_index, NONE);
}

void ai_debug_dispose_from_old_map(void)
{
	scenario *scenario = global_scenario_try_and_get();

	if (scenario == NULL || ai_debug.selected_squad_index == NONE)
	{
		csstrnzcpy(ai_debug.selected_squad_name, "", sizeof(ai_debug.selected_squad_name));
	}
	else
	{
		squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_squad_index), struct squad_definition);
		match_assert(THIS_FILE, 283, squad_definition);

		csstrnzcpy(ai_debug.selected_squad_name, squad_definition->name, sizeof(ai_debug.selected_squad_name));
	}
}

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

static real_argb_color global_temporary_render_color;

real_argb_color *actor_action_debug_color(long actor_index)
{
	global_temporary_render_color = *global_real_argb_black;
	return &global_temporary_render_color;
}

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

void ai_debug_path_storage_update(void)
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
						&& ai_distance_squared3d(&path->path_state.input.start_point, &other_path->path_state.input.start_point) < 0.09f
						&& path->path_state.destination_valid == other_path->path_state.destination_valid
						&& (!path->path_state.destination_valid || ai_distance_squared3d(&path->path_state.destination.point, &other_path->path_state.destination.point) < 0.09f))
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

void ai_debug_render_firing_position_with_info(firing_position_ref firing_position_index, bool fill)
{
	real_argb_color const *color = NULL;
	zone_definition *zone = NULL;
	bool is_vehicle_area = false;
	bool corner = false;
	firing_position_definition *firing_position = firing_position_ref_get_definition(firing_position_index);
	match_assert(THIS_FILE, 1149, firing_position);

	if (FIRING_POSITION_REF_STATIC(firing_position_index))
	{
		short zone_index = firing_position_index.source_index;
		if (zone_index != NONE)
		{
			zone = zone_definition_get(zone_index);
			match_assert(THIS_FILE, 1157, zone);
			if (zone->runtime_structure_bsp_reference_index != global_structure_bsp_index)
			{
				color = global_real_argb_grey;
			}
			else if (firing_position->area_index >= 0 && firing_position->area_index < zone->areas.count)
			{
				area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, firing_position->area_index, area_definition);
				is_vehicle_area = TEST_BIT(area->flags, _area_flags_vehicle_bit);
			}
		}
	}

	corner = TEST_BIT(firing_position->flags, _firing_position_wall_lean_bit);

	if (color == NULL)
	{
		if (!ai_debug.render_firing_position_info)
		{
			if (firing_position->area_index != NONE)
			{
				color = &global_ai_debug_firing_position_colors[firing_position->area_index % k_number_of_global_colors];
			}
			else
			{
				color = global_real_argb_red;
			}
		}
		else
		{
			if (TEST_BIT(firing_position->flags, _firing_position_open_bit))
			{
				color = global_real_argb_green;
			}
			else if (TEST_BIT(firing_position->flags, _firing_position_partial_bit))
			{
				color = global_real_argb_yellow;
			}
			else if (TEST_BIT(firing_position->flags, _firing_position_closed_bit))
			{
				color = global_real_argb_red;
			}
			else
			{
				color = global_real_argb_grey;
			}

			if (TEST_BIT(firing_position->flags, _firing_position_wall_lean_bit))
			{
				real_point3d world_position;
				ai_point_get_position(&firing_position->position, &world_position);
				render_debug_string_at_point(&world_position, "wall lean", global_real_argb_blue);
			}
			else if (TEST_BIT(firing_position->flags, _firing_position_perch_bit))
			{
				real_point3d world_position;
				ai_point_get_position(&firing_position->position, &world_position);
				render_debug_string_at_point(&world_position, "perch", global_real_argb_blue);
			}
		}
	}

	ai_debug_render_firing_position(firing_position_index, color, fill, is_vehicle_area, corner);
}

void ai_debug_render_zone_firing_positions(void)
{
	scenario *scenario = global_scenario_get();

	for (short zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
	{
		zone_definition *zone = zone_definition_get(zone_index);

		for (short firing_position_index = 0; firing_position_index < zone->firing_points.count; firing_position_index++)
		{
			firing_position_ref ref;

			ref.firing_position_index = firing_position_index;
			ref.source_index = zone_index;
			ai_debug_render_firing_position(ref, global_real_argb_white, false, false, false);
		}
	}
}

void ai_debug_render_firing_positions(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (ai_debug.render_discarded_firing_positions)
	{
		for (short index = 0; index < NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR; index++)
		{
			if (!fp_ref_equals(actor->firing_positions.discarded_firing_positions[index].index, FP_REF_NONE))
			{
				firing_position_definition *firing_position = firing_position_ref_get_definition(actor->firing_positions.discarded_firing_positions[index].index);
				if (firing_position != NULL)
				{
					ai_debug_render_firing_position(actor->firing_positions.discarded_firing_positions[index].index, global_real_argb_red, true, false, false);
				}
			}
		}
	}

	if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
	{
		firing_position_definition *firing_position = firing_position_ref_get_definition(actor->firing_positions.current_position_index);
		if (firing_position != NULL)
		{
			ai_debug_render_firing_position(actor->firing_positions.current_position_index, global_real_argb_white, true, false, false);
		}
	}

	{
		short num_firing_positions = actor_get_available_firing_positions(actor_index, global_debug_firing_positions, MAXIMUM_FIRING_POSITIONS_PER_ZONE, NULL);
		for (short index = 0; index < num_firing_positions; index++)
		{
			firing_position *firing_position = &global_debug_firing_positions[index];
			firing_position = firing_position;
			ai_debug_render_firing_position_with_info(firing_position->original_index, false);
		}
	}
}

void ai_debug_render_squad(long squad_index)
{
	squad_actor_iterator iterator;

	squad_actor_iterator_new(&iterator, squad_index);
	while (squad_actor_iterator_next(&iterator) != NULL)
	{
		ai_debug_render_actor(iterator.index, false, NULL);
	}
}

void ai_debug_render_paths_failed(void)
{
	short path_index;
	real_point3d temp_point;

	for (path_index = 0; path_index < MAXIMUM_PATH_DEBUG_STORAGE; path_index++)
	{
		path_debug_storage *path = &actor_path_debug_array[path_index];
		if (path->valid && path->failure)
		{
			real_point3d drawstack_base;
			char aibuf[256];

			point_from_line3d(ai_point_get_position(&path->path_state.input.start_point, &temp_point), global_up3d, 1.0f, &drawstack_base);
			ai_debug_drawstack_setup(&drawstack_base);
			ai_describe_actor(path->actor_index, NONE, true, aibuf, sizeof(aibuf));
			render_debug_string_at_point(ai_debug_drawstack(), aibuf, global_real_argb_red);
			ai_debug_render_path_storage(path);
		}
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

void ai_debug_render_path_nodes(struct path_state *path_state, bool bsp_access_allowed, bool render_all_nodes, bool render_polygons, bool render_costs, bool render_closest);

void ai_debug_render_path_storage(path_debug_storage *path)
{
	real_point3d temp_point;
	real_point3d temp_point2;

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

		match_assert(THIS_FILE, 3935, NUMBEROF(traverse_strings) == NUMBER_OF_PATH_TRAVERSE_RESULTS);
		match_assert(THIS_FILE, 3936, NUMBEROF(build_strings) == NUMBER_OF_PATH_BUILD_RESULTS);
		match_assert(THIS_FILE, 3938, (path->path_traverse_result >= 0) && (path->path_traverse_result < NUMBER_OF_PATH_TRAVERSE_RESULTS));
		match_assert(THIS_FILE, 3939, (path->path_build_result >= 0) && (path->path_build_result < NUMBER_OF_PATH_BUILD_RESULTS));

		render_debug_string_at_point(
			ai_debug_drawstack(),
			csnzprintf(temporary, sizeof(temporary), "error stage: %d", path->result.error_info.error_stage),
			global_real_argb_red);

		render_debug_string_at_point(
			ai_debug_drawstack(),
			csnzprintf(temporary, sizeof(temporary), "%s / %s (%d)",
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
				render_debug_line_offset(
					true,
					ai_point_get_position(&path->path_state.input.start_point, &temp_point),
					ai_point_get_position(&path->path_state.destination.point, &temp_point2),
					global_real_argb_pink,
					0.1f);
				render_debug_point(
					true,
					ai_point_get_position(&path->path_state.destination.point, &temp_point),
					0.3f,
					global_real_argb_green);
				if (path->path_state.destination.target_radius > 0.0f)
				{
					render_debug_sphere(
						true,
						ai_point_get_position(&path->path_state.destination.point, &temp_point),
						path->path_state.destination.target_radius,
						global_real_argb_green);
				}
				if (path->path_state.destination.sector_index != NONE && valid_bsp)
				{
					ai_debug_render_sector(path->path_state.pathfinding_data, path->path_state.destination.sector_index, 0.05f, global_real_argb_green);
				}
			}
			else
			{
				render_debug_string_at_point(ai_debug_drawstack(), "undirected", global_real_argb_green);
			}
		}

		if (ai_debug.render_paths_raw)
		{
			ai_debug_render_path_line(
				ai_point_get_position(&path->path_state.input.start_point, &temp_point),
				path->raw_step_count,
				path->raw_steps,
				global_real_argb_red);
		}
		if (ai_debug.render_paths_smoothed)
		{
			ai_debug_render_path_line(
				ai_point_get_position(&path->path_state.input.start_point, &temp_point),
				path->smoothed_step_count,
				path->smoothed_steps,
				global_real_argb_green);
		}
		if (ai_debug.render_paths_avoided)
		{
			ai_debug_render_path_line(
				ai_point_get_position(&path->path_state.input.start_point, &temp_point),
				path->avoided_step_count,
				path->avoided_steps,
				global_real_argb_blue);
		}

		for (short segment_index = 0; segment_index < path->stored_obstacle_step_count; segment_index++)
		{
			if (ai_debug.render_paths_avoidance_obstacles)
			{
				render_debug_obstacles(&path->path_obstacles[segment_index], path->path_obstacle_paths[segment_index].radius);
			}
			if (ai_debug.render_paths_avoidance_search && valid_bsp)
			{
				render_debug_path(&path->path_obstacle_paths[segment_index]);
			}
		}

		if (ai_debug.render_paths_error_thresholds)
		{
			for (short threshold_index = 0; threshold_index < path->result.error_info.num_thresholds; threshold_index++)
			{
				if (TEST_BIT(path->result.error_info.error_stage, threshold_index))
				{
					path_step_source *source = &path->result.error_info.failed_threshold[threshold_index];
					ai_debug_render_failed_link(source, global_real_argb_red);
				}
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

void ai_debug_lineofsight(real_point3d const *p0, short p0_cluster_index, real_point3d const *p1, short p1_cluster_index)
{
	ai_debug_lineofsight_storeray(
		ai_debug_lineofsight_findpoint(p0, p0_cluster_index),
		ai_debug_lineofsight_findpoint(p1, p1_cluster_index));
}

void ai_debug_drawstack_setup(real_point3d const *drawstack_base)
{
	s_observer_result const *camera = observer_get_camera(0);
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

void ai_debug_render_path(void)
{
	real_point3d temp_point;
	real_point3d temp_point2;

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

		render_debug_line(
			true,
			ai_point_get_position(&ai_debug.path_start_point, &temp_point),
			ai_point_get_position(&ai_debug.path_destination.point, &temp_point2),
			color);
	}

	if (ai_debug.path_debug.valid)
	{
		ai_debug_drawstack_setup(ai_point_get_position(&ai_debug.path_debug.path_state.input.start_point, &temp_point));
		ai_debug_render_path_storage(&ai_debug.path_debug);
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
	draw_string_reset_state();
	if (async_usable())
	{
		global_ai_debug_string_position -= (cursor.y - bounds.y0);
	}
}

void ai_debug_render_path_line(real_point3d const *start_point, short step_count, path_step *steps, real_argb_color const *color)
{
	real_point3d temp_point;
	real_point3d temp_point2;
	short index;

	if (step_count > 0)
	{
		if (steps[0].type != NONE)
		{
			render_debug_line_offset(true, start_point, ai_point_get_position(&steps[0].point, &temp_point), global_real_argb_white, 0.1f);
		}
		else
		{
			render_debug_line_offset(true, start_point, ai_point_get_position(&steps[0].point, &temp_point), color, 0.1f);
		}
	}

	for (index = 0; index < step_count; index++)
	{
		if (index > 0)
		{
			if (steps[index].type != NONE)
			{
				render_debug_line_offset(
					true,
					ai_point_get_position(&steps[index - 1].point, &temp_point),
					ai_point_get_position(&steps[index].point, &temp_point2),
					global_real_argb_white,
					0.1f);
			}
			else
			{
				render_debug_line_offset(
					true,
					ai_point_get_position(&steps[index - 1].point, &temp_point),
					ai_point_get_position(&steps[index].point, &temp_point2),
					color,
					0.1f);
			}
		}

		render_debug_tick(true, ai_point_get_position(&steps[index].point, &temp_point), global_up3d, 0.02f, color);
	}
}

void ai_debug_render_sector(pathfinding_data const *pf_data, long sector_index, real offset, real_argb_color const *color)
{
	sector *sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1604, pf_data)->sectors, sector_index, struct sector);
	long link_index = match_assert_return(THIS_FILE, 1605, sector)->first_link_index;

	do
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1609, pf_data)->sector_links, link_index, sector_link);
		match_assert(THIS_FILE, 1610, link);
		bool edge_reversed = link->sectors[1] == sector_index;
		real_point3d *point0 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1612, pf_data)->sector_vertices, link->index, real_point3d);
		real_point3d *point1 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1613, pf_data)->sector_vertices, link->index2, real_point3d);
		render_debug_line_offset(true, point0, point1, color, 0.015f + offset);
		link_index = link->links[edge_reversed];
	}
	while (link_index != sector->first_link_index);
}

void ai_debug_render_path_node(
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
	s_observer_result const *camera = observer_get_camera(0);
	real_point3d text_point;
	real text_increment_height;
	real_point3d position;

	midpoint3d(ai_point_get_position(&node->entry_point, &position), child_point, &text_point);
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
		render_debug_line_offset(true, ai_point_get_position(&node->entry_point, &position), child_point, path_color, 0.03f);
		render_debug_tick(true, ai_point_get_position(&node->entry_point, &position), global_up3d, 0.02f, path_color);
		if (child_node == NULL)
		{
			render_debug_tick(true, child_point, global_up3d, 0.02f, path_color);
		}
	}

	if (polygon_color != NULL && bsp_access_allowed)
	{
		sector_render_debug(node->sector_index, pf_data, polygon_color);
	}

	if (cost_color != NULL)
	{
		render_debug_string_at_point(&text_point, csnzprintf(temporary, sizeof(temporary), "%.1f", node->linear_distance_to_entry_point), cost_color);
		point_from_line3d(&text_point, global_up3d, text_increment_height, &text_point);
	}

	if (closest_color != NULL && node->closest_distance < k_real_max)
	{
		real_point3d closest_text_point = *ai_point_get_position(&node->closest_point, &position);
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

		render_debug_point(true, ai_point_get_position(&node->closest_point, &position), 0.15f, closest_color);
		point_from_line3d(&closest_text_point, global_up3d, 0.15f + closest_text_increment_height, &closest_text_point);
		render_debug_string_at_point(&closest_text_point, csnzprintf(temporary, sizeof(temporary), "%.1f", node->closest_distance), closest_color);
	}

	if (state != NULL && state->input.attractor_valid)
	{
		real attractor_distance = k_real_max;
		ai_point3d child_ai_point;

		child_ai_point.point = *child_point;
		child_ai_point.reference_frame = NONE;
		real attractor_weight = path_attractor_weight(state, &node->entry_point, &child_ai_point, &attractor_distance);

		if (attractor_distance_color != NULL)
		{
			render_debug_string_at_point(&text_point, csnzprintf(temporary, sizeof(temporary), "%.1f", attractor_distance), global_real_argb_yellow);
			point_from_line3d(&text_point, global_up3d, text_increment_height, &text_point);
		}
		if (attractor_weight_color != NULL && attractor_weight > 0.0f)
		{
			render_debug_string_at_point(&text_point, csnzprintf(temporary, sizeof(temporary), "%.1f", state->input.attractor_weight), global_real_argb_red);
			if (attractor_distance_color != NULL)
			{
				point_from_line3d(&text_point, global_up3d, text_increment_height, &text_point);
			}
		}
	}
}

void ai_debug_highlight_unit(long object_index, bool highlight_exclusive, real_argb_color const *color)
{
	object_datum *object_data = object_get(object_index);
	biped_datum *unit_data = biped_try_and_get(object_index);
	object_datum *parent_object = NULL;
	unit_datum *parent_unit = NULL;

	if (object_data->object.parent_object_index != NONE)
	{
		parent_object = object_get(object_data->object.parent_object_index);
		parent_unit = unit_try_and_get(object_data->object.parent_object_index);
	}

	real_point3d base;
	real pill_height;
	real radius;
	if (unit_data != NULL)
	{
		if (parent_unit != NULL && parent_unit->unit.motion_control_unit_index == object_index)
		{
			object_get_bounding_sphere(unit_data->object.parent_object_index, &base, &radius);
			pill_height = 0.0f;
		}
		else
		{
			biped_get_physics_pill(object_index, &base, &pill_height, &radius);
		}
	}
	else
	{
		object_get_bounding_sphere(object_index, &base, &radius);
		pill_height = 0.0f;
	}

	if (highlight_exclusive && pill_height > 0.0f)
	{
		real_vector3d directedheight;
		set_real_vector3d(&directedheight, 0.0f, 0.0f, pill_height);
		render_debug_pill(true, &base, &directedheight, radius, color);
	}
	else
	{
		render_debug_sphere(true, &base, 0.75f * radius, color);
	}

	if (highlight_exclusive)
	{
		render_debug_point(true, &base, 1.8f * radius, color);
	}
}

void ai_debug_lineoffire_new(real_point3d *origin, real_vector3d *vector)
{
	ai_debug.lineoffire_valid = true;
	ai_debug.lineoffire_success = false;
	ai_debug.lineoffire_origin = *origin;
	ai_debug.lineoffire_vector = *vector;
	ai_debug.lineoffire_numpills = 0;
}

void ai_debug_lineoffire_addpill(real_point3d *base, real_vector3d *directedheight, real width, bool hit)
{
	match_assert(THIS_FILE, 4049, ai_debug.lineoffire_valid);
	if (VALID_INDEX(ai_debug.lineoffire_numpills, MAXIMUM_LINEOFFIRE_PILLS))
	{
		ai_debug.lineoffire_pillhit[ai_debug.lineoffire_numpills] = hit;
		ai_debug.lineoffire_pillbase[ai_debug.lineoffire_numpills] = *base;
		ai_debug.lineoffire_pilldirectedheight[ai_debug.lineoffire_numpills] = *directedheight;
		ai_debug.lineoffire_pillwidth[ai_debug.lineoffire_numpills] = width;
		ai_debug.lineoffire_numpills++;
	}
}

void ai_debug_lineoffire_success(bool success)
{
	ai_debug.lineoffire_success = success;
}

void ai_debug_render_lineoffire(void)
{
	if (ai_debug.lineoffire_valid)
	{
		real_point3d endpt;
		long itr;

		point_from_line3d(&ai_debug.lineoffire_origin, &ai_debug.lineoffire_vector, 1.0f, &endpt);
		render_debug_line(true, &ai_debug.lineoffire_origin, &endpt, ai_debug.lineoffire_success ? global_real_argb_green : global_real_argb_red);

		for (itr = 0; itr < ai_debug.lineoffire_numpills; itr++)
		{
			render_debug_pill(true, &ai_debug.lineoffire_pillbase[itr], &ai_debug.lineoffire_pilldirectedheight[itr], ai_debug.lineoffire_pillwidth[itr],
				ai_debug.lineoffire_pillhit[itr] ? global_real_argb_red : global_real_argb_blue);
		}
	}
}

void ai_debug_render_ballistic_lineoffire(void)
{
	if (ai_debug.ballistic_valid)
	{
		short itr;

		render_debug_point(true, &ai_debug.ballistic_origin, 0.1f, global_real_argb_yellow);
		render_debug_vector(true, &ai_debug.ballistic_origin, &ai_debug.ballistic_initial_velocity, 1.0f, global_real_argb_yellow);

		for (itr = 0; itr < ai_debug.ballistic_numpills; itr++)
		{
			render_debug_pill(true, &ai_debug.ballistic_pillbase[itr], &ai_debug.ballistic_pilldirectedheight[itr], ai_debug.ballistic_pillwidth[itr], global_real_argb_blue);
		}

		for (itr = 0; itr < ai_debug.ballistic_numpoints - 1; itr++)
		{
			real_argb_color const *color = ai_debug.ballistic_success
				? global_real_argb_green
				: (itr == ai_debug.ballistic_numpoints - 2 ? global_real_argb_orange : global_real_argb_red);
			render_debug_line(true, &ai_debug.ballistic_points[itr], &ai_debug.ballistic_points[itr + 1], color);
		}
	}
}

void ai_debug_lineofsight_reset(void)
{
	ai_debug.lineofsight_numpoints = 0;
	ai_debug.lineofsight_numrays = 0;
}

short ai_debug_lineofsight_findpoint(real_point3d const *point, short cluster_index)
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
		match_assert(THIS_FILE, 4185, index <= SHORT_MAX);
		ai_debug.lineofsight_pointcounts[index] += 1;
	}

	return (short)index;
}

long ai_debug_lineofsight_storeray(short p0_index, short p1_index)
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

void ai_debug_render_lineofsight(void)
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
		csnzprintf(temporary, sizeof(temporary), "%d", ai_debug.lineofsight_pointcounts[index]);
		render_debug_string_at_point(&ai_debug.lineofsight_points[index], temporary,
			*lineofsight_colors[MIN(ai_debug.lineofsight_pointcounts[index], max_lineofsight_colors - 1)]);
	}

	for (index = 0; index < ai_debug.lineofsight_numrays; index++)
	{
		render_debug_line(true,
			&ai_debug.lineofsight_points[ai_debug.lineofsight_rays[index][0]],
			&ai_debug.lineofsight_points[ai_debug.lineofsight_rays[index][1]],
			*lineofsight_colors[MIN(ai_debug.lineofsight_rays[index][2], max_lineofsight_colors - 1)]);
	}
}

long ai_debug_actor_get_squad(long actor_index)
{
	long squad_index = NONE;
	actor_datum *actor = (actor_datum *)datum_try_and_get(actor_data, actor_index);

	if (actor != NULL)
	{
		squad_index = actor->meta.squad_index;
	}

	return squad_index;
}

long ai_debug_object_get_actor(long object_index)
{
	long actor_index = NONE;
	object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);

	if (TEST_FLAG(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_datum *unit = (unit_datum *)object;

		actor_index = unit->unit.actor_index;
		if (actor_index == NONE && unit->unit.motion_control_unit_index != NONE)
		{
			unit_datum *control_unit = unit_get(unit->unit.motion_control_unit_index);

			actor_index = control_unit->unit.actor_index;
		}
	}
	else if (object->object.object_identifier.get_type() == _object_type_creature)
	{
		creature_datum *creature = (creature_datum *)object;
		swarm_creature_state *creature_state = creature->creature.ai_state_type == _ai_creature_state_swarm ? (swarm_creature_state *)object_header_block_get(object_index, &creature->creature.ai_state_storage) : NULL;

		if (creature_state != NULL)
		{
			actor_index = creature_state->actor_index;
		}
	}

	return actor_index;
}

void ai_debug_render_aiming_validity(void)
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
		s_observer_result const *camera = observer_get_camera(0);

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

				render_debug_vector(true, &actor->input.position.head_position, &to_camera, 1.0f, global_real_argb_white);
				render_debug_vector(true, &actor->input.position.head_position, &actor->input.facing_vector, 1.0f, global_real_argb_red);
			}
		}

		if (ai_debug.aiming_validity_aiming_stored)
		{
			real_point3d pos;
			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.05f, &pos);
			render_debug_vector(true, &pos, &ai_debug.aiming_validity_aiming_stored_vector, 1.0f, global_real_argb_green);
		}

		if (ai_debug.aiming_validity_looking_stored)
		{
			real_point3d pos;
			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.05f, &pos);
			render_debug_vector(true, &pos, &ai_debug.aiming_validity_looking_stored_vector, 1.0f, global_real_argb_blue);
		}
	}
}

void ai_scripting_break_on_vocalization(string_id vocalization_name_id)
{
	ai_debug.break_on_vocalization = vocalization_name_id;
}

void ai_debug_idle_look_clear(long actor_index)
{
	ai_debug.idle_look_valid = actor_index != NONE;
	ai_debug.prop_idle_actor_index = actor_index;
	ai_debug.prop_idle_look_count = 0;
}

void ai_debug_idle_look_addprop(long prop_index, real distance)
{
	match_assert(THIS_FILE, 4891, ai_debug.idle_look_valid);
	if (ai_debug.prop_idle_look_count < MAXIMUM_IDLE_LOOK_PROPS)
	{
		ai_debug.prop_idle_look_indices[ai_debug.prop_idle_look_count] = prop_index;
		ai_debug.prop_idle_look_distances[ai_debug.prop_idle_look_count] = distance;
		ai_debug.prop_idle_look_count++;
	}
}

void ai_debug_render_idle_look(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->control.idle_major_timer > 0)
	{
		real_vector3d direction;
		if (actor_look_decode_direction(actor_index, &actor->control.idle_major_direction, NULL, &direction, NULL, NULL))
		{
			real_point3d end_point;
			point_from_line3d(&actor->input.position.head_position, &direction, 0.5f, &end_point);
			render_debug_line(true, &actor->input.position.head_position, &end_point, global_real_argb_blue);
			render_debug_string_at_point(&end_point, "Major direction", global_real_argb_blue);
		}
		else
		{
			render_debug_string_at_point(ai_debug_drawstack(), "Invalid major idle look axis", global_real_argb_red);
		}
	}

	if (actor->control.idle_minor_timer > 0)
	{
		real_vector3d direction;
		if (actor_look_decode_direction(actor_index, &actor->control.idle_minor_direction, NULL, &direction, NULL, NULL))
		{
			real_point3d end_point;
			point_from_line3d(&actor->input.position.head_position, &direction, 0.5f, &end_point);
			render_debug_line(true, &actor->input.position.head_position, &end_point, global_real_argb_green);
			render_debug_string_at_point(&end_point, "Minor direction", global_real_argb_green);
		}
		else
		{
			render_debug_string_at_point(ai_debug_drawstack(), "Invalid minor idle look axis", global_real_argb_red);
		}
	}
}

void ai_debug_render_spatial_effects(void)
{
	long current_time = game_time_get();

	for (short effect_index = ai_globals->spatial_effects_first_index; effect_index != ai_globals->spatial_effects_last_index; effect_index = NEXT_SPATIAL_EFFECT_INDEX(effect_index))
	{
		ai_sound_data *spatial_effect = &ai_globals->spatial_effects[effect_index];
		if (spatial_effect->type != NONE)
		{
			real_argb_color const *const *colors[5] = {
				&global_real_argb_darkgreen,
				&global_real_argb_green,
				&global_real_argb_blue,
				&global_real_argb_yellow,
				&global_real_argb_red
			};
			real_argb_color const *color = global_real_argb_white;
			if (spatial_effect->type >= 0 && spatial_effect->type < 5)
			{
				color = *colors[spatial_effect->type];
			}

			render_debug_sphere(true, &spatial_effect->spatial.position, 0.2f, color);
			real_point3d string_point;
			point_from_line3d(&spatial_effect->spatial.position, global_up3d, 0.3f, &string_point);
			render_debug_string_at_point(&string_point, csnzprintf(temporary, sizeof(temporary), "c%d t%d", spatial_effect->spatial.count, current_time - spatial_effect->spatial.last_tick), color);
		}
	}
}

void ai_debug_render_dynamic_firing_set(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->firing_positions.dynamic_firing_set_index != NONE)
	{
		dynamic_firing_set_datum *firing_set = (dynamic_firing_set_datum *)datum_get(dynamic_firing_set_data, actor->firing_positions.dynamic_firing_set_index);
		real_point3d position;

		render_debug_line(true, ai_point_get_position(&firing_set->position, &position), &actor->input.position.head_position, global_real_argb_red);
		render_debug_string_at_point(ai_point_get_position(&firing_set->position, &position),
			csnzprintf(temporary, sizeof(temporary), "Dynamic firing set: %i", DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->firing_positions.dynamic_firing_set_index)),
			global_real_argb_red);
	}
}

void ai_debug_render_clumps(void)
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
		global_real_argb_yellow
	};

	actor_iterator_new(&iterator, true);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.clump_index != NONE)
		{
			clump = clump_get(actor->meta.clump_index);
			if (ai_debug.render_clump_props_all)
			{
				cur_color = global_real_argb_black;
			}
			else if (ai_debug.render_clump_props)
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

			render_debug_line(true, &clump->position, &actor->input.position.head_position, cur_color);
		}
	}

	clump_iterator_new(&c_iterator);
	while ((clump = clump_iterator_next(&c_iterator)) != NULL)
	{
		if (ai_debug.render_clump_props_all)
		{
			if (clump->active)
			{
				cur_color = global_real_argb_green;
			}
			else
			{
				cur_color = global_real_argb_darkgreen;
			}
		}
		else if (ai_debug.render_clump_props)
		{
			if (ai_debug.selected_clump_index != NONE && DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_clump_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(c_iterator.index))
			{
				if (clump->active)
				{
					cur_color = global_real_argb_green;
				}
				else
				{
					cur_color = global_real_argb_darkgreen;
				}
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

		render_debug_sphere(true, &clump->position, 0.5f, cur_color);
		point_from_line3d(&clump->position, global_up3d, 0.1f, &stack_base);
		ai_debug_drawstack_setup(&stack_base);

		char clumpbuf[1024];
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(clumpbuf, sizeof(clumpbuf), "Min salience: %s", salience_names[clump->importance_threshold]), cur_color);
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(clumpbuf, sizeof(clumpbuf), "State: %s", clump_state_names[clump->behavior_state]), cur_color);
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(clumpbuf, sizeof(clumpbuf), "Props: %i", clump_num_props(c_iterator.index)), cur_color);
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(clumpbuf, sizeof(clumpbuf), "Members: %i", clump->num_members), cur_color);

		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(clumpbuf, sizeof(clumpbuf), "Relevant: %s",
			clump->last_relevance_time == NONE
				? "Never"
				: csnzprintf(temporary, sizeof(temporary), "%.1fsec ago", game_ticks_to_seconds((real)(game_time_get() - clump->last_relevance_time)))), cur_color);
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(clumpbuf, sizeof(clumpbuf), "Clump %i", c_iterator.index), cur_color);

		if ((ai_debug.render_clump_props && ai_debug.selected_clump_index != NONE && DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_clump_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(c_iterator.index))
			|| ai_debug.render_clump_props_all)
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
					if (!ai_debug.render_clump_props_all || clump->active)
					{
						render_debug_line(true, &clump->position, &origin, color_table[prop->importance]);
					}
					else
					{
						render_debug_line(true, &clump->position, &origin, global_real_argb_darkgreen);
					}
				}
			}
		}
	}
}

void ai_debug_render_decisions(void)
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
		render_debug_string_at_point(ai_debug_drawstack(), actor_debug->actor_decisions, global_real_argb_green);
	}
}

void ai_debug_render_behavior_stacks(void)
{
	real_point3d drawstack_position;
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &drawstack_position);
		ai_debug_drawstack_setup(&drawstack_position);

		for (short layer = 0; layer <= actor->state.leaf_layer; layer++)
		{
			short bindex = actor->state.behavior_states[layer].behavior_index;
			render_debug_string_at_point(ai_debug_drawstack(), behavior_names[bindex], global_real_argb_green);
		}
	}
}

void ai_debug_render_link_specific(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data != NULL)
	{
		sector_link_render_debug_full(ai_debug.render_link_specific, pf_data);
	}
}

void ai_debug_render_links(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data != NULL)
	{
		sector_render_links(pf_data);
	}
}

void ai_debug_render_sectors(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();
	if (pf_data == NULL)
	{
		return;
	}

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
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5244, pf_data)->sector_links, link_index, sector_link);
		if ((link->sectors[0] >= min && link->sectors[0] <= max)
			|| (link->sectors[1] >= min && link->sectors[1] <= max))
		{
			long sector_index = NONE;
			if (!sector_index_is_none(link->sectors[0]))
			{
				sector_index = link->sectors[0];
			}
			else
			{
				sector_index = link->sectors[1];
			}
			match_assert(THIS_FILE, 5255, sector_index != NONE);
			struct sector *sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5257, pf_data)->sectors, sector_index, struct sector);
			match_assert(THIS_FILE, 5258, link->index != static_cast<unsigned short>(NONE));

			real_point3d v0 = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5260, pf_data)->sector_vertices, link->index, real_point3d);
			real_point3d v1 = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5261, pf_data)->sector_vertices, link->index2, real_point3d);

			if (TEST_BIT(sector->flags, _sector_mobile))
			{
				short reference_frame = sector_find_reference_frame(link->sectors[0]);
				if (reference_frame != NONE)
				{
					ai_reference_frame_transform_point(reference_frame, &v0, &v0);
					ai_reference_frame_transform_point(reference_frame, &v1, &v1);
				}
			}

			render_debug_line(true, &v0, &v1, global_real_argb_red);
		}
	}
}

void ai_debug_render_sector_bsps(void)
{
	sector_bsps_debug();
}

void ai_debug_render_sector_link_errors(void);

void ai_debug_render_intersection_links(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data == NULL)
	{
		return;
	}

	for (long link_index = 0; link_index < pf_data->sector_links.count; link_index++)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5386, pf_data)->sector_links, link_index, sector_link);

		if (TEST_FLAG(link->flags, 1))
		{
			sector_link_render_debug(link_index, pf_data, global_real_argb_yellow);
		}
	}
}

void ai_debug_render_non_walkable_sectors(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data == NULL)
	{
		return;
	}

	for (long sector_index = 0; sector_index < pf_data->sectors.count; sector_index++)
	{
		sector *sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5401, pf_data)->sectors, sector_index, struct sector);

		if (TEST_FLAG(sector->flags, 4) && TEST_FLAG(sector->flags, 10))
		{
			sector_render_debug(sector_index, pf_data, global_real_argb_yellow);
		}
	}

	for (long sector_index = 0; sector_index < pf_data->sectors.count; sector_index++)
	{
		sector *sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5411, pf_data)->sectors, sector_index, struct sector);

		if (TEST_FLAG(sector->flags, 4) && !TEST_FLAG(sector->flags, 0))
		{
			sector_render_debug(sector_index, pf_data, global_real_argb_red);
		}
	}
}

void ai_debug_render_threshold_links(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data == NULL)
	{
		return;
	}

	for (long link_index = 0; link_index < pf_data->sector_links.count; link_index++)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5426, pf_data)->sector_links, link_index, sector_link);

		if (TEST_FLAG(link->flags, 7))
		{
			sector_link_render_debug(link_index, pf_data, global_real_argb_orange);
		}
	}
}

void ai_debug_render_orders(void)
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
			squad_datum *squad = (squad_datum *)datum_get_absolute(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index));
			squad_definition *def = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_definition);

			if (squad->orders_index != NONE)
			{
				orders_definition *order = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, squad->orders_index, orders_definition);
				render_debug_string_at_point(ai_debug_drawstack(), order->name, color_table[actor->meta.squad_index % 8]);

				if (squad->next_order_index != NONE)
				{
					orders_definition *next_order = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, squad->next_order_index, orders_definition);

					render_debug_string_at_point(ai_debug_drawstack(),
						csnzprintf(temporary, sizeof(temporary), "(pending %s - %d)", next_order->name, squad->next_order_timer),
						color_table[actor->meta.squad_index % 8]);
				}
			}
			else
			{
				render_debug_string_at_point(ai_debug_drawstack(), "NONE", color_table[actor->meta.squad_index % 8]);
			}

			render_debug_string_at_point(ai_debug_drawstack(), def->name, color_table[actor->meta.squad_index % 8]);
		}
		else
		{
			render_debug_string_at_point(ai_debug_drawstack(), "NONE", global_real_argb_red);
			render_debug_string_at_point(ai_debug_drawstack(), "NONE", global_real_argb_red);
		}
	}
}

void ai_debug_render_suppress_combat(void)
{
	actor_iterator iterator;
	actor_datum *actor;

	actor_iterator_new(&iterator, true);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->state.suppress_combat)
		{
			render_debug_string_at_point(&actor->input.position.head_position, "COMBAT SUPPRESSED", global_real_argb_blue);
		}
	}
}

void ai_debug_tracking_data(void)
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

		csnzprintf(buff, sizeof(buff), "Tracking data: %i", track_count);
		render_debug_string_at_point(ai_debug_drawstack(), buff, global_real_argb_green);
		total += track_count;
	}

	csnzprintf(buff, sizeof(buff), "Total tracking data: %i", total);
	ai_debug_string(buff, 0, NULL, global_real_argb_green);
}

void ai_debug_perception_data(void)
{
	char buffer[500];

	csnzprintf(buffer, sizeof(buffer), "Total clumps: %i/%i|nTotal clump props: %i/%i|n, Total prop-refs: %i/%i|nTotal tracks:%i/%i",
		clump_data->actual_count, 20,
		prop_data->actual_count, 256,
		prop_ref_data->actual_count, 1024,
		tracking_data->actual_count, 100);
	rasterizer_draw_string(NULL, NULL, NULL, 0, buffer);
}

void debug_combat_status(void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;
	real_point3d stack_base;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &stack_base);
		ai_debug_drawstack_setup(&stack_base);
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "Combat status: %i", actor->state.combat_status), global_real_argb_green);
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "Highest prop class: %i", actor->situation.highest_prop_class), global_real_argb_green);
	}
}

void debug_render_joint_behaviors(void)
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
			short current_behavior = NONE;
			for (long index = 0; index <= actor->state.leaf_layer; index++)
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
			render_debug_sphere(true, &leader_origin, 0.5f, global_real_argb_green);

			point_from_line3d(&leader_origin, global_up3d, 0.2f, &position);
			ai_debug_drawstack_setup(&position);
			render_debug_string_at_point(ai_debug_drawstack(), joint_status_names[joint->status], global_real_argb_green);
			if (current_behavior != NONE)
			{
				render_debug_string_at_point(ai_debug_drawstack(), behavior_names[current_behavior], global_real_argb_green);
			}

			for (long index = 1; index < MAX_JOINT_PARTICIPANTS; index++)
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
							render_debug_line(true, &leader_origin, &position, global_real_argb_black);
							break;
						case _joint_actor_undecided:
							render_debug_line(true, &leader_origin, &position, global_real_argb_darkgreen);
							break;
						case _joint_actor_accepted:
							render_debug_line(true, &leader_origin, &position, global_real_argb_green);
							break;
						}
					}
				}
			}
		}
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

void ai_debug_render_dialogue_variants(void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, false);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.unit_index != NONE)
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);
			s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(actor->meta.unit_index, unit, &unit->unit.speech_storage);
			if (unit_speech->dialogue_index != NONE)
			{
				s_dialogue_definition *dialogue_definition = dialogue_definition_get(unit_speech->dialogue_index);
				char designator[128];
				string_id_get_string(dialogue_definition->designator, designator);
				render_debug_string_at_point(&actor->input.position.head_position, designator, global_real_argb_white);
			}
		}
	}
}

void ai_debug_render_action_selection_failure(void)
{
	actor_iterator iterator;
	actor_datum *actor;

	actor_iterator_new(&iterator, true);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.unit_index != NONE)
		{
			actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index)];

			if (actor_debug->action_selection_failed)
			{
				unit_render_debug_indicator(actor->meta.unit_index, global_real_argb_red);
			}

			if (actor_debug->no_firing_positions)
			{
				unit_render_debug_indicator(actor->meta.unit_index, global_real_argb_green);
			}
		}
	}
}

void ai_debug_select_and_describe_actor(long actor_index)
{
	if (actor_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);

		ai_describe_actor(actor_index, NONE, true, temporary, sizeof(temporary));
		console_printf("selected %s", temporary);
		ai_debug_select_actor(actor->meta.squad_index, actor_index);
	}
	else
	{
		ai_debug_select_actor(NONE, NONE);
	}
}

void ai_debug_select_this_actor(void)
{
	long actor_index = ai_debug_get_this_actor();

	ai_debug_select_and_describe_actor(actor_index);
	ai_debug.select_this_actor = false;
}

void ai_debug_select_actor_by_object(long object_index)
{
	long actor_index = NONE;
	object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);

	if (TEST_FLAG(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_datum *unit = (unit_datum *)object;

		actor_index = unit->unit.actor_index;
	}
	else if (object->object.object_identifier.get_type() == _object_type_creature)
	{
		creature_datum *creature = (creature_datum *)object;
		swarm_creature_state *creature_state = creature->creature.ai_state_type == _ai_creature_state_swarm ? (swarm_creature_state *)object_header_block_get(object_index, &creature->creature.ai_state_storage) : NULL;

		if (creature_state != NULL)
		{
			actor_index = creature_state->actor_index;
		}
	}

	if (actor_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);

		ai_debug_select_actor(actor->meta.squad_index, actor_index);
	}
}

void ai_debug_render_speech(void)
{
	c_object_iterator<unit_datum> iterator;
	iterator.begin(_object_mask_unit, 0);

	while (iterator.next())
	{
		long unit_index = iterator.get_index();
		unit_datum *unit = iterator.get_datum();
		s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);
		if (unit_speech->current.priority > 0 && !unit_speech->finished)
		{
			real_point3d head_position;
			unit_get_head_position(iterator.get_index(), &head_position);
			render_debug_string_at_point(
				&head_position,
				csnzprintf(temporary, sizeof(temporary), "%s", vocalization_get_line(unit_speech->current.vocalization_index)),
				global_real_argb_white);
		}
	}
}

bool ai_behavior_modification_allowed(void)
{
	bool allowed = !game_is_networked();

	return allowed;
}

void ai_debug_set_path(real_point3d const *start_point, real_point3d const *end_point)
{
	if (distance3d(start_point, &ai_debug.cached_world_start_point) > 0.1f || distance3d(end_point, &ai_debug.cached_world_end_point) > 0.1f)
	{
		ai_debug.path_start_sector_index = sector_index_from_point(global_pathfinding_data_get(), start_point, &ai_debug.path_start_point);
		ai_debug.path_destination.sector_index = sector_index_from_point(global_pathfinding_data_get(), end_point, &ai_debug.path_destination.point);
		ai_debug.path_destination.target_radius = 0.0f;

		if (ai_debug.path_start_sector_index != NONE && ai_debug.path_destination.sector_index != NONE)
		{
			ai_debug.path_enable = true;
			ai_debug.path_start_valid = true;
			ai_debug.path_end_freeze = true;
			ai_debug.path_start_freeze = true;
			ai_debug.path_start_unit_index = NONE;
			ai_debug.path_destination_valid = true;
		}
		else
		{
			ai_debug.path_enable = false;
		}

		ai_debug.cached_world_start_point = *start_point;
		ai_debug.cached_world_end_point = *end_point;
	}
}

void ai_debug_render_unit_speech(void)
{
	c_object_iterator<unit_datum> iterator;
	iterator.begin(_object_mask_unit, 0);

	while (iterator.next())
	{
		long unit_index = iterator.get_index();
		unit_datum *unit = iterator.get_datum();
		s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

		{
			real_point3d stack_base;
			real_point3d head_position;

			unit_get_head_position(iterator.get_index(), &head_position);
			point_from_line3d(&head_position, global_up3d, 0.1f, &stack_base);
			ai_debug_drawstack_setup(&stack_base);
		}

		if (ai_debug.render_speech && unit_speech->current.priority > 0)
		{
			char temp[128];
			vocalization_get_name(unit_speech->current.vocalization_index, temp, sizeof(temp));
			render_debug_string_at_point(
				ai_debug_drawstack(),
				csnzprintf(temporary, sizeof(temporary), "%s %s %s (%d %d)",
					dialogue_priority_get_name(unit_speech->current.priority),
					unit_speech->current.vocalization_index == NONE ? "NONE" : temp,
					unit_speech->current.sound_definition_index == NONE ? "NONE" : tag_name_strip_path(tag_get_name(unit_speech->current.sound_definition_index)),
					unit_speech->sound_timer,
					unit_speech->post_delay_timer),
				global_real_argb_white);
		}

		if (ai_debug.print_speech && !ai_debug.render_speech && unit_speech->current.priority > 0)
		{
			real_argb_color const *color;
			switch (unit_speech->current.priority)
			{
			case _dialogue_priority_involuntary:
			case _dialogue_priority_death:
				color = global_real_argb_red;
				break;
			case _dialogue_priority_scripted:
				color = global_real_argb_blue;
				break;
			default:
				color = global_real_argb_white;
				break;
			}

			char speechbuf[512];
			render_debug_string_at_point(
				ai_debug_drawstack(),
				unit_describe_speech(iterator.get_index(), false, sizeof(speechbuf), speechbuf),
				color);
		}
	}
}

void ai_debug_render_scenes(void)
{
	scenario *scenario = global_scenario_get();
	c_data_iterator<joint_command_script_datum> iterator;
	iterator.begin(joint_command_script_data);

	while (iterator.next())
	{
		joint_command_script_datum *joint_cs = iterator.get_datum();
		if (joint_cs->scene_index != NONE && joint_cs->scene_index >= 0 && joint_cs->scene_index < scenario->ai_mission_dialogue_scenes.count)
		{
			ai_scene *scene = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5748, scenario)->ai_mission_dialogue_scenes, joint_cs->scene_index, ai_scene);
			real_point3d average = *global_origin3d;
			real count = 0.0f;
			real_point3d stack_point;

			for (short member_index = 0; member_index < joint_cs->member_count; member_index++)
			{
				if (joint_cs->members[member_index].actor_index != NONE)
				{
					actor_datum *actor = actor_get(joint_cs->members[member_index].actor_index);
					point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &stack_point);
					ai_debug_drawstack_setup(&stack_point);

					match_assert(THIS_FILE, 5765, (joint_cs->members[member_index].role_index >= 0) && (joint_cs->members[member_index].role_index < scene->roles.count));
					ai_scene_role *role = TAG_BLOCK_GET_ELEMENT(&scene->roles, joint_cs->members[member_index].role_index, ai_scene_role);
					char role_string[128];
					string_id_get_string(role->name, role_string);
					render_debug_string_at_point(ai_debug_drawstack(), role_string, global_real_argb_green);

					add_vectors3d((real_vector3d *)&actor->input.position.body_position, (real_vector3d *)&average, (real_vector3d *)&average);
					count += 1.0f;
				}
			}

			if (count > 0.0f)
			{
				scale_vector3d((real_vector3d *)&average, 1.0f / count, (real_vector3d *)&average);
				char scene_name[128];
				string_id_get_string(scene->name, scene_name);
				render_debug_string_at_point(&average, scene_name, global_real_argb_green);
			}

			for (short member_index = 0; member_index < joint_cs->member_count; member_index++)
			{
				if (joint_cs->members[member_index].actor_index != NONE)
				{
					actor_datum *actor = actor_get(joint_cs->members[member_index].actor_index);
					render_debug_line(true, &average, &actor->input.position.head_position, global_real_argb_green);
				}
			}
		}
	}
}

void ai_debug_render_all_actors(bool render_inactive)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, !render_inactive);

	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		ai_debug_render_actor(iterator.index, iterator.index == ai_debug.selected_actor_index, NULL);
	}
}

void ai_debug_render(void)
{
	if (ai_globals->ai_initialized_for_map)
	{
		rectangle2d bounds;
		rasterizer_get_resolution(&bounds);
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
			if (ai_debug.render_all_firing_positions)
			{
				ai_debug_render_zone_firing_positions();
			}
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
			if (ai_debug.render_dialogue_triggers)
			{
				ai_dialogue_debug_triggers();
			}
			if (ai_debug.render_dialogue)
			{
				ai_debug_render_speech();
			}
			if (ai_debug.render_dialogue_queue)
			{
				ai_dialogue_render_queue();
			}
			if (ai_debug.render_dialogue_player_weights)
			{
				ai_dialogue_render_player_weights();
			}
			if (ai_debug.render_speech || ai_debug.print_speech)
			{
				ai_debug_render_unit_speech();
			}
			if (ai_debug.render_spatial_effects)
			{
				ai_debug_render_spatial_effects();
			}
			if (ai_debug.render_clumps || ai_debug.render_clump_props || ai_debug.render_clump_props_all)
			{
				ai_debug_render_clumps();
			}
			if (ai_debug.render_decisions)
			{
				ai_debug_render_decisions();
			}
			if (ai_debug.render_behavior_stack_all)
			{
				ai_debug_render_behavior_stacks();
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
			if (ai_debug.render_user_hints)
			{
				ai_render_user_hints();
			}
			if (ai_debug.render_hints)
			{
				ai_render_hints();
			}
			if (ai_debug.render_object_hints_all)
			{
				ai_render_object_hints(false);
			}
			else if (ai_debug.render_object_hints)
			{
				ai_render_object_hints(true);
			}
			if (ai_debug.render_object_properties)
			{
				ai_render_object_properties();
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
			if (ai_debug.render_threshold_links)
			{
				ai_debug_render_threshold_links();
			}
			if (ai_debug.render_orders)
			{
				ai_debug_render_orders();
			}
			if (ai_debug.render_suppress_combat)
			{
				ai_debug_render_suppress_combat();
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
			if (ai_debug.render_flocks)
			{
				debug_render_flocks();
			}
			if (ai_debug.render_command_scripts)
			{
				render_command_scripts();
			}
			if (ai_debug.render_scenes)
			{
				ai_debug_render_scenes();
			}
			if (ai_debug.render_dialogue_variants)
			{
				ai_debug_render_dialogue_variants();
			}
			if (!ai_debug.hide_actor_errors)
			{
				ai_debug_render_action_selection_failure();
			}
			if (ai_debug.render_vehicle_interest)
			{
				debug_render_vehicle_interest();
			}
		}
	}
}

void ai_debug_speech_update(void);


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
			long unit_index = player_get_unit_index_from_user_index(players_first_active_user());

			if (unit_index != NONE)
			{
				biped_datum *biped = (biped_datum *)object_try_and_get_and_verify_type(unit_index, _object_mask_biped);

				if (biped != NULL)
				{
					long start_surface_index;
					long pathfinding_object_index;
					real_point3d start_point;
					long start_sector_index;
					unsigned long bsp_reference;

					biped_find_pathfinding_location(unit_index, &start_surface_index, &start_sector_index, &start_point, &pathfinding_object_index, &bsp_reference);

					if (start_surface_index != NONE)
					{
						ai_point3d_new(&start_point, pathfinding_object_index, bsp_reference, &ai_debug.path_start_point);
						ai_debug.path_start_surface_index = start_surface_index;
						ai_debug.path_start_sector_index = start_sector_index;
						ai_debug.path_start_unit_index = unit_index;
						ai_debug.path_start_valid = true;
					}
				}
			}
			else
			{
				ai_debug.path_start_valid = false;
			}
		}

		if (!ai_debug.path_end_freeze)
		{
			s_observer_result const *camera = observer_get_camera(0);

			if (camera != NULL)
			{
				collision_result collision;
				real_vector3d collision_vector;

				ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
				collision_log_begin_user(THIS_FILE, 520, _collision_user_debugging);

				scale_vector3d(global_down3d, 1000.0f, &collision_vector);
				collision.object_index = NONE;

				if (collision_test_vector(
						FLAG(_collision_test_front_facing_surfaces_bit) |
							FLAG(_collision_test_structure_bit) |
							FLAG(_collision_test_instanced_geometry_bit) |
							FLAG(_collision_test_objects_bit) |
							FLAG(_collision_test_ignore_nonpathfindable_objects_bit),
						&camera->position, &collision_vector, NONE, NONE, &collision))
				{
					ai_debug.path_destination_valid = true;
					ai_point3d_new(&collision.point, collision.object_index, collision.bsp_reference, &ai_debug.path_destination.point);
					match_assert(THIS_FILE, 541, (collision.type != _collision_result_structure) || (collision.object_index==NONE));
					ai_debug.path_destination.sector_index = collision_surface_get_sector(collision.surface_index, collision.instanced_geometry_instance_index, collision.object_index, collision.bsp_reference, &collision.point);
					ai_debug.path_destination.target_radius = 0.0f;
				}

				collision_log_end_user(THIS_FILE, 552);
			}
		}

		if (ai_debug.path_start_valid)
		{
			path_input input;
			path_input_new(&input, 0.2f, false, ai_debug.path_start_unit_index, 0.0f);
			path_input_set_start(&input, &ai_debug.path_start_point, ai_debug.path_start_sector_index);

			if (ai_debug.path_maximum_radius > 0.0f)
			{
				path_input_set_search_bounds(&input, ai_debug.path_maximum_radius);
			}

			if (ai_debug.path_attractor)
			{
				long unit_index = player_get_unit_index_from_user_index(players_first_active_user());

				if (unit_index != NONE)
				{
					real_point3d origin;

					object_get_origin(unit_index, &origin);
					path_input_set_attractor(&input, &origin,
						ai_debug.path_attractor_radius == 0.0f ? 8.0f : ai_debug.path_attractor_radius, NONE,
						ai_debug.path_attractor_weight == 0.0f ? 20.0f : ai_debug.path_attractor_weight, true);
				}
			}

			match_assert(THIS_FILE, 594, k_hint_type_count < 32);
			struct special_movement special_movement;

			special_movement.flags = 0xff;
			special_movement.jump_height_flags = 0x3f;
			special_movement.jump_infinite = true;
			special_movement.hint_type_flags = 0xffff;
			special_movement.ignore_size = 1;
			special_movement.swipable_size = 0;
			special_movement.leapable_size_min = 0;
			special_movement.leapable_size_max = 0;
			special_movement.ignored_obstacle_object_index = NONE;

			ai_debug.path.error_info.error_stage = 0;
			ai_debug.path.error_info.num_thresholds = 0;
			path_state_new(&input, &ai_debug.path_state, &ai_debug.path.error_info, &ai_debug.path_debug, &special_movement);

			if (ai_debug.path_destination_valid && !ai_debug.path_flood)
			{
				path_state_destination(&ai_debug.path_state, &ai_debug.path_destination.point, ai_debug.path_destination.sector_index, ai_debug.path_accept_radius);
			}

			path_state_find(&ai_debug.path_state);

			if (ai_debug.path_destination_valid && ai_debug.path_flood)
			{
				path_state_destination(&ai_debug.path_state, &ai_debug.path_destination.point, ai_debug.path_destination.sector_index, ai_debug.path_accept_radius);
			}

			ai_debug.path_state.force_destructible = ai_debug.path_destructible;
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
		s_observer_result const *camera = observer_get_camera(user_index);
		match_assert(THIS_FILE, 4452, camera != NULL);

		if (director_get_perspective(user_index) == _director_perspective_first_person)
		{
			ignore_object_index = player_get_unit_index_from_user_index(user_index);
		}

		scale_vector3d(&camera->forward, 50.0f, &v);
		collision_log_begin_user(THIS_FILE, 4460, _collision_user_debugging);
		if (collision_test_vector(FLAG(_collision_test_objects_bit) | FLAG(_collision_test_front_facing_surfaces_bit), &camera->position, &v, ignore_object_index, NONE, &collision)
			&& collision.type == _collision_result_object)
		{
			object_index = collision.object_index;
		}

		collision_log_end_user(THIS_FILE, 4468);

		if (object_index != NONE)
		{
			actor_index = ai_debug_object_get_actor(object_index);
		}
	}

	return actor_index;
}

#undef memcpy
#undef memset

void ai_debug_clear_storage(void)
{
	match_assert(THIS_FILE, 293, actor_debug_array);
	memset(actor_debug_array, 0, sizeof(actor_debug_info) * MAXIMUM_ACTORS_PER_MAP);
	match_assert(THIS_FILE, 296, actor_path_debug_array);
	memset(actor_path_debug_array, 0, sizeof(path_debug_storage) * MAXIMUM_PATH_DEBUG_STORAGE);
}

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
		else if (found_path_index == NONE && !path->valid)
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
			match_assert(THIS_FILE, 384, path->valid);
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
		memset(found_path, 0, sizeof(path_debug_storage));
		found_path->valid = true;
		found_path->actor_index = actor_index;
		found_path->path_time = game_time_get();
	}

	return found_path;
}

void ai_debug_render_actor(long actor_index, bool render_exclusive, long *pursuit_history_start_time)
{
	actor_datum *actor = actor_get(actor_index);
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

	real_point3d temp_point, temp_point2;

	if (actor->meta.clump_index != NONE)
	{
		ai_debug.selected_clump_index = actor->meta.clump_index;
	}

	if (actor_debug->last_render_id != ai_debug.current_render_id)
	{
		ai_debug_render_firing_positions(actor_index);
		path_debug_storage *path = ai_debug_get_last_path(actor_index);

		unit_datum *unit = NULL;
		struct unit_definition *unit_definition = NULL;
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
				match_assert(THIS_FILE, 1842, view);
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
			if (actor->meta.swarm_index != NONE)
			{
				swarm_creature_iterator iterator;
				swarm_creature_iterator_new(actor->meta.swarm_index, &iterator);
				creature_datum *creature;
				while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
				{
					ai_debug_highlight_unit(iterator.creature_index, render_exclusive, actor_action_debug_color(actor_index));
				}
			}
		}
		else
		{
			ai_debug_highlight_unit(actor->meta.unit_index, render_exclusive, actor_action_debug_color(actor_index));
		}

		if (ai_debug.render_lineoffire_crouching)
		{
			if (actor->emotions.crouch_blocking_line_of_fire || actor->emotions.crouch_friends_in_line_of_fire || actor->emotions.crouch_blocking_player_line_of_fire)
			{
				render_debug_string_at_point(
					ai_debug_drawstack(),
					csnzprintf(temporary, sizeof(temporary), "%s%s",
						actor->emotions.crouch_blocking_player_line_of_fire ? "blocking-player " : (actor->emotions.crouch_blocking_line_of_fire ? "blocking " : ""),
						actor->emotions.crouch_friends_in_line_of_fire ? "friends-blocking" : ""),
					global_real_argb_orange);
			}
			if (actor->emotions.moving_into_player_line_of_fire)
			{
				render_debug_string_at_point(
					ai_debug_drawstack(),
					csnzprintf(temporary, sizeof(temporary), "%sforce-stop %d",
						actor->emotions.moving_into_player_line_of_fire ? "moving-into-fire" : "",
						actor->emotions.crouch_timer),
					global_real_argb_pink);
			}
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
				prop_datum *cprop = PROP_GET(pref->prop_index);
				if (prop_acknowledged(pref) && !cprop->enemy && cprop->player)
				{
					found_player = true;
					real_vector3d aiming_vector;
					unit_get_aiming_vector(pref->object_index, &aiming_vector);
					short obstruction = actor_perception_aiming_vector_test_blockage(&state->body_position, &aiming_vector, &actor->input.position.body_position, NULL, NULL);
					player_obstruction = player_obstruction > obstruction ? player_obstruction : obstruction;
				}
			}

			if (found_player)
			{
				switch (player_obstruction)
				{
				case _actor_aiming_clear:
					render_debug_string_at_point(ai_debug_drawstack(), "not-occluding-player", global_real_argb_green);
					break;
				case _actor_aiming_occluded:
					render_debug_string_at_point(ai_debug_drawstack(), "occluding-player", global_real_argb_blue);
					break;
				case _actor_aiming_blocked:
					render_debug_string_at_point(ai_debug_drawstack(), "blocking-player", global_real_argb_red);
					break;
				default:
					render_debug_string_at_point(ai_debug_drawstack(), "aiming occlusion error", global_real_argb_pink);
					break;
				}
			}
		}

		if (ai_debug.render_vector_avoidance
			&& ai_debug.vector_avoidance.actor_index == actor_index
			&& ai_debug.vector_avoidance.time != NONE
			&& ai_debug.vector_avoidance.time + game_seconds_integer_to_ticks(1) > game_time_get())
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
						render_debug_line(true, &ai_debug.vector_avoidance.sense_ray_origin[ray_index], &hit_point, global_real_argb_white);
						render_debug_point(true, &hit_point, 0.2f, color);
						render_debug_line(true, &hit_point, &end_point, color);

						if (ai_debug.render_vector_avoidance_sense_t)
						{
							point_from_line3d(&hit_point, global_up3d, 0.25f, &hit_point);
							render_debug_string_at_point(&hit_point, csnzprintf(temporary, sizeof(temporary), "%.3f", ai_debug.vector_avoidance.sense_ray_t[ray_index]), color);
						}
					}
					else
					{
						render_debug_vector(true, &ai_debug.vector_avoidance.sense_ray_origin[ray_index], &ai_debug.vector_avoidance.sense_ray_direction[ray_index], 1.0f, global_real_argb_white);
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
							render_debug_line(true, &ai_debug.vector_avoidance.avoid_ray_origin[direction_index][ray_index], &hit_point, global_real_argb_blue);
							render_debug_point(true, &hit_point, 0.2f, color);
							render_debug_line(true, &hit_point, &end_point, color);

							if (ai_debug.render_vector_avoidance_avoid_t)
							{
								point_from_line3d(&hit_point, global_up3d, 0.25f, &hit_point);
								render_debug_string_at_point(&hit_point, csnzprintf(temporary, sizeof(temporary), "%.3f", ai_debug.vector_avoidance.avoid_ray_t[direction_index][ray_index]), color);
							}
						}
						else
						{
							render_debug_vector(true, &ai_debug.vector_avoidance.avoid_ray_origin[direction_index][ray_index], &ai_debug.vector_avoidance.avoid_ray_direction[direction_index][ray_index], 1.0f, global_real_argb_blue);
						}
					}

					if (ai_debug.render_vector_avoidance_weights && ray_index == 1)
					{
						real_point3d string_point;
						point_from_line3d(&ai_debug.vector_avoidance.avoid_ray_origin[direction_index][ray_index], &ai_debug.vector_avoidance.avoid_ray_direction[direction_index][ray_index], 0.25f, &string_point);
						point_from_line3d(&string_point, global_up3d, 0.15f, &string_point);
						render_debug_string_at_point(&string_point, csnzprintf(temporary, sizeof(temporary), "%d: w%.2f", direction_index, ai_debug.vector_avoidance.avoidance_weights[direction_index]), global_real_argb_green);
					}
				}
			}

			if (ai_debug.render_vector_avoidance_intermediate)
			{
				real_argb_color const *best_color = ai_debug.vector_avoidance.sharp_turn ? global_real_argb_magenta : global_real_argb_cyan;
				render_debug_vector(true, &ai_debug.vector_avoidance.avoidance_data.origin, &ai_debug.vector_avoidance.forward, 5.0f, global_real_argb_yellow);
				render_debug_vector(true, &ai_debug.vector_avoidance.avoidance_data.origin, &ai_debug.vector_avoidance.movement_direction, 1.0f, global_real_argb_purple);

				real_vector3d avoidance_direction;
				actor_move_get_avoidance_direction(&ai_debug.vector_avoidance.avoidance_data, (real)ai_debug.vector_avoidance.best_avoidance_direction, &avoidance_direction);
				render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "best %.2f at %d", ai_debug.vector_avoidance.best_avoidance_weight, ai_debug.vector_avoidance.best_avoidance_direction), best_color);
				render_debug_vector(true, &ai_debug.vector_avoidance.avoidance_data.origin, &avoidance_direction, 2.0f, best_color);

				actor_move_get_avoidance_direction(&ai_debug.vector_avoidance.avoidance_data, ai_debug.vector_avoidance.movement_direction_approximation, &avoidance_direction);
				render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "curr ~%.2f at %.2f", ai_debug.vector_avoidance.movement_avoidance_weight_approximation, ai_debug.vector_avoidance.movement_direction_approximation), global_real_argb_green);
				render_debug_vector(true, &ai_debug.vector_avoidance.avoidance_data.origin, &avoidance_direction, 2.0f, global_real_argb_green);

				render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "danger %.2f turncos %.2f", ai_debug.vector_avoidance.avoidance_weight_difference, ai_debug.vector_avoidance.forward_projection), global_real_argb_yellow);

				if (ai_debug.vector_avoidance.turn_valid)
				{
					actor_move_transform_avoidance_vector(&ai_debug.vector_avoidance.avoidance_data, &ai_debug.vector_avoidance.turn_direction, &avoidance_direction);
					render_debug_vector(true, &ai_debug.vector_avoidance.avoidance_data.origin, &avoidance_direction, 2.0f, global_real_argb_darkgreen);
					render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "turn angvel %.2f danger %.2f bonus %.2f", ai_debug.vector_avoidance.turn_speed, ai_debug.vector_avoidance.turn_avoidance_weight_approximation, ai_debug.vector_avoidance.turn_weight), global_real_argb_darkgreen);
				}
			}

			if (ai_debug.render_vector_avoidance_objects)
			{
				for (short avoidance_object_index = 0; avoidance_object_index < ai_debug.vector_avoidance.avoidance_data.avoidance_object_count; avoidance_object_index++)
				{
					vehicle_avoidance_cylinder *avoidance_object = &ai_debug.vector_avoidance.avoidance_data.avoidance_objects[avoidance_object_index];
					real_vector3d height;
					set_real_vector3d(&height, 0.0f, 0.0f, avoidance_object->height);
					render_debug_pill(true, &avoidance_object->base, &height, avoidance_object->width, global_real_argb_aqua);
				}
			}

			{
				bool show_emergency = false;
				switch (ai_debug.vector_avoidance.decision)
				{
				case _vector_avoidance_decision_clear:
					csnzprintf(temporary, sizeof(temporary), "clear");
					break;
				case _vector_avoidance_decision_sensed:
					csnzprintf(temporary, sizeof(temporary), "sensed at %f, turn %f", ai_debug.vector_avoidance.maximum_obstruction, ai_debug.vector_avoidance.turn_rotation_angle);
					show_emergency = true;
					break;
				case _vector_avoidance_decision_sign_no_danger:
					csnzprintf(temporary, sizeof(temporary), "sign no-danger %f < %f", ai_debug.vector_avoidance.avoidance_weight_difference, 1.2999999523162842);
					break;
				case _vector_avoidance_decision_sign_too_far:
					csnzprintf(temporary, sizeof(temporary), "sign too-far cosangle %f < %f", ai_debug.vector_avoidance.direction_cosangle, 0.5);
					break;
				case _vector_avoidance_decision_sign_rotated:
					csnzprintf(temporary, sizeof(temporary), "sign rotated %f", ai_debug.vector_avoidance.rotation_angle);
					show_emergency = true;
					break;
				case _vector_avoidance_decision_sharp_new_turn:
					csnzprintf(temporary, sizeof(temporary), "sharp new-turn");
					show_emergency = true;
					break;
				case _vector_avoidance_decision_sharp_change_direction:
					csnzprintf(temporary, sizeof(temporary), "sharp change-dir");
					show_emergency = true;
					break;
				case _vector_avoidance_decision_sharp_continue:
					csnzprintf(temporary, sizeof(temporary), "sharp continue");
					show_emergency = true;
					break;
				default:
					csnzprintf(temporary, sizeof(temporary), "<error>");
					break;
				}
				render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_orange);

				if (show_emergency)
				{
					render_debug_vector(true, &ai_debug.vector_avoidance.avoidance_data.origin, &ai_debug.vector_avoidance.avoidance_rotation, 4.0f, global_real_argb_pink);
					render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "move emergency %.2f", ai_debug.vector_avoidance.emergency_amount), global_real_argb_pink);
				}
			}
		}

		if (ai_debug.render_activation)
		{
			{
				char squadbuf[256];
				real_argb_color const *squad_color;
				if (actor->meta.squad_index != NONE)
				{
					squad_definition const *squad_definition = (::squad_definition const *)tag_block_get_element_with_size(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), sizeof(::squad_definition));
					squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_datum);
					bool outside_bsp = false;

					if (squad_get_runtime_structure_bsp_reference_index(actor->meta.squad_index) == NONE)
					{
						squad_color = global_real_argb_green;
						csnzprintf(squadbuf, sizeof(squadbuf), "%s (no-bsp)", squad_definition->name);
					}
					else
					{
						outside_bsp = squad_get_runtime_structure_bsp_reference_index(actor->meta.squad_index) != global_structure_bsp_index;
						csnzprintf(squadbuf, sizeof(squadbuf), "%s (bsp %d)", squad_definition->name, squad_get_runtime_structure_bsp_reference_index(actor->meta.squad_index));
					}

					squad_color = TEST_FLAG(squad->flags, _squad_runtime_active_bit)
						? global_real_argb_green
						: (outside_bsp ? global_real_argb_red : global_real_argb_purple);
				}
				else
				{
					squad_color = global_real_argb_blue;
					csstrnzcpy(squadbuf, "squadless", sizeof(squadbuf));
				}

				render_debug_string_at_point(ai_debug_drawstack(), squadbuf, squad_color);
			}

			{
				real_argb_color const *actor_color = actor_activation_debug_color(actor_index);
				actor_color = actor_color;
				long unit_index = actor->meta.unit_index;
				s_observer_result const *camera = observer_get_camera(players_first_active_user());
				unsigned long const *active_area = game_get_cluster_activation();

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
						render_debug_line(true, &p0, &p1, actor_color);
						render_debug_line(true, &p1, &p2, actor_color);
						render_debug_line(true, &p2, &p3, actor_color);
						render_debug_line(true, &p3, &p0, actor_color);
					}
					else if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2237, active_area), cluster_index))
					{
						real_point3d mid_point;
						real_point3d p1, p2, p3;
						real_point3d p0 = base_point;
						point_from_line3d(&base_point, global_up3d, 0.2f, &p2);
						point_from_line3d(&base_point, global_up3d, 0.1f, &mid_point);
						point_from_line3d(&mid_point, &offset_vector, 0.1f, &p1);
						point_from_line3d(&mid_point, &offset_vector, -0.1f, &p3);
						render_debug_line(true, &p0, &p1, actor_color);
						render_debug_line(true, &p1, &p2, actor_color);
						render_debug_line(true, &p2, &p3, actor_color);
						render_debug_line(true, &p3, &p0, actor_color);
					}
					else
					{
						real_point3d p0, p1, p2, p3;
						point_from_line3d(&base_point, &offset_vector, 0.1f, &p0);
						point_from_line3d(&base_point, &offset_vector, -0.1f, &p3);
						point_from_line3d(&p0, global_up3d, 0.2f, &p1);
						point_from_line3d(&p3, global_up3d, 0.2f, &p2);
						render_debug_line(true, &p0, &p2, actor_color);
						render_debug_line(true, &p1, &p3, actor_color);
					}
				}
			}
		}

		if (ai_debug.render_vitality)
		{
			if (actor->input.body_vitality > 0.0f)
			{
				render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "body %3.2f", actor->input.body_vitality), global_real_argb_red);
			}
			if (actor->input.shield_vitality > 0.0f)
			{
				render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "shld %3.2f", actor->input.shield_vitality), global_real_argb_blue);
			}
		}

		if (ai_debug.render_recent_damage)
		{
			if (actor->input.recent_body_damage > 0.0f)
			{
				render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "b/dmg %3.2f", actor->input.recent_body_damage), global_real_argb_yellow);
			}
			if (actor->input.recent_shield_damage > 0.0f)
			{
				render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "s/dmg %3.2f", actor->input.recent_shield_damage), global_real_argb_green);
			}
		}

		if (ai_debug.render_current_damage)
		{
			unit_datum *unit_data = unit_get(actor->meta.unit_index);
			if (unit_data->object.current_body_damage > 0.0f)
			{
				render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "b/dmg %3.2f", unit_data->object.current_body_damage), global_real_argb_red);
			}
			if (unit_data->object.current_shield_damage > 0.0f)
			{
				render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "s/dmg %3.2f", unit_data->object.current_shield_damage), global_real_argb_yellow);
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
			render_debug_string_at_point(
				ai_debug_drawstack(),
				csnzprintf(temporary, sizeof(temporary), "%s %d %.2f", decision_names[actor_debug->active_cover_decision], actor_debug->active_cover_target_visible_ticks, actor_debug->active_cover_shield_vitality),
				global_real_argb_yellow);
		}

		if (ai_debug.render_threats && actor->situation.known_enemies != 0)
		{
			render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "enemy %d", actor->situation.known_enemies), global_real_argb_red);
		}

		if (ai_debug.render_emotions)
		{
			render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "dngr %3.2f/%3.2f", actor->emotions.instantaneous_danger, actor->emotions.perceived_danger), global_real_argb_yellow);
		}

		if (ai_debug.render_teams)
		{
			render_debug_string_at_point(
				ai_debug_drawstack(),
				(actor->meta.team_index >= 0 && actor->meta.team_index < k_campaign_team_count)
					? global_campaign_team_names[actor->meta.team_index]
					: "none",
				global_real_argb_green);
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
			csnzprintf(textstring, sizeof(textstring), "aud/%s %.1fp/%.1fd", aud_type, actor_debug->audibility_perception_distance, actor_debug->audibility_straight_distance);
			if (actor_debug->audibility_propagation_distance != -1.0f)
			{
				csnzappendf(textstring, sizeof(textstring), "/%.1fs/%.1ff", actor_debug->audibility_propagation_distance, actor_debug->audibility_final_distance);
			}
			render_debug_string_at_point(ai_debug_drawstack(), textstring, color);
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
				prop_datum *cprop = PROP_GET(pref->prop_index);

				total_count++;
				if (state->dead)
				{
					dead_count++;
				}
				else if (pref->status >= _prop_status_orphan)
				{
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
						render_debug_line(true, &prop_start_point, &state->head_position, global_real_argb_yellow);
						break;
					case _prop_status_unacknowledged:
					case _prop_status_becoming_acknowledged:
						{
							real_point3d obj_origin;
							object_get_origin(pref->object_index, &obj_origin);
							real_point3d origin;
							set_real_point3d(
								&origin,
								(1.0f - pref->awareness) * prop_start_point.x + pref->awareness * obj_origin.x,
								(1.0f - pref->awareness) * prop_start_point.y + pref->awareness * obj_origin.y,
								(1.0f - pref->awareness) * prop_start_point.z + pref->awareness * obj_origin.z);
							render_debug_line(true, &prop_start_point, &origin, global_real_argb_yellow);
							render_debug_line(true, &origin, &obj_origin, global_real_argb_black);
						}
						break;
					case _prop_status_orphan:
						{
							real_argb_color const *color = global_real_argb_blue;
							real_argb_color const *alt_color = global_real_argb_yellow;
							if (view != NULL && view->orphan_inspected)
							{
								color = global_real_argb_purple;
								alt_color = global_real_argb_blue;
							}
							render_debug_line(true, &prop_start_point, &state->head_position, color);
							render_debug_sphere(true, &state->head_position, 0.2f, alt_color);
							if (view != NULL)
							{
								real_vector3d hint_vector;
								set_real_vector3d(&hint_vector, view->orphan_hint_vector.i, view->orphan_hint_vector.j, 0.0f);
								render_debug_vector(true, &state->head_position, &hint_vector, 1.0f, alt_color);
							}
						}
						break;
					}

					point_from_line3d(&prop_start_point, global_up3d, 0.03f, &prop_start_point);

					if (pref->status >= _prop_status_orphan && view != NULL)
					{
						csstrnzcpy(temporary, "", sizeof(temporary));
						if (pref->status >= _prop_status_orphan)
						{
							csnzappendf(temporary, sizeof(temporary), "o%d ", view->orphan_lifespan_ticks);
						}
						if (uninspected_orphan(pref))
						{
							csnzappendf(temporary, sizeof(temporary), "i%d ", view->orphan_inspection_ticks);
						}
						render_debug_string_at_point(&string_point, temporary, global_real_argb_pink);
						point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
					}

					if (ai_debug.render_props_target_weight)
					{
						real w = 0.0f;
						if (view != NULL)
						{
							w = view->target_weight;
						}
						render_debug_string_at_point(
							&string_point,
							csnzprintf(temporary, sizeof(temporary), "%.2f", w),
							cprop->ignore ? global_real_argb_blue : (state->preferred_target ? global_real_argb_pink : global_real_argb_red));
						point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);

						if (iterator.index == actor->target.target_prop_index)
						{
							render_debug_string_at_point(&string_point, "target", global_real_argb_white);
							point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
						}
					}

					if (ai_debug.render_props_unreachable && view != NULL && view->last_unreachable_time != NONE)
					{
						render_debug_string_at_point(
							&string_point,
							csnzprintf(temporary, sizeof(temporary), "unr %d", view->last_unreachable_time == NONE ? NONE : game_time_get() - view->last_unreachable_time),
							global_real_argb_darkgreen);
						point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
					}
				}
			}

			if (render_exclusive || ai_debug.render_props_web)
			{
				csnzprintf(temporary, sizeof(temporary), "d%d o%d e%d f%d", dead_count, orphan_count, enemy_count, friend_count);
			}
			else
			{
				csnzprintf(temporary, sizeof(temporary), "%d", total_count);
			}
			render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_green);
		}

		if (ai_debug.render_pursuit)
		{
			struct pursuit_location *pursuit_location = actor_get_pursuit_location(actor_index);
			if (pursuit_location != NULL)
			{
				real_vector3d *hint_vector = NULL;
				if (actor->target.target_prop_index != NONE)
				{
					prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
					prop_view *view = prop_view_get(pref);
					if (view != NULL)
					{
						hint_vector = &view->orphan_hint_vector;
					}
				}

				if (pursuit_location->type == _pursuit_location_target && actor->target.target_prop_index != NONE)
				{
					prop_state *state = prop_state_get(actor->target.target_prop_index);
					render_debug_line(true, &actor->input.position.head_position, &state->body_position, global_real_argb_red);
					render_debug_string_at_point(&state->body_position, "target", global_real_argb_red);
					render_debug_sphere(true, &state->body_position, 0.4f, global_real_argb_red);
					if (hint_vector != NULL)
					{
						render_debug_vector(true, &state->body_position, hint_vector, 0.5f, global_real_argb_red);
					}
				}
				else if (pursuit_location->type == _pursuit_location_position)
				{
					render_debug_line(true, &actor->input.position.head_position, ai_point_get_position(&pursuit_location->position, &temp_point), global_real_argb_red);
					render_debug_string_at_point(ai_point_get_position(&pursuit_location->position, &temp_point), "firing position", global_real_argb_red);
					render_debug_sphere(true, ai_point_get_position(&pursuit_location->position, &temp_point), 0.4f, global_real_argb_red);
					if (hint_vector != NULL)
					{
						render_debug_vector(true, ai_point_get_position(&pursuit_location->position, &temp_point), hint_vector, 0.5f, global_real_argb_red);
					}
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

			if (actor->input.root_vehicle_index == NONE)
			{
				p0 = actor->input.position.head_position;
			}
			else
			{
				object_get_origin(actor->input.root_vehicle_index, &p0);
			}

			point_from_line3d(&p0, &actor->control.desired_facing_vector, 1.5f * unit->object.bounding_sphere_radius, &p1);
			render_debug_line(true, &p0, &p1, global_real_argb_orange);
			render_debug_string_at_point(&p1, "facing", global_real_argb_orange);

			point_from_line3d(&p0, &actor->control.desired_aiming_vector, 1.4f * unit->object.bounding_sphere_radius, &p1);
			render_debug_line(true, &p0, &p1, global_real_argb_green);
			render_debug_string_at_point(&p1, "aiming", global_real_argb_green);

			point_from_line3d(&p0, &actor->control.desired_looking_vector, 1.3f * unit->object.bounding_sphere_radius, &p1);
			render_debug_line(true, &p0, &p1, global_real_argb_cyan);
			render_debug_string_at_point(&p1, "looking", global_real_argb_cyan);

			point_from_line3d(&p0, &actor->control.moving_towards_vector, 1.0f, &p1);
			render_debug_line(true, &p0, &p1, global_real_argb_blue);
			render_debug_string_at_point(&p1, "destination", global_real_argb_blue);

			point_from_line3d(&p0, global_up3d, -0.04f, &p0);
			unit_get_facing_vector(actor->meta.unit_index, &facing_vector);
			render_debug_vector(true, &p0, &facing_vector, 1.0f * unit->object.bounding_sphere_radius, global_real_argb_red);
			render_debug_vector(true, &p0, &unit->unit.aiming_vector, 1.0f * unit->object.bounding_sphere_radius, global_real_argb_darkgreen);
			render_debug_vector(true, &p0, &unit->unit.looking_vector, 1.0f * unit->object.bounding_sphere_radius, global_real_argb_blue);

			if (actor->control.moving_facing_direction == _actor_facing_forward)
			{
				render_debug_string_at_point(ai_debug_drawstack(), "facing forward", global_real_argb_blue);
			}
			else if (actor->control.moving_facing_direction == _actor_facing_backward)
			{
				render_debug_string_at_point(ai_debug_drawstack(), "facing backward", global_real_argb_blue);
			}
			else if (actor->control.moving_facing_direction == _actor_facing_left)
			{
				render_debug_string_at_point(ai_debug_drawstack(), "facing left", global_real_argb_blue);
			}
			else if (actor->control.moving_facing_direction == _actor_facing_right)
			{
				render_debug_string_at_point(ai_debug_drawstack(), "facing right", global_real_argb_blue);
			}
			else if (actor->control.moving_facing_direction == NUMBER_OF_ACTOR_FACINGS)
			{
				render_debug_string_at_point(ai_debug_drawstack(), "facing free", global_real_argb_blue);
			}

			if (unit->object.object_identifier.get_type() == _object_type_biped && unit->object.parent_object_index == NONE)
			{
				biped_datum *biped = biped_get(actor->meta.unit_index);
				unit_get_facing_vector(actor->meta.unit_index, &facing_vector);
				real_vector3d throttle_vector;

				if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_flying)
				{
					real_vector3d left_vector, up_vector;
					real_vector3d_build_axes_from_forward(&facing_vector, &left_vector, &up_vector);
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
				point_from_line3d(&p0, &throttle_vector, 1.6f, &p1);
				render_debug_vector(true, &p0, &throttle_vector, 1.6f, global_real_argb_pink);
				render_debug_string_at_point(&p1, "throttle", global_real_argb_pink);
			}
		}

		if (ai_debug.render_gun_positions && actor->meta.unit_index != NONE)
		{
			real_vector3d *gun_offset = NULL;
			real_argb_color const *color = global_real_argb_red;
			character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
			real_vector3d aiming_facing = actor->input.aiming_vector;

			if (normalize2d((real_vector2d *)&aiming_facing) > 0.0f)
			{
				aiming_facing.k = 0.0f;
			}
			else
			{
				aiming_facing = actor->input.facing_vector;
			}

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
				actor_estimate_position(actor->meta.unit_index, 3, &actor->input.position.body_position, &aiming_facing, gun_offset, &gun_point);
			}
			render_debug_vector(true, &gun_point, &actor->input.aiming_vector, 1.0f, color);
		}

		if ((ai_debug.render_targets || ai_debug.render_targets_last_visible) && actor->target.target_prop_index != NONE)
		{
			real_point3d p0;
			real_point3d p1;
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			real_argb_color const *target_color = global_real_argb_white;

			switch (target_get_prop_class(actor))
			{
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
			render_debug_line(true, &p0, &p1, target_color);

			if (ai_debug.render_targets_last_visible && view != NULL && view->last_visible_time != NONE)
			{
				render_debug_sphere(true, &state->head_position, 0.2f, target_color);
			}

			if (view != NULL && view->last_unreachable_time != NONE && (!ai_debug.render_props || !ai_debug.render_props_unreachable))
			{
				render_debug_string_at_point(
					ai_debug_drawstack(),
					csnzprintf(temporary, sizeof(temporary), "unr %d", view->last_unreachable_time == NONE ? NONE : game_time_get() - view->last_unreachable_time),
					global_real_argb_darkgreen);
			}
		}

		if (ai_debug.render_states)
		{
			s_observer_result const *camera = observer_get_camera(0);
			if (camera != NULL)
			{
				real_point3d from_point;
				point_from_line3d(&camera->position, &camera->forward, 0.05f, &from_point);
				render_debug_line(true, &from_point, &actor->input.position.head_position, actor_action_debug_color(actor_index));
			}
		}

		if (ai_debug.render_shooting)
		{
			if (actor_debug->firing_decision != _firing_decision_no_target)
			{
				render_debug_string_at_point(
					ai_debug_drawstack(),
					csnzprintf(temporary, sizeof(temporary), "blocked projectiles count: %i", actor->control.blocked_projectiles_count),
					global_real_argb_white);
				render_debug_string_at_point(
					ai_debug_drawstack(),
					csnzprintf(temporary, sizeof(temporary), "%srof %.1f err %.1f dmg %.1f blk %d",
						actor_move_animation_busy(actor_index) ? "busy " : "",
						actor_debug->shooting_rof,
						actor->control.burst_error,
						actor->control.burst_damage_modifier,
						actor->control.blocked_timer),
					global_real_argb_white);

				if (actor->state.berserk)
				{
					render_debug_string_at_point(ai_debug_drawstack(), "berserk", global_real_argb_yellow);
				}

				switch (actor->control.fire_state)
				{
				case _actor_fire_state_none:
					render_debug_string_at_point(ai_debug_drawstack(), "none", global_real_argb_red);
					break;
				case _actor_fire_state_holding:
					render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "delay %d", actor->control.fire_state_timer), global_real_argb_red);
					break;
				case _actor_fire_state_bursting:
					render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "burst %d", actor->control.fire_state_timer), global_real_argb_red);
					break;
				case _actor_fire_state_pausing:
					render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "pause %d", actor->control.fire_state_timer), global_real_argb_red);
					break;
				case _actor_fire_state_wild:
					render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "wildfire %d", actor->control.fire_state_timer), global_real_argb_red);
					break;
				default:
					match_halt(THIS_FILE, 2939);
					break;
				}

				render_debug_string_at_point(
					ai_debug_drawstack(),
					csnzprintf(temporary, sizeof(temporary), "accuracy: %f", actor->control.accuracy),
					global_real_argb_red);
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
				render_debug_string_at_point(ai_debug_drawstack(), firing_decision_names[actor_debug->firing_decision], global_real_argb_blue);
			}
		}

		if (ai_debug.render_grenades)
		{
			if (actor_debug->grenade_eval_time != NONE && actor_debug->grenade_eval_time + game_seconds_to_ticks_round(0.25f) >= game_time_get())
			{
				switch (actor_debug->grenade_decision)
				{
				case _grenade_vehicle: csstrnzcpy(temporary, "in vehicle", sizeof(temporary)); break;
				case _grenade_unit_busy: csstrnzcpy(temporary, "unit busy", sizeof(temporary)); break;
				case _grenade_being_hurt: csnzprintf(temporary, sizeof(temporary), "dmg %.2f", actor_debug->grenade_current_damage); break;
				case _grenade_no_grenades: csstrnzcpy(temporary, "no grenades", sizeof(temporary)); break;
				case _grenade_random_failed: csnzprintf(temporary, sizeof(temporary), "random %.2f > %.2f", actor_debug->grenade_random_value, actor_debug->grenade_random_chance); break;
				case _grenade_encounter_timeout: csnzprintf(temporary, sizeof(temporary), "encounter time %d", actor_debug->grenade_encounter_timeout_ticks); break;
				case _grenade_target_failed: csstrnzcpy(temporary, "no target", sizeof(temporary)); break;
				case _grenade_not_enough_enemies: csnzprintf(temporary, sizeof(temporary), "not enough enemy %d < %d", actor_debug->grenade_enemy_count, actor_debug->grenade_required_enemy_count); break;
				case _grenade_collateral_damage: csstrnzcpy(temporary, "collateral dmg", sizeof(temporary)); break;
				case _grenade_trajectory_failed: csstrnzcpy(temporary, "no trajectory", sizeof(temporary)); break;
				case _grenade_success: csstrnzcpy(temporary, "success", sizeof(temporary)); break;
				default: csstrnzcpy(temporary, "<unknown>", sizeof(temporary)); break;
				}
				render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_pink);
			}

			if (actor_debug->grenade_attempt_valid)
			{
				render_debug_sphere(true, &actor_debug->last_grenade_attempt, 0.3f, global_real_argb_orange);
				render_debug_string_at_point(&actor_debug->last_grenade_attempt, "grenade attempt", global_real_argb_orange);
			}
		}

		if (ai_debug.render_danger_zones && actor->danger_zone.danger_type > _actor_danger_zone_none)
		{
			real_argb_color const *color = prop_acknowledged(prop_ref_get(actor->danger_zone.pref_index))
				? global_real_argb_yellow
				: global_real_argb_darkgreen;

			render_debug_line(true, &actor->input.position.head_position, &actor->danger_zone.position, color);
			render_debug_sphere(true, &actor->danger_zone.position, actor->danger_zone.danger_radius, global_real_argb_red);
			render_debug_line(true, &actor->danger_zone.position, &actor->danger_zone.predict_danger_position, global_real_argb_red);
			render_debug_sphere(true, &actor->danger_zone.bounding_sphere_center, actor->danger_zone.bounding_sphere_radius, global_real_argb_orange);

			if (actor->danger_zone.danger_type == _actor_danger_zone_projectile)
			{
				render_debug_string_at_point(
					&actor->danger_zone.position,
					actor->danger_zone.time_until_explosion == NONE ? "NONE" : csnzprintf(temporary, sizeof(temporary), "%d", actor->danger_zone.time_until_explosion),
					color);
			}
			if (actor->danger_zone.danger_type == _actor_danger_vehicle_explosion)
			{
				render_debug_string_at_point(
					&actor->danger_zone.position,
					actor->danger_zone.time_until_explosion == NONE ? "NONE" : csnzprintf(temporary, sizeof(temporary), "%d", actor->danger_zone.time_until_explosion),
					color);
			}
			if (actor->danger_zone.danger_type == _actor_danger_zone_suicide)
			{
				render_debug_string_at_point(
					&actor->danger_zone.position,
					actor->danger_zone.time_until_explosion == NONE ? "NONE" : csnzprintf(temporary, sizeof(temporary), "%d", actor->danger_zone.time_until_explosion),
					color);
			}

			if (actor_debug->danger_avoidance_time != NONE && actor_debug->danger_avoidance_time + game_seconds_to_ticks_round(0.5f) >= game_time_get())
			{
				if (actor_debug->danger_abandoned_path)
				{
					render_debug_string_at_point(ai_debug_drawstack(), "discarded fp", global_real_argb_magenta);
				}

				bool render_decision = true;
				switch (actor_debug->danger_decision)
				{
				case _danger_avoidance_none: render_decision = false; break;
				case _danger_avoidance_unnoticed: csstrnzcpy(temporary, "unnoticed", sizeof(temporary)); break;
				case _danger_avoidance_animation_busy: csstrnzcpy(temporary, "animation busy", sizeof(temporary)); break;
				case _danger_avoidance_vehicle: csstrnzcpy(temporary, "in vehicle", sizeof(temporary)); break;
				case _danger_avoidance_far_away: csnzprintf(temporary, sizeof(temporary), "far away (%.1f > %.1f)", actor_debug->danger_far_dist, actor_debug->danger_far_radius); break;
				case _danger_avoidance_outside_zone: csnzprintf(temporary, sizeof(temporary), "outside (%.1f > %.1f)", actor_debug->danger_zone_dist, actor_debug->danger_zone_radius); break;
				case _danger_avoidance_evasion_disallowed: csstrnzcpy(temporary, "evasion not allowed", sizeof(temporary)); break;
				case _danger_avoidance_no_safe_direction: csstrnzcpy(temporary, "no safe direction", sizeof(temporary)); break;
				case _danger_avoidance_no_desire:
					if (actor_debug->danger_intersect_time == k_real_max)
					{
						csstrnzcpy(temporary, "no desire (no int'n)", sizeof(temporary));
					}
					else
					{
						csnzprintf(temporary, sizeof(temporary), "no desire (int'n %.1f)", actor_debug->danger_intersect_time);
					}
					break;
				case _danger_avoidance_can_avoid: csstrnzcpy(temporary, "can avoid", sizeof(temporary)); break;
				case _danger_avoidance_imminent_explosion: csstrnzcpy(temporary, "imminent explosion", sizeof(temporary)); break;
				case _danger_avoidance_imminent_impact: csstrnzcpy(temporary, "imminent impact", sizeof(temporary)); break;
				case _danger_avoidance_no_animation: csstrnzcpy(temporary, "no animation", sizeof(temporary)); break;
				case _danger_avoidance_attached_to_us: csstrnzcpy(temporary, "attached to us", sizeof(temporary)); break;
				default: csstrnzcpy(temporary, "<error>", sizeof(temporary)); break;
				}

				if (render_decision)
				{
					render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_magenta);
				}
			}

			if (actor_debug->dive_decision_time != NONE && actor_debug->dive_decision_time + game_seconds_to_ticks_round(0.5f) >= game_time_get())
			{
				switch (actor_debug->dive_decision)
				{
				case _dive_not_attempted: csstrnzcpy(temporary, "not attempted", sizeof(temporary)); break;
				case _dive_cannot_move: csstrnzcpy(temporary, "cannot move", sizeof(temporary)); break;
				case _dive_no_animation: csstrnzcpy(temporary, "animation unavailable", sizeof(temporary)); break;
				case _dive_animation_failure: csstrnzcpy(temporary, "animation failed", sizeof(temporary)); break;
				case _dive_success: csstrnzcpy(temporary, "success", sizeof(temporary)); break;
				default: csstrnzcpy(temporary, "<error>", sizeof(temporary)); break;
				}
				render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_purple);
			}
		}

		if (ai_debug.render_trigger && TEST_BIT_64(actor->output.control_flags, _unit_control_primary_weapon_primary_trigger_bit))
		{
			render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "trigger %.1f", actor->output.analog_primary_trigger), global_real_argb_yellow);
		}

		if (ai_debug.render_control && actor->meta.unit_index != NONE)
		{
			char const *control_flag_names[k_unit_control_flags_count] = {
				"crouch",
				"jump",
				"trick",
				"brake",
				"light",
				"exactfacing",
				"equipment",
				"melee",
				"melee lunge",
				"leanleft",
				"leanright",
				"lunge",
				"jetpack",
				"boost",
				"turn boost",
				"phantoms active",
				"e-brake",
				"gaze",
				"p-trigger",
				"p-trigger2",
				"p-pred-p-trigger",
				"p-pred-s-trigger",
				"p-power-toggle",
				"s-trigger",
				"s-trigger2",
				"s-pred-p-trigger",
				"s-pred-s-trigger",
				"s-power-toggle",
				"grenade",
				"lower-weapon",
				"reload",
				"tertiary-weapon",
				"p-fire-empty",
				"s-fire-empty",
				"navpoint_ping"
			};

			short num_flags = 0;
			short i;
			csstrnzcpy(temporary, "", sizeof(temporary));
			for (i = 0; i < k_unit_control_flags_count; i++)
			{
				if (TEST_BIT_64(actor->output.control_flags, i))
				{
					if (num_flags > 0)
					{
						csstrnzcat(temporary, " ", sizeof(temporary));
					}
					if (i < NUMBEROF(control_flag_names))
					{
						csstrnzcat(temporary, control_flag_names[i], sizeof(temporary));
					}
					else
					{
						csnzappendf(temporary, sizeof(temporary), "<unknown %d>", i);
					}
					num_flags++;
				}
			}

			if (num_flags > 0)
			{
				render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_yellow);
			}

			/* an original bug: movement_type is a string_id, not an index, so movement_names is read far out of bounds */
			char const *movement_names[7] = { "noncombat", "asleep", "combat", "flee" };
			char const *aiming_speed_names[k_unit_aiming_speeds_count] = { "alert", "casual" };
			render_debug_string_at_point(
				ai_debug_drawstack(),
				csnzprintf(temporary, sizeof(temporary), "m-%s a-%s",
					movement_names[actor->output.movement_type],
					aiming_speed_names[actor->output.aiming_speed]),
				global_real_argb_magenta);

			if (TEST_BIT_64(actor->output.control_flags, _unit_control_primary_weapon_primary_trigger_bit))
			{
				render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "analog %.2f", actor->output.analog_primary_trigger), global_real_argb_cyan);
			}

			if (actor->output.animation.impulse != NONE)
			{
				real_point3d base_point;
				point_from_line3d(&actor->input.position.body_position, global_up3d, 0.2f, &base_point);
				real_vector3d alignment_vector_3d;
				*(real_vector2d *)&alignment_vector_3d = actor->output.animation.alignment_vector;
				alignment_vector_3d.k = 0.0f;
				render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "animation %d", actor->output.animation.impulse), global_real_argb_pink);
				render_debug_vector(true, &base_point, &alignment_vector_3d, 1.0f, global_real_argb_pink);
			}

			{
				real_point3d p1, p0;
				point_from_line3d(&actor->input.position.head_position, global_up3d, 0.01f, &p0);
				point_from_line3d(&actor->input.position.head_position, &actor->output.facing_vector, 1.3f, &p1);
				point_from_line3d(&p1, global_up3d, 0.01f, &p1);
				render_debug_line(true, &p0, &p1, global_real_argb_red);

				point_from_line3d(&actor->input.position.head_position, &actor->output.aiming_vector, 1.2f, &p1);
				point_from_line3d(&p1, global_up3d, 0.02f, &p1);
				render_debug_line(true, &p0, &p1, global_real_argb_green);

				point_from_line3d(&actor->input.position.head_position, &actor->output.looking_vector, 1.1f, &p1);
				point_from_line3d(&p1, global_up3d, 0.03f, &p1);
				render_debug_line(true, &p0, &p1, global_real_argb_blue);

				if (unit->object.object_identifier.get_type() == _object_type_biped && unit->object.parent_object_index == NONE)
				{
					biped_datum *biped = biped_get(actor->meta.unit_index);
					real_vector3d facing_vector;
					unit_get_facing_vector(actor->meta.unit_index, &facing_vector);
					real_vector3d planar_left, throttle_vector;

					if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_flying)
					{
						real_vector3d left_vector, up_vector;
						real_vector3d_build_axes_from_forward(&facing_vector, &left_vector, &up_vector);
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
					render_debug_vector(true, &p0, &throttle_vector, 1.0f, global_real_argb_purple);
				}
			}
		}

		if (ai_debug.render_charge_decisions
			&& actor_debug->charge_last_time != NONE
			&& actor_debug->charge_last_time + game_seconds_integer_to_ticks(1) >= game_time_get())
		{
			switch (actor_debug->charge_decision)
			{
			case _charge_vehicle_success: csstrnzcpy(temporary, "vehicle-success", sizeof(temporary)); break;
			case _charge_vehicle_not_driver: csstrnzcpy(temporary, "vehicle-notdriver", sizeof(temporary)); break;
			case _charge_melee_swarm_cant: csstrnzcpy(temporary, "melee-swarmcan't", sizeof(temporary)); break;
			case _charge_melee_inhibited: csstrnzcpy(temporary, "melee-inhibited", sizeof(temporary)); break;
			case _charge_melee_notarget: csstrnzcpy(temporary, "melee-notarget", sizeof(temporary)); break;
			case _charge_melee_no_animation: csnzprintf(temporary, sizeof(temporary), "melee-noanimation (%sairborne)", actor_debug->charge_leaping ? "" : "not-"); break;
			case _charge_melee_cannot_move: csnzprintf(temporary, sizeof(temporary), "melee-cannotmove (%f)", actor_debug->charge_accept_radius); break;
			case _charge_melee_success: csnzprintf(temporary, sizeof(temporary), "melee-success (%sairborne)", actor_debug->charge_leaping ? "" : "not-"); break;
			case _charge_stalking_success: csstrnzcpy(temporary, "stalking-success", sizeof(temporary)); break;
			case _charge_close_success: csstrnzcpy(temporary, "close-success", sizeof(temporary)); break;
			default: csnzprintf(temporary, sizeof(temporary), "<unknown charge-setup decision %d>", actor_debug->charge_decision); break;
			}
			render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_red);
		}

		if (ai_debug.render_melee_check
			&& actor_debug->last_melee_time != NONE
			&& actor_debug->last_melee_time + game_seconds_integer_to_ticks(1) >= game_time_get())
		{
			render_debug_vector(true, &actor_debug->melee_origin, &actor_debug->melee_facing_vector, 1.5f, global_real_argb_red);
			render_debug_point(true, &actor_debug->melee_target_position, 0.2f, global_real_argb_red);
			if (!actor_debug->melee_point_blank)
			{
				render_debug_line(true, &actor_debug->melee_target_position, &actor_debug->melee_estimated_target_position, global_real_argb_purple);
				render_debug_sphere(true, &actor_debug->melee_estimated_target_position, 0.2f, global_real_argb_purple);

				real_point3d p0, p1, center;
				point_from_line3d(&actor_debug->melee_origin, &actor_debug->melee_vector_to_target, (actor_debug->melee_maximum_range), &p0);
				render_debug_line(true, &actor_debug->melee_origin, &p0, global_real_argb_green);
				point_from_line3d(&actor_debug->melee_origin, &actor_debug->melee_vector_to_target, (actor_debug->melee_minimum_range), &center);
				real_vector3d perp;
				perpendicular3d(&actor_debug->melee_vector_to_target, &perp);
				point_from_line3d(&center, &perp, 0.3f, &p0);
				point_from_line3d(&center, &perp, -0.3f, &p1);
				render_debug_line(true, &p0, &p1, global_real_argb_green);
			}
			render_debug_vector(true, &actor_debug->melee_origin, &actor_debug->melee_vector_to_target, 2.0f,
				actor_debug->melee_attack
					? (actor_debug->melee_point_blank ? global_real_argb_yellow : global_real_argb_purple)
					: global_real_argb_white);
		}

		if (ai_debug.render_vehicle_avoidance
			&& actor_debug->vehicle_avoidance_time != NONE
			&& actor_debug->vehicle_avoidance_time + game_seconds_integer_to_ticks(1) >= game_time_get())
		{
			render_debug_line(true, &actor_debug->vehicle_avoidance_point, &actor_debug->vehicle_intended_entry_point, global_real_argb_green);
			render_debug_sphere(true, &actor_debug->vehicle_center, actor_debug->vehicle_radius, global_real_argb_yellow);

			real_point3d p0, p1;
			p0 = p1 = actor_debug->vehicle_intended_entry_point;
			p0.x -= 0.2f; p1.x += 0.2f;
			render_debug_line(true, &p0, &p1, global_real_argb_red);
			p0.x += 0.2f; p1.x -= 0.2f;
			p0.y -= 0.2f; p1.y += 0.2f;
			render_debug_line(true, &p0, &p1, global_real_argb_red);
			p0.y += 0.2f; p1.y -= 0.2f;
			p0.z -= 0.2f; p1.z += 0.2f;
			render_debug_line(true, &p0, &p1, global_real_argb_red);

			real_vector3d vector;
			vector_from_points3d(&actor_debug->vehicle_avoidance_point, &actor_debug->vehicle_intended_entry_point, &vector);
			real_point3d hit_point;
			point_from_line3d(&actor_debug->vehicle_avoidance_point, &vector, (actor_debug->vehicle_intersect_t), &hit_point);
			p0 = p1 = hit_point;
			p0.x -= 0.2f; p1.x += 0.2f;
			render_debug_line(true, &p0, &p1, global_real_argb_blue);
			p0.x += 0.2f; p1.x -= 0.2f;
			p0.y -= 0.2f; p1.y += 0.2f;
			render_debug_line(true, &p0, &p1, global_real_argb_blue);
			p0.y += 0.2f; p1.y -= 0.2f;
			p0.z -= 0.2f; p1.z += 0.2f;
			render_debug_line(true, &p0, &p1, global_real_argb_blue);

			if (actor_debug->vehicle_modified)
			{
				render_debug_line(true, &actor_debug->vehicle_center, &actor_debug->vehicle_modified_point, global_real_argb_yellow);
				render_debug_line(true, &actor_debug->vehicle_avoidance_point, &actor_debug->vehicle_modified_point, global_real_argb_red);
				real_point3d p0, p1;
				p0 = p1 = actor_debug->vehicle_modified_point;
				p0.x -= 0.2f; p1.x += 0.2f;
				render_debug_line(true, &p0, &p1, global_real_argb_blue);
				p0.x += 0.2f; p1.x -= 0.2f;
				p0.y -= 0.2f; p1.y += 0.2f;
				render_debug_line(true, &p0, &p1, global_real_argb_blue);
				p0.y += 0.2f; p1.y -= 0.2f;
				p0.z -= 0.2f; p1.z += 0.2f;
				render_debug_line(true, &p0, &p1, global_real_argb_blue);
			}
		}

		if (ai_debug.render_projectile_aiming
			&& actor_debug->aim_last_time != NONE
			&& actor_debug->aim_last_time + game_seconds_to_ticks_round(0.5f) >= game_time_get())
		{
			real_point3d p0, p1;
			p0 = p1 = actor_debug->aim_last_origin;
			p0.x -= 0.2f; p1.x += 0.2f;
			render_debug_line(true, &p0, &p1, global_real_argb_blue);
			p0.x += 0.2f; p1.x -= 0.2f;
			p0.y -= 0.2f; p1.y += 0.2f;
			render_debug_line(true, &p0, &p1, global_real_argb_blue);
			p0.y += 0.2f; p1.y -= 0.2f;
			p0.z -= 0.2f; p1.z += 0.2f;
			render_debug_line(true, &p0, &p1, global_real_argb_blue);

			render_debug_vector(true, &actor_debug->aim_last_origin, &actor_debug->aim_last_vector, 2.0f, actor_debug->aim_last_by_vector ? global_real_argb_blue : global_real_argb_red);
			if (!actor_debug->aim_last_by_vector)
			{
				render_debug_sphere(true, &actor_debug->aim_last_target, 0.2f, global_real_argb_red);
			}
			if (actor_debug->aim_last_rotated)
			{
				render_debug_vector(true, &actor->input.position.head_position, &actor_debug->aim_last_rotated_original_vector, 1.0f, global_real_argb_white);
				render_debug_vector(true, &actor_debug->aim_last_origin, &actor_debug->aim_last_rotated_vector, 2.0f, global_real_argb_purple);
			}
		}

		if (ai_debug.render_burst_geometry && actor->control.fire_state == _actor_fire_state_bursting)
		{
			real_point3d initial_burst_position;
			ai_point_get_position(&actor->control.burst_initial_position, &initial_burst_position);
			render_debug_line(true, &initial_burst_position, &actor_debug->burst_last_known_position, global_real_argb_green);
			if (magnitude_squared3d(&actor_debug->burst_lead_vector) > 0.0001f)
			{
				render_debug_vector(true, &actor_debug->burst_tracked_position, &actor_debug->burst_lead_vector, 1.0f, global_real_argb_purple);
			}

			real_point3d p1 = actor->control.burst_origin;
			real_point3d p0 = p1;
			p0.x -= 0.2f;
			p1.x += 0.2f;
			render_debug_line(true, &p0, &p1, global_real_argb_blue);
			p0.x += 0.2f;
			p1.x -= 0.2f;
			p0.y -= 0.2f;
			p1.y += 0.2f;
			render_debug_line(true, &p0, &p1, global_real_argb_blue);
			p0.y += 0.2f;
			p1.y -= 0.2f;
			p0.z -= 0.2f;
			p1.z += 0.2f;
			render_debug_line(true, &p0, &p1, global_real_argb_blue);

			render_debug_sphere(true, &actor->control.burst_target, 0.1f, global_real_argb_red);
			render_debug_vector(true, &actor->control.burst_target, &actor->control.burst_adjustment, 5.0f, global_real_argb_red);
		}

		if (render_exclusive && ai_debug.render_vision_cones)
		{
			real max_distance;
			real perception_factor;
			real_point3d last_points[2][2][2];
			real const angle_step = 5.0f * k_degrees_to_radians;
			real_argb_color const *const *colors[2] = { &global_real_argb_red, &global_real_argb_blue };
			real angle_itr;
			character_perception_properties *perception_properties = actor_perception_properties_get(actor_index);
			if (perception_properties != NULL)
			{
				if (actor_debug->vision_last_time != NONE && actor_debug->vision_last_time + game_seconds_to_ticks_round(0.5f) >= game_time_get())
				{
					max_distance = actor_debug->vision_last_maximum_distance;
					perception_factor = actor_debug->vision_last_perception_factor;
				}
				else
				{
					max_distance = perception_properties->maximum_vision_distance;
					perception_factor = 1.0f;
				}

				render_debug_vector(true, &actor->input.position.head_position, &actor->input.looking_vector, max_distance * perception_factor, global_real_argb_yellow);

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

						cosine_vertical_angle[0] = cosine(30.0f * k_degrees_to_radians);
						sine_vertical_angle[0] = sine(30.0f * k_degrees_to_radians);
						cosine_vertical_angle[1] = cosine(45.0f * k_degrees_to_radians);
						sine_vertical_angle[1] = -sine(45.0f * k_degrees_to_radians);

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
									render_debug_line(true, &current_points[ring_index][side_index][height_index], &actor->input.position.head_position, *colors[ring_index]);
								}
								if (angle_itr > 0.0f)
								{
									render_debug_line(
										true,
										&last_points[ring_index][side_index][height_index],
										&current_points[ring_index][side_index][height_index],
										*colors[ring_index]);
								}
							}
							if (angle_itr > 0.0f || side_index == 0)
							{
								render_debug_line(true, &current_points[ring_index][side_index][0], &current_points[ring_index][side_index][1], *colors[ring_index]);
							}
						}
					}
					memcpy(last_points, current_points, sizeof(last_points));
				}
			}
		}

		if (render_exclusive && ai_debug.render_detailed_state)
		{
			short tabs[] = { 100, 175, 250, 325, 400, 475, 550 };
			char detail_buffer[1024];
			csstrnzcpy(detail_buffer, "|n|n|n|n", sizeof(detail_buffer));

			if (actor->meta.unit_index != NONE)
			{
				csnzappendf(detail_buffer, sizeof(detail_buffer), "body|t%3.2f|t[0.0,%3.2f]|nshield|t%3.2f|t[0.0,%3.2f]|n|n",
					object_get_actual_body_vitality(actor->meta.unit_index, false),
					object_get_maximum_body_vitality(actor->meta.unit_index, false),
					object_get_actual_shield_vitality(actor->meta.unit_index, false),
					object_get_maximum_shield_vitality(actor->meta.unit_index, false));
			}

			csnzappendf(detail_buffer, sizeof(detail_buffer), "|ntype|tstate|tvis|taud|tlos|ttarget|tlook|n");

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

					csnzappendf(detail_buffer, sizeof(detail_buffer), "%s|t%s|t%s%s|t%s|t%s|t%3.2f|t%3.2f|n",
						tag_get_name(object_get(pref->object_index)->definition_index),
						states[pref->status],
						perceptions[pref->visibility],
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
			draw_string_reset_state();
		}

		if (ai_debug.render_paths && (!ai_debug.render_paths_selected_only || render_exclusive))
		{
			if (ai_debug.render_paths_current && actor_path_has_path(actor_index))
			{
				real_argb_color const *color = actor_path_finished(actor_index)
					? global_real_argb_yellow
					: (actor->control.path.path.steps_finish_path ? global_real_argb_pink : global_real_argb_purple);
				short first_index = actor->control.path.path.step_index;
				real_point3d offset_point;

				render_debug_line_offset(true, &actor->input.position.body_position, ai_point_get_position(&actor->control.path.path.steps[first_index].point, &temp_point), color, 0.1f);
				for (short index = first_index; index < actor->control.path.path.step_count; index++)
				{
					if (index > first_index)
					{
						render_debug_line_offset(
							true,
							ai_point_get_position(&actor->control.path.path.steps[index - 1].point, &temp_point),
							ai_point_get_position(&actor->control.path.path.steps[index].point, &temp_point2),
							color,
							0.1f);
					}
					point_from_line3d(ai_point_get_position(&actor->control.path.path.steps[index].point, &temp_point), global_up3d, 0.1f, &offset_point);
					render_debug_tick(true, &offset_point, global_up3d, 0.02f, color);
				}

				point_from_line3d(ai_point_get_position(&actor->control.path.path.endpoint.point, &temp_point), global_up3d, 0.1f, &offset_point);
				render_debug_sphere(true, &offset_point, 0.15f, color);
			}

			if (actor_path_has_path(actor_index))
			{
				csnzprintf(temporary, sizeof(temporary), "following path (%d/%d%s)",
					actor->control.path.path.step_index,
					actor->control.path.path.step_count,
					actor_path_finished(actor_index) ? " (at destination)" : "");
			}
			else
			{
				csstrnzcpy(temporary, "no current path", sizeof(temporary));
			}

			if (actor->emotions.ignorant_of_broken_surfaces)
			{
				csstrnzcat(temporary, " [ignorant]", sizeof(temporary));
			}
			render_debug_string_at_point(ai_debug_drawstack(), temporary, global_real_argb_orange);

			if (actor_debug->last_path_refresh == NONE || actor_debug->last_path_refresh + game_seconds_integer_to_ticks(5) < game_time_get())
			{
				render_debug_string_at_point(ai_debug_drawstack(), "not refreshing path", global_real_argb_blue);
			}
			else
			{
				render_debug_string_at_point(
					ai_debug_drawstack(),
					csnzprintf(temporary, sizeof(temporary), "path refreshed (%d)", game_time_get() - actor_debug->last_path_refresh),
					global_real_argb_blue);

				if (path == NULL || !path->valid)
				{
					render_debug_string_at_point(ai_debug_drawstack(), "path debugging not available", global_real_argb_red);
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

		if (ai_debug.render_hints_movement)
		{
			debug_hints_movement(actor_index);
		}

		if (ai_debug.render_behavior_stack)
		{
			for (short layer = 0; layer <= actor->state.leaf_layer; layer++)
			{
				short bindex = actor->state.behavior_states[layer].behavior_index;
				render_debug_string_at_point(ai_debug_drawstack(), behavior_names[bindex], global_real_argb_green);
			}
		}

		if (ai_debug.render_swarm && actor->meta.swarm_index != NONE)
		{
			swarm_render_debug(actor_index);
		}

		if (ai_debug.render_dynamic_firing_positions)
		{
			ai_debug_render_dynamic_firing_set(actor_index);
		}

		if (ai_debug.render_combat_status)
		{
			render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "Combat status: %i", actor->state.combat_status), global_real_argb_red);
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
			else if (actor->input.root_vehicle_index == NONE)
			{
				character_general_properties *general = character_definition_general_properties_get(actor->meta.character_definition_index);
				if (TEST_BIT(general->flags, _character_general_flying_bit))
				{
					debug_nondirectional_flying_turn_info(actor_index);
				}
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
					render_debug_line(true, &actor->input.position.head_position, &object_position, global_real_argb_yellow);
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
					prop_datum *cprop = PROP_GET(pref->prop_index);
					real_point3d object_position;
					object_get_origin(cprop->object_index, &object_position);
					real_point3d head;
					point_from_line3d(&object_position, global_up3d, 0.5f, &head);
					ai_debug_drawstack_setup(&head);
					render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "Awareness: %.4f", view->awareness_of_me), global_real_argb_green);
					render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "Scariness: %.4f", view->scariness), global_real_argb_green);
					if (cprop != NULL)
					{
						render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "Damage sustained: %.4f", cprop->damage_sustained), global_real_argb_green);
						render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "Damage inflicted: %.4f", cprop->damage_inflicted), global_real_argb_green);
					}
					render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "Target weight: %.4f", view->target_weight), global_real_argb_green);
					render_debug_line(true, &actor->input.position.head_position, &object_position, global_real_argb_green);
				}
			}
		}
	}
}

void ai_debug_render_firing_position(firing_position_ref firing_position_index, real_argb_color const *color, bool fill, bool diagonal, bool corner)
{
	real const width = 0.25f;
	firing_position_definition *firing_position = firing_position_ref_get_definition(firing_position_index);
	match_assert(THIS_FILE, 1079, firing_position);
	real_point3d world_position;
	ai_point_get_position(&firing_position->position, &world_position);
	real_vector3d firing_position_normal;
	firing_position_get_normal(firing_position_index, &firing_position_normal);

	real_point3d points[4];
	points[0].z = points[1].z = points[2].z = points[3].z = 0.05f;
	points[0].x = points[3].x = -width;
	points[1].x = points[2].x = width;
	points[0].y = points[1].y = -width;
	points[2].y = points[3].y = width;

	real_matrix4x3 local_transform;
	matrix4x3_rotation_between_vectors(&local_transform, global_up3d, &firing_position_normal);
	local_transform.position = world_position;
	matrix4x3_transform_points(&local_transform, 4, points, points);

	if (fill)
	{
		render_debug_polygon(points, 4, color);
	}
	else
	{
		render_debug_polygon_edges(points, 4, color);
	}

	if (diagonal)
	{
		render_debug_line(true, &points[0], &points[2], global_real_argb_black);
	}

	if (corner)
	{
		real length = 2.0f * width / 3.0f;
		real_argb_color const *corner_color = fill ? global_real_argb_black : color;
		real_point3d corners[8];

		corners[0].z = corners[1].z = corners[2].z = corners[3].z =
			corners[4].z = corners[5].z = corners[6].z = corners[7].z = 0.05f;

		corners[0].x = corners[3].x = width - length;
		corners[1].x = corners[2].x = width;
		corners[7].x = corners[4].x = -width + length;
		corners[5].x = corners[6].x = -width;

		corners[0].y = corners[7].y = width;
		corners[1].y = corners[6].y = width - length;
		corners[2].y = corners[5].y = -width + length;
		corners[3].y = corners[4].y = -width;

		matrix4x3_transform_points(&local_transform, 8, corners, corners);
		render_debug_line(true, &corners[0], &corners[1], corner_color);
		render_debug_line(true, &corners[2], &corners[3], corner_color);
		render_debug_line(true, &corners[4], &corners[5], corner_color);
		render_debug_line(true, &corners[6], &corners[7], corner_color);
	}
}

void ai_debug_render_path_nodes(struct path_state *path_state, bool bsp_access_allowed, bool render_all_nodes, bool render_polygons, bool render_costs, bool render_closest)
{
	real_argb_color const *polygon_color = render_polygons ? global_real_argb_purple : NULL;
	real_argb_color const *cost_color = render_costs ? global_real_argb_white : NULL;
	real_argb_color const *attractor_distance_color = render_costs ? global_real_argb_yellow : NULL;
	real_argb_color const *attractor_weight_color = render_costs ? global_real_argb_red : NULL;
	real_argb_color const *closest_color = render_closest ? global_real_argb_yellow : NULL;
	real_point3d temp_point;
	real_point3d temp_point2;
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
				path_state->pathfinding_data,
				bsp_access_allowed,
				path_state,
				node,
				previous_node,
				previous_node == NULL ? ai_point_get_position(&path_state->destination.point, &temp_point) : ai_point_get_position(&previous_node->entry_point, &temp_point),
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
						render_debug_line_offset(
							true,
							ai_point_get_position(&previous_node->entry_point, &temp_point),
							ai_point_get_position(&node->entry_point, &temp_point2),
							global_real_argb_blue,
							0.1f);
					}
					break;
				}
				else
				{
					/* an original bug: midpoint is not initialized, and link_index never advances, so one vertex is added to garbage */
					ai_point3d midpoint;
					if (previous_node == NULL)
					{
						if (bsp_access_allowed)
						{
							pathfinding_data const *pf_data = path_state->pathfinding_data;
							struct sector *sect = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1509, pf_data)->sectors, node->sector_index, struct sector);
							short reference_frame = sector_find_reference_frame(node->sector_index);
							long link_index = match_assert_return(THIS_FILE, 1512, sect)->first_link_index;
							short num_links = 0;
							do
							{
								sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1517, pf_data)->sector_links, link_index, sector_link);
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
								sector_vertex *vertex0 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1525, pf_data)->sector_vertices, vindex, sector_vertex);
								num_links++;
								add_vectors3d((real_vector3d *)&vertex0->point, (real_vector3d *)&midpoint.point, (real_vector3d *)&midpoint.point);
							}
							while (link_index != sect->first_link_index);
							scale_vector3d((real_vector3d *)&midpoint.point, 1.0f / (real)num_links, (real_vector3d *)&midpoint.point);
							midpoint.reference_frame = reference_frame;
						}
						else
						{
							midpoint = node->closest_point;
						}
					}

					/* an original bug: the child point is node's own entry point instead of previous_node's, so its line has no length */
					ai_debug_render_path_node(
						path_state->pathfinding_data,
						bsp_access_allowed,
						path_state,
						node,
						previous_node,
						previous_node == NULL ? ai_point_get_position(&midpoint, &temp_point) : ai_point_get_position(&node->entry_point, &temp_point),
						global_real_argb_blue,
						polygon_color,
						cost_color,
						attractor_distance_color,
						attractor_weight_color,
						closest_color);
				}
				node->debug_render_traverse_index = current_traverse_index;
				previous_node = node;
				node_index = node->parent_node_index;
			}
		}
	}
}

void ai_debug_render_failed_link(path_step_source *source, real_argb_color const *color)
{
	if (source->type == NONE)
	{
		sector_link_render_debug(source->sector_link_index, global_pathfinding_data_get(), global_real_argb_red);
	}
}

void ai_debug_render_sector_link_errors(void)
{
	short num = 0;
	real_point3d *ref_array[100];
	sector_link *link_array[100];
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data == NULL)
	{
		return;
	}

	long link_index;
	for (link_index = 0; link_index < pf_data->sector_links.count && num < 100; link_index++)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5299, pf_data)->sector_links, link_index, sector_link);
		if (TEST_BIT(link->flags, _sector_link_bsp2d_creation_error)
			|| TEST_BIT(link->flags, _sector_link_topology_error)
			|| TEST_BIT(link->flags, _sector_link_chain_error))
		{
			sector_vertex *v0 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5306, pf_data)->sector_vertices, link->index, sector_vertex);
			ref_array[num] = &v0->point;
			link_array[num] = link;
			num++;
		}
	}

	for (link_index = 0; link_index < pf_data->sector_links.count && num < 100; link_index++)
	{
		bool rend = false;
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5319, pf_data)->sector_links, link_index, sector_link);
		real_point3d *p0 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5323, pf_data)->sector_vertices, link->index, real_point3d);
		real_point3d *p1 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5324, pf_data)->sector_vertices, link->index2, real_point3d);

		for (word bbb = 0; bbb < num; bbb++)
		{
			if (link != link_array[bbb] && (distance3d(p0, ref_array[bbb]) < 20.0 || distance3d(p1, ref_array[bbb]) < 20.0))
			{
				rend = true;
				break;
			}
		}

		if (rend)
		{
			render_debug_line(true, p0, p1, global_real_argb_blue);
		}
	}

	for (short error_index = 0; error_index < num; error_index++)
	{
		sector_link *link = link_array[error_index];
		real_point3d *p0 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5349, pf_data)->sector_vertices, link->index, real_point3d);
		real_point3d *p1 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5350, pf_data)->sector_vertices, link->index2, real_point3d);
		real_argb_color const *color = NULL;
		char const *error_name = NULL;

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
			match_assert(THIS_FILE, 5371, FALSE);
		}

		render_debug_line(true, p0, p1, color);
		render_debug_string_at_point(p0, error_name, color);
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
			csstrnzcpy(atom_buffer, "(SLEEPING)", sizeof(atom_buffer));
		}
		else if (cs->status == _cs_status_finished)
		{
			csstrnzcpy(atom_buffer, "(FINISHED)", sizeof(atom_buffer));
		}
		else if (cs->status == _cs_status_failed)
		{
			csstrnzcpy(atom_buffer, "(FAILED)", sizeof(atom_buffer));
		}
		else
		{
			atom_buffer[0] = '(';
			cs_atom_string(cs_index, &atom_buffer[1], sizeof(atom_buffer) - 2);
			csstrnzcat(atom_buffer, ")", sizeof(atom_buffer));
		}

		render_debug_string_at_point(ai_debug_drawstack(), atom_buffer, color);
		render_debug_string_at_point(ai_debug_drawstack(), script->name, color);
	}
}

void ai_debug_initialize(void)
{
	memset(&ai_debug, 0, sizeof(ai_debug));
	ai_debug.selected_actor_index = NONE;
	ai_debug.selected_clump_index = NONE;
	ai_debug.selected_squad_index = NONE;
	ai_debug.selected_zone_index = NONE;
	ai_debug.render_link_specific = NONE;
	ai_debug.current_render_id = 1;
	ai_debug.render = true;
	ai_debug.render_sectors_max = NONE;
	ai_debug.render_sectors_min = NONE;
	ai_debug.break_on_vocalization = (string_id)NONE;
	ai_debug.hide_actor_errors = true;

	if (actor_debug_array == NULL)
	{
		actor_debug_array = (actor_debug_info *)match_malloc(THIS_FILE, 229, sizeof(actor_debug_info) * MAXIMUM_ACTORS_PER_MAP);
	}

	if (actor_path_debug_array == NULL)
	{
		actor_path_debug_array = (path_debug_storage *)match_malloc(THIS_FILE, 234, sizeof(path_debug_storage) * MAXIMUM_PATH_DEBUG_STORAGE);
	}

	match_malloc_assert(THIS_FILE, 237, actor_debug_array && actor_path_debug_array);
}

void ai_debug_dispose(void)
{
	if (actor_debug_array != NULL)
	{
		match_free(THIS_FILE, 247, actor_debug_array);
		actor_debug_array = NULL;
	}
	if (actor_path_debug_array != NULL)
	{
		match_free(THIS_FILE, 253, actor_path_debug_array);
		actor_path_debug_array = NULL;
	}
}

long ai_debug_get_selected_actor(void)
{
	return ai_debug.selected_actor_index;
}

long ai_debug_get_selected_squad(void)
{
	return ai_debug.selected_squad_index;
}

void ai_debug_sound_point_set(void)
{
}

void ai_debug_speech_update(void)
{
}

void ai_debug_change_selected_squad(bool search_forwards)
{
	if (ai_globals->ai_initialized_for_map)
	{
		squad_datum *squad = NULL;
		long squad_index = search_forwards
			? data_next_index(squad_data, ai_debug.selected_squad_index)
			: data_previous_index(squad_data, ai_debug.selected_squad_index);
		if (squad_index != NONE)
		{
			squad = (squad_datum *)datum_get_absolute(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index));
		}

		if (squad == NULL)
		{
			console_printf("no more squads");
			ai_debug_select_squad(NONE);
		}
		else
		{
			squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
			char bsp_label[256];
			if (TEST_FLAG(match_assert_return(THIS_FILE, 822, squad_definition)->flags, _squad_3d_firing_positions_bit))
			{
				csstrnzcpy(bsp_label, "3d-positions", sizeof(bsp_label));
			}
			else
			{
				char bsp_index_string[256];
				if (squad_get_runtime_structure_bsp_reference_index(squad_index) == NONE)
				{
					csstrnzcpy(bsp_index_string, "NONE", sizeof(bsp_index_string));
				}
				else
				{
					csnzprintf(bsp_index_string, sizeof(bsp_index_string), "%d", squad_get_runtime_structure_bsp_reference_index(squad_index));
				}
				csnzprintf(bsp_label, sizeof(bsp_label), "bsp %s", bsp_index_string);
			}

			console_printf("squad %s [%s %s] (%d actors)", squad_definition->name, TEST_FLAG(squad->flags, _squad_runtime_active_bit) ? "active" : "inactive", bsp_label, squad->current_count);
			ai_debug_select_squad(squad_index);
		}
	}
}

void ai_debug_change_selected_actor(bool search_forwards)
{
	if (ai_globals->ai_initialized_for_map)
	{
		struct scenario *scenario = global_scenario_get();
		squad_datum *squad = NULL;
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_squad_index) >= 0 &&
			DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_squad_index) < scenario->ai_squads.count)
		{
			squad = (squad_datum *)datum_get_absolute(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_squad_index));
		}
		if (squad == NULL)
		{
			console_printf("no squad selected (use F2/F3)");
			ai_debug_select_actor(NONE, NONE);
		}
		else
		{
			squad_actor_iterator iterator;
			actor_datum *actor = NULL;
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
				ai_describe_actor(iterator.index, NONE, true, temporary, sizeof(temporary));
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
}
