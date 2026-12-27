#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "math/random_math.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_channel.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_event.h"
#include "networking/replication/replication_scheduler.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"

/* ---------- constants */

#undef memset
#undef memcmp

#undef MASK
#define MASK(count) ((long)(FLAG_64(count) - 1))

enum
{
	k_simulation_entity_type_none = NONE,
	k_simulation_entity_creation_block_type = 14,
	k_simulation_entity_state_block_type = 15
};

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_entity_database.cpp"

/* ---------- public code */

void c_simulation_entity_database::destroy()
{
	match_assert(THIS_FILE, 115, m_initialized);
	match_assert(THIS_FILE, 116, m_entity_manager);

	reset();
	m_entity_manager->detach_client(this);
	m_initialized = false;
	m_world = NULL;
	m_entity_manager = NULL;
	m_type_collection = NULL;
}

char const *c_simulation_entity_database::get_entity_type_name(long entity_type) const
{
	match_assert(THIS_FILE, 210, m_initialized);
	match_assert(THIS_FILE, 211, m_type_collection);

	return m_type_collection->get_entity_type_name(entity_type);
}

void c_simulation_entity_database::rotate_entity_index(long *entity_index) const
{
	match_assert(THIS_FILE, 449, m_entity_manager);
	match_assert(THIS_FILE, 450, entity_index);

	if (*entity_index != NONE)
	{
		*entity_index = m_entity_manager->rotate_entity_index(*entity_index);
	}
}

void c_simulation_entity_database::initialize(c_simulation_world *world, c_replication_entity_manager *entity_manager, c_simulation_type_collection *type_collection)
{
	match_assert(THIS_FILE, 35, !m_initialized);
	match_assert(THIS_FILE, 36, world);
	match_assert(THIS_FILE, 37, world->exists());
	match_assert(THIS_FILE, 38, entity_manager);
	match_assert(THIS_FILE, 39, type_collection);

	m_resetting = false;
	m_world = world;
	m_entity_manager = entity_manager;
	m_type_collection = type_collection;
	entity_manager->attach_client(this);
	reset();
	m_initialized = true;
}


void c_simulation_entity_database::debug_render()
{
}

void c_simulation_entity_database::reset()
{
	m_resetting = true;
	if (!m_initialized)
	{
		memset(m_entity_data, 0, sizeof(m_entity_data));
	}
	for (long entity_index = 0; entity_index < k_simulation_entity_database_maximum_entities; entity_index++)
	{
		s_simulation_entity *entity = &m_entity_data[entity_index];
		if (m_initialized)
		{
			if (entity->entity_index != NONE)
			{
				entity_delete_internal(entity->entity_index);
			}
		}
		else
		{
			entity->entity_index = NONE;
			entity->entity_type = NONE;
		}
		match_assert(THIS_FILE, 96, entity->entity_index==NONE);
		match_assert(THIS_FILE, 97, entity->entity_type== k_simulation_entity_type_none);
		match_assert(THIS_FILE, 98, entity->creation_data_size==0);
		match_assert(THIS_FILE, 99, entity->creation_data==NULL);
		match_assert(THIS_FILE, 100, entity->state_data_size==0);
		match_assert(THIS_FILE, 101, entity->state_data==NULL);
	}
	m_resetting = false;
}

void c_simulation_entity_database::process_pending_updates()
{
	match_assert(THIS_FILE, 138, m_initialized);
	match_assert(THIS_FILE, 139, m_world);
	match_assert(THIS_FILE, 140, m_world->is_distributed());
	match_assert(THIS_FILE, 141, m_world->is_authority());

	for (long entity_absolute_index = 0; entity_absolute_index < k_simulation_entity_database_maximum_entities; entity_absolute_index++)
	{
		s_simulation_entity *entity = &m_entity_data[entity_absolute_index];
		if (entity->entity_index != NONE && entity->pending_update_mask != 0)
		{
			if (entity->exists_in_gameworld)
			{
				c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);

				match_assert(THIS_FILE, 155, m_entity_manager);
				match_assert(THIS_FILE, 156, m_entity_manager->is_entity_local(entity->entity_index));
				match_assert(THIS_FILE, 157, !m_entity_manager->is_entity_being_deleted(entity->entity_index));
				match_assert(THIS_FILE, 160, entity_definition!=NULL);
				match_assert(THIS_FILE, 161, entity->state_data_size==entity_definition->state_data_size());

				unsigned long actual_update_mask = entity->pending_update_mask;
				if (entity_definition->build_updated_state_data(entity, &actual_update_mask, entity->state_data_size, entity->state_data))
				{
					actual_update_mask |= entity->force_update_mask;
					match_assert(THIS_FILE, 174, (actual_update_mask & ~MASK(entity_definition->update_flag_count()))==0);
					match_assert(THIS_FILE, 175, (actual_update_mask & entity->pending_update_mask) == actual_update_mask);
					entity_validate_state_data(entity->entity_index);
					if (actual_update_mask != 0)
					{
						m_entity_manager->set_entity_dirty(entity->entity_index, actual_update_mask);
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:entity: process_pending_updates: cannot capture state data for entity [0x%08X] type %d", entity->entity_index, entity->entity_type));
				}
			}
			entity->pending_update_mask = 0;
			entity->force_update_mask = 0;
		}
	}
}

bool c_simulation_entity_database::entity_is_required_to_join(long entity_index) const
{
	s_simulation_entity const *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
	match_assert(THIS_FILE, 284, entity_definition);
	return entity_definition->entity_replication_required_for_view_activation(entity);
}

bool c_simulation_entity_database::entity_is_local(long entity_index) const
{
	match_assert(THIS_FILE, 292, m_entity_manager);
	match_assert(THIS_FILE, 293, m_world->is_distributed());
	return m_entity_manager->is_entity_local(entity_index);
}

long c_simulation_entity_database::entity_create(long entity_type)
{
	long entity_index = NONE;
	long creation_data_size;
	void *creation_data = NULL;
	long state_data_size;
	void *state_data = NULL;

	match_assert(THIS_FILE, 308, m_world);
	match_assert(THIS_FILE, 309, m_entity_manager);
	match_assert(THIS_FILE, 310, m_world->is_distributed());
	match_assert(THIS_FILE, 311, m_world->is_authority());

	if (entity_allocate_creation_data(entity_type, &creation_data_size, &creation_data) &&
		entity_allocate_state_data(entity_type, &state_data_size, &state_data))
	{
		entity_index = m_entity_manager->create_local_entity();
		if (entity_index != NONE)
		{
			entity_create_internal(entity_index, entity_type, creation_data_size, creation_data, state_data_size, state_data);
			creation_data = NULL;
			state_data = NULL;

			NETWORK_EVENT(_network_event_level_status, ("simulation:entity: created entity 0x%08X of type %d", entity_index, entity_type));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:entity: unable to allocate replication instance for new simulation entity (type %d)", entity_type));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:entity: unable to allocate memory for new simulation entity (type %d)", entity_type));
	}

	if (creation_data != NULL)
	{
		network_heap_free_block(THIS_FILE, 349, k_simulation_entity_creation_block_type, creation_data);
	}
	if (state_data != NULL)
	{
		network_heap_free_block(THIS_FILE, 350, k_simulation_entity_state_block_type, state_data);
	}

	return entity_index;
}

void c_simulation_entity_database::entity_delete(long entity_index)
{
	match_assert(THIS_FILE, 400, m_world);
	match_assert(THIS_FILE, 401, m_world->is_distributed());
	match_assert(THIS_FILE, 402, m_world->is_authority());
	match_assert(THIS_FILE, 403, m_entity_manager);
	match_assert(THIS_FILE, 404, m_entity_manager->is_entity_local(entity_index));

	m_entity_manager->delete_local_entity(entity_index);
}

void c_simulation_entity_database::entity_update(long entity_index, unsigned long update_mask, bool force_update)
{
	s_simulation_entity *entity = entity_get(entity_index);

	match_assert(THIS_FILE, 423, update_mask!=0);
	match_assert(THIS_FILE, 424, entity->exists_in_gameworld);
	match_assert(THIS_FILE, 426, m_world);
	match_assert(THIS_FILE, 427, m_world->is_distributed());
	match_assert(THIS_FILE, 428, m_world->is_authority());
	match_assert(THIS_FILE, 429, m_entity_manager);
	match_assert(THIS_FILE, 430, m_entity_manager->is_entity_local(entity_index));
	match_assert(THIS_FILE, 431, !m_entity_manager->is_entity_being_deleted(entity_index));

	entity->pending_update_mask |= update_mask;
	if (force_update)
	{
		entity->force_update_mask |= update_mask;
	}
}

void c_simulation_entity_database::event_reference_add(long entity_index, c_replication_outgoing_event const *event)
{
	s_simulation_entity *entity = entity_get(entity_index);
	long event_type = event->get_type();

#ifdef DEBUG
	{
		c_simulation_event_definition *event_definition = m_type_collection->get_event_definition(event_type);
		match_assert(THIS_FILE, 474, event_definition);
		match_assert(THIS_FILE, 475, event_definition->reference_delays_entity_deletion());
	}
#endif

	match_assert(THIS_FILE, 481, !m_entity_manager->is_entity_being_deleted(entity_index));
	match_assert(THIS_FILE, 483, entity->event_reference_count<CHAR_MAX);

	entity->event_reference_count += 1;

	match_assert(THIS_FILE, 487, event_type>=0 && event_type<=CHAR_MAX);
#ifdef DEBUG
	if (entity->event_reference_debug_type_count < NUMBEROF(entity->event_reference_debug_types))
	{
		entity->event_reference_debug_types[entity->event_reference_debug_type_count] = static_cast<char>(event_type);
		entity->event_reference_debug_type_count++;
	}
#endif
}

void c_simulation_entity_database::event_reference_remove(long entity_index, c_replication_outgoing_event const *event)
{
	long event_type = event->get_type();
	s_simulation_entity *entity = entity_try_and_get(entity_index);

#ifdef DEBUG
	{
		c_simulation_event_definition *event_definition = m_type_collection->get_event_definition(event_type);
		match_assert(THIS_FILE, 510, event_definition);
		match_assert(THIS_FILE, 511, event_definition->reference_delays_entity_deletion());
	}
#endif

	if (entity != NULL)
	{
		match_assert(THIS_FILE, 522, entity->event_reference_count>0);
		entity->event_reference_count -= 1;

#ifdef DEBUG
		for (long debug_reference_index = 0; debug_reference_index < entity->event_reference_debug_type_count; debug_reference_index++)
		{
			if (entity->event_reference_debug_types[debug_reference_index] == event_type)
			{
				if (debug_reference_index < entity->event_reference_debug_type_count - 1)
				{
					entity->event_reference_debug_types[debug_reference_index] = entity->event_reference_debug_types[entity->event_reference_debug_type_count - 1];
				}
				entity->event_reference_debug_type_count--;
				break;
			}
		}
#endif
	}
}

void c_simulation_entity_database::calculate_creation_requirements(long entity_index, unsigned long update_mask, void const *in_telemetry_data, real *priority, long *minimum_required_bits)
{
	s_simulation_entity *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
	s_simulation_view_telemetry_data const *telemetry_data = static_cast<s_simulation_view_telemetry_data const *>(in_telemetry_data);
	unsigned long initial_update_mask;

	match_assert(THIS_FILE, 561, entity_definition);
	match_assert(THIS_FILE, 562, entity->creation_data_size==entity_definition->creation_data_size());
	match_assert(THIS_FILE, 567, entity->pending_update_mask==0);
	match_assert(THIS_FILE, 568, entity->force_update_mask==0);

	if (telemetry_data->joining && !entity_definition->entity_replication_required_for_view_activation(entity) ||
		!entity_definition->entity_can_be_created(entity, telemetry_data))
	{
		*priority = 0.0f;
		*minimum_required_bits = 0;
	}
	else
	{
		*priority = simulation_calculate_entity_creation_priority(entity, telemetry_data, NULL);
		entity_definition->creation_minimum_required_bits(entity, telemetry_data, minimum_required_bits);

		initial_update_mask = entity_definition->initial_update_mask();
		if (initial_update_mask != 0)
		{
			s_entity_update_data update_data;
			long update_minimum_required_bits;

			(*minimum_required_bits)++;
			update_data.update_mask = update_mask & initial_update_mask;
			update_data.update_timestamp = 0;
			update_data.telemetry = telemetry_data;
			entity_definition->update_minimum_required_bits(entity, &update_data, &update_minimum_required_bits);
			*minimum_required_bits += update_minimum_required_bits;
		}
	}
}

void c_simulation_entity_database::write_creation_description_to_string(long entity_index, void const *in_telemetry_data, long buffer_length, char *buffer)
{
	s_simulation_entity *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
	s_simulation_view_telemetry_data const *telemetry_data = static_cast<s_simulation_view_telemetry_data const *>(in_telemetry_data);

	match_assert(THIS_FILE, 618, entity_definition);
	match_assert(THIS_FILE, 619, entity->creation_data_size==entity_definition->creation_data_size());

	entity_definition->write_creation_description_to_string(entity, telemetry_data, buffer_length, buffer);
}

void c_simulation_entity_database::calculate_update_requirements(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *in_telemetry_data, real *priority, long *minimum_required_bits)
{
	s_simulation_entity *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
	s_simulation_view_telemetry_data const *telemetry_data = static_cast<s_simulation_view_telemetry_data const *>(in_telemetry_data);

	match_assert(THIS_FILE, 1041, entity_definition);
	match_assert(THIS_FILE, 1042, entity->state_data_size==entity_definition->state_data_size());
	match_assert(THIS_FILE, 1047, entity->pending_update_mask==0);
	match_assert(THIS_FILE, 1048, entity->force_update_mask==0);

	if (telemetry_data->joining)
	{
		*priority = 0.0f;
		*minimum_required_bits = 0;
	}
	else
	{
		s_entity_update_data update_data;
		update_data.update_mask = update_mask;
		update_data.update_timestamp = update_timestamp;
		update_data.telemetry = telemetry_data;
		entity_definition->update_minimum_required_bits(entity, &update_data, minimum_required_bits);
		*priority = simulation_calculate_entity_update_priority(entity, &update_data, NULL, NULL);
	}
}

void c_simulation_entity_database::write_update_description_to_string(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *in_telemetry_data, long buffer_length, char *buffer)
{
	s_simulation_entity *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);

	match_assert(THIS_FILE, 1085, entity_definition);
	match_assert(THIS_FILE, 1086, entity->state_data_size==entity_definition->state_data_size());

	s_entity_update_data update_data;
	update_data.update_mask = update_mask;
	update_data.update_timestamp = update_timestamp;
	update_data.telemetry = static_cast<s_simulation_view_telemetry_data const *>(in_telemetry_data);
	entity_definition->write_update_description_to_string(entity, &update_data, buffer_length, buffer);
}

void c_simulation_entity_database::calculate_deletion_requirements(long entity_index, void const *in_telemetry_data, real *priority)
{
	s_simulation_entity *entity = entity_get(entity_index);
	if (entity->event_reference_count > 0)
	{
		*priority = 0.0f;
	}
	else
	{
		*priority = 0.85f;
	}
}

void c_simulation_entity_database::notify_entity_collision(long old_entity_index, long entity_index, long entity_type, s_replication_allocation_block const *block)
{
	s_simulation_entity *old_entity = entity_get(old_entity_index);
	c_simulation_entity_definition *old_entity_definition = m_type_collection->get_entity_definition(old_entity->entity_type);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity_type);

	match_assert(THIS_FILE, 1391, ENTITY_INDEX_TO_ABSOLUTE_INDEX(old_entity_index)==ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index));

	if (old_entity_index != entity_index)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:entity: entity collision upon creation, replacing %d/%s/0x%08X with %d/%s/0x%08X",
			old_entity->entity_type, old_entity_definition->entity_type_name(), old_entity_index,
			entity_type, entity_definition->entity_type_name(), entity_index));
	}
	else if (old_entity->entity_type != entity_type)
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:entity: entity types differ upon recreation of %d/%s/[0x%08X]",
			old_entity->entity_type, old_entity_definition->entity_type_name(), old_entity_index,
			entity_type, entity_definition->entity_type_name(), entity_index));
	}
	else
	{
		bool creation_data_differs = false;

		enum { _network_memory_block_simulation_entity_creation = k_simulation_entity_creation_block_type };
		match_assert(THIS_FILE, 1413, block);
		match_assert(THIS_FILE, 1414, block->block_type==_network_memory_block_simulation_entity_creation);
		match_assert(THIS_FILE, 1415, block->block_size==old_entity->creation_data_size);

		if (old_entity->creation_data_size > 0)
		{
			match_assert(THIS_FILE, 1419, block->block_data!=NULL);
			creation_data_differs = memcmp(old_entity->creation_data, block->block_data, old_entity->creation_data_size) != 0;
		}

		if (creation_data_differs)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:entity: entity creation-data differs upon recreation of %d/%s/[0x%08X]",
				old_entity->entity_type, old_entity_definition->entity_type_name(), old_entity_index,
				entity_type, entity_definition->entity_type_name(), entity_index));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, ("simulation:entity: entity duplicate creation of %d/%s/0x%08X",
				old_entity->entity_type, old_entity_definition->entity_type_name(), old_entity_index,
				entity_type, entity_definition->entity_type_name(), entity_index));
		}
	}
}

void c_simulation_entity_database::notify_delete_entity(long entity_index)
{
	s_simulation_entity *entity = entity_get(entity_index);
	match_assert(THIS_FILE, 1459, !entity->exists_in_gameworld);
	entity_delete_internal(entity_index);
}

unsigned long c_simulation_entity_database::generate_current_entity_update_mask(long entity_index)
{
	s_simulation_entity *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
	byte baseline_state_data[k_simulation_entity_maximum_state_data_size];
	long baseline_state_data_size = entity_definition->state_data_size();

	match_assert(THIS_FILE, 1529, baseline_state_data_size<=sizeof(baseline_state_data));
	memset(baseline_state_data, 0, baseline_state_data_size);

	match_assert(THIS_FILE, 1533, entity->creation_data_size==entity_definition->creation_data_size());
	bool baseline_valid = entity_definition->build_baseline_state_data(entity->creation_data_size, entity->creation_data, baseline_state_data_size, baseline_state_data);
	match_assert(THIS_FILE, 1535, baseline_valid);

	unsigned long update_mask = MASK(entity_definition->update_flag_count());
	if (entity_definition->build_updated_state_data(entity, &update_mask, baseline_state_data_size, baseline_state_data))
	{
		// update_mask now holds every flag that differs from the baseline
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:entity: generate_current_entity_update_mask: cannot build state data for entity [0x%08X] type %d", entity_index, entity->entity_type));
		update_mask = 0;
	}

	return update_mask;
}

void c_simulation_entity_database::entity_delete_internal(long entity_index)
{
	s_simulation_entity *entity;
	if (m_resetting)
	{
		long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
		match_assert(THIS_FILE, 1654, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));
		entity = &m_entity_data[absolute_index];
	}
	else
	{
		entity = entity_get(entity_index);
		match_assert(THIS_FILE, 1657, m_entity_manager);
		match_assert(THIS_FILE, 1658, m_entity_manager->is_entity_allocated(entity_index));
		match_assert(THIS_FILE, 1659, m_entity_manager->is_entity_being_deleted(entity_index));
		match_assert(THIS_FILE, 1662, !entity->exists_in_gameworld);
		match_assert(THIS_FILE, 1663, entity->gamestate_index==NONE);
	}

	if (entity->creation_data != NULL)
	{
		network_heap_free_block(THIS_FILE, 1675, k_simulation_entity_creation_block_type, entity->creation_data);
		entity->creation_data = NULL;
		entity->creation_data_size = 0;
	}
	if (entity->state_data != NULL)
	{
		network_heap_free_block(THIS_FILE, 1683, k_simulation_entity_state_block_type, entity->state_data);
		entity->state_data = NULL;
		entity->state_data_size = 0;
	}

	entity->entity_index = NONE;
	entity->entity_type = NONE;
}

s_simulation_entity const *c_simulation_entity_database::entity_get(long entity_index) const
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 221, m_entity_manager);
	match_assert(THIS_FILE, 222, m_entity_manager->is_entity_allocated(entity_index));
	match_assert(THIS_FILE, 223, m_entity_data[absolute_index].entity_index==entity_index);
	return &m_entity_data[absolute_index];
}

s_simulation_entity *c_simulation_entity_database::entity_get(long entity_index)
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 234, m_entity_manager);
	match_assert(THIS_FILE, 235, m_entity_manager->is_entity_allocated(entity_index));
	match_assert(THIS_FILE, 236, m_entity_data[absolute_index].entity_index==entity_index);
	return &m_entity_data[absolute_index];
}

s_simulation_entity const *c_simulation_entity_database::entity_try_and_get(long entity_index) const
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	s_simulation_entity const *entity = NULL;
	if (entity_index != NONE && m_entity_data[absolute_index].entity_index == entity_index)
	{
		entity = entity_get(entity_index);
	}
	return entity;
}

s_simulation_entity *c_simulation_entity_database::entity_try_and_get(long entity_index)
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	s_simulation_entity *entity = NULL;
	if (entity_index != NONE && m_entity_data[absolute_index].entity_index == entity_index)
	{
		entity = entity_get(entity_index);
	}
	return entity;
}

void c_simulation_entity_database::entity_create_internal(long entity_index, long entity_type, long creation_data_size, void *creation_data, long state_data_size, void *state_data)
{
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity_type);

	match_assert(THIS_FILE, 1570, m_entity_manager);
	match_assert(THIS_FILE, 1571, m_entity_manager->is_entity_allocated(entity_index));
	match_assert(THIS_FILE, 1572, entity_definition);
	match_assert(THIS_FILE, 1574, creation_data_size==entity_definition->creation_data_size());
	match_assert(THIS_FILE, 1575, creation_data_size==0 || creation_data!=NULL);
	match_assert(THIS_FILE, 1576, state_data_size==entity_definition->state_data_size());
	match_assert(THIS_FILE, 1577, state_data!=NULL);

	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 1577, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));

	s_simulation_entity *entity = &m_entity_data[absolute_index];
	match_assert(THIS_FILE, 1585, entity->entity_index==NONE);
	match_assert(THIS_FILE, 1586, entity->entity_type==NONE);

	entity->entity_index = entity_index;
	entity->entity_type = entity_type;
	entity->exists_in_gameworld = false;
	entity->gamestate_index = NONE;
	entity->pending_update_mask = 0;
	entity->force_update_mask = 0;
	entity->event_reference_count = 0;
	entity->creation_data_size = creation_data_size;
	entity->creation_data = creation_data;
	entity->state_data_size = state_data_size;
	entity->state_data = state_data;
}
bool c_simulation_entity_database::entity_allocate_creation_data(long entity_type, long *out_creation_data_size, void **out_creation_data) const
{
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity_type);
	void *creation_data = NULL;
	bool success = true;

	match_assert(THIS_FILE, 1860, entity_definition);
	match_assert(THIS_FILE, 1861, out_creation_data_size);
	match_assert(THIS_FILE, 1862, out_creation_data);

	long creation_data_size = entity_definition->creation_data_size();
	match_assert(THIS_FILE, 1865, creation_data_size>=0 && creation_data_size<=k_simulation_entity_maximum_creation_data_size);

	if (creation_data_size > 0)
	{
		creation_data = network_heap_allocate_block(THIS_FILE, 1869, k_simulation_entity_creation_block_type, creation_data_size);
		if (creation_data != NULL)
		{
			memset(creation_data, 0, creation_data_size);
		}
		else
		{
			static c_network_event event;
			if (event.query(_network_event_level_error))
			{
				char heapbuf[1024];
				event.generate("simulation:entity: OUT OF MEMORY allocating creation data for new simulation entity (type %d, [%d] bytes) [%s]", entity_type, creation_data_size, network_heap_describe(heapbuf, sizeof(heapbuf)));
			}
			success = false;
		}
	}

	*out_creation_data_size = creation_data_size;
	*out_creation_data = creation_data;
	return success;
}

bool c_simulation_entity_database::entity_allocate_state_data(long entity_type, long *out_state_data_size, void **out_state_data) const
{
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity_type);
	void *state_data = NULL;
	bool success = true;

	match_assert(THIS_FILE, 1904, entity_definition);
	match_assert(THIS_FILE, 1905, out_state_data_size);
	match_assert(THIS_FILE, 1906, out_state_data);

	long state_data_size = entity_definition->state_data_size();
	match_assert(THIS_FILE, 1909, state_data_size>=0 && state_data_size<=k_simulation_entity_maximum_state_data_size);

	state_data = network_heap_allocate_block(THIS_FILE, 1911, k_simulation_entity_state_block_type, state_data_size);
	if (state_data != NULL)
	{
		memset(state_data, 0, state_data_size);
	}
	else
	{
		static c_network_event event;
		if (event.query(_network_event_level_error))
		{
			char heapbuf[1024];
			event.generate("simulation:entity: OUT OF MEMORY allocating state data for new simulation entity (type %d, [%d] bytes) [%s]", entity_type, state_data_size, network_heap_describe(heapbuf, sizeof(heapbuf)));
		}
		success = false;
	}

	*out_state_data_size = state_data_size;
	*out_state_data = state_data;
	return success;
}
