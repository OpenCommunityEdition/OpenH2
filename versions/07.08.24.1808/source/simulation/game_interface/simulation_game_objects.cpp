/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_engine.h"
#include "items/items.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "networking/network_event.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/simulation.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_world.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\simulation\\game_interface\\simulation_game_objects.cpp"

enum
{
	k_object_constraint_count = 16,
	k_maximum_number_of_model_states = 12
};

/* ---------- globals */

static long const k_object_region_state_size_bits = 3;
static long const k_object_constraint_count_bit_count = 5;
static real const k_object_translational_velocity_magnitude_maximum = 350.0f;
static real const k_object_translational_velocity_magnitude_minimum = 0.03f;
static real const k_object_angular_velocity_magnitude_maximum = 30.0f;
static real const k_object_angular_velocity_magnitude_minimum = 0.03f;
static real const k_object_body_vitality_maximum = 1.0f;
static real const k_object_body_vitality_minimum = -1.0f;
static real const k_object_shield_vitality_maximum = 3.0f;
static real const k_object_shield_vitality_minimum = 0.0f;
static real const k_object_scale_maximum = 10.0f;

/* ---------- public code */

long simulation_object_get_replicated_object_from_entity(long entity_index)
{
	long object_index = NONE;

	if (entity_index != NONE)
	{
		c_simulation_world *world = simulation_get_world();
		c_simulation_entity_database *entity_database = world->get_entity_database();
		s_simulation_entity *entity = entity_database->entity_try_and_get(entity_index);
		if (entity)
		{
			c_simulation_type_collection *type_collection = simulation_get_type_collection();
			c_simulation_entity_definition *entity_definition = type_collection->get_entity_definition(entity->entity_type);
			if (entity_definition->entity_attached_to_object(entity) && entity->object_index != NONE)
			{
				object_index = entity->object_index;
			}
		}
	}

	return object_index;
}

long simulation_object_get_authoritative_entity(long object_index)
{
	long entity_index = NONE;

	if (object_index != NONE)
	{
		c_simulation_world *world = simulation_get_world();
		c_simulation_entity_database *entity_database = world->get_entity_database();
		object_datum *object = object_get(object_index);
		if (object->object.simulation_entity_index != NONE && entity_database->entity_is_local(object->object.simulation_entity_index))
		{
			entity_index = object->object.simulation_entity_index;
		}
	}

	return entity_index;
}

long simulation_object_get_predictive_entity(long object_index)
{
	long entity_index = NONE;

	if (object_index != NONE)
	{
		c_simulation_world *world = simulation_get_world();
		c_simulation_entity_database *entity_database = world->get_entity_database();
		object_datum *object = object_get(object_index);
		if (object->object.simulation_entity_index != NONE && !entity_database->entity_is_local(object->object.simulation_entity_index))
		{
			entity_index = object->object.simulation_entity_index;
		}
	}

	return entity_index;
}

bool c_simulation_object_entity_definition::entity_replication_required_for_view_activation(s_simulation_entity const *entity)
{
	bool entity_required = false;

	if (entity->object_index != NONE)
	{
		entity_required = object_required_to_join_game(entity->object_index);
	}

	return entity_required;
}

void c_simulation_object_entity_definition::build_creation_data(s_simulation_entity const *entity, long creation_data_size, void *creation_data)
{
	match_assert(THIS_FILE, 156, entity);
	match_assert(THIS_FILE, 157, entity->object_index!=NONE);

	object_header_datum *object_header = object_header_get(entity->object_index);
	match_assert(THIS_FILE, 165, !TEST_BIT(object_header->flags, _object_header_being_deleted_bit));

	build_object_creation_data(entity->object_index, creation_data_size, creation_data);
}

bool c_simulation_object_entity_definition::build_updated_state_data(s_simulation_entity const *entity, unsigned long *update_mask, long update_state_data_size, void *update_state_data)
{
	bool updated_success = false;

	match_assert(THIS_FILE, 183, entity);
	match_assert(THIS_FILE, 184, update_mask);

	if (entity->object_index != NONE)
	{
		unsigned long incoming_update_mask = *update_mask;
		object_datum *object = object_get(entity->object_index);
		if (object->object.object_identifier.get_type() == _object_type_vehicle)
		{
			incoming_update_mask &= MASK(k_simulation_object_update_flag_count);
		}
		*update_mask = handle_object_update(entity->object_index, incoming_update_mask, update_state_data_size, update_state_data);
		updated_success = true;
	}

	return updated_success;
}

bool c_simulation_object_entity_definition::create_game_entity(s_simulation_entity *entity, long creation_data_size, void const *creation_data, unsigned long initial_update_mask, long initial_state_data_size, void const *initial_state_data)
{
	unsigned long pending_update_mask = initial_update_mask;
	bool created = false;

	match_assert(THIS_FILE, 218, entity);
	match_assert(THIS_FILE, 219, entity->object_index==NONE);

	entity->object_index = create_object(creation_data_size, creation_data, &pending_update_mask, initial_state_data_size, initial_state_data);
	match_assert(THIS_FILE, 224, (pending_update_mask&~initial_update_mask)==0);

	if (entity->object_index != NONE)
	{
		object_datum *object = object_get(entity->object_index);
		object_header_datum *object_header = object_header_get(entity->object_index);
		if (!TEST_BIT(object_header->flags, _object_header_being_deleted_bit))
		{
			object_attach_simulation_entity(entity->object_index, entity->entity_index);
			created = true;
			if (pending_update_mask != 0)
			{
				apply_object_update(entity->object_index, pending_update_mask, initial_state_data_size, initial_state_data);
			}
		}
		else
		{
			entity->object_index = NONE;

			NETWORK_EVENT(_network_event_level_error, ("simulation:entities: create_game_entity created an object but it was immediately deleted (entity [0x%08X]/type-%d %s)", entity->entity_index, entity->entity_type, tag_name_strip_path(tag_get_name(object->definition_index))));
		}
	}

	return created;
}

bool c_simulation_object_entity_definition::update_game_entity(s_simulation_entity *entity, unsigned long update_mask, long update_state_data_size, void const *update_state_data)
{
	bool updated_object = false;

	match_assert(THIS_FILE, 273, entity);
	match_assert(THIS_FILE, 274, update_mask!=0);

	if (entity->object_index != NONE)
	{
		apply_object_update(entity->object_index, update_mask, update_state_data_size, update_state_data);
		updated_object = true;
	}

	return updated_object;
}

bool c_simulation_object_entity_definition::delete_game_entity(s_simulation_entity *entity)
{
	bool handled_deletion = false;

	match_assert(THIS_FILE, 290, entity);

	if (entity->object_index != NONE)
	{
		object_datum *object = object_get(entity->object_index);
		if (handle_delete_object(entity->object_index))
		{
			match_assert(THIS_FILE, 301, object->object.simulation_entity_index==NONE);
		}
		else
		{
			object_detach_simulation_entity(entity->object_index, entity->entity_index);
			object_delete(entity->object_index);
		}
		entity->object_index = NONE;
		handled_deletion = true;
	}

	return handled_deletion;
}

void c_simulation_object_entity_definition::object_rotate_entity_index(s_simulation_entity const *entity)
{
	match_assert(THIS_FILE, 321, entity);
	match_assert(THIS_FILE, 322, entity->entity_type==entity_type());

	if (entity->object_index != NONE)
	{
		object_rotate_simulation_entity(entity->object_index, entity->entity_index);
	}
}

bool c_simulation_object_entity_definition::promote_entity_to_authority(s_simulation_entity *entity)
{
	bool promoted = false;

	match_assert(THIS_FILE, 340, entity);

	if (entity->object_index != NONE)
	{
		object_datum *object = object_get(entity->object_index);
		match_assert(THIS_FILE, 348, object->object.simulation_entity_index==entity->entity_index);
		promoted = promote_object_to_authority(entity->object_index);
	}

	return promoted;
}

bool c_simulation_object_entity_definition::entity_attached_to_object(s_simulation_entity const *entity)
{
	bool attached = false;

	match_assert(THIS_FILE, 362, entity);

	attached = entity->object_index != NONE && entity->exists_in_gameworld;

	return attached;
}

void c_simulation_object_entity_definition::object_build_creation_data(long object_index, s_simulation_object_creation_data *object_creation_data)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 378, object_creation_data);

	object_creation_data->object_definition_index = object->definition_index;
	object_creation_data->scenario_datum_index = object->object.scenario_datum_index;
	object_creation_data->multiplayer_spawn_monitor_index = object->object.multiplayer_spawn_monitor_index;
	object_creation_data->emblem_info = object->object.emblem_info;
}

bool c_simulation_object_entity_definition::object_build_baseline_state_data(s_simulation_object_creation_data const *object_creation_data, s_simulation_object_state_data *object_baseline_state_data)
{
	bool baseline_valid = false;

	match_assert(THIS_FILE, 395, object_creation_data);
	match_assert(THIS_FILE, 396, object_baseline_state_data);

	if (tag_try_and_get_unsafe(OBJECT_DEFINITION_TAG, object_creation_data->object_definition_index))
	{
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_creation_data->object_definition_index);

		match_assert(THIS_FILE, 401, object_definition);

		object_baseline_state_data->position = *global_origin3d;
		object_baseline_state_data->forward = *global_forward3d;
		object_baseline_state_data->up = *global_up3d;
		object_baseline_state_data->scale = 1.0f;

		if (object_creation_data->scenario_datum_index != NONE)
		{
			e_object_type object_type = (e_object_type)object_definition->object.type;
			object_type_definition *definition = object_type_definition_get(object_type);
			if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
			{
				scenario *scenario = global_scenario_get();
				long scenario_datum_element_size = 0;
				tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
				if (PIN(object_creation_data->scenario_datum_index, 0, scenario_datums->count - 1) == object_creation_data->scenario_datum_index)
				{
					s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, object_creation_data->scenario_datum_index, scenario_datum_element_size);
					object_baseline_state_data->position = scenario_object->object.position;
					vectors3d_from_euler_angles3d(&object_baseline_state_data->forward, &object_baseline_state_data->up, &scenario_object->object.rotation);
					object_baseline_state_data->scale = scenario_object_get_scale(scenario_object);
				}
			}
		}

		object_baseline_state_data->region_count = 1;
		object_baseline_state_data->constraint_count = 0;
		object_baseline_state_data->body_stun_ticks_is_zero = true;
		object_baseline_state_data->shield_stun_ticks_is_zero = true;

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			if (model_definition->damage_info.count > 0)
			{
				s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info);
				if (damage_info->maximum_body_vitality > 0.0f)
				{
					object_baseline_state_data->body_vitality = 1.0f;
				}
				if (damage_info->maximum_shield_vitality > 0.0f)
				{
					object_baseline_state_data->shield_vitality = 1.0f;
				}
				object_baseline_state_data->constraint_count = (byte)damage_info->damage_constraint_infos.count;
				match_assert(THIS_FILE, 461, object_baseline_state_data->constraint_count<=k_object_constraint_count);
			}
			if (model_definition->runtime_regions.count > 0)
			{
				object_baseline_state_data->region_count = (byte)model_definition->runtime_regions.count;
			}
		}

		baseline_valid = true;
	}

	return baseline_valid;
}

bool c_simulation_object_entity_definition::object_setup_placement_data(s_simulation_object_creation_data const *object_creation_data, s_simulation_object_state_data const *object_state_data, unsigned long *initial_update_mask, object_placement_data *placement_data)
{
	bool setup_placement = false;

	match_assert(THIS_FILE, 485, object_creation_data);
	match_assert(THIS_FILE, 486, placement_data);

	if (object_creation_data->scenario_datum_index != NONE)
	{
		/* scenario objects are placed from their scenario datum */
	}
	else
	{
		object_placement_data_new(placement_data, object_creation_data->object_definition_index, NONE, NULL);
		SET_BIT(placement_data->flags, _new_object_exact_placement_bit, true);
		SET_BIT(placement_data->flags, _new_object_disable_automatic_deletion_bit, true);
		placement_data->emblem_info = object_creation_data->emblem_info;

		if (TEST_BIT(*initial_update_mask, _simulation_object_update_position_bit))
		{
			placement_data->position = object_state_data->position;
			SET_BIT(*initial_update_mask, _simulation_object_update_position_bit, false);
		}
		if (TEST_BIT(*initial_update_mask, _simulation_object_update_forward_and_up_bit))
		{
			placement_data->forward = object_state_data->forward;
			placement_data->up = object_state_data->up;
			SET_BIT(*initial_update_mask, _simulation_object_update_forward_and_up_bit, false);
		}
		if (TEST_BIT(*initial_update_mask, _simulation_object_update_scale_bit))
		{
			placement_data->scale = object_state_data->scale;
			SET_BIT(*initial_update_mask, _simulation_object_update_scale_bit, false);
		}
		if (TEST_BIT(*initial_update_mask, _simulation_object_update_translational_velocity_bit))
		{
			placement_data->translational_velocity = object_state_data->translational_velocity;
			SET_BIT(*initial_update_mask, _simulation_object_update_translational_velocity_bit, false);
		}
		if (TEST_BIT(*initial_update_mask, _simulation_object_update_angular_velocity_bit))
		{
			placement_data->angular_velocity = object_state_data->angular_velocity;
			SET_BIT(*initial_update_mask, _simulation_object_update_angular_velocity_bit, false);
		}

		setup_placement = true;
	}

	return setup_placement;
}

long c_simulation_object_entity_definition::object_create_object(s_simulation_object_creation_data const *object_creation_data, s_simulation_object_state_data const *object_state_data, unsigned long *initial_update_mask, object_placement_data *placement_data)
{
	long object_index = NONE;

	match_assert(THIS_FILE, 549, object_creation_data);
	match_assert(THIS_FILE, 550, placement_data);

	if (object_creation_data->scenario_datum_index != NONE)
	{
		object_index = object_create_object_by_scenario_datum_index(object_creation_data);
	}
	else
	{
		object_index = object_new(placement_data);
		match_assert(THIS_FILE, 563, placement_data->definition_index==object_creation_data->object_definition_index);
	}

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object->object.multiplayer_spawn_monitor_index = object_creation_data->multiplayer_spawn_monitor_index;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:objects: object creation failed for %s '%s'", entity_type_name(), tag_name_strip_path(tag_get_name(object_creation_data->object_definition_index))));
	}

	return object_index;
}

unsigned long c_simulation_object_entity_definition::object_handle_update(long object_index, unsigned long update_mask, s_simulation_object_state_data *object_state_data)
{
	object_datum *object = object_get(object_index);
	unsigned long valid_update_mask = 0;

	match_assert(THIS_FILE, 591, (update_mask & ~MASK(k_simulation_object_update_flag_count))==0);
	match_assert(THIS_FILE, 592, object_state_data);

	if (TEST_BIT(update_mask, _simulation_object_update_dead_bit))
	{
		if (object_state_data->dead != object->object.damage_flags.test(_object_dead_bit))
		{
			object_state_data->dead = object->object.damage_flags.test(_object_dead_bit);
			SET_BIT(valid_update_mask, _simulation_object_update_dead_bit, true);
		}
	}

	if (object->object.parent_object_index == NONE)
	{
		if (TEST_BIT(update_mask, _simulation_object_update_position_bit))
		{
			structure_bsp *bsp = global_structure_bsp_get();
			real_point3d pinned_position;

			pinned_position.x = PIN(object->object.relative_position.x, bsp->world_bounds.x0, bsp->world_bounds.x1);
			pinned_position.y = PIN(object->object.relative_position.y, bsp->world_bounds.y0, bsp->world_bounds.y1);
			pinned_position.z = PIN(object->object.relative_position.z, bsp->world_bounds.z0, bsp->world_bounds.z1);
			if (!realcmp(object_state_data->position.x, pinned_position.x) ||
				!realcmp(object_state_data->position.y, pinned_position.y) ||
				!realcmp(object_state_data->position.z, pinned_position.z))
			{
				object_state_data->position = pinned_position;
				SET_BIT(valid_update_mask, _simulation_object_update_position_bit, true);
			}
		}

		if (TEST_BIT(update_mask, _simulation_object_update_forward_and_up_bit))
		{
			if (!realcmp(object_state_data->forward.i, object->object.forward.i) ||
				!realcmp(object_state_data->forward.j, object->object.forward.j) ||
				!realcmp(object_state_data->forward.k, object->object.forward.k) ||
				!realcmp(object_state_data->up.i, object->object.up.i) ||
				!realcmp(object_state_data->up.j, object->object.up.j) ||
				!realcmp(object_state_data->up.k, object->object.up.k))
			{
				object_state_data->forward = object->object.forward;
				object_state_data->up = object->object.up;
				SET_BIT(valid_update_mask, _simulation_object_update_forward_and_up_bit, true);
			}
		}
	}

	if (TEST_BIT(update_mask, _simulation_object_update_scale_bit))
	{
		real pinned_scale = PIN(object->object.scale, 0.0f, k_object_scale_maximum);
		if (object_state_data->scale != pinned_scale)
		{
			object_state_data->scale = pinned_scale;
			SET_BIT(valid_update_mask, _simulation_object_update_scale_bit, true);
		}
	}

	if (TEST_BIT(update_mask, _simulation_object_update_translational_velocity_bit))
	{
		real_vector3d pinned_velocity = object->object.translational_velocity;
		limit3d(&pinned_velocity, k_object_translational_velocity_magnitude_maximum);
		if (!realcmp(object_state_data->translational_velocity.i, pinned_velocity.i) ||
			!realcmp(object_state_data->translational_velocity.j, pinned_velocity.j) ||
			!realcmp(object_state_data->translational_velocity.k, pinned_velocity.k))
		{
			object_state_data->translational_velocity = pinned_velocity;
			SET_BIT(valid_update_mask, _simulation_object_update_translational_velocity_bit, true);
		}
	}

	if (TEST_BIT(update_mask, _simulation_object_update_angular_velocity_bit))
	{
		real_vector3d pinned_angular_velocity = object->object.angular_velocity;
		limit3d(&pinned_angular_velocity, k_object_angular_velocity_magnitude_maximum);
		if (!realcmp(object_state_data->angular_velocity.i, pinned_angular_velocity.i) ||
			!realcmp(object_state_data->angular_velocity.j, pinned_angular_velocity.j) ||
			!realcmp(object_state_data->angular_velocity.k, pinned_angular_velocity.k))
		{
			object_state_data->angular_velocity = pinned_angular_velocity;
			SET_BIT(valid_update_mask, _simulation_object_update_angular_velocity_bit, true);
		}
	}

	if (TEST_BIT(update_mask, _simulation_object_update_body_vitality_bit))
	{
		real pinned_body_vitality = PIN(object->object.body_vitality, k_object_body_vitality_minimum, k_object_body_vitality_maximum);
		bool body_stun_ticks_is_zero = object->object.body_stun_ticks == 0;
		if (object_state_data->body_vitality != pinned_body_vitality || object_state_data->body_stun_ticks_is_zero != body_stun_ticks_is_zero)
		{
			object_state_data->body_vitality = pinned_body_vitality;
			object_state_data->body_stun_ticks_is_zero = body_stun_ticks_is_zero;
			SET_BIT(valid_update_mask, _simulation_object_update_body_vitality_bit, true);
		}
	}

	if (TEST_BIT(update_mask, _simulation_object_update_shield_vitality_bit))
	{
		real pinned_shield_vitality = PIN(object->object.shield_vitality, k_object_shield_vitality_minimum, k_object_shield_vitality_maximum);
		bool shield_stun_ticks_is_zero = object->object.shield_stun_ticks == 0;
		if (object_state_data->shield_vitality != pinned_shield_vitality || object_state_data->shield_stun_ticks_is_zero != shield_stun_ticks_is_zero)
		{
			object_state_data->shield_vitality = pinned_shield_vitality;
			object_state_data->shield_stun_ticks_is_zero = shield_stun_ticks_is_zero;
			SET_BIT(valid_update_mask, _simulation_object_update_shield_vitality_bit, true);
		}
	}

	if (TEST_BIT(update_mask, _simulation_object_update_region_state_bit))
	{
		object_region_information *region_information = NULL;
		long region_count = 0;

		object_get_region_information(object_index, &region_count, NULL, NULL, &region_information);
		if (object_state_data->region_count != region_count)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: object 0x%08X region count mismatch %d->%d", object_index, object_state_data->region_count, region_count));
		}
		else
		{
			long region_index = 0;
			for (region_index = 0; region_index < region_count; region_index++)
			{
				if (object_state_data->region_state[region_index] != region_information[region_index].region_state)
				{
					object_state_data->region_state[region_index] = region_information[region_index].region_state;
					SET_BIT(valid_update_mask, _simulation_object_update_region_state_bit, true);
				}
			}
		}
	}

	if (TEST_BIT(update_mask, _simulation_object_update_constraints_bit))
	{
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

		match_assert(THIS_FILE, 745, object_definition);

		long constraint_count = 0;

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			if (model_definition->damage_info.count > 0)
			{
				s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info);
				constraint_count = damage_info->damage_constraint_infos.count;
			}
		}

		if (object_state_data->constraint_count != constraint_count)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: object 0x%08X constraint_count count mismatch %d->%d", object_index, object_state_data->constraint_count, constraint_count));
		}
		else
		{
			if (object_state_data->destroyed_constraints != object->object.destroyed_constraints || object_state_data->loosened_constraints != object->object.loosened_constraints)
			{
				object_state_data->destroyed_constraints |= object->object.destroyed_constraints;
				object_state_data->loosened_constraints |= object->object.loosened_constraints;
				SET_BIT(valid_update_mask, _simulation_object_update_constraints_bit, true);
			}
		}
	}

	return valid_update_mask;
}

void c_simulation_object_entity_definition::object_apply_update(long object_index, unsigned long update_mask, s_simulation_object_state_data const *object_state_data)
{
	match_assert(THIS_FILE, 786, update_mask!=0);
	match_assert(THIS_FILE, 787, (update_mask & ~MASK(k_simulation_object_update_flag_count))==0);
	match_assert(THIS_FILE, 788, object_state_data);

	if (TEST_BIT(update_mask, _simulation_object_update_dead_bit) && object_state_data->dead)
	{
		object_cause_fatal_damage_aftermath(object_index);
	}

	if (TEST_BIT(update_mask, _simulation_object_update_position_bit) ||
		TEST_BIT(update_mask, _simulation_object_update_forward_and_up_bit) ||
		TEST_BIT(update_mask, _simulation_object_update_translational_velocity_bit) ||
		TEST_BIT(update_mask, _simulation_object_update_angular_velocity_bit))
	{
		object_datum *object = object_get(object_index);
		if (object->object.parent_object_index == NONE)
		{
			real_point3d const *position = NULL;
			real_vector3d const *forward = NULL;
			real_vector3d const *up = NULL;
			real_vector3d const *translational_velocity = NULL;
			real_vector3d const *angular_velocity = NULL;

			if (TEST_BIT(update_mask, _simulation_object_update_position_bit))
			{
				position = &object_state_data->position;
				if (TEST_BIT(_object_mask_item, object_get_type(object_index)))
				{
					item_datum *item = item_get(object_index);
					item->item.flags.set(_item_on_object_bit, false);
				}
			}
			if (TEST_BIT(update_mask, _simulation_object_update_forward_and_up_bit))
			{
				forward = &object_state_data->forward;
				up = &object_state_data->up;
			}
			if (TEST_BIT(update_mask, _simulation_object_update_translational_velocity_bit))
			{
				translational_velocity = &object_state_data->translational_velocity;
			}
			if (TEST_BIT(update_mask, _simulation_object_update_angular_velocity_bit))
			{
				angular_velocity = &object_state_data->angular_velocity;
			}

			long update_context = simulation_query_local_predictive_control(object_index, _simulation_query_control_motion) ? _position_update_context_correction : _position_update_context_authoritative;
			long update_result = simulation_evaluate_position_update(object_index, update_context, position, forward, up, translational_velocity, angular_velocity);
			simulation_apply_position_update(object_index, update_context, update_result, position, forward, up, translational_velocity, angular_velocity);
		}
	}

	if (TEST_BIT(update_mask, _simulation_object_update_scale_bit))
	{
		object_set_scale(object_index, object_state_data->scale, 0.0f);
	}

	if (TEST_BIT(update_mask, _simulation_object_update_body_vitality_bit))
	{
		object_set_body_vitality(object_index, object_state_data->body_vitality, !object_state_data->body_stun_ticks_is_zero);
	}

	if (TEST_BIT(update_mask, _simulation_object_update_shield_vitality_bit))
	{
		object_set_shield_vitality(object_index, object_state_data->shield_vitality, !object_state_data->shield_stun_ticks_is_zero);
	}

	if (TEST_BIT(update_mask, _simulation_object_update_region_state_bit))
	{
		long region_count = 0;

		object_get_region_information(object_index, &region_count, NULL, NULL, NULL);
		if (region_count != object_state_data->region_count)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: object_set_region_state object 0x%08X region count mismatch %d->%d", object_index, object_state_data->region_count, region_count));
		}
		else
		{
			object_set_region_state(object_index, object_state_data->region_count, object_state_data->region_state);
		}
	}

	if (TEST_BIT(update_mask, _simulation_object_update_constraints_bit))
	{
		object_datum *object = object_get(object_index);
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

		match_assert(THIS_FILE, 892, object_definition);

		long constraint_count = 0;

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			if (model_definition->damage_info.count > 0)
			{
				s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info);
				constraint_count = damage_info->damage_constraint_infos.count;
			}
		}

		if (object_state_data->constraint_count != constraint_count)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: object 0x%08X updated constraint_count count mismatch %d->%d", object_index, object_state_data->constraint_count, constraint_count));
		}
		else
		{
			if (object_state_data->destroyed_constraints != 0 || object_state_data->loosened_constraints != 0)
			{
				object_damage_constraints(object_index, object_state_data->destroyed_constraints, object_state_data->loosened_constraints);
				object_set_at_rest(object_index, false);
			}
		}
	}
}

long c_simulation_object_entity_definition::object_creation_required_bits()
{
	long required_bits = 92;
	required_bits += simulation_definition_index_bits();
	return required_bits;
}

void c_simulation_object_entity_definition::object_creation_encode(s_simulation_object_creation_data const *object_creation_data, c_bitstream *packet)
{
	match_assert(THIS_FILE, 950, object_creation_data);
	match_assert(THIS_FILE, 951, packet);

	packet->push_structure("object-creation", NONE, 0);
	simulation_definition_index_encode("object-definition-index", packet, object_creation_data->object_definition_index);
	packet->write_bool("object-scenario-datum-index-exists", object_creation_data->scenario_datum_index != NONE);
	if (object_creation_data->scenario_datum_index != NONE)
	{
		packet->write_integer("object-scenario-datum-index", object_creation_data->scenario_datum_index, 13);
	}
	packet->write_integer("multiplayer-spawn-monitor-index", object_creation_data->multiplayer_spawn_monitor_index + 1, 7);
	if (object_creation_data->emblem_info.foreground_emblem_index == 0 &&
		object_creation_data->emblem_info.background_emblem_index == 0 &&
		object_creation_data->emblem_info.flags.get_unsafe() == 0)
	{
		packet->write_bool("emblem-info-exists", false);
	}
	else
	{
		packet->write_bool("emblem-info-exists", true);
		packet->write_integer("emblem-info-foreground-index", object_creation_data->emblem_info.foreground_emblem_index, 6);
		packet->write_integer("emblem-info-background-index", object_creation_data->emblem_info.background_emblem_index, 6);
		packet->write_integer("emblem-info-flags", object_creation_data->emblem_info.flags.get_unsafe(), 4);
	}
	packet->pop_structure("object-creation", NONE);
}

bool c_simulation_object_entity_definition::object_creation_decode(s_simulation_object_creation_data *object_creation_data, c_bitstream *packet)
{
	match_assert(THIS_FILE, 996, object_creation_data);
	match_assert(THIS_FILE, 997, packet);

	packet->push_structure("object-creation", NONE, 0);
	object_creation_data->object_definition_index = simulation_definition_index_decode("object-definition-index", packet);
	if (packet->read_bool("object-scenario-datum-index-exists"))
	{
		object_creation_data->scenario_datum_index = packet->read_integer("object-scenario-datum-index", 13);
	}
	else
	{
		object_creation_data->scenario_datum_index = NONE;
	}
	object_creation_data->multiplayer_spawn_monitor_index = (char)(packet->read_integer("multiplayer-spawn-monitor-index", 7) - 1);
	if (packet->read_bool("emblem-info-exists"))
	{
		object_creation_data->emblem_info.foreground_emblem_index = (byte)packet->read_integer("emblem-info-foreground-index", 6);
		object_creation_data->emblem_info.background_emblem_index = (byte)packet->read_integer("emblem-info-background-index", 6);
		object_creation_data->emblem_info.flags.set_unsafe((byte)packet->read_integer("emblem-info-flags", 4));
	}
	else
	{
		object_creation_data->emblem_info.foreground_emblem_index = 0;
		object_creation_data->emblem_info.background_emblem_index = 0;
		object_creation_data->emblem_info.flags.set_unsafe(0);
	}
	packet->pop_structure("object-creation", NONE);

	bool decode_success = !packet->overflowed();
	decode_success = decode_success && object_creation_data->object_definition_index != NONE;
	if (object_creation_data->multiplayer_spawn_monitor_index != NONE)
	{
		decode_success = decode_success && object_creation_data->multiplayer_spawn_monitor_index >= 0 && object_creation_data->multiplayer_spawn_monitor_index < game_engine_get_spawn_monitor_count();
	}

	return decode_success;
}

bool c_simulation_object_entity_definition::object_creation_compare(s_simulation_object_creation_data *object_creation_data_a, s_simulation_object_creation_data *object_creation_data_b)
{
	return true;
}

void c_simulation_object_entity_definition::object_calculate_update_requirements(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *out_minimum_required_bits)
{
	long minimum_required_bits = LONG_MAX;
	unsigned long update_mask = update_data->update_mask;

	if (TEST_BIT(update_mask, _simulation_object_update_position_bit))
	{
		long required_bits = 58;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_forward_and_up_bit))
	{
		long required_bits = 31;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_scale_bit))
	{
		long required_bits = 17;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_translational_velocity_bit) || TEST_BIT(update_mask, _simulation_object_update_angular_velocity_bit))
	{
		long required_bits = 33;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_body_vitality_bit))
	{
		long required_bits = 19;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_shield_vitality_bit))
	{
		long required_bits = 19;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_dead_bit))
	{
		long required_bits = 11;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_region_state_bit))
	{
		long required_bits = 14;
		required_bits += k_object_region_state_size_bits * MAXIMUM_REGIONS_PER_MODEL;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_constraints_bit))
	{
		long required_bits = 15;
		required_bits += 2 * k_object_constraint_count;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	if (minimum_required_bits == LONG_MAX)
	{
		minimum_required_bits = 0;
	}

	*out_minimum_required_bits = minimum_required_bits;
}

void c_simulation_object_entity_definition::object_write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer)
{
	csstrnzcpy(buffer, "", buffer_length);

	long object_index = entity->object_index;
	unsigned long update_mask = update_data->update_mask;
	if (object_index != NONE)
	{
		object_datum *object = (object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_all);
		if (object)
		{
			csstrnzcat(buffer, tag_name_strip_path(tag_get_name(object->definition_index)), buffer_length);
			csstrnzcat(buffer, ":", buffer_length);
		}
	}

	if (TEST_BIT(update_mask, _simulation_object_update_dead_bit))
	{
		csstrnzcat(buffer, "dead:", buffer_length);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_position_bit))
	{
		csstrnzcat(buffer, "position:", buffer_length);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_forward_and_up_bit))
	{
		csstrnzcat(buffer, "axes:", buffer_length);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_scale_bit))
	{
		csstrnzcat(buffer, "scale:", buffer_length);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_translational_velocity_bit))
	{
		csstrnzcat(buffer, "translational-velocity:", buffer_length);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_angular_velocity_bit))
	{
		csstrnzcat(buffer, "angular-velocity:", buffer_length);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_body_vitality_bit))
	{
		csstrnzcat(buffer, "body-vitality:", buffer_length);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_shield_vitality_bit))
	{
		csstrnzcat(buffer, "shield-vitality:", buffer_length);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_region_state_bit))
	{
		csstrnzcat(buffer, "region-state:", buffer_length);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_constraints_bit))
	{
		csstrnzcat(buffer, "rconstraints:", buffer_length);
	}
}

bool c_simulation_object_entity_definition::object_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, s_simulation_object_state_data const *object_state_data, c_bitstream *packet, long must_leave_space_bits, bool ensure_position_update_quantization_inside_bsp)
{
	c_entity_update_encode_helper update;
	bool wrote_update = false;

	match_assert(THIS_FILE, 1224, (update_mask & ~MASK(k_simulation_object_update_flag_count))==0);
	match_assert(THIS_FILE, 1225, update_mask_written);
	match_assert(THIS_FILE, 1226, (*update_mask_written & MASK(k_simulation_object_update_flag_count))==0);
	match_assert(THIS_FILE, 1227, packet);

	packet->push_structure("object-update", NONE, 0);
	if (update.make_room_for_update(packet, must_leave_space_bits, 0, k_simulation_object_update_flag_count, update_mask))
	{
		if (update.write_component_header(_simulation_object_update_dead_bit, "dead-exists"))
		{
			packet->write_bool("dead", object_state_data->dead);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_object_update_position_bit, "position-exists"))
		{
			bool position_inside_bsp = initial_update || ensure_position_update_quantization_inside_bsp;
			simulation_write_quantized_position(packet, &object_state_data->position, 16, position_inside_bsp);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_object_update_forward_and_up_bit, "forward-and-up-exists"))
		{
			packet->write_axes("forward-and-up", &object_state_data->forward, &object_state_data->up);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_object_update_scale_bit, "scale-exists"))
		{
			packet->write_quantized_real("scale", object_state_data->scale, 0.0f, k_object_scale_maximum, 7, false);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_object_update_translational_velocity_bit, "translational-velocity-exists"))
		{
			packet->write_vector("translational-velocity", &object_state_data->translational_velocity, k_object_translational_velocity_magnitude_minimum, k_object_translational_velocity_magnitude_maximum, 10);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_object_update_angular_velocity_bit, "angular-velocity-exists"))
		{
			packet->write_vector("angular-velocity", &object_state_data->angular_velocity, k_object_angular_velocity_magnitude_minimum, k_object_angular_velocity_magnitude_maximum, 8);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_object_update_body_vitality_bit, "body-vitality-exists"))
		{
			packet->write_quantized_real("body-vitality", object_state_data->body_vitality, k_object_body_vitality_minimum, k_object_body_vitality_maximum, 8, true);
			packet->write_bool("body-stun-ticks-is-zero", object_state_data->body_stun_ticks_is_zero);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_object_update_shield_vitality_bit, "shield-vitality-exists"))
		{
			packet->write_quantized_real("shield-vitality", object_state_data->shield_vitality, k_object_shield_vitality_minimum, k_object_shield_vitality_maximum, 8, true);
			packet->write_bool("shield-stun-ticks-is-zero", object_state_data->shield_stun_ticks_is_zero);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_object_update_region_state_bit, "region-state-exists"))
		{
			packet->write_integer("region-count", object_state_data->region_count, 4);
			for (long region_index = 0; region_index < MAXIMUM_REGIONS_PER_MODEL; region_index++)
			{
				packet->write_integer("region-state", object_state_data->region_state[region_index], k_object_region_state_size_bits);
			}
		}
		update.finish_component();

		if (update.write_component_header(_simulation_object_update_constraints_bit, "constraint-state-exists"))
		{
			match_assert(THIS_FILE, 1321, object_state_data->constraint_count>=0 && object_state_data->constraint_count<=k_object_constraint_count);
			packet->write_integer("constraint-count", object_state_data->constraint_count, k_object_constraint_count_bit_count);
			if (object_state_data->constraint_count > 0)
			{
				packet->write_integer("destroyed-constraints", object_state_data->destroyed_constraints, object_state_data->constraint_count);
				packet->write_integer("loosened-constraints", object_state_data->loosened_constraints, object_state_data->constraint_count);
			}
		}
		update.finish_component();

		update.finish_update(update_mask_written);
		wrote_update = true;
	}
	packet->pop_structure("object-update", NONE);

	return wrote_update;
}

bool c_simulation_object_entity_definition::object_update_decode(bool initial_update, unsigned long *update_mask, s_simulation_object_state_data *object_state_data, c_bitstream *packet)
{
	bool decode_success = true;

	match_assert(THIS_FILE, 1350, update_mask);
	match_assert(THIS_FILE, 1351, object_state_data);
	match_assert(THIS_FILE, 1352, packet);
	match_assert(THIS_FILE, 1353, (*update_mask & MASK(k_simulation_object_update_flag_count))==0);

	packet->push_structure("object-update", NONE, 0);

	if (packet->read_bool("dead-exists"))
	{
		object_state_data->dead = packet->read_bool("dead");
		SET_BIT(*update_mask, _simulation_object_update_dead_bit, true);
	}

	if (packet->read_bool("position-exists"))
	{
		simulation_read_quantized_position(packet, &object_state_data->position, 16);
		SET_BIT(*update_mask, _simulation_object_update_position_bit, true);
		decode_success = decode_success && valid_real_point3d(&object_state_data->position);
		if (!decode_success)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: failed to decode object position"));
		}
	}

	if (packet->read_bool("forward-and-up-exists"))
	{
		packet->read_axes("forward-and-up", &object_state_data->forward, &object_state_data->up);
		SET_BIT(*update_mask, _simulation_object_update_forward_and_up_bit, true);
		decode_success = decode_success && valid_real_vector3d_axes2(&object_state_data->forward, &object_state_data->up);
		if (!decode_success)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: failed to decode object forward/up"));
		}
	}

	if (packet->read_bool("scale-exists"))
	{
		object_state_data->scale = packet->read_quantized_real("scale", 0.0f, k_object_scale_maximum, 7, false);
		SET_BIT(*update_mask, _simulation_object_update_scale_bit, true);
		decode_success = decode_success && valid_real(object_state_data->scale);
		if (!decode_success)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: failed to decode object scale"));
		}
	}

	if (packet->read_bool("translational-velocity-exists"))
	{
		packet->read_vector("translational-velocity", &object_state_data->translational_velocity, k_object_translational_velocity_magnitude_minimum, k_object_translational_velocity_magnitude_maximum, 10);
		SET_BIT(*update_mask, _simulation_object_update_translational_velocity_bit, true);
		decode_success = decode_success && valid_real_vector3d(&object_state_data->translational_velocity);
		if (!decode_success)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: failed to decode translational velocity"));
		}
	}

	if (packet->read_bool("angular-velocity-exists"))
	{
		packet->read_vector("angular-velocity", &object_state_data->angular_velocity, k_object_angular_velocity_magnitude_minimum, k_object_angular_velocity_magnitude_maximum, 8);
		SET_BIT(*update_mask, _simulation_object_update_angular_velocity_bit, true);
		decode_success = decode_success && valid_real_vector3d(&object_state_data->angular_velocity);
		if (!decode_success)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: failed to decode angular velocity"));
		}
	}

	if (packet->read_bool("body-vitality-exists"))
	{
		object_state_data->body_vitality = packet->read_quantized_real("body-vitality", k_object_body_vitality_minimum, k_object_body_vitality_maximum, 8, true);
		object_state_data->body_stun_ticks_is_zero = packet->read_bool("body-stun-ticks-is-zero");
		SET_BIT(*update_mask, _simulation_object_update_body_vitality_bit, true);
		decode_success = decode_success && valid_real(object_state_data->body_vitality);
		if (!decode_success)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: failed to decode body vitality"));
		}
	}

	if (packet->read_bool("shield-vitality-exists"))
	{
		object_state_data->shield_vitality = packet->read_quantized_real("shield-vitality", k_object_shield_vitality_minimum, k_object_shield_vitality_maximum, 8, true);
		object_state_data->shield_stun_ticks_is_zero = packet->read_bool("shield-stun-ticks-is-zero");
		SET_BIT(*update_mask, _simulation_object_update_shield_vitality_bit, true);
		decode_success = decode_success && valid_real(object_state_data->shield_vitality);
		if (!decode_success)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: failed to decode shield vitality"));
		}
	}

	if (packet->read_bool("region-state-exists"))
	{
		object_state_data->region_count = (byte)packet->read_integer("region-count", 4);
		decode_success = decode_success && object_state_data->region_count <= MAXIMUM_REGIONS_PER_MODEL;
		for (long region_index = 0; region_index < MAXIMUM_REGIONS_PER_MODEL; region_index++)
		{
			object_state_data->region_state[region_index] = (byte)packet->read_integer("region-state", k_object_region_state_size_bits);
			decode_success = decode_success && object_state_data->region_state[region_index] < k_maximum_number_of_model_states;
			if (!decode_success)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: failed to decode region state"));
			}
		}
		SET_BIT(*update_mask, _simulation_object_update_region_state_bit, true);
	}

	if (packet->read_bool("constraint-state-exists"))
	{
		object_state_data->constraint_count = (byte)packet->read_integer("constraint-count", k_object_constraint_count_bit_count);
		decode_success = decode_success && object_state_data->constraint_count <= k_object_constraint_count;
		if (!decode_success)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: failed to constraint cound"));
		}
		if (object_state_data->constraint_count > 0)
		{
			object_state_data->destroyed_constraints = (word)packet->read_integer("destroyed-constraints", object_state_data->constraint_count);
			object_state_data->loosened_constraints = (word)packet->read_integer("loosened-constraints", object_state_data->constraint_count);
		}
		SET_BIT(*update_mask, _simulation_object_update_constraints_bit, true);
	}

	packet->pop_structure("object-update", NONE);

	decode_success = decode_success && !packet->overflowed();
	if (!decode_success)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:objects: packet overflowed!"));
	}

	return decode_success;
}

bool c_simulation_object_entity_definition::object_state_compare(s_simulation_object_state_data *object_state_data_a, s_simulation_object_state_data *object_state_data_b)
{
	bool result = true;

	result = result && simulation_compare_quantized_positions(&object_state_data_a->position, &object_state_data_b->position, 16);
	object_state_data_a->position = object_state_data_b->position = *global_origin3d;

	result = result && c_bitstream::compare_axes(&object_state_data_a->forward, &object_state_data_a->up, &object_state_data_b->forward, &object_state_data_b->up);
	object_state_data_a->forward = object_state_data_b->forward = *global_zero_vector3d;
	object_state_data_a->up = object_state_data_b->up = *global_zero_vector3d;

	result = result && c_bitstream::compare_quantized_reals(object_state_data_a->scale, object_state_data_b->scale, 0.0f, k_object_scale_maximum, 7, false, false);
	object_state_data_a->scale = object_state_data_b->scale = 0.0f;

	result = result && c_bitstream::compare_vectors(&object_state_data_a->translational_velocity, &object_state_data_b->translational_velocity, k_object_translational_velocity_magnitude_minimum, k_object_translational_velocity_magnitude_maximum, 10);
	object_state_data_a->translational_velocity = object_state_data_b->translational_velocity = *global_zero_vector3d;

	result = result && c_bitstream::compare_vectors(&object_state_data_a->angular_velocity, &object_state_data_b->angular_velocity, k_object_angular_velocity_magnitude_minimum, k_object_angular_velocity_magnitude_maximum, 8);
	object_state_data_a->angular_velocity = object_state_data_b->angular_velocity = *global_zero_vector3d;

	result = result && c_bitstream::compare_quantized_reals(object_state_data_a->body_vitality, object_state_data_b->body_vitality, k_object_body_vitality_minimum, k_object_body_vitality_maximum, 8, true, false);
	object_state_data_a->body_vitality = object_state_data_b->body_vitality = 0.0f;

	result = result && c_bitstream::compare_quantized_reals(object_state_data_a->shield_vitality, object_state_data_b->shield_vitality, k_object_shield_vitality_minimum, k_object_shield_vitality_maximum, 8, true, false);
	object_state_data_a->shield_vitality = object_state_data_b->shield_vitality = 0.0f;

	csmemset(&object_state_data_a->interpolation_data, 0, sizeof(object_state_data_a->interpolation_data));
	csmemset(&object_state_data_b->interpolation_data, 0, sizeof(object_state_data_b->interpolation_data));

	return result;
}

long c_simulation_object_entity_definition::object_create_object_by_scenario_datum_index(s_simulation_object_creation_data const *object_creation_data)
{
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_creation_data->object_definition_index);

	match_assert(THIS_FILE, 1600, object_definition);

	e_object_type object_type = (e_object_type)object_definition->object.type;
	object_type_definition *definition = object_type_definition_get(object_type);
	long object_index = NONE;

	if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
	{
		scenario *scenario = global_scenario_get();
		long scenario_datum_element_size = 0;
		tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
		if (PIN(object_creation_data->scenario_datum_index, 0, scenario_datums->count - 1) != object_creation_data->scenario_datum_index)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:objects: invalid scenario datum index [0x%08X] , object creation failed for '%s'", object_creation_data->scenario_datum_index, tag_name_strip_path(tag_get_name(object_creation_data->object_definition_index))));
		}
		else
		{
			s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, object_creation_data->scenario_datum_index, scenario_datum_element_size);
			long old_object_index = scenario_object->object.object_identifier.find_object_index();
			if (old_object_index != NONE)
			{
				simulation_action_object_detach_from_entity_and_delete(old_object_index);
			}

			tag_block *palette = scenario_get_object_type_scenario_palette(scenario, object_type);
			if (scenario_object->header.palette_entry_index == NONE || PIN(scenario_object->header.palette_entry_index, 0, palette->count - 1) != scenario_object->header.palette_entry_index)
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:objects: attempted to create an object by scenario datum index [0x%08X] with an out of range palette entry index [0x%08X] (%s)", object_creation_data->scenario_datum_index, scenario_object->header.palette_entry_index, tag_name_strip_path(tag_get_name(object_creation_data->object_definition_index))));
			}
			else
			{
				scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(palette, scenario_object->header.palette_entry_index, scenario_object_palette_entry);
				if (palette_entry->reference.index != object_creation_data->object_definition_index)
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:objects: attempted to create an object by scenario datum index [0x%08X] that had a palette reference mismatch [0x%08X]->[0x%08X] (%s)", object_creation_data->scenario_datum_index, palette_entry->reference.index, object_creation_data->object_definition_index, tag_name_strip_path(tag_get_name(object_creation_data->object_definition_index))));
				}
				else
				{
					object_index = object_new_from_scenario_bypass_simulation_object_placement_test(object_type, object_creation_data->scenario_datum_index, scenario_object, palette);
				}
			}
		}
	}

	return object_index;
}
