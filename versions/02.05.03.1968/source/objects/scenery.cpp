/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "animations/animation_graph_definitions.h"
#include "animations/animation_navigator.h"
#include "cache/cache_files.h"
#include "main/console.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/havok.h"
#include "physics/havok_sdk_dynamics.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static void scenery_animation_start_private(long scenery_index, long animation_graph_index, char const *animation_name, short frame_index);

/* ---------- public code */

void scenery_initialize(void)
{
}

void scenery_initialize_for_new_map(void)
{
}

void scenery_dispose_from_old_map(void)
{
}

void scenery_dispose(void)
{
}

bool scenery_pathfindable(scenario *scenario, s_scenario_scenery *scenario_scenery)
{
	bool result = false;

	if (scenario_scenery->scenery.pathfinding_policy == _scenario_scenery_pathfinding_static)
	{
		result = true;
	}
	else if (scenario_scenery->scenery.pathfinding_policy == _scenario_scenery_pathfinding_default)
	{
		if (scenario_scenery->header.palette_entry_index != NONE)
		{
			scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->scenery_palette, scenario_scenery->header.palette_entry_index, scenario_object_palette_entry);

			if (palette_entry->reference.index != NONE)
			{
				scenery_definition *definition = scenery_definition_get(palette_entry->reference.index);

				if (definition->scenery.pathfinding_policy == _scenery_pathfinding_static)
				{
					result = true;
				}
			}
		}
	}

	return result;
}

void scenery_place(long scenery_index, s_scenario_scenery *scenario_scenery)
{
	object_add_scenario_permutation(scenery_index, &scenario_scenery->permutation);

	scenery_datum *scenery = scenery_get(scenery_index);
	bool pathfinding = scenery_pathfindable(global_scenario_get(), scenario_scenery);

	if (pathfinding)
	{
		SET_FLAG(scenery->object.flags, _object_static_pathfinding_bit, true);
		scenery->scenery.pathfinding_object_index = scenario_scenery->scenery.pathfinding_object_index;
	}
	else
	{
		SET_FLAG(scenery->object.flags, _object_static_pathfinding_bit, false);
		scenery->scenery.pathfinding_object_index = NONE;
	}

	scenario_scenery->scenery.object_index = scenery_index;
}

bool scenery_new(long object_index)
{
	scenery_datum *scenery = scenery_get(object_index);

	scenery->scenery.lightmap_object_index = NONE;
	scenery_animation_idle(object_index);

	return true;
}

void scenery_delete(long scenery_index)
{
}

void scenery_animation_idle(long scenery_index)
{
	scenery_datum *scenery = scenery_get(scenery_index);

	if (scenery)
	{
		SET_FLAG(scenery->scenery.flags, _scenery_self_animated_idle_bit, false);

		{
			scenery_datum *scenery = scenery_get(scenery_index);

			if (scenery->object.animation.valid_graph())
			{
				c_animation2_rig_definition *rig;

				scenery->object.animation.get_graph_classes(NULL, &rig);
				scenery->object.animation.m_impulse.reset();

				if (rig && rig->m_animations.count > 0)
				{
					long animation_index = rig->find_animation(_string_id_idle);

					if (animation_index != NONE)
					{
						scenery->object.animation.m_impulse.force_animation(animation_index);

						if (scenery->object.animation.m_impulse.valid())
						{
							SET_FLAG(scenery->scenery.flags, _scenery_self_animated_idle_bit, true);
							SET_FLAG(scenery->object.flags, _object_reconnect_when_moved_bit, false);
						}
					}
				}
			}
		}
	}
}

bool scenery_update(long scenery_index)
{
	scenery_datum *scenery = scenery_get(scenery_index);
	char const *scenery_name = tag_get_name(scenery->definition_index);

	if (!scenery_name)
	{
		error(_error_silent, "no name string found");
	}

	if (scenery->object.animation.valid())
	{
		animation_update(&scenery->object.animation, &scenery->object.animation.m_impulse, NULL);
	}

	SET_FLAG(scenery->object.flags, _object_do_not_recompute_node_matrices_bit, scenery->object.parent_object_index == NONE && (!scenery->object.animation.valid() || scenery->object.animation.get_animation()->frame_count <= 1));

	return true;
}

void scenery_animation_start(long scenery_index, long animation_graph_index, char const *animation_name)
{
	scenery_animation_start_private(scenery_index, animation_graph_index, animation_name, 0);
}

void scenery_animation_start_at_frame(long scenery_index, long animation_graph_index, char const *animation_name, short frame_index)
{
	scenery_animation_start_private(scenery_index, animation_graph_index, animation_name, frame_index);
}

static void scenery_animation_start_private(long scenery_index, long animation_graph_index, char const *animation_name, short frame_index)
{
	if (scenery_index != NONE && animation_graph_index != NONE && animation_name)
	{
		scenery_datum *scenery = scenery_get(scenery_index);
		animation_graph *graph = animation_graph_definition_get(animation_graph_index);
		c_animation2_rig_definition *rig;
		long animation_index;

		scenery->object.animation.reset_graph(graph->animation2_graph_index, true);
		scenery->object.animation.get_graph_classes(NULL, &rig);
		animation_index = rig->find_animation(string_id_exists(animation_name));

		if (animation_index != NONE)
		{
			scenery->object.animation.m_impulse.force_animation(animation_index);
			scenery->object.animation.set_frame_time(frame_index);
			SET_FLAG(scenery->object.flags, _object_reconnect_when_moved_bit, true);
			SET_FLAG(scenery->scenery.flags, _scenery_self_animated_idle_bit, false);
		}
		else
		{
			console_warning("the animation '%s' doesn't exist in the graph '%s'", animation_name, tag_get_name(animation_graph_index));
		}
	}
}

short scenery_get_animation_time(long scenery_index)
{
	short result = 0;
	scenery_datum *scenery = scenery_get(scenery_index);

	if (scenery->object.animation.valid())
	{
		animation const *animation = scenery->object.animation.get_animation();

		result = (short)MAX(animation->frame_count - scenery->object.animation.get_frame_index() - 2, 0);
	}

	return result;
}

void scenery_accelerate(long object_index, real_vector3d const *velocity)
{
	real const angular_velocity_scale = _pi;
	object_datum *object = object_get(object_index);
	hkRigidBody *entity = havok_object_get_entity(object_index);

	if (entity && magnitude3d(velocity) > _real_epsilon)
	{
		real_vector3d translational_velocity;
		real_vector3d velocity_axis;
		real velocity_magnitude;
		real_vector3d angular_velocity;

		add_vectors3d(&object->object.translational_velocity, velocity, &translational_velocity);
		cross_product3d(global_up3d, velocity, &velocity_axis);
		velocity_magnitude = normalize3d(&velocity_axis);

		if (velocity_magnitude > _real_epsilon)
		{
			scale_vector3d(&velocity_axis, velocity_magnitude * angular_velocity_scale, &velocity_axis);
			add_vectors3d(&velocity_axis, &object->object.angular_velocity, &angular_velocity);
			object_set_velocities(object_index, &translational_velocity, &angular_velocity);
		}
		else
		{
			object_set_velocities(object_index, &translational_velocity, NULL);
		}

		entity->forceActivate();
		SET_FLAG(object->object.flags, _object_at_rest_bit, false);
	}
}
