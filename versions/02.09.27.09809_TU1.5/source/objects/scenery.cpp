/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "ai/sector.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "hs/hs.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/havok.h"
#include "physics/physics_models.h"
#include "scenario/scenario.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: validate the scenario reference used by scenery notifications. */
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\objects\\scenery.cpp"

/* ---------- prototypes */

static bool scenery_animation_start_private(long scenery_index, long animation_graph_index, string_id animation_name_id, short frame_index, long relative_object_index, bool custom_animation, bool enable_looping);
static void scenery_initialize_lightmap_object_index(long object_index);
static long scenery_get_lightmap_object_index(c_object_identifier *object_identifier, long model_checksum);

/* ---------- public code */

void scenery_initialize_for_new_structure_bsp(long scenery_index)
{
	scenery_initialize_lightmap_object_index(scenery_index);
}

short scenery_pathfinding_policy(long scenery_definition_index, s_scenario_scenery *scenery_placement)
{
	short result = _pathfinding_policy_none;

	if (scenery_definition_index != NONE)
	{
		switch (scenery_placement->scenery.pathfinding_policy)
		{
		case _scenario_scenery_pathfinding_default:
			{
				struct scenery_definition const *scenery_definition = (struct scenery_definition *)tag_get(SCENERY_DEFINITION_TAG, scenery_definition_index);

				result = scenery_definition->scenery.pathfinding_policy;
			}
			break;
		case _scenario_scenery_pathfinding_dynamic:
			result = _pathfinding_policy_dynamic;
			break;
		case _scenario_scenery_pathfinding_cut_out:
			result = _pathfinding_policy_cut_out;
			break;
		case _scenario_scenery_pathfinding_static:
			result = _pathfinding_policy_static;
			break;
		default:
			result = _pathfinding_policy_none;
			break;
		}
	}

	return result;
}

short scenery_lightmapping_policy(long scenery_index)
{
	scenery_datum const *scenery = scenery_get(scenery_index);
	scenery_definition const *definition = (scenery_definition *)tag_get(SCENERY_DEFINITION_TAG, scenery->definition_index);

	return definition->scenery.lightmapping_policy;
}

void scenery_place(long scenery_index, s_scenario_scenery *scenario_scenery)
{
	scenery_datum *scenery = scenery_get(scenery_index);

	object_set_scenario_permutation(scenery_index, &scenario_scenery->permutation);

	match_assert(THIS_FILE, 98, scenery->object.object_identifier.is_equal(&scenario_scenery->object.object_identifier));

	scenery->scenery.pathfinding_object_index = NONE;
	scenery->object.flags.set(_object_static_pathfinding_bit, false);
	scenery->object.flags.set(_object_dynamic_pathfinding_disabled_bit, false);
	scenery->scenery.pathfinding_policy = scenery_pathfinding_policy(scenery->definition_index, scenario_scenery);

	switch (scenery->scenery.pathfinding_policy)
	{
	case _pathfinding_policy_static:
		if (global_structure_bsp_index >= 0 && global_structure_bsp_index < scenario_scenery->scenery.pathfinding_object_indices.count)
		{
			pathfinding_object_index_list const *reference = TAG_BLOCK_GET_ELEMENT(&scenario_scenery->scenery.pathfinding_object_indices, global_structure_bsp_index, pathfinding_object_index_list);

			scenery->scenery.pathfinding_object_index = reference->pathfinding_object_index;
			if (reference->pathfinding_object_index != NONE)
			{
				scenery->object.flags.set(_object_static_pathfinding_bit, true);
			}
		}
		/* fall through */
	case _pathfinding_policy_cut_out:
	case _pathfinding_policy_none:
		scenery->object.flags.set(_object_dynamic_pathfinding_disabled_bit, true);
		break;
	}

	object_update_collision_culling(scenery_index);
}

bool scenery_new(long object_index, object_placement_data *data, bool *out_of_memory)
{
	scenery_datum *scenery = scenery_get(object_index);
	long mopp_index = scenery_get_mopp_index(object_index);

	scenery_initialize_lightmap_object_index(object_index);
	scenery->scenery.animation_relative_object_index = NONE;
	scenery->scenery.pathfinding_policy = _pathfinding_policy_none;
	object_set_at_rest(object_index, true);
	scenery_animation_start_idle(object_index);
	scenery->scenery.flags = 0;

	match_assert(THIS_FILE, 152, !object_is_in_mopp_objects_list(object_index));

	if (mopp_index != NONE)
	{
		havok_notify_mopp_object_created(object_index, mopp_index);
	}

	return true;
}

void scenery_delete(long scenery_index)
{
	scenery_detach_from_physics(scenery_index);
}

void scenery_detach_from_physics(long scenery_index)
{
	scenery_datum *scenery = scenery_get(scenery_index);

	havok_notify_static_geometry_deleted();

	if (!TEST_BIT(scenery->scenery.flags, _scenery_detached_from_physics_bit))
	{
		long mopp_index = scenery_get_mopp_index(scenery_index);

		if (mopp_index != NONE)
		{
			havok_notify_mopp_object_deleted(scenery_index, mopp_index);
		}

		SET_BIT(scenery->scenery.flags, _scenery_detached_from_physics_bit, true);
	}

	match_assert(THIS_FILE, 189, !object_is_in_mopp_objects_list(scenery_index));
}

bool scenery_update(long scenery_index)
{
	scenery_datum *scenery = scenery_get(scenery_index);
	bool awake = false;

	if (object_has_animation_manager(scenery_index))
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(scenery_index, scenery, &scenery->object.animation_manager);

		animation_manager->update_state_animation(object_animation_callback, scenery_index, 0, NULL, NULL);
		if (animation_manager->valid() && animation_manager->get_current_state_animation()->get_frame_count() > 1)
		{
			object_set_requires_motion(scenery_index);
			awake = true;
		}
	}

	return awake;
}

void scenery_preprocess_root_node_matrix(long object_index, real_matrix4x3 *node_matrix)
{
	scenery_datum const *scenery = scenery_get(object_index);

	match_assert(THIS_FILE, 230, node_matrix);

	if (scenery->scenery.animation_relative_object_index != NONE)
	{
		object_datum const *relative_object = (object_datum *)object_try_and_get_and_verify_type(scenery->scenery.animation_relative_object_index, _object_mask_all);

		if (relative_object != NULL)
		{
			real_matrix4x3 const *relative_node_matrix = object_get_node_matrix(scenery->scenery.animation_relative_object_index, 0);

			matrix4x3_multiply(relative_node_matrix, node_matrix, node_matrix);
		}
	}
}

void scenery_animation_start(long scenery_index, long animation_graph_index, string_id animation_name_id)
{
	scenery_animation_start_private(scenery_index, animation_graph_index, animation_name_id, 0, NONE, true, false);
}

void scenery_animation_start_relative(long scenery_index, long animation_graph_index, string_id animation_name_id, long relative_object_index)
{
	scenery_animation_start_private(scenery_index, animation_graph_index, animation_name_id, 0, relative_object_index, true, false);
}

void scenery_animation_start_loop(long scenery_index, long animation_graph_index, string_id animation_name_id)
{
	scenery_animation_start_private(scenery_index, animation_graph_index, animation_name_id, 0, NONE, true, true);
}

void scenery_animation_start_relative_loop(long scenery_index, long animation_graph_index, string_id animation_name_id, long relative_object_index)
{
	scenery_animation_start_private(scenery_index, animation_graph_index, animation_name_id, 0, relative_object_index, true, true);
}

void scenery_animation_start_at_frame(long scenery_index, long animation_graph_index, string_id animation_name_id, short frame_index)
{
	scenery_animation_start_private(scenery_index, animation_graph_index, animation_name_id, frame_index, NONE, true, false);
}

void scenery_animation_start_idle(long scenery_index)
{
	scenery_datum *scenery = scenery_get(scenery_index);

	SET_BIT(scenery->scenery.flags, _scenery_self_animated_idle_bit, false);

	if (object_has_animation_manager(scenery_index))
	{
		c_animation_manager const *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(scenery_index, scenery, &scenery->object.animation_manager);
		long animation_graph_index = animation_manager->get_graph_tag_index();

		if (animation_graph_index != NONE)
		{
			if (scenery_animation_start_private(scenery_index, animation_graph_index, _string_id_idle, 0, NONE, false, true))
			{
				SET_BIT(scenery->scenery.flags, _scenery_self_animated_idle_bit, true);
			}
		}
	}
}

short scenery_animation_get_ticks_remaining_for_scripting(long scenery_index)
{
	short hs_ticks_remaining = 0;

	if (scenery_index != NONE && object_get_type(scenery_index) == _object_type_scenery)
	{
		scenery_datum const *scenery = scenery_get(scenery_index);

		if (object_has_animation_manager(scenery_index))
		{
			c_animation_manager const *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(scenery_index, scenery, &scenery->object.animation_manager);

			if (animation_manager->valid())
			{
				c_model_animation const *animation = animation_manager->get_current_state_animation();
				real animation_time = animation_manager->get_state_animation_time();
				real animation_duration = (real)animation->get_frame_count() / k_animation_frames_per_second;

				hs_ticks_remaining = (short)hs_seconds_to_ticks(animation_duration - animation_time);
				hs_ticks_remaining = (short)MAX(hs_ticks_remaining - 2, 0);
			}
		}
	}

	return hs_ticks_remaining;
}

bool scenery_is_fixed_rigid_body(long scenery_index)
{
	bool is_fixed_rigid_body = false;
	object_header_datum const *scenery_header = DATUM_GET(object_header_data, scenery_index, object_header_datum);
	scenery_datum const *scenery = scenery_get(scenery_index);
	scenery_definition const *scenery_definition = (::scenery_definition *)tag_get(SCENERY_DEFINITION_TAG, scenery->definition_index);

	if (scenery_header->cluster_index != NONE)
	{
		if (scenery_has_physics_model(scenery_index))
		{
			is_fixed_rigid_body = true;
		}
		else if (scenery_definition->object.model.index != NONE)
		{
			s_model_definition const *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, scenery_definition->object.model.index);

			if (model_definition->collision_model.index != NONE && model_definition->runtime_regions.count > 0)
			{
				collision_model_definition const *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model_definition->collision_model.index);

				for (long region_index = 0; region_index < model_definition->runtime_regions.count; region_index++)
				{
					s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&model_definition->runtime_regions, region_index, s_model_region);

					if (region->collision_region_index != NONE)
					{
						collision_model_region const *collision_region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region->collision_region_index, collision_model_region);

						if (region->permutations.count > 0)
						{
							long valid_permutation_count = 0;

							for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
							{
								s_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);

								if (permutation->collision_permutation_index != NONE)
								{
									collision_model_permutation const *collision_permutation = TAG_BLOCK_GET_ELEMENT(&collision_region->permutations, permutation->collision_permutation_index, collision_model_permutation);

									if (collision_permutation->bsp_physics.count == 1)
									{
										valid_permutation_count++;
									}
								}
							}

							if (region->permutations.count == valid_permutation_count)
							{
								is_fixed_rigid_body = true;
							}
							else
							{
								is_fixed_rigid_body = false;
								break;
							}
						}
					}
				}
			}
		}
	}

	return is_fixed_rigid_body;
}

bool scenery_has_physics_model(long scenery_index)
{
	s_physics_model_instance instance;

	return physics_model_instance_new(&instance, scenery_index);
}

long scenery_get_mopp_index(long scenery_index)
{
	scenery_datum const *scenery = scenery_get(scenery_index);
	long scenery_mopp_index = NONE;

	if (scenery->object.scenario_datum_index != NONE)
	{
#ifdef OPENH2_NATIVE
		/* port: placement notifications can precede the MOPP table rebuild. */
		tag_block const &placements = global_scenario_get()->scenery;
		if (!VALID_INDEX(scenery->object.scenario_datum_index, placements.count) ||
			!cache_file_tag_block_valid<s_scenario_scenery>(placements))
			throw std::runtime_error("Invalid scenery placement");
#endif
		s_scenario_scenery const *scenario_scenery = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->scenery, scenery->object.scenario_datum_index, s_scenario_scenery);

		scenery_mopp_index = scenario_scenery->scenery.havok_mopp_index - 1;
#ifdef OPENH2_NATIVE
		/* port: zero in the map converts to NONE. */
		if (scenery_mopp_index != NONE && !VALID_INDEX(scenery_mopp_index, placements.count))
			throw std::runtime_error("Invalid scenery MOPP index");
#endif
	}

	return scenery_mopp_index;
}

/* ---------- private code */

static bool scenery_animation_start_private(long scenery_index, long animation_graph_index, string_id animation_name_id, short frame_index, long relative_object_index, bool custom_animation, bool enable_looping)
{
	bool success = false;

	if (scenery_index != NONE && animation_graph_index != NONE && animation_name_id != _string_id_empty_string)
	{
		scenery_datum *scenery = scenery_get(scenery_index);

		if (object_has_animation_manager(scenery_index))
		{
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(scenery_index, scenery, &scenery->object.animation_manager);
			scenery_definition const *scenery_definition = (::scenery_definition *)tag_get(SCENERY_DEFINITION_TAG, scenery->definition_index);

			if (animation_manager->compare_graph_indices(animation_graph_index)
				|| animation_manager->reset_graph(animation_graph_index, scenery_definition->object.model.index, true))
			{
				c_animation_id animation_id = animation_manager->find_animation(animation_name_id);

				if (animation_id.valid())
				{
					long playback_flags = FLAG(_animation_playback_autoplay_bit);

					if (custom_animation)
					{
						playback_flags |= FLAG(_animation_playback_custom_animation_bit);
					}
					else
					{
						playback_flags |= k_animation_playback_default_flags;
					}

					if (enable_looping)
					{
						playback_flags |= FLAG(_animation_playback_loop_bit);
					}
					else
					{
						playback_flags &= ~FLAG(_animation_playback_loop_bit);
					}

					if (animation_manager->set_custom_goal(animation_id, playback_flags))
					{
						real animation_time = (real)frame_index / k_animation_frames_per_second;

						success = true;
						animation_manager->set_state_animation_time(animation_time);
						SET_BIT(scenery->scenery.flags, _scenery_self_animated_idle_bit, false);
						object_activate(scenery_index);
						scenery->scenery.animation_relative_object_index = relative_object_index;

						if (relative_object_index != NONE)
						{
							object_stop_having_parent(scenery_index);
							if (scenery->object.physics_flags.test(_object_connected_to_physics_bit))
							{
								object_disconnect_from_physics(scenery_index);
							}

							object_set_position(scenery_index, global_origin3d, global_forward3d, global_up3d, NULL);
							object_wake(scenery_index);
							object_set_in_limbo(scenery_index, false);
							object_activate(scenery_index);
						}

						object_set_at_rest(scenery_index, true);
						object_compute_node_matrices(scenery_index);
					}
				}
			}
		}
		else
		{
			error(_error_silent, "scenery object is not animated, cannot play an animation from the graph '%s'", tag_get_name(animation_graph_index));
		}
	}

	return success;
}

static void scenery_initialize_lightmap_object_index(long object_index)
{
	scenery_datum *scenery = scenery_get(object_index);
	object_definition const *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, scenery->definition_index);
	long lightmap_object_index = NONE;

	if (definition->object.model.index != NONE && scenery_lightmapping_policy(object_index) != _scenery_lightmapping_policy_dynamic)
	{
		s_model_definition const *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);

		if (model_definition->render_model.index != NONE)
		{
			render_model_definition const *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model_definition->render_model.index);

			lightmap_object_index = scenery_get_lightmap_object_index(&scenery->object.object_identifier, render_model->runtime_import_info_checksum);
		}
	}

	scenery->scenery.lightmap_object_index = lightmap_object_index;
}

static long scenery_get_lightmap_object_index(c_object_identifier *object_identifier, long model_checksum)
{
	long out_lightmap_object_index = NONE;

	if (global_structure_lightmap_get() != NULL && global_structure_lightmap_get()->groups.count > 0)
	{
		structure_lightmap const *lightmap = global_structure_lightmap_get();
		structure_lightmap_group const *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

		for (long object_info_index = 0; object_info_index < group->scenery_object_infos.count; object_info_index++)
		{
			structure_lightmap_scenery_object_info const *object_info = TAG_BLOCK_GET_ELEMENT(&group->scenery_object_infos, object_info_index, structure_lightmap_scenery_object_info);

			if (object_info->object_identifier.is_equal(object_identifier) && object_info->render_model_checksum == model_checksum)
			{
				out_lightmap_object_index = object_info_index;
				break;
			}
		}
	}

	return out_lightmap_object_index;
}
