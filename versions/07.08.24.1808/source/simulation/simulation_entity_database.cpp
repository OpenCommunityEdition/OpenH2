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

#define THIS_FILE "..\\simulation\\simulation_entity_database.cpp"

/* ---------- public code */

void c_simulation_entity_database::initialize(c_simulation_world *world, c_replication_entity_manager *entity_manager, c_simulation_type_collection *type_collection)
{
	match_assert(THIS_FILE, 32, !m_initialized);
	match_assert(THIS_FILE, 33, world);
	match_assert(THIS_FILE, 34, world->exists());
	match_assert(THIS_FILE, 35, entity_manager);
	match_assert(THIS_FILE, 36, type_collection);

	m_resetting = false;
	m_world = world;
	m_entity_manager = entity_manager;
	m_type_collection = type_collection;
	entity_manager->attach_client(this);
	reset();
	m_initialized = true;
}

void c_simulation_entity_database::reset()
{
	m_resetting = true;
	if (!m_initialized)
	{
		csmemset(m_entity_data, 0, sizeof(m_entity_data));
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
		match_assert(THIS_FILE, 93, entity->entity_index==NONE);
		match_assert(THIS_FILE, 94, entity->entity_type==NONE);
		match_assert(THIS_FILE, 95, entity->creation_data_size==0);
		match_assert(THIS_FILE, 96, entity->creation_data==NULL);
		match_assert(THIS_FILE, 97, entity->state_data_size==0);
		match_assert(THIS_FILE, 98, entity->state_data==NULL);
	}
	m_resetting = false;
}

void c_simulation_entity_database::destroy()
{
	match_assert(THIS_FILE, 112, m_initialized);
	match_assert(THIS_FILE, 113, m_entity_manager);

	reset();
	m_entity_manager->detach_client(this);
	m_initialized = false;
	m_world = NULL;
	m_entity_manager = NULL;
	m_type_collection = NULL;
}

void c_simulation_entity_database::process_pending_updates()
{
	match_assert(THIS_FILE, 135, m_initialized);
	match_assert(THIS_FILE, 136, m_world);
	match_assert(THIS_FILE, 137, m_world->is_distributed());
	match_assert(THIS_FILE, 138, m_world->is_authority());

	for (long entity_absolute_index = 0; entity_absolute_index < k_simulation_entity_database_maximum_entities; entity_absolute_index++)
	{
		s_simulation_entity *entity = &m_entity_data[entity_absolute_index];
		if (entity->entity_index != NONE && entity->pending_update_mask != 0)
		{
			if (entity->exists_in_gameworld)
			{
				c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);

				match_assert(THIS_FILE, 152, m_entity_manager);
				match_assert(THIS_FILE, 153, m_entity_manager->is_entity_local(entity->entity_index));
				match_assert(THIS_FILE, 154, !m_entity_manager->is_entity_being_deleted(entity->entity_index));
				match_assert(THIS_FILE, 157, entity_definition!=NULL);
				match_assert(THIS_FILE, 158, entity->state_data_size==entity_definition->state_data_size());

				unsigned long actual_update_mask = entity->pending_update_mask;
				if (entity_definition->build_updated_state_data(entity, &actual_update_mask, entity->state_data_size, entity->state_data))
				{
					actual_update_mask |= entity->force_update_mask;
					match_assert(THIS_FILE, 171, (actual_update_mask & ~MASK(entity_definition->update_flag_count()))==0);
					match_assert(THIS_FILE, 172, (actual_update_mask & entity->pending_update_mask) == actual_update_mask);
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

char const *c_simulation_entity_database::get_entity_type_name(long entity_type) const
{
	match_assert(THIS_FILE, 207, m_initialized);
	match_assert(THIS_FILE, 208, m_type_collection);

	return m_type_collection->get_entity_type_name(entity_type);
}

s_simulation_entity const *c_simulation_entity_database::entity_get(long entity_index) const
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 218, m_entity_manager);
	match_assert(THIS_FILE, 219, m_entity_manager->is_entity_allocated(entity_index));
	match_assert(THIS_FILE, 220, m_entity_data[absolute_index].entity_index==entity_index);
	return &m_entity_data[absolute_index];
}

s_simulation_entity *c_simulation_entity_database::entity_get(long entity_index)
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 231, m_entity_manager);
	match_assert(THIS_FILE, 232, m_entity_manager->is_entity_allocated(entity_index));
	match_assert(THIS_FILE, 233, m_entity_data[absolute_index].entity_index==entity_index);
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

bool c_simulation_entity_database::entity_is_required_to_join(long entity_index) const
{
	s_simulation_entity const *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
	match_assert(THIS_FILE, 281, entity_definition);
	return entity_definition->entity_replication_required_for_view_activation(entity);
}

bool c_simulation_entity_database::entity_is_local(long entity_index) const
{
	match_assert(THIS_FILE, 289, m_entity_manager);
	match_assert(THIS_FILE, 290, m_world->is_distributed());
	return m_entity_manager->is_entity_local(entity_index);
}

long c_simulation_entity_database::entity_create(long entity_type)
{
	long entity_index = NONE;
	long creation_data_size;
	void *creation_data = NULL;
	long state_data_size;
	void *state_data = NULL;

	match_assert(THIS_FILE, 305, m_world);
	match_assert(THIS_FILE, 306, m_entity_manager);
	match_assert(THIS_FILE, 307, m_world->is_distributed());
	match_assert(THIS_FILE, 308, m_world->is_authority());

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
		network_heap_free_block(THIS_FILE, 346, _network_memory_block_simulation_entity_creation, creation_data);
	}
	if (state_data != NULL)
	{
		network_heap_free_block(THIS_FILE, 347, _network_memory_block_simulation_entity_state, state_data);
	}

	return entity_index;
}

bool c_simulation_entity_database::entity_create_collection(long entity_count, long const *entity_types, long *out_entity_indices)
{
	bool out_of_memory = false;
	bool success = true;

	match_assert(THIS_FILE, 365, entity_count>1);
	match_assert(THIS_FILE, 366, entity_types);
	match_assert(THIS_FILE, 367, out_entity_indices);
	match_assert(THIS_FILE, 369, m_world);
	match_assert(THIS_FILE, 370, m_entity_manager);
	match_assert(THIS_FILE, 371, m_world->is_distributed());
	match_assert(THIS_FILE, 372, m_world->is_authority());

	long creation_data_size[k_replication_entity_manager_maximum_collection_size];
	void *creation_data[k_replication_entity_manager_maximum_collection_size];
	long state_data_size[k_replication_entity_manager_maximum_collection_size];
	void *state_data[k_replication_entity_manager_maximum_collection_size];
	csmemset(creation_data_size, 0, sizeof(creation_data_size));
	csmemset(creation_data, 0, sizeof(creation_data));
	csmemset(state_data_size, 0, sizeof(state_data_size));
	csmemset(state_data, 0, sizeof(state_data));

	for (long entity_index = 0; entity_index < entity_count; entity_index++)
	{
		if (entity_allocate_creation_data(entity_types[entity_index], &creation_data_size[entity_index], &creation_data[entity_index]) &&
			entity_allocate_state_data(entity_types[entity_index], &state_data_size[entity_index], &state_data[entity_index]))
		{
		}
		else
		{
			out_of_memory = true;
			success = false;
			break;
		}
	}

	if (success)
	{
		if (m_entity_manager->create_local_entity_collection(entity_count, out_entity_indices))
		{
			long entity_index;
			for (entity_index = 0; entity_index < entity_count; entity_index++)
			{
				entity_create_internal(out_entity_indices[entity_index], entity_types[entity_index], creation_data_size[entity_index], creation_data[entity_index], state_data_size[entity_index], state_data[entity_index]);
			}

			char collection_description[256];
			csnzprintf(collection_description, sizeof(collection_description), "count %d:", entity_count);
			for (entity_index = 0; entity_index < entity_count; entity_index++)
			{
				csnzappendf(collection_description, sizeof(collection_description), " %d/%s/%lx", entity_types[entity_index], m_type_collection->get_entity_type_name(entity_types[entity_index]), out_entity_indices[entity_index]);
			}

			NETWORK_EVENT(_network_event_level_status, ("simulation:entity: created entity collection (%s)", collection_description));
		}
		else
		{
			success = false;
		}
	}

	if (!success)
	{
		char collection_description[256];
		long entity_num;

		csnzprintf(collection_description, sizeof(collection_description), "count %d:", entity_count);
		for (entity_num = 0; entity_num < entity_count; entity_num++)
		{
			csnzappendf(collection_description, sizeof(collection_description), " %d/%s", entity_types[entity_num], m_type_collection->get_entity_type_name(entity_types[entity_num]));
		}

		NETWORK_EVENT(_network_event_level_status, ("simulation:entity: %s: unable to create entity collection (%s)", out_of_memory ? "OUT OF MEMORY" : "out of entities", collection_description));

		for (entity_num = 0; entity_num < entity_count; entity_num++)
		{
			if (creation_data[entity_num] != NULL)
			{
				network_heap_free_block(THIS_FILE, 467, _network_memory_block_simulation_entity_creation, creation_data[entity_num]);
			}
			if (state_data[entity_num] != NULL)
			{
				network_heap_free_block(THIS_FILE, 471, _network_memory_block_simulation_entity_state, state_data[entity_num]);
			}
		}
	}

	return success;
}

void c_simulation_entity_database::entity_capture_creation_data(long entity_index)
{
	s_simulation_entity *entity = entity_get(entity_index);

	match_assert(THIS_FILE, 487, m_world);
	match_assert(THIS_FILE, 488, m_world->is_distributed());
	match_assert(THIS_FILE, 489, m_world->is_authority());
	match_assert(THIS_FILE, 490, m_type_collection);

	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
	match_assert(THIS_FILE, 493, entity_definition);

	match_assert(THIS_FILE, 496, entity->creation_data_size==entity_definition->creation_data_size());
	entity_definition->build_creation_data(entity, entity->creation_data_size, entity->creation_data);

	match_assert(THIS_FILE, 500, entity->state_data_size==entity_definition->state_data_size());
	bool baseline_valid = entity_definition->build_baseline_state_data(entity->creation_data_size, entity->creation_data, entity->state_data_size, entity->state_data);
	match_assert(THIS_FILE, 502, baseline_valid);

	entity_validate_creation_data(entity_index);
	entity->exists_in_gameworld = true;
	entity->pending_update_mask = MASK(entity_definition->update_flag_count());
	entity->force_update_mask = 0;
}

void c_simulation_entity_database::entity_delete(long entity_index)
{
	match_assert(THIS_FILE, 524, m_world);
	match_assert(THIS_FILE, 525, m_world->is_distributed());
	match_assert(THIS_FILE, 526, m_world->is_authority());
	match_assert(THIS_FILE, 527, m_entity_manager);
	match_assert(THIS_FILE, 528, m_entity_manager->is_entity_local(entity_index));

	if (m_entity_manager->is_entity_collection_master(entity_index))
	{
		m_entity_manager->delete_local_entity_collection(entity_index);
	}
	else if (m_entity_manager->is_entity_collection_slave(entity_index))
	{
		// slaves are deleted along with their collection master
	}
	else
	{
		m_entity_manager->delete_local_entity(entity_index);
	}
}

void c_simulation_entity_database::entity_update(long entity_index, unsigned long update_mask, bool force_update)
{
	s_simulation_entity *entity = entity_get(entity_index);

	match_assert(THIS_FILE, 561, update_mask!=0);
	match_assert(THIS_FILE, 562, entity->exists_in_gameworld);
	match_assert(THIS_FILE, 564, m_world);
	match_assert(THIS_FILE, 565, m_world->is_distributed());
	match_assert(THIS_FILE, 566, m_world->is_authority());
	match_assert(THIS_FILE, 567, m_entity_manager);
	match_assert(THIS_FILE, 568, m_entity_manager->is_entity_local(entity_index));
	match_assert(THIS_FILE, 569, !m_entity_manager->is_entity_being_deleted(entity_index));

	entity->pending_update_mask |= update_mask;
	if (force_update)
	{
		entity->force_update_mask |= update_mask;
	}
}

void c_simulation_entity_database::rotate_entity_index(long *entity_index) const
{
	match_assert(THIS_FILE, 587, m_entity_manager);
	match_assert(THIS_FILE, 588, entity_index);

	if (*entity_index != NONE)
	{
		*entity_index = m_entity_manager->rotate_entity_index(*entity_index);
	}
}

void c_simulation_entity_database::event_reference_add(long entity_index, c_replication_outgoing_event const *event)
{
	s_simulation_entity *entity = entity_get(entity_index);
	long event_type = event->get_type();

#ifdef DEBUG
	{
		c_simulation_event_definition *event_definition = m_type_collection->get_event_definition(event_type);
		match_assert(THIS_FILE, 612, event_definition);
		match_assert(THIS_FILE, 613, event_definition->reference_delays_entity_deletion());
	}
#endif

	match_assert(THIS_FILE, 619, !m_entity_manager->is_entity_being_deleted(entity_index));
	match_assert(THIS_FILE, 621, entity->event_reference_count<CHAR_MAX);

	entity->event_reference_count += 1;

	match_assert(THIS_FILE, 625, event_type>=0 && event_type<=CHAR_MAX);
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
		match_assert(THIS_FILE, 648, event_definition);
		match_assert(THIS_FILE, 649, event_definition->reference_delays_entity_deletion());
	}
#endif

	if (entity != NULL)
	{
		match_assert(THIS_FILE, 660, entity->event_reference_count>0);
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

	match_assert(THIS_FILE, 699, entity_definition);
	match_assert(THIS_FILE, 700, entity->creation_data_size==entity_definition->creation_data_size());
	match_assert(THIS_FILE, 705, entity->pending_update_mask==0);
	match_assert(THIS_FILE, 706, entity->force_update_mask==0);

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

	match_assert(THIS_FILE, 756, entity_definition);
	match_assert(THIS_FILE, 757, entity->creation_data_size==entity_definition->creation_data_size());

	entity_definition->write_creation_description_to_string(entity, telemetry_data, buffer_length, buffer);
}

bool c_simulation_entity_database::write_creation_to_packet(long entity_index, unsigned long update_mask, void const *in_telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask)
{
	s_simulation_entity *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
	s_simulation_view_telemetry_data const *telemetry_data = static_cast<s_simulation_view_telemetry_data const *>(in_telemetry_data);
	bool write_success = true;

	match_assert(THIS_FILE, 779, entity_definition);
	match_assert(THIS_FILE, 780, entity->creation_data_size==entity_definition->creation_data_size());
	match_assert(THIS_FILE, 781, entity->state_data_size==entity_definition->state_data_size());
	match_assert(THIS_FILE, 783, out_update_mask);

	*out_update_mask = 0;
	packet->write_integer("entity-type", entity->entity_type, k_simulation_entity_type_bits);
	entity_definition->entity_creation_encode(entity->creation_data_size, entity->creation_data, telemetry_data, packet);

	unsigned long initial_update_mask = entity_definition->initial_update_mask();
	if (initial_update_mask != 0)
	{
		unsigned long desired_update_mask = update_mask & initial_update_mask;
		packet->write_bool("initial-update-exists", desired_update_mask != 0);
		if (desired_update_mask != 0)
		{
			entity_validate_state_data(entity_index);
			bool wrote_update = entity_definition->entity_update_encode(true, desired_update_mask, out_update_mask, entity->state_data_size, entity->state_data, telemetry_data, packet, must_leave_space_bits);
			match_assert(THIS_FILE, 809, (*out_update_mask&~desired_update_mask)==0);
			if (!wrote_update || *out_update_mask != desired_update_mask)
			{
				NETWORK_EVENT(_network_event_level_verbose, ("simulation:entity: write_creation_to_packet: entity %d/%s/0x%08X unable to write entire initial update (write-%s, actual 0x%08X, desired 0x%08X)",
					entity->entity_type,
					entity_definition->entity_type_name(),
					entity_index,
					wrote_update ? "success" : "failed",
					*out_update_mask,
					desired_update_mask));
				write_success = false;
			}
		}
	}

	return write_success;
}

long c_simulation_entity_database::read_creation_from_packet(long entity_index, long *out_entity_type, unsigned long *out_entity_initial_update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet)
{
	long result = _network_read_result_corrupt;
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);

	match_assert(THIS_FILE, 844, absolute_index>=0 && absolute_index<k_simulation_entity_database_maximum_entities);
	match_assert(THIS_FILE, 845, packet);

	long entity_type = packet->read_integer("entity-type", k_simulation_entity_type_bits);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity_type);
	if (entity_definition != NULL)
	{
		long creation_data_size = entity_definition->creation_data_size();
		long state_data_size = entity_definition->state_data_size();
		void *creation_data = NULL;
		void *state_data = NULL;

		if (creation_data_size > 0)
		{
			creation_data = network_heap_allocate_block(THIS_FILE, 860, _network_memory_block_simulation_entity_creation, creation_data_size);
			if (creation_data == NULL)
			{
				static c_network_event event;
				if (event.query(_network_event_level_error))
				{
					char heapbuf[1024];
					event.generate("simulation:entity: OUT OF MEMORY allocating %s creation data [%d] bytes [%s]", entity_definition->entity_type_name(), creation_data_size, network_heap_describe(heapbuf, sizeof(heapbuf)));
				}
				result = _network_read_result_discard;
			}
		}

		state_data = network_heap_allocate_block(THIS_FILE, 874, _network_memory_block_simulation_entity_state, state_data_size);
		if (state_data == NULL)
		{
			static c_network_event event;
			if (event.query(_network_event_level_error))
			{
				char heapbuf[1024];
				event.generate("simulation:entity: OUT OF MEMORY allocating %s state data [%d] bytes, heap [%s]", entity_definition->entity_type_name(), state_data_size, network_heap_describe(heapbuf, sizeof(heapbuf)));
			}
			result = _network_read_result_discard;
		}

		if ((creation_data_size == 0 || creation_data != NULL) && state_data != NULL)
		{
			if (creation_data_size > 0)
			{
				csmemset(creation_data, 0, creation_data_size);
			}

			if (entity_definition->entity_creation_decode(creation_data_size, creation_data, packet) &&
				entity_definition->build_baseline_state_data(creation_data_size, creation_data, state_data_size, state_data))
			{
				unsigned long initial_update_mask = entity_definition->initial_update_mask();
				unsigned long update_mask = 0;
				bool initial_update_success = true;

				if (initial_update_mask != 0 && packet->read_bool("initial-update-exists"))
				{
					if (entity_definition->entity_update_decode(true, &update_mask, state_data_size, state_data, packet))
					{
						if ((update_mask & ~initial_update_mask) == 0)
						{
							// the initial update only contains flags we expect
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, ("simulation:entity: read_update_from_packet: initial creation update read [0x%08X] (expecting mask of [0x%08X]) for entity [0x%08X] type %d", update_mask, initial_update_mask, entity_type, entity_definition->entity_type_name(), entity_index));
							initial_update_success = false;
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("simulation:entity: read_update_from_packet: failed to decode initial creation update for entity %d/%s/0x%08X", entity_type, entity_definition->entity_type_name(), entity_index));
						initial_update_success = false;
					}
				}

				if (initial_update_success)
				{
					match_assert(THIS_FILE, 935, out_entity_type);
					match_assert(THIS_FILE, 936, out_entity_initial_update_mask);
					*out_entity_type = entity_type;
					*out_entity_initial_update_mask = update_mask;

					match_assert(THIS_FILE, 940, block_count);
					match_assert(THIS_FILE, 941, blocks);
					match_assert(THIS_FILE, 942, *block_count+2<=maximum_block_count);
					blocks[*block_count].block_type = _network_memory_block_simulation_entity_creation;
					blocks[*block_count].block_size = static_cast<short>(creation_data_size);
					blocks[*block_count].block_data = creation_data;
					blocks[*block_count + 1].block_type = _network_memory_block_simulation_entity_state;
					blocks[*block_count + 1].block_size = static_cast<short>(state_data_size);
					blocks[*block_count + 1].block_data = state_data;
					*block_count += 2;

					creation_data = NULL;
					state_data = NULL;
					result = _network_read_result_ok;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:entity: read_creation_from_packet: unable to read initial update for entity %d/%s/[0x%08X]", entity_type, entity_definition->entity_type_name(), entity_index));
					result = _network_read_result_corrupt;
					if (packet->read_only_for_consistency())
					{
						match_vassert(THIS_FILE, 967, false, "entity initial update decode failed consistency checking a packet");
					}
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:entity: read_creation_from_packet: corrupt creation data reading entity %d/%s/[0x%08X]", entity_type, entity_definition->entity_type_name(), entity_index));
				result = _network_read_result_corrupt;
				if (packet->read_only_for_consistency())
				{
					match_vassert(THIS_FILE, 979, false, "entity creation data decode failed consistency checking a packet");
				}
			}
		}

		if (creation_data != NULL)
		{
			network_heap_free_block(THIS_FILE, 985, _network_memory_block_simulation_entity_creation, creation_data);
		}
		if (state_data != NULL)
		{
			network_heap_free_block(THIS_FILE, 986, _network_memory_block_simulation_entity_state, state_data);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:entity: read_creation_from_packet: unknown entity type %d", entity_type));
		result = _network_read_result_corrupt;
	}

	return result;
}

void c_simulation_entity_database::process_creation(long entity_index, long entity_type, unsigned long initial_update_mask, long block_count, s_replication_allocation_block *blocks)
{
	match_assert(THIS_FILE, 1015, entity_index!=NONE);
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 1017, absolute_index>=0 && absolute_index<k_simulation_entity_database_maximum_entities);
	match_assert(THIS_FILE, 1020, m_entity_manager);
	match_assert(THIS_FILE, 1021, m_entity_manager->is_entity_allocated(entity_index));
	match_assert(THIS_FILE, 1025, entity_type!=NONE);
	match_assert(THIS_FILE, 1026, block_count==2);
	match_assert(THIS_FILE, 1027, blocks[0].block_type==_network_memory_block_simulation_entity_creation);
	match_assert(THIS_FILE, 1028, blocks[1].block_type==_network_memory_block_simulation_entity_state);

	long creation_data_size = blocks[0].block_size;
	void *creation_data = blocks[0].block_data;
	long state_data_size = blocks[1].block_size;
	void *state_data = blocks[1].block_data;
	csmemset(blocks, 0, block_count * sizeof(s_replication_allocation_block));

	match_assert(THIS_FILE, 1036, entity_type!=NONE);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity_type);
	match_assert(THIS_FILE, 1038, entity_definition!=NULL);

	match_assert(THIS_FILE, 1041, creation_data_size==entity_definition->creation_data_size());
	match_assert(THIS_FILE, 1042, state_data_size==entity_definition->state_data_size());
	match_assert(THIS_FILE, 1043, (creation_data==NULL)==(creation_data_size==0));
	match_assert(THIS_FILE, 1044, (state_data==NULL)==(state_data_size==0));

	entity_create_internal(entity_index, entity_type, creation_data_size, creation_data, state_data_size, state_data);
	s_simulation_entity *entity = entity_get(entity_index);
	match_assert(THIS_FILE, 1050, entity!=NULL);

	entity_validate_creation_data(entity_index);
	entity_validate_state_data(entity_index);

	random_seed_allow_use();
	if (entity_definition->create_game_entity(entity, entity->creation_data_size, entity->creation_data, initial_update_mask, entity->state_data_size, entity->state_data))
	{
		entity->exists_in_gameworld = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:entity: unable to create gameworld representation for new entity [0x%08X] (type %d)", entity_index, entity_type));
		entity->exists_in_gameworld = false;
	}
	random_seed_disallow_use();
}

void c_simulation_entity_database::calculate_update_requirements(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *in_telemetry_data, real *priority, long *minimum_required_bits)
{
	s_simulation_entity *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
	s_simulation_view_telemetry_data const *telemetry_data = static_cast<s_simulation_view_telemetry_data const *>(in_telemetry_data);

	match_assert(THIS_FILE, 1088, entity_definition);
	match_assert(THIS_FILE, 1089, entity->state_data_size==entity_definition->state_data_size());
	match_assert(THIS_FILE, 1094, entity->pending_update_mask==0);
	match_assert(THIS_FILE, 1095, entity->force_update_mask==0);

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

	match_assert(THIS_FILE, 1132, entity_definition);
	match_assert(THIS_FILE, 1133, entity->state_data_size==entity_definition->state_data_size());

	s_entity_update_data update_data;
	update_data.update_mask = update_mask;
	update_data.update_timestamp = update_timestamp;
	update_data.telemetry = static_cast<s_simulation_view_telemetry_data const *>(in_telemetry_data);
	entity_definition->write_update_description_to_string(entity, &update_data, buffer_length, buffer);
}

bool c_simulation_entity_database::write_update_to_packet(long entity_index, unsigned long update_mask, void const *in_telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask)
{
	s_simulation_entity *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
	s_simulation_view_telemetry_data const *telemetry_data = static_cast<s_simulation_view_telemetry_data const *>(in_telemetry_data);
	bool wrote_update = false;

	match_assert(THIS_FILE, 1160, update_mask!=0);
	match_assert(THIS_FILE, 1161, packet);
	match_assert(THIS_FILE, 1162, out_update_mask);
	match_assert(THIS_FILE, 1165, entity_definition!=NULL);
	match_assert(THIS_FILE, 1166, entity->state_data_size==entity_definition->state_data_size());

	entity_validate_state_data(entity_index);
	*out_update_mask = 0;
	wrote_update = entity_definition->entity_update_encode(false, update_mask, out_update_mask, entity->state_data_size, entity->state_data, telemetry_data, packet, must_leave_space_bits);
	wrote_update = wrote_update && *out_update_mask != 0;
	return wrote_update;
}

long c_simulation_entity_database::read_update_from_packet(long entity_index, unsigned long *out_update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet)
{
	long read_result = _network_read_result_corrupt;
	s_simulation_entity *entity = entity_try_and_get(entity_index);
	if (entity != NULL)
	{
		c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
		bool state_data_valid = false;

		match_assert(THIS_FILE, 1198, entity_definition!=NULL);
		match_assert(THIS_FILE, 1199, entity->state_data_size==entity_definition->state_data_size());

		void *state_data = network_heap_allocate_block(THIS_FILE, 1201, _network_memory_block_simulation_entity_state, entity->state_data_size);
		if (state_data != NULL)
		{
			if (packet->read_only_for_consistency())
			{
				csmemset(state_data, 0, entity->state_data_size);
				state_data_valid = entity_definition->build_baseline_state_data(entity->creation_data_size, entity->creation_data, entity->state_data_size, state_data);
				if (!state_data_valid)
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:entity: read_update_from_packet: unable to build baseline data for entity [0x%08X] type %d", entity_index, entity->entity_type));
					read_result = _network_read_result_corrupt;
				}
			}
			else
			{
				csmemcpy(state_data, entity->state_data, entity->state_data_size);
				state_data_valid = true;
			}
		}
		else
		{
			static c_network_event event;
			if (event.query(_network_event_level_error))
			{
				char heapbuf[1024];
				event.generate("simulation:entity: OUT OF MEMORY allocating %s pending state data [%d] bytes, heap [%s]", entity_definition->entity_type_name(), entity->state_data_size, network_heap_describe(heapbuf, sizeof(heapbuf)));
			}
			read_result = _network_read_result_discard;
		}

		if (state_data_valid)
		{
			unsigned long update_mask = 0;
			if (entity_definition->entity_update_decode(false, &update_mask, entity->state_data_size, state_data, packet))
			{
				match_assert(THIS_FILE, 1249, out_update_mask);
				*out_update_mask = update_mask;

				match_assert(THIS_FILE, 1252, block_count);
				match_assert(THIS_FILE, 1253, blocks);
				match_assert(THIS_FILE, 1254, *block_count+1<=maximum_block_count);
				blocks[*block_count].block_type = _network_memory_block_simulation_entity_state;
				blocks[*block_count].block_size = static_cast<short>(entity->state_data_size);
				blocks[*block_count].block_data = state_data;
				(*block_count)++;

				state_data = NULL;
				read_result = _network_read_result_ok;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:entity: read_update_from_packet: failed to decode update for entity [0x%08X] type %d", entity_index, entity->entity_type));
				read_result = _network_read_result_corrupt;
				if (packet->read_only_for_consistency())
				{
					match_vassert(THIS_FILE, 1274, false, "entity decode failed consistency checking a packet");
				}
			}
		}

		if (state_data != NULL)
		{
			network_heap_free_block(THIS_FILE, 1280, _network_memory_block_simulation_entity_state, state_data);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:entity: read_update_from_packet: invalid entity 0x%08X", entity_index));
		read_result = _network_read_result_corrupt;
	}

	return read_result;
}

void c_simulation_entity_database::process_update(long entity_index, unsigned long update_mask, long block_count, s_replication_allocation_block *blocks)
{
	s_simulation_entity *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);

	match_assert(THIS_FILE, 1301, entity_definition!=NULL);
	match_assert(THIS_FILE, 1302, update_mask!=0);
	match_assert(THIS_FILE, 1305, block_count==1);
	match_assert(THIS_FILE, 1306, blocks[0].block_type==_network_memory_block_simulation_entity_state);
	match_assert(THIS_FILE, 1307, blocks[0].block_size==entity->state_data_size);
	match_assert(THIS_FILE, 1308, blocks[0].block_data!=NULL);

	csmemcpy(entity->state_data, blocks[0].block_data, entity->state_data_size);

	random_seed_allow_use();
	if (entity_definition->update_game_entity(entity, update_mask, entity->state_data_size, entity->state_data))
	{
		// the gameworld representation is up to date
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:entity: unable to update entity, no gameworld representation exists for entity [0x%08X] (type %d)", entity_index, entity->entity_type));
	}
	random_seed_disallow_use();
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

void c_simulation_entity_database::notify_mark_entity_for_deletion(long entity_index)
{
	entity_delete_gameworld(entity_index);
}

void c_simulation_entity_database::notify_entity_collision(long old_entity_index, long entity_index, long entity_type, s_replication_allocation_block const *block)
{
	s_simulation_entity *old_entity = entity_get(old_entity_index);
	c_simulation_entity_definition *old_entity_definition = m_type_collection->get_entity_definition(old_entity->entity_type);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity_type);

	match_assert(THIS_FILE, 1381, ENTITY_INDEX_TO_ABSOLUTE_INDEX(old_entity_index)==ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index));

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

		match_assert(THIS_FILE, 1403, block);
		match_assert(THIS_FILE, 1404, block->block_type==_network_memory_block_simulation_entity_creation);
		match_assert(THIS_FILE, 1405, block->block_size==old_entity->creation_data_size);

		if (old_entity->creation_data_size > 0)
		{
			match_assert(THIS_FILE, 1409, block->block_data!=NULL);
			creation_data_differs = csmemcmp(old_entity->creation_data, block->block_data, old_entity->creation_data_size) != 0;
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
	match_assert(THIS_FILE, 1449, !entity->exists_in_gameworld);
	entity_delete_internal(entity_index);
}

bool c_simulation_entity_database::notify_promote_to_authority(long entity_index)
{
	s_simulation_entity *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
	bool promoted = false;

	match_assert(THIS_FILE, 1465, entity_definition!=NULL);

	if (entity_definition->promote_entity_to_authority(entity))
	{
		promoted = true;
	}

	return promoted;
}

void c_simulation_entity_database::rotate_entity_seeds()
{
	match_assert(THIS_FILE, 1487, m_entity_manager);

	for (long entity_absolute_index = 0; entity_absolute_index < k_simulation_entity_database_maximum_entities; entity_absolute_index++)
	{
		s_simulation_entity *entity = &m_entity_data[entity_absolute_index];
		if (entity->entity_index != NONE)
		{
			c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
			entity->entity_index = m_entity_manager->rotate_entity_index(entity->entity_index);
			match_assert(THIS_FILE, 1499, m_entity_manager->is_entity_local(entity->entity_index));
			entity_definition->rotate_entity_indices(entity);
		}
	}
}

unsigned long c_simulation_entity_database::generate_current_entity_update_mask(long entity_index)
{
	s_simulation_entity *entity = entity_get(entity_index);
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
	byte baseline_state_data[k_simulation_entity_maximum_state_data_size];
	long baseline_state_data_size = entity_definition->state_data_size();

	match_assert(THIS_FILE, 1525, baseline_state_data_size<=sizeof(baseline_state_data));
	csmemset(baseline_state_data, 0, baseline_state_data_size);

	match_assert(THIS_FILE, 1529, entity->creation_data_size==entity_definition->creation_data_size());
	bool baseline_valid = entity_definition->build_baseline_state_data(entity->creation_data_size, entity->creation_data, baseline_state_data_size, baseline_state_data);
	match_assert(THIS_FILE, 1531, baseline_valid);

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

void c_simulation_entity_database::entity_create_internal(long entity_index, long entity_type, long creation_data_size, void *creation_data, long state_data_size, void *state_data)
{
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity_type);

	match_assert(THIS_FILE, 1566, m_entity_manager);
	match_assert(THIS_FILE, 1567, m_entity_manager->is_entity_allocated(entity_index));
	match_assert(THIS_FILE, 1568, entity_definition);
	match_assert(THIS_FILE, 1570, creation_data_size==entity_definition->creation_data_size());
	match_assert(THIS_FILE, 1571, creation_data_size==0 || creation_data!=NULL);
	match_assert(THIS_FILE, 1572, state_data_size==entity_definition->state_data_size());
	match_assert(THIS_FILE, 1573, state_data!=NULL);

	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 1577, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));

	s_simulation_entity *entity = &m_entity_data[absolute_index];
	match_assert(THIS_FILE, 1581, entity->entity_index==NONE);
	match_assert(THIS_FILE, 1582, entity->entity_type==NONE);

	entity->entity_index = entity_index;
	entity->entity_type = static_cast<short>(entity_type);
	entity->exists_in_gameworld = false;
	entity->object_index = NONE;
	entity->pending_update_mask = 0;
	entity->force_update_mask = 0;
	entity->event_reference_count = 0;
	entity->creation_data_size = creation_data_size;
	entity->creation_data = creation_data;
	entity->state_data_size = state_data_size;
	entity->state_data = state_data;
}

void c_simulation_entity_database::entity_delete_gameworld(long entity_index)
{
	s_simulation_entity *entity = entity_get(entity_index);
	if (entity->exists_in_gameworld)
	{
		c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
		match_assert(THIS_FILE, 1617, entity_definition!=NULL);

		random_seed_allow_use();
		if (entity_definition->delete_game_entity(entity))
		{
			// the gameworld representation is gone
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:entity: no gameworld representation exists to delete for entity [0x%08X] (type %d)", entity_index, entity->entity_type));
		}
		random_seed_disallow_use();

		match_assert(THIS_FILE, 1631, entity->object_index==NONE);
		entity->exists_in_gameworld = false;
		entity->pending_update_mask = 0;
		entity->force_update_mask = 0;
	}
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
		match_assert(THIS_FILE, 1663, m_entity_manager);
		match_assert(THIS_FILE, 1664, m_entity_manager->is_entity_allocated(entity_index));
		match_assert(THIS_FILE, 1665, m_entity_manager->is_entity_being_deleted(entity_index));
		match_assert(THIS_FILE, 1668, !entity->exists_in_gameworld);
		match_assert(THIS_FILE, 1669, entity->object_index==NONE);
	}

	if (entity->creation_data != NULL)
	{
		network_heap_free_block(THIS_FILE, 1681, _network_memory_block_simulation_entity_creation, entity->creation_data);
		entity->creation_data = NULL;
		entity->creation_data_size = 0;
	}
	if (entity->state_data != NULL)
	{
		network_heap_free_block(THIS_FILE, 1689, _network_memory_block_simulation_entity_state, entity->state_data);
		entity->state_data = NULL;
		entity->state_data_size = 0;
	}

	entity->entity_index = NONE;
	entity->entity_type = NONE;
}

#ifdef DEBUG
void c_simulation_entity_database::entity_validate_creation_data(long entity_index) const
{
	if (game_in_progress() && g_simulation_entity_validate)
	{
		s_simulation_entity const *entity = entity_get(entity_index);
		c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
		byte encoded_buffer[k_simulation_entity_maximum_creation_data_size];
		c_bitstream encoded_stream(encoded_buffer, sizeof(encoded_buffer));

		match_assert(THIS_FILE, 1714, entity_definition);

		encoded_stream.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
		entity_definition->entity_creation_encode(entity->creation_data_size, entity->creation_data, NULL, &encoded_stream);
		encoded_stream.finish_writing(NULL);

		if (encoded_stream.begin_consistency_check())
		{
			byte decoded_creation_data[k_simulation_entity_maximum_creation_data_size];
			long decoded_creation_data_size = entity_definition->creation_data_size();
			match_assert(THIS_FILE, 1727, decoded_creation_data_size > 0 && decoded_creation_data_size<=sizeof(decoded_creation_data));
			csmemset(decoded_creation_data, 0, decoded_creation_data_size);

			bandwidth_profiler_record_push(_bandwidth_usage_type_simulation_entity_creation, &encoded_stream);
			bool decode_success = entity_definition->entity_creation_decode(decoded_creation_data_size, decoded_creation_data, &encoded_stream);
			bandwidth_profiler_record_pop(_bandwidth_usage_type_simulation_entity_creation, &encoded_stream);
			encoded_stream.finish_consistency_check();
			match_vassert(THIS_FILE, 1736, decode_success, "decode failed on outgoing entity creation");

			{
				byte copied_creation_data[k_simulation_entity_maximum_creation_data_size];
				byte copied_decoded_creation_data[k_simulation_entity_maximum_creation_data_size];
				match_assert(THIS_FILE, 1744, entity->creation_data_size > 0 && entity->creation_data_size<=sizeof(copied_creation_data));
				csmemcpy(copied_creation_data, entity->creation_data, entity->creation_data_size);
				match_assert(THIS_FILE, 1748, entity->creation_data_size > 0 && entity->creation_data_size<=sizeof(copied_decoded_creation_data) && entity->creation_data_size<=sizeof(decoded_creation_data));
				csmemcpy(copied_decoded_creation_data, decoded_creation_data, entity->creation_data_size);
				match_vassert(THIS_FILE, 1752, entity_definition->entity_creation_lossy_compare(copied_creation_data, copied_decoded_creation_data, decoded_creation_data_size), "decode compare mismatch on outgoing entity creation");
				match_vassert(THIS_FILE, 1755, csmemcmp(copied_creation_data, copied_decoded_creation_data, entity->creation_data_size)==0, "decode memcmp mismatch on outgoing creation state");
			}
		}
	}
}

void c_simulation_entity_database::entity_validate_state_data(long entity_index) const
{
	if (game_in_progress() && g_simulation_entity_validate)
	{
		s_simulation_entity const *entity = entity_get(entity_index);
		c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity->entity_type);
		byte encoded_buffer[k_simulation_entity_maximum_state_data_size];
		c_bitstream encoded_stream(encoded_buffer, sizeof(encoded_buffer));

		match_assert(THIS_FILE, 1782, entity_definition);

		unsigned long test_update_mask = MASK(entity_definition->update_flag_count());
		unsigned long mask_written = 0;
		encoded_stream.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
		if (entity_definition->entity_update_encode(false, test_update_mask, &mask_written, entity->state_data_size, entity->state_data, NULL, &encoded_stream, 0))
		{
			encoded_stream.finish_writing(NULL);
			match_vassert(THIS_FILE, 1802, mask_written==test_update_mask, "entity update encode failed to write complete state");

			if (encoded_stream.begin_consistency_check())
			{
				byte decoded_state_data[k_simulation_entity_maximum_state_data_size];
				long decoded_state_data_size = entity_definition->state_data_size();
				unsigned long decoded_update_mask = 0;
				match_assert(THIS_FILE, 1813, decoded_state_data_size > 0 && decoded_state_data_size<=sizeof(decoded_state_data));
				csmemset(decoded_state_data, 0, decoded_state_data_size);

				bandwidth_profiler_record_push(_bandwidth_usage_type_simulation_entity_update, &encoded_stream);
				bool decode_success = entity_definition->entity_update_decode(false, &decoded_update_mask, decoded_state_data_size, decoded_state_data, &encoded_stream);
				bandwidth_profiler_record_pop(_bandwidth_usage_type_simulation_entity_update, &encoded_stream);
				encoded_stream.finish_consistency_check();
				match_vassert(THIS_FILE, 1822, decode_success, "decode failed on outgoing entity state");

				{
					byte copied_state_data[k_simulation_entity_maximum_state_data_size];
					byte copied_decoded_state_data[k_simulation_entity_maximum_state_data_size];
					match_assert(THIS_FILE, 1830, entity->state_data_size > 0 && entity->state_data_size<=sizeof(copied_state_data));
					csmemcpy(copied_state_data, entity->state_data, entity->state_data_size);
					match_assert(THIS_FILE, 1834, entity->state_data_size<=sizeof(copied_decoded_state_data) && entity->state_data_size<=sizeof(decoded_state_data));
					csmemcpy(copied_decoded_state_data, decoded_state_data, entity->state_data_size);
					match_vassert(THIS_FILE, 1838, entity_definition->entity_state_lossy_compare(copied_state_data, copied_decoded_state_data, decoded_state_data_size), "decode compare mismatch on outgoing entity state");
					match_vassert(THIS_FILE, 1841, csmemcmp(copied_state_data, copied_decoded_state_data, entity->state_data_size)==0, "decode memcmp mismatch on outgoing entity state");
				}
			}
		}
		else
		{
			match_vassert(THIS_FILE, 1851, false, "entity update encode overflowed buffer");
		}
	}
}
#endif

bool c_simulation_entity_database::entity_allocate_creation_data(long entity_type, long *out_creation_data_size, void **out_creation_data) const
{
	c_simulation_entity_definition *entity_definition = m_type_collection->get_entity_definition(entity_type);
	void *creation_data = NULL;
	bool success = true;

	match_assert(THIS_FILE, 1869, entity_definition);
	match_assert(THIS_FILE, 1870, out_creation_data_size);
	match_assert(THIS_FILE, 1871, out_creation_data);

	long creation_data_size = entity_definition->creation_data_size();
	match_assert(THIS_FILE, 1874, creation_data_size>=0 && creation_data_size<=k_simulation_entity_maximum_creation_data_size);

	if (creation_data_size > 0)
	{
		creation_data = network_heap_allocate_block(THIS_FILE, 1878, _network_memory_block_simulation_entity_creation, creation_data_size);
		if (creation_data != NULL)
		{
			csmemset(creation_data, 0, creation_data_size);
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

	match_assert(THIS_FILE, 1913, entity_definition);
	match_assert(THIS_FILE, 1914, out_state_data_size);
	match_assert(THIS_FILE, 1915, out_state_data);

	long state_data_size = entity_definition->state_data_size();
	match_assert(THIS_FILE, 1918, state_data_size>=0 && state_data_size<=k_simulation_entity_maximum_state_data_size);

	state_data = network_heap_allocate_block(THIS_FILE, 1920, _network_memory_block_simulation_entity_state, state_data_size);
	if (state_data != NULL)
	{
		csmemset(state_data, 0, state_data_size);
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

void c_simulation_entity_database::debug_render()
{
}
