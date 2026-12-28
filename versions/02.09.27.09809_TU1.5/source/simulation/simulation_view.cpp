/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/texture_cache.h"
#include "game/game.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "math/random_math.h"
#include "memory/data_compress.h"
#include "memory/ring_buffer.h"
#include "networking/delivery/network_channel.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_simulation_synchronous.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_event_manager_view.h"
#include "networking/replication/replication_scheduler.h"
#include "networking/session/network_observer.h"
#include "networking/transport/transport.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\simulation_view.cpp"

enum
{
	k_synchronous_client_maximum_block_milliseconds = 2000,
	k_synchronous_catchup_maximum_gamestate_block_size = 1024
};

/* ---------- types */

enum e_synchronous_catchup_item_type
{
	_synchronous_catchup_item_join = 0,
	_synchronous_catchup_item_gamestate,
	_synchronous_catchup_item_update,
	k_synchronous_catchup_item_type_count
};

struct s_synchronous_catchup_item_header
{
	short item_type;
	short item_size;
	long item_value;
};

/* ---------- globals */

char const *g_simulation_view_reason_strings[k_simulation_view_reason_count] =
{
	"none",
	"disconnected",
	"out-of-sync",
	"failed-to-join",
	"blocking",
	"catchup-fail",
	"ended",
	"mode-error",
	"player-error",
	"replication-entity",
	"replication-event",
	"replication-game-results",
	"no-longer-authority"
};

/* ---------- public code */

void c_simulation_view::initialize_view(long view_datum_index, long view_type, c_simulation_distributed_view *distributed_view, s_machine_identifier const *remote_machine_identifier, long remote_machine_index, char const *remote_machine_name)
{
	match_assert(THIS_FILE, 91, view_datum_index!=NONE);
	match_assert(THIS_FILE, 92, view_type>_simulation_view_type_none && view_type<k_simulation_view_type_count);
	match_assert(THIS_FILE, 93, remote_machine_identifier);
	match_assert(THIS_FILE, 94, remote_machine_index>=0 && remote_machine_index<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 96, remote_machine_name);
	match_assert(THIS_FILE, 99, m_view_type==_simulation_view_type_none);

	m_view_type = (short)view_type;
	m_view_datum_index = view_datum_index;
	m_distributed_view = distributed_view;
	m_remote_machine_identifier = *remote_machine_identifier;
	m_remote_machine_index = remote_machine_index;
	csstrnzcpy(m_remote_machine_name, remote_machine_name, NUMBEROF(m_remote_machine_name));
	m_world = NULL;
	m_world_view_index = NONE;
	m_observer = NULL;
	m_observer_channel_index = NONE;
	m_view_death_reason = _simulation_view_reason_none;
	m_view_establishment_mode = _simulation_view_establishment_mode_none;
	m_view_establishment_identifier = NONE;
	m_remote_establishment_mode = _simulation_view_establishment_mode_none;
	m_remote_establishment_identifier = NONE;
	m_channel_index = NONE;
	m_channel_connection_identifier = NONE;
	m_simulation_active = false;

	if (is_client_view())
	{
		m_simulation_player_acknowledged_mask = 0;
	}

	if (is_distributed())
	{
		match_assert(THIS_FILE, 139, m_distributed_view);
	}

	if (m_view_type == _simulation_view_type_synchronous_to_remote_client)
	{
		m_synchronous_received_action_number = NONE;
		m_synchronous_acknowledged_update_number = NONE;
		m_synchronous_catchup_attempt_count = 0;
		m_synchronous_catchup_buffer = NULL;
		m_synchronous_catchup_buffer_size = 0;
		m_synchronous_catchup_stream_items = 0;
		m_synchronous_client_blocked = false;
	}
	else if (m_view_type == _simulation_view_type_synchronous_to_remote_authority)
	{
		m_synchronous_next_action_number = 0;
	}
}

void c_simulation_view::destroy_view()
{
	match_assert(THIS_FILE, 171, exists());
	match_assert(THIS_FILE, 172, m_world==NULL);
	match_assert(THIS_FILE, 173, m_observer_channel_index==NONE);
	match_assert(THIS_FILE, 174, m_channel_index==NONE);
	match_assert(THIS_FILE, 175, m_channel_connection_identifier==NONE);

	if (m_view_type == _simulation_view_type_synchronous_to_remote_client)
	{
		match_assert(THIS_FILE, 182, m_synchronous_catchup_buffer==NULL);
	}

	m_view_type = _simulation_view_type_none;
}

char const *c_simulation_view::get_view_description() const
{
	char const *description = NULL;
	csnzprintf(m_view_description, NUMBEROF(m_view_description), "v%d/m%d/%s", m_world_view_index, m_remote_machine_index, m_remote_machine_name);
	description = m_view_description;
	return description;
}

void c_simulation_view::attach_to_world(c_simulation_world *world)
{
	match_assert(THIS_FILE, 211, exists());
	match_assert(THIS_FILE, 212, world);
	match_assert(THIS_FILE, 213, m_world==NULL);
	match_assert(THIS_FILE, 214, m_world_view_index==NONE);

	m_world_view_index = world->attach_view(this);
	match_assert(THIS_FILE, 217, m_world_view_index!=NONE);
	m_world = world;
}

void c_simulation_view::detach_from_world()
{
	match_assert(THIS_FILE, 227, exists());
	match_assert(THIS_FILE, 228, m_world!=NULL);
	match_assert(THIS_FILE, 229, m_world_view_index!=NONE);

	if (m_view_type == _simulation_view_type_synchronous_to_remote_client)
	{
		synchronous_catchup_terminate();
	}

	m_world->detach_view(this, m_world_view_index);
	m_world_view_index = NONE;
	m_world = NULL;
}

void c_simulation_view::attach_observer_channel(c_network_observer *observer, long observer_channel_index, s_transport_secure_address const *remote_address)
{
	match_assert(THIS_FILE, 256, exists());
	match_assert(THIS_FILE, 257, m_world!=NULL);
	match_assert(THIS_FILE, 258, m_observer==NULL);
	match_assert(THIS_FILE, 259, m_observer_channel_index==NONE);
	match_assert(THIS_FILE, 260, m_channel_index==NONE);
	match_assert(THIS_FILE, 261, m_channel_connection_identifier==NONE);
	match_assert(THIS_FILE, 263, observer);
	match_assert(THIS_FILE, 264, observer_channel_index!=NONE);
	match_assert(THIS_FILE, 265, remote_address);

	long found_observer_channel_index = observer->observer_channel_request(_network_observer_owner_simulation, remote_address);
	match_assert(THIS_FILE, 269, found_observer_channel_index==observer_channel_index);

	long channel_index = observer->observer_channel_get_network_channel(_network_observer_owner_simulation, observer_channel_index);
	match_assert(THIS_FILE, 273, channel_index!=NONE);

	c_network_channel *channel = network_channel_get(channel_index);
	match_assert(THIS_FILE, 277, channel->connected());
	match_assert(THIS_FILE, 278, channel->get_identifier()!=NONE);

	m_observer = observer;
	m_observer_channel_index = observer_channel_index;
	m_channel_index = channel_index;
	m_channel_connection_identifier = channel->get_identifier();
	m_view_death_reason = _simulation_view_reason_none;

	if (is_distributed())
	{
		c_replication_event_manager *event_manager = m_world->get_event_manager();
		c_replication_entity_manager *entity_manager = m_world->get_entity_manager();
		match_assert(THIS_FILE, 295, event_manager);
		match_assert(THIS_FILE, 296, entity_manager);
		match_assert(THIS_FILE, 297, m_distributed_view);

		m_distributed_view->m_replication_scheduler.initialize(m_world_view_index, get_view_description());
		m_distributed_view->m_telemetry_provider.initialize(this);
		m_distributed_view->m_replication_scheduler.register_telemetry_provider(&m_distributed_view->m_telemetry_provider);
		m_distributed_view->m_event_view.initialize(m_world_view_index, event_manager);
		m_distributed_view->m_replication_scheduler.register_client(_replication_scheduler_client_index_event_manager_view, &m_distributed_view->m_event_view);
		event_manager->register_view(m_world_view_index, &m_distributed_view->m_event_view);
		m_distributed_view->m_entity_view.initialize(m_world_view_index, entity_manager);
		m_distributed_view->m_replication_scheduler.register_client(_replication_scheduler_client_index_entity_manager_view, &m_distributed_view->m_entity_view);
		entity_manager->register_view(m_world_view_index, &m_distributed_view->m_entity_view);
		m_distributed_view->m_control_view.initialize(&m_distributed_view->m_telemetry_provider);
		m_distributed_view->m_replication_scheduler.register_client(_replication_scheduler_client_index_control_view, &m_distributed_view->m_control_view);
		m_distributed_view->m_game_results_replicator.initialize(this);
	}

	{
		unsigned long client_flags[4];
		long client_count = 0;
		c_network_channel_client *clients[4];
		if (is_distributed())
		{
			match_assert(THIS_FILE, 333, m_distributed_view);
			client_flags[client_count] = FLAG(_network_channel_client_simulation_client_bit) | FLAG(_network_channel_client_wants_retired_events_bit) | FLAG(_network_channel_client_can_lose_connection_bit);
			clients[client_count++] = &m_distributed_view->m_replication_scheduler;
		}

		m_channel_interface.initialize(m_world->is_authority(), this, simulation_notify_channel_closure, client_count, client_flags, clients);
	}
	channel->attach_simulation(&m_channel_interface);
	m_simulation_active = false;

	NETWORK_EVENT(_network_event_level_message, ("simulation:view: attach_observer_channel: view %s connected, sending current mode(%d/%d)", get_view_description(), m_view_establishment_mode, m_view_establishment_identifier));

	set_view_establishment(m_view_establishment_mode, m_view_establishment_identifier);
}

void c_simulation_view::detach_observer_channel()
{
	match_assert(THIS_FILE, 362, exists());
	match_assert(THIS_FILE, 363, m_world!=NULL);
	match_assert(THIS_FILE, 365, m_observer);
	match_assert(THIS_FILE, 366, m_observer_channel_index!=NONE);
	match_assert(THIS_FILE, 367, m_channel_index!=NONE);
	match_assert(THIS_FILE, 368, m_channel_connection_identifier!=NONE);

	if (get_view_establishment_mode() != _simulation_view_establishment_mode_none)
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s detaching from channel, setting mode to none(%d/%d)", get_view_description(), _simulation_view_establishment_mode_none, NONE));
		set_view_establishment(_simulation_view_establishment_mode_none, NONE);
	}

	match_assert(THIS_FILE, 380, !established());
	match_assert(THIS_FILE, 381, m_synchronous_catchup_buffer==NULL);

	c_network_channel *channel = network_channel_get(m_channel_index);
	channel->detach_simulation(&m_channel_interface);
	m_channel_interface.dispose();

	if (is_distributed())
	{
		c_replication_event_manager *event_manager = m_world->get_event_manager();
		c_replication_entity_manager *entity_manager = m_world->get_entity_manager();
		match_assert(THIS_FILE, 397, event_manager);
		match_assert(THIS_FILE, 398, entity_manager);
		match_assert(THIS_FILE, 399, m_distributed_view);

		m_distributed_view->m_replication_scheduler.deregister_client(_replication_scheduler_client_index_entity_manager_view);
		m_distributed_view->m_replication_scheduler.deregister_client(_replication_scheduler_client_index_event_manager_view);
		m_distributed_view->m_replication_scheduler.deregister_telemetry_provider();
		entity_manager->deregister_view(m_world_view_index);
		event_manager->deregister_view(m_world_view_index);
		m_distributed_view->m_control_view.destroy();
		m_distributed_view->m_event_view.destroy();
		m_distributed_view->m_entity_view.destroy();
		m_distributed_view->m_replication_scheduler.destroy();
		m_distributed_view->m_game_results_replicator.destroy();
	}

	m_observer->observer_channel_release(_network_observer_owner_simulation, m_observer_channel_index);
	m_channel_connection_identifier = NONE;
	m_channel_index = NONE;
	m_observer_channel_index = NONE;
	m_observer = NULL;
}

bool c_simulation_view::observer_channel_backlogged() const
{
	bool backlogged = false;
	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 438, m_observer!=NULL);
		backlogged = m_observer->observer_channel_backlogged(_network_observer_owner_simulation, m_observer_channel_index, _network_message_distributed_game_results);
	}
	else
	{
		match_assert(THIS_FILE, 444, is_dead(NULL));
		backlogged = true;
	}
	return backlogged;
}

void c_simulation_view::observer_channel_waiting_on_backlog(long message_type)
{
	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 459, m_observer!=NULL);
		m_observer->observer_channel_set_waiting_on_backlog(_network_observer_owner_simulation, m_observer_channel_index, message_type);
	}
}

bool c_simulation_view::observer_channel_get_bandwidth_event_counters(long bandwidth_event_type_count, long *bandwidth_event_counters) const
{
	bool success = false;

	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 475, m_observer!=NULL);
		m_observer->observer_channel_get_bandwidth_event_counters(_network_observer_owner_simulation, m_observer_channel_index, bandwidth_event_type_count, bandwidth_event_counters);
		success = true;
	}

	return success;
}

void c_simulation_view::send_message(long message_type, long message_size, void const *message_payload) const
{
	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 493, m_observer!=NULL);
		m_observer->observer_channel_send_message(_network_observer_owner_simulation, m_observer_channel_index, false, message_type, message_size, message_payload);
	}
	else
	{
		match_assert(THIS_FILE, 499, is_dead(NULL));
	}
}

void c_simulation_view::no_longer_authority()
{
	match_assert(THIS_FILE, 509, exists());

	/* The original diagnostic omits the argument for the view description. */
	NETWORK_EVENT(_network_event_level_error, ("simulation:view: view %s is no longer the authority"));
	kill_view(_simulation_view_reason_no_longer_authority);
}

void c_simulation_view::go_out_of_sync()
{
	match_assert(THIS_FILE, 521, exists());
	match_assert(THIS_FILE, 522, m_view_type==_simulation_view_type_synchronous_to_remote_client);
	match_assert(THIS_FILE, 523, m_world!=NULL);

	NETWORK_EVENT(_network_event_level_error, ("simulation:view: view %s is OUT OF SYNC at update/time [#%d]/[#%d]", get_view_description(), m_world->get_next_update_number(), m_world->get_time()));

	random_seed_debug_out_of_sync();
	kill_view(_simulation_view_reason_out_of_sync);
}

void c_simulation_view::failed_to_join()
{
	match_assert(THIS_FILE, 539, exists());
	match_assert(THIS_FILE, 540, is_client_view());
	match_assert(THIS_FILE, 541, m_world!=NULL);

	NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s failed to join remote authority, dying", get_view_description()));

	kill_view(_simulation_view_reason_failed_to_join);
}

void c_simulation_view::update()
{
	match_assert(THIS_FILE, 553, exists());
	match_assert(THIS_FILE, 554, m_world!=NULL);

	if (!is_dead(NULL) && is_distributed())
	{
		match_assert(THIS_FILE, 559, m_distributed_view);
		if (m_distributed_view->m_entity_view.has_fatal_error())
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:view: fatal entity replication error raised, dying"));
			kill_view(_simulation_view_reason_replication_entity_error);
		}
		else if (m_distributed_view->m_event_view.has_fatal_error())
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:view: fatal event replication error raised, dying"));
			kill_view(_simulation_view_reason_replication_event_error);
		}
		else if (m_distributed_view->m_game_results_replicator.has_fatal_error())
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:view: fatal game results replication error raised, dying"));
			kill_view(_simulation_view_reason_replication_game_results_error);
		}
	}

	if (!is_dead(NULL) && is_distributed())
	{
		match_assert(THIS_FILE, 582, m_distributed_view);
		m_distributed_view->m_game_results_replicator.update();
	}
}

void c_simulation_view::set_view_establishment(long establishment_mode, long establishment_identifier)
{
	match_assert(THIS_FILE, 598, exists());
	match_assert(THIS_FILE, 599, establishment_mode>=0 && establishment_mode<k_simulation_view_establishment_mode_count);
	match_assert(THIS_FILE, 602, m_world!=NULL);
	match_assert(THIS_FILE, 603, m_channel_index!=NONE);

	if (is_dead(NULL))
	{
		match_assert(THIS_FILE, 608, establishment_mode==_simulation_view_establishment_mode_none);
	}

	bool valid_mode;
	if (establishment_mode < _simulation_view_establishment_mode_established)
	{
		valid_mode = establishment_identifier == NONE;
	}
	else if (establishment_mode == _simulation_view_establishment_mode_established)
	{
		valid_mode = establishment_identifier >= 0;
	}
	else
	{
		valid_mode = establishment_identifier == m_view_establishment_identifier && establishment_mode == m_view_establishment_mode + 1;
	}

	if (!valid_mode)
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:view: view %s mode logic error: not uniformly ascending while above established (%d/%d -> %d/%d)", get_view_description(), m_view_establishment_mode, m_view_establishment_identifier, establishment_mode, establishment_identifier));
		kill_view(_simulation_view_reason_mode_error);
	}
	else if (m_view_establishment_mode == establishment_mode && m_view_establishment_identifier == establishment_identifier)
	{
		NETWORK_EVENT(_network_event_level_status, ("simulation:view: view %s suppressing duplicate mode %d/%d", get_view_description(), m_view_establishment_mode, m_view_establishment_identifier));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_status, ("simulation:view: view %s mode change %d/%d -> %d/%d", get_view_description(), m_view_establishment_mode, m_view_establishment_identifier, establishment_mode, establishment_identifier));

		m_view_establishment_mode = establishment_mode;
		m_view_establishment_identifier = establishment_identifier;

		s_network_message_view_establishment message;
		csmemset(&message, 0, sizeof(message));
		message.establishment_mode = m_view_establishment_mode;
		message.establishment_identifier = m_view_establishment_identifier;
		send_message(_network_message_view_establishment, sizeof(message), &message);

		update_view_activation_state();
	}
}

bool c_simulation_view::handle_remote_establishment(long establishment_mode, long establishment_identifier)
{
	bool success = false;

	match_assert(THIS_FILE, 682, exists());
	match_assert(THIS_FILE, 683, establishment_mode>=0 && establishment_mode<k_simulation_view_establishment_mode_count);

	if (m_world != NULL && m_channel_index != NONE)
	{
		bool send_current_mode = false;
		long previous_mode = m_view_establishment_mode;
		long previous_identifier = m_view_establishment_identifier;
		long previous_remote_mode = m_remote_establishment_mode;
		long previous_remote_identifier = m_remote_establishment_identifier;

		m_remote_establishment_mode = establishment_mode;
		m_remote_establishment_identifier = establishment_identifier;

		if (is_dead(NULL))
		{
			NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote %s mode %d/%d -> %d/%d but we are dead (currently %d/%d)", get_view_description(), is_client_view() ? "client" : "authority", previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
		}
		else if (is_client_view())
		{
			if (m_view_establishment_mode < _simulation_view_establishment_mode_established)
			{
				match_assert(THIS_FILE, 721, m_view_establishment_identifier==NONE);

				if (m_remote_establishment_mode < _simulation_view_establishment_mode_established && m_remote_establishment_identifier == NONE)
				{
					NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote client mode %d/%d -> %d/%d is non-established (authority %d/%d)", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote client mode %d/%d -> %d/%d is erroneously established (authority %d/%d), resending", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
					send_current_mode = true;
				}
			}
			else if (m_view_establishment_mode == _simulation_view_establishment_mode_established)
			{
				match_assert(THIS_FILE, 745, m_view_establishment_identifier>=0);

				if (m_remote_establishment_mode == _simulation_view_establishment_mode_established && m_remote_establishment_identifier == m_view_establishment_identifier)
				{
					NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote client mode %d/%d -> %d/%d acknowledging establishment (authority %d/%d)", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				}
				else if (previous_remote_mode == _simulation_view_establishment_mode_established && previous_remote_identifier == m_view_establishment_identifier)
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:view: view %s remote client mode %d/%d -> %d/%d abort establishment (authority %d/%d), dying", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
					kill_view(_simulation_view_reason_mode_error);
				}
				else if (m_remote_establishment_mode < _simulation_view_establishment_mode_connected)
				{
					NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote client mode %d/%d -> %d/%d disconnects client (authority %d/%d), disconnecting", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
					set_view_establishment(_simulation_view_establishment_mode_connected, NONE);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote client mode %d/%d -> %d/%d does not establish (authority %d/%d), waiting", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
					send_current_mode = true;
				}
			}
			else
			{
				match_assert(THIS_FILE, 798, m_view_establishment_identifier>=0);

				if (m_remote_establishment_mode == _simulation_view_establishment_mode_none)
				{
					NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote client mode %d/%d -> %d/%d died (authority %d/%d), dying", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
					kill_view(_simulation_view_reason_remote_ended);
				}
				else if (m_remote_establishment_identifier == m_view_establishment_identifier && m_remote_establishment_mode > _simulation_view_establishment_mode_established && m_remote_establishment_mode <= m_view_establishment_mode && m_remote_establishment_mode == previous_remote_mode + 1)
				{
					NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote client mode %d/%d -> %d/%d acknowledged (authority %d/%d)", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:view: view %s remote client mode %d/%d -> %d/%d establishment error (authority %d/%d), dying", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
					kill_view(_simulation_view_reason_mode_error);
				}
			}
		}
		else
		{
			if (establishment_mode == _simulation_view_establishment_mode_established && m_view_establishment_identifier == NONE)
			{
				NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote authority mode %d/%d -> %d/%d initiating establishment (currently %d/%d)", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				set_view_establishment(establishment_mode, establishment_identifier);
			}
			else if (establishment_mode >= _simulation_view_establishment_mode_established && m_view_establishment_identifier == establishment_identifier)
			{
				NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote authority mode %d/%d -> %d/%d continuing establishment (currently %d/%d)", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				set_view_establishment(establishment_mode, establishment_identifier);
			}
			else if (m_view_establishment_mode >= _simulation_view_establishment_mode_established)
			{
				NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote authority mode %d/%d -> %d/%d disconnects us (currently %d/%d), dying", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				kill_view(_simulation_view_reason_remote_ended);
			}
			else if (previous_remote_mode == _simulation_view_establishment_mode_none && establishment_mode > _simulation_view_establishment_mode_none)
			{
				NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote authority mode %d/%d -> %d/%d newly created, resending local mode %d/%d", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				send_current_mode = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s remote authority mode %d/%d -> %d/%d ignored as unestablished/unrecognized (currently %d/%d)", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
			}
		}

		if (send_current_mode)
		{
			s_network_message_view_establishment message;
			csmemset(&message, 0, sizeof(message));
			message.establishment_mode = m_view_establishment_mode;
			message.establishment_identifier = m_view_establishment_identifier;
			send_message(_network_message_view_establishment, sizeof(message), &message);
		}

		update_view_activation_state();
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:view: view %s ignoring mode %d/%d, not attached to a channel", get_view_description(), establishment_mode, establishment_identifier));
	}

	return success;
}

void c_simulation_view::notify_closed()
{
	match_assert(THIS_FILE, 912, exists());
	match_assert(THIS_FILE, 913, m_channel_index!=NONE);
	match_assert(THIS_FILE, 914, m_channel_connection_identifier!=NONE);

	NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s channel closed at update/time [#%d]/[#%d]", get_view_description(), m_world->get_next_update_number(), m_world->get_time()));

	kill_view(_simulation_view_reason_channel_disconnect);
	detach_observer_channel();
}

bool c_simulation_view::client_join_is_finished() const
{
	bool join_finished = false;

	match_assert(THIS_FILE, 933, exists());
	match_assert(THIS_FILE, 934, is_client_view());
	match_assert(THIS_FILE, 935, m_view_establishment_mode==_simulation_view_establishment_mode_joining);

	if (is_distributed())
	{
		if (distributed_join_in_progress())
		{
			// the distributed join is still running
		}
		else
		{
			join_finished = true;
		}
	}
	else
	{
		if (synchronous_catchup_in_progress() && synchronous_catchup_items_to_send() > 0)
		{
			// the gamestate catchup still has data to send
		}
		else
		{
			join_finished = true;
		}
	}

	return join_finished;
}

unsigned long c_simulation_view::get_acknowledged_player_mask() const
{
	match_assert(THIS_FILE, 968, exists());
	match_assert(THIS_FILE, 969, is_client_view());
	match_assert(THIS_FILE, 970, established());

	return m_simulation_player_acknowledged_mask;
}

void c_simulation_view::force_unacknowledge_player(long player_index)
{
	match_assert(THIS_FILE, 979, exists());
	match_assert(THIS_FILE, 980, is_client_view());
	match_assert(THIS_FILE, 981, established());
	match_assert(THIS_FILE, 985, m_world);
	match_assert(THIS_FILE, 986, !TEST_BIT(m_world->get_player_active_mask(), player_index));
	match_assert(THIS_FILE, 988, player_index>=0 && player_index<k_maximum_players);

	SET_BIT(m_simulation_player_acknowledged_mask, player_index, false);
	m_world->verify_player_activation();
}

bool c_simulation_view::handle_player_acknowledge(unsigned long player_valid_mask, unsigned long player_in_game_mask, s_player_identifier const *player_identifiers)
{
	bool handled = false;

	match_assert(THIS_FILE, 1004, player_identifiers);
	match_assert(THIS_FILE, 1005, exists());
	match_assert(THIS_FILE, 1006, m_world!=NULL);
	match_assert(THIS_FILE, 1007, is_client_view());

	if (established())
	{
		long player_index;
		unsigned long previous_acknowledged_mask = m_simulation_player_acknowledged_mask;
		unsigned long acknowledged_mask = 0;
		for (player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (TEST_BIT(player_valid_mask, player_index) && TEST_BIT(player_in_game_mask, player_index) && m_world->player_is_in_game(player_index, &player_identifiers[player_index]))
			{
				SET_BIT(acknowledged_mask, player_index, true);
			}
		}

		if (client_in_game())
		{
			unsigned long player_active_mask = m_world->get_player_active_mask();
			if (TEST_MASK(player_active_mask, ~acknowledged_mask))
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:view: view [%s] player-acknowledge exists/ingame [0x%04X]/[0x%04X]: ack [0x%04X] -> [0x%04X] unacknowledges active players (host exists/ingame/active [0x%04X]/[0x%04X]/[0x%04X]), view must die", get_view_description(), player_valid_mask, player_in_game_mask, previous_acknowledged_mask, acknowledged_mask, m_world->get_player_exists_mask(), m_world->get_player_in_game_mask(), m_world->get_player_active_mask()));
				kill_view(_simulation_view_reason_player_activation_error);
			}
		}

		m_simulation_player_acknowledged_mask = acknowledged_mask;
		m_world->verify_player_activation();

		NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s player-acknowledge exists/ingame 0x%04X/0x%04X: ack %s/0x%04X -> %s/0x%04X (host exists/ingame/active 0x%04X/0x%04X/0x%04X)",
			get_view_description(),
			player_valid_mask,
			player_in_game_mask,
			client_in_game() ? "ingame" : "joining",
			previous_acknowledged_mask,
			!established() ? "dying" : (m_world->view_has_acknowledged_active_players(this) ? "ready" : "pending"),
			acknowledged_mask,
			m_world->get_player_exists_mask(),
			m_world->get_player_in_game_mask(),
			m_world->get_player_active_mask()));

		handled = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:view: view %s ignoring player-acknowledge 0x%04X/0x%04X, not established (mode %d/%d remote %d/%d)", get_view_description(), player_valid_mask, player_in_game_mask, m_view_establishment_mode, m_view_establishment_identifier, m_remote_establishment_mode, m_remote_establishment_identifier));
	}

	return handled;
}

bool c_simulation_view::handle_synchronous_update(struct simulation_update const *update)
{
	bool success = false;

	match_assert(THIS_FILE, 1075, exists());
	match_assert(THIS_FILE, 1076, m_view_type==_simulation_view_type_synchronous_to_remote_authority);
	match_assert(THIS_FILE, 1077, m_world!=NULL);
	match_assert(THIS_FILE, 1078, update);

	if (m_world->time_running())
	{
		success = m_world->handle_synchronous_update(update);
	}

	return success;
}

bool c_simulation_view::handle_synchronous_join(long next_update_number)
{
	bool success = false;

	match_assert(THIS_FILE, 1095, exists());
	match_assert(THIS_FILE, 1096, m_view_type==_simulation_view_type_synchronous_to_remote_authority);
	match_assert(THIS_FILE, 1097, m_world!=NULL);
	match_assert(THIS_FILE, 1099, next_update_number>=0);

	if (m_world->get_state() == _simulation_world_state_joining && !m_world->synchronous_gamestate_write_in_progress())
	{
		if (m_world->synchronous_gamestate_write_begin())
		{
			NETWORK_EVENT(_network_event_level_message, ("simulation:view: synchronous-join received at [#%d] (currently  [#%d])", next_update_number, game_time_get()));

			match_assert(THIS_FILE, 1112, !m_world->time_running());
			m_world->time_start(next_update_number);
			m_world->time_set_immediate_update(true);
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:view: synchronous-join unable to begin gamestate write"));
			kill_view(_simulation_view_reason_synchronous_catchup_fail);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:view: synchronous-join rejected, world is in state #%d (gamestate-write %s)", m_world->get_state(), m_world->synchronous_gamestate_write_in_progress() ? "in-progress" : "not-in-progress"));
	}

	return success;
}

bool c_simulation_view::handle_distributed_game_results(long establishment_identifier, long update_number, s_game_results_incremental_update const *incremental_update)
{
	bool success = false;

	match_assert(THIS_FILE, 1145, exists());
	match_assert(THIS_FILE, 1146, m_view_type==_simulation_view_type_distributed_to_remote_authority);
	match_assert(THIS_FILE, 1147, m_distributed_view);

	if (establishment_identifier == m_view_establishment_identifier)
	{
		success = m_distributed_view->m_game_results_replicator.handle_update(update_number, incremental_update);
	}
	else if (establishment_identifier < m_view_establishment_identifier)
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:view: ignoring incremental game results (message establishment identifier %d < current %d)", establishment_identifier, m_view_establishment_identifier));
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:view: failing to handle incremental game results (message establishment identifier [%d] > current [%d])", establishment_identifier, m_view_establishment_identifier));
	}

	return success;
}

bool c_simulation_view::handle_synchronous_gamestate(long gamestate_chunk_offset, long gamestate_chunk_size, void const *gamestate_chunk_data)
{
	bool success = false;

	match_assert(THIS_FILE, 1183, exists());
	match_assert(THIS_FILE, 1184, m_view_type==_simulation_view_type_synchronous_to_remote_authority);
	match_assert(THIS_FILE, 1185, m_world!=NULL);

	if (m_world->synchronous_gamestate_write_in_progress())
	{
		if (gamestate_chunk_size > 0)
		{
			success = m_world->synchronous_gamestate_write_compressed(gamestate_chunk_offset, gamestate_chunk_size, gamestate_chunk_data);
		}
		else
		{
			success = m_world->synchronous_gamestate_write_decompress(gamestate_chunk_offset);
		}

		if (!success)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:view: synchronous-gamestate block %d@%d rejected, gamestate write has failed", gamestate_chunk_size, gamestate_chunk_offset));
			kill_view(_simulation_view_reason_synchronous_catchup_fail);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:view: synchronous-gamestate rejected, world has no gamestate-write in progress (state #%d)", m_world->get_state()));
	}

	return success;
}

bool c_simulation_view::handle_synchronous_actions(long action_number, long client_update_number, bool out_of_sync, unsigned long valid_user_mask, player_action const *user_actions)
{
	bool success = false;

	match_assert(THIS_FILE, 1227, exists());
	match_assert(THIS_FILE, 1228, m_view_type==_simulation_view_type_synchronous_to_remote_client);
	match_assert(THIS_FILE, 1229, m_world!=NULL);

	if (out_of_sync)
	{
		go_out_of_sync();
		success = true;
	}
	else if (action_number < m_synchronous_received_action_number || client_update_number < m_synchronous_acknowledged_update_number)
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:view: view %s synchronous-actions discarded action/update [#%d]/[#%d] < most recent [#%d]/[#%d]", get_view_description(), action_number, client_update_number, m_synchronous_received_action_number, m_synchronous_acknowledged_update_number));
	}
	else if (client_update_number >= m_world->get_next_update_number())
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:view: view [%s] synchronous-actions discarded action/update [#%d]/[#%d] in the future (update/time [#%d]/[#%d])", get_view_description(), action_number, client_update_number, m_world->get_next_update_number(), m_world->get_time()));
	}
	else if (m_world->get_state() == _simulation_world_state_active)
	{
		m_synchronous_received_action_number = action_number;
		m_synchronous_acknowledged_update_number = client_update_number;
		m_world->handle_synchronous_client_actions(&m_remote_machine_identifier, valid_user_mask, user_actions);
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s synchronous-actions discarded action/update [#%d]/[#%d], world not active", get_view_description(), action_number, client_update_number));
		success = true;
	}

	return success;
}

void c_simulation_view::dispatch_synchronous_actions(unsigned long valid_user_mask, player_action const *user_actions)
{
	long user_index;

	match_assert(THIS_FILE, 1280, exists());
	match_assert(THIS_FILE, 1281, m_view_type==_simulation_view_type_synchronous_to_remote_authority);
	match_assert(THIS_FILE, 1282, m_world!=NULL);

	if (active())
	{
		s_network_message_synchronous_actions message;
		csmemset(&message, 0, sizeof(message));
		message.action_number = m_synchronous_next_action_number++;
		message.current_update_number = m_world->get_next_update_number() - 1;
		message.out_of_sync = m_world->is_out_of_sync();
		message.valid_user_mask = valid_user_mask;
		for (user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (TEST_BIT(valid_user_mask, user_index))
			{
				message.user_actions[user_index] = user_actions[user_index];
			}
		}
		send_message(_network_message_synchronous_actions, sizeof(message), &message);
	}
}

void c_simulation_view::dispatch_synchronous_update(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 1312, exists());
	match_assert(THIS_FILE, 1313, m_view_type==_simulation_view_type_synchronous_to_remote_client);
	match_assert(THIS_FILE, 1314, m_world!=NULL);
	match_assert(THIS_FILE, 1315, update);

	if (m_view_establishment_mode == _simulation_view_establishment_mode_active)
	{
		s_network_message_synchronous_update message;
		csmemset(&message, 0, sizeof(message));
		message.update = *update;
		send_message(_network_message_synchronous_update, sizeof(message), &message);
	}
	else if (synchronous_catchup_in_progress())
	{
		if (synchronous_catchup_submit_simulation_update(update))
		{
			synchronous_catchup_send_data();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:view: view [%s] synchronous-catchup failed to submit update [#%d]", get_view_description(), update->update_number));
			kill_view(_simulation_view_reason_synchronous_catchup_fail);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_verbose, ("simulation:view: view %s not yet in game, skipping synchronous-update [#%d]", get_view_description(), update->update_number));
	}
}

long c_simulation_view::synchronous_client_get_acknowledged_update_number()
{
	match_assert(THIS_FILE, 1359, exists());
	match_assert(THIS_FILE, 1360, m_view_type==_simulation_view_type_synchronous_to_remote_client);

	return m_synchronous_acknowledged_update_number;
}

void c_simulation_view::synchronous_client_block(bool blocked)
{
	match_assert(THIS_FILE, 1370, exists());
	match_assert(THIS_FILE, 1371, m_view_type==_simulation_view_type_synchronous_to_remote_client);

	if (blocked && !m_synchronous_client_blocked)
	{
		m_synchronous_client_block_start_time = network_time_get();
	}
	m_synchronous_client_blocked = blocked;

	if (m_synchronous_client_blocked && network_time_since(m_synchronous_client_block_start_time) >= k_synchronous_client_maximum_block_milliseconds)
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:view: view [%s] has blocked for [%dms] and is now dead at update/time [#%d]/[#%d]", get_view_description(), network_time_since(m_synchronous_client_block_start_time), m_world->get_next_update_number(), m_world->get_time()));
		kill_view(_simulation_view_reason_synchronous_block);
	}
}

bool c_simulation_view::synchronous_catchup_in_progress() const
{
	match_assert(THIS_FILE, 1397, exists());
	match_assert(THIS_FILE, 1398, m_world!=NULL);
	match_assert(THIS_FILE, 1399, m_view_type==_simulation_view_type_synchronous_to_remote_client);

	return m_synchronous_catchup_buffer != NULL;
}

long c_simulation_view::synchronous_catchup_attempt_count() const
{
	match_assert(THIS_FILE, 1408, exists());
	match_assert(THIS_FILE, 1409, m_world!=NULL);

	return m_synchronous_catchup_attempt_count;
}

long c_simulation_view::synchronous_catchup_items_to_send() const
{
	match_assert(THIS_FILE, 1418, exists());
	match_assert(THIS_FILE, 1419, m_world!=NULL);
	match_assert(THIS_FILE, 1420, synchronous_catchup_in_progress());

	return m_synchronous_catchup_stream_items;
}

void c_simulation_view::update_view_activation_state()
{
	bool simulation_established = false;
	bool simulation_active = false;
	if (m_world != NULL && m_channel_index != NONE && m_view_establishment_identifier == m_remote_establishment_identifier)
	{
		simulation_established = m_view_establishment_mode >= _simulation_view_establishment_mode_established && m_remote_establishment_mode >= _simulation_view_establishment_mode_established;
		simulation_active = m_view_establishment_mode >= _simulation_view_establishment_mode_active && m_remote_establishment_mode >= _simulation_view_establishment_mode_active;
	}

	match_assert(THIS_FILE, 1446, !(simulation_active && !simulation_established));

	if (simulation_established != established())
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s simulation is now %s", get_view_description(), simulation_established ? "ESTABLISHED" : "NON-ESTABLISHED"));
		m_channel_interface.set_established(simulation_established);

		if (!simulation_established)
		{
			if (is_client_view())
			{
				m_simulation_player_acknowledged_mask = 0;
				if (m_view_type == _simulation_view_type_synchronous_to_remote_client)
				{
					m_synchronous_received_action_number = NONE;
					m_synchronous_acknowledged_update_number = NONE;
					if (synchronous_catchup_in_progress())
					{
						synchronous_catchup_terminate();
					}
				}
				else if (m_view_type == _simulation_view_type_distributed_to_remote_client)
				{
					distributed_join_terminate();
				}
			}
			else if (m_view_type == _simulation_view_type_synchronous_to_remote_authority)
			{
				m_synchronous_next_action_number = 0;
			}
		}

		if (is_distributed())
		{
			m_distributed_view->m_game_results_replicator.handle_view_establishment(simulation_established);
		}
		m_world->handle_view_establishment(this, simulation_established);
	}

	if (m_simulation_active != simulation_active)
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s simulation is now %s", get_view_description(), simulation_active ? "ACTIVE" : "INACTIVE"));
		m_simulation_active = simulation_active;
		m_world->handle_view_activation(this, m_simulation_active);
	}
}

void c_simulation_view::kill_view(long death_reason)
{
	if (!is_dead(NULL))
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s dying (%s) in mode %d/%d", get_view_description(), get_death_reason_string(death_reason), m_view_establishment_mode, m_view_establishment_identifier));
		set_view_establishment(_simulation_view_establishment_mode_none, NONE);
		m_view_death_reason = death_reason;
	}
}

bool c_simulation_view::synchronous_catchup_initiate()
{
	bool success = false;
	long const catchup_buffer_size = 512 * 1024;
	long const gamestate_buffer_size = 256 * 1024;
	long const scratch_buffer_size = k_data_compression_scratch_size;

	match_assert(THIS_FILE, 1547, exists());
	match_assert(THIS_FILE, 1548, m_world!=NULL);
	match_assert(THIS_FILE, 1549, m_view_type==_simulation_view_type_synchronous_to_remote_client);
	match_assert(THIS_FILE, 1550, !synchronous_catchup_in_progress());
	match_assert(THIS_FILE, 1551, m_synchronous_catchup_buffer==NULL);

	m_synchronous_catchup_attempt_count++;

	void *catchup_buffer = texture_cache_malloc(catchup_buffer_size, _texture_cache_allocation_more_reliable, THIS_FILE, 1557, this, NULL, synchronous_catchup_buffer_deallocated_callback);
	void *gamestate_buffer = texture_cache_malloc(gamestate_buffer_size, _texture_cache_allocation_more_reliable, THIS_FILE, 1558, NULL, NULL, NULL);
	void *scratch_buffer = texture_cache_malloc(scratch_buffer_size, _texture_cache_allocation_more_reliable, THIS_FILE, 1559, NULL, NULL, NULL);
	if (catchup_buffer != NULL && gamestate_buffer != NULL && scratch_buffer != NULL)
	{
		m_synchronous_catchup_buffer = catchup_buffer;
		m_synchronous_catchup_buffer_size = catchup_buffer_size;
		m_synchronous_catchup_stream.set_enforcement(true);
		m_synchronous_catchup_stream.attach(m_synchronous_catchup_buffer_size, (byte *)m_synchronous_catchup_buffer);
		m_synchronous_catchup_stream_items = 0;
		success = true;

		s_synchronous_catchup_item_header join_header;
		csmemset(&join_header, 0, sizeof(join_header));
		join_header.item_type = _synchronous_catchup_item_join;
		join_header.item_size = 0;
		join_header.item_value = m_world->get_next_update_number();
		if (m_synchronous_catchup_stream.add_block(sizeof(join_header), &join_header) != NONE)
		{
			m_synchronous_catchup_stream_items++;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:view: view [%s] synchronous-catchup failed to add join-initiate ([%d] bytes)", get_view_description(), sizeof(join_header)));
			success = false;
		}

		if (success)
		{
			long gamestate_size;
			m_world->synchronous_gamestate_read_begin(&gamestate_size);
			if (!synchronous_catchup_submit_gamestate(gamestate_size, gamestate_buffer, gamestate_buffer_size, scratch_buffer, scratch_buffer_size))
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:view: view [%s] synchronous-catchup failed to read and submit gamestate", get_view_description()));
				success = false;
			}
			m_world->synchronous_gamestate_read_end();
		}

		if (!success)
		{
			synchronous_catchup_terminate();
		}
	}
	else if (catchup_buffer != NULL)
	{
		texture_cache_free(catchup_buffer, THIS_FILE, 1633);
	}

	if (gamestate_buffer != NULL)
	{
		texture_cache_free(gamestate_buffer, THIS_FILE, 1638);
	}

	if (scratch_buffer != NULL)
	{
		texture_cache_free(scratch_buffer, THIS_FILE, 1643);
	}

	match_assert(THIS_FILE, 1647, success==synchronous_catchup_in_progress());

	return success;
}

void c_simulation_view::synchronous_catchup_complete()
{
	match_assert(THIS_FILE, 1656, synchronous_catchup_in_progress());
	match_assert(THIS_FILE, 1657, m_synchronous_catchup_stream_items==0);

	synchronous_catchup_terminate();
}

void c_simulation_view::synchronous_catchup_terminate()
{
	if (synchronous_catchup_in_progress())
	{
		m_synchronous_catchup_stream.detach();
		match_assert(THIS_FILE, 1671, m_synchronous_catchup_buffer!=NULL);
		texture_cache_free(m_synchronous_catchup_buffer, THIS_FILE, 1672);
		m_synchronous_catchup_buffer = NULL;
		m_synchronous_catchup_buffer_size = 0;
	}
}

void c_simulation_view::synchronous_catchup_send_data()
{
	long items_sent = 0;
	bool send_more = true;

	match_assert(THIS_FILE, 1687, synchronous_catchup_in_progress());

	while (send_more)
	{
		send_more = false;
		if (!established())
		{
			// nothing can be sent until the view is established
		}
		else if (m_synchronous_catchup_stream_items == 0)
		{
			// everything queued has been sent
		}
		else
		{
			long const k_message_space_required = 1536;
			c_network_channel *channel = network_channel_get(m_channel_index);
			bool item_transmitted;
			if (channel->get_message_space_available() >= k_message_space_required)
			{
				s_synchronous_catchup_item_header item_header;
#ifdef OPENH2_NATIVE
				/* port: updates can use the full positive range of the signed item size. */
				byte item_data[SHORT_MAX];
				if (m_synchronous_catchup_stream.current_size() < (long)sizeof(item_header))
				{
					kill_view(_simulation_view_reason_synchronous_catchup_fail);
					return;
				}
#else
				byte item_data[k_synchronous_catchup_maximum_gamestate_block_size];
#endif

				item_transmitted = false;
				m_synchronous_catchup_stream.remove_block(sizeof(item_header), &item_header);
#ifdef OPENH2_NATIVE
				/* port: check each queued record against its producer before removing data. */
				if (item_header.item_size < 0 || item_header.item_size > m_synchronous_catchup_stream.current_size() ||
					(item_header.item_type == _synchronous_catchup_item_join && item_header.item_size != 0) ||
					(item_header.item_type == _synchronous_catchup_item_gamestate && item_header.item_size > k_synchronous_catchup_maximum_gamestate_block_size) ||
					(item_header.item_type == _synchronous_catchup_item_update && !item_header.item_size) ||
					item_header.item_type < 0 || item_header.item_type >= k_synchronous_catchup_item_type_count)
				{
					kill_view(_simulation_view_reason_synchronous_catchup_fail);
					return;
				}
#endif
				if (item_header.item_size > 0)
				{
					m_synchronous_catchup_stream.remove_block(item_header.item_size, item_data);
				}

				switch (item_header.item_type)
				{
				case _synchronous_catchup_item_join:
				{
					s_network_message_synchronous_join message;
					csmemset(&message, 0, sizeof(message));
					message.next_update_number = item_header.item_value;
					send_message(_network_message_synchronous_join, sizeof(message), &message);
					item_transmitted = true;
				}
				break;
				case _synchronous_catchup_item_gamestate:
				{
#ifdef OPENH2_NATIVE
					/* port: reserve only the header and one checked gamestate block. */
					byte message_buffer[sizeof(s_network_message_synchronous_gamestate) + k_synchronous_catchup_maximum_gamestate_block_size];
#else
					byte message_buffer[k_network_message_maximum_size];
#endif
					s_network_message_synchronous_gamestate *message = (s_network_message_synchronous_gamestate *)message_buffer;
					void *gamestate_data = message_buffer + sizeof(s_network_message_synchronous_gamestate);
					csmemset(message, 0, sizeof(*message));
					message->gamestate_offset = item_header.item_value;
					message->gamestate_size = item_header.item_size;
					if (message->gamestate_size > 0)
					{
						match_assert(THIS_FILE, 1751, message->gamestate_size>0 && sizeof(*message)+message->gamestate_size<=sizeof(message_buffer));
						csmemcpy(gamestate_data, item_data, message->gamestate_size);
					}
					send_message(_network_message_synchronous_gamestate, sizeof(*message) + message->gamestate_size, message);
					item_transmitted = true;
				}
				break;
				case _synchronous_catchup_item_update:
				{
					s_network_message_synchronous_update message;
					csmemset(&message, 0, sizeof(message));
					if (simulation_update_read_from_buffer(&message.update, item_header.item_size, item_data))
					{
						send_message(_network_message_synchronous_update, sizeof(message), &message);
						item_transmitted = true;
					}
				}
				break;
				default:
					match_unreachable(THIS_FILE, 1779);
				}

				if (item_transmitted)
				{
					m_synchronous_catchup_stream_items--;
					items_sent++;
					send_more = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:view: view [%s] synchronous-catchup failed to send item (type %d size [%d]-bytes)", get_view_description(), item_header.item_type, item_header.item_size));
					kill_view(_simulation_view_reason_synchronous_catchup_fail);
				}
			}
		}
	}
}

bool c_simulation_view::synchronous_catchup_submit_gamestate(long gamestate_size, void *temporary_buffer, long temporary_buffer_size, void *scratch_buffer, long scratch_buffer_size)
{
	bool success = false;

	match_assert(THIS_FILE, 1818, synchronous_catchup_in_progress());
	match_assert(THIS_FILE, 1819, temporary_buffer);
	match_assert(THIS_FILE, 1820, temporary_buffer_size>0);
	match_assert(THIS_FILE, 1821, scratch_buffer);
	match_assert(THIS_FILE, 1822, scratch_buffer_size>0);

	unsigned long compressed_size;
	{
		void const *uncompressed_gamestate;
		m_world->synchronous_gamestate_read(0, gamestate_size, &uncompressed_gamestate);
		success = runtime_data_compress(uncompressed_gamestate, gamestate_size, temporary_buffer, &compressed_size, temporary_buffer_size, k_zlib_compression_best, scratch_buffer_size, scratch_buffer);
	}
	if (success)
	{
		long block_offset = 0;
		long size_remaining = compressed_size;
		while (success && size_remaining > 0)
		{
			void *block_data = offset_pointer(temporary_buffer, block_offset);
			s_synchronous_catchup_item_header block_header;
			csmemset(&block_header, 0, sizeof(block_header));
			block_header.item_type = _synchronous_catchup_item_gamestate;
			block_header.item_size = (short)MIN(size_remaining, k_synchronous_catchup_maximum_gamestate_block_size);
			block_header.item_value = block_offset;
			if (m_synchronous_catchup_stream.add_block(sizeof(block_header), &block_header) != NONE && m_synchronous_catchup_stream.add_block(block_header.item_size, block_data) != NONE)
			{
				block_offset += block_header.item_size;
				size_remaining -= block_header.item_size;
				m_synchronous_catchup_stream_items++;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:view: view [%s] synchronous-catchup failed to add add gamestate block ([%d] + [%d@%d] bytes)", get_view_description(), sizeof(block_header), block_header.item_size, block_offset));
				success = false;
			}
		}

		if (success)
		{
			s_synchronous_catchup_item_header finish_header;
			csmemset(&finish_header, 0, sizeof(finish_header));
			finish_header.item_type = _synchronous_catchup_item_gamestate;
			finish_header.item_size = 0;
			finish_header.item_value = block_offset;
			if (m_synchronous_catchup_stream.add_block(sizeof(finish_header), &finish_header) != NONE)
			{
				m_synchronous_catchup_stream_items++;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:view: view [%s] synchronous-catchup failed to add gamestate-finish block ([%d] bytes)", get_view_description(), sizeof(finish_header)));
				success = false;
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:view: view [%s] synchronous-catchup failed to compress gamestate ([%d] -> [%d] bytes)", get_view_description(), gamestate_size, temporary_buffer_size));
	}

	return success;
}

bool c_simulation_view::synchronous_catchup_submit_simulation_update(struct simulation_update const *update)
{
	bool success = false;

	match_assert(THIS_FILE, 1907, synchronous_catchup_in_progress());

	byte encoded_buffer[k_network_message_maximum_size];
	long encoded_size;
	if (simulation_update_write_to_buffer(update, sizeof(encoded_buffer), encoded_buffer, &encoded_size))
	{
#ifdef OPENH2_NATIVE
		/* port: reject an unrepresentable length before adding either block. */
		if (encoded_size <= 0 || encoded_size > SHORT_MAX)
			return false;
#endif
		s_synchronous_catchup_item_header update_header;
		csmemset(&update_header, 0, sizeof(update_header));
		update_header.item_type = _synchronous_catchup_item_update;
		update_header.item_size = (short)encoded_size;
		update_header.item_value = update->update_number;
		if (m_synchronous_catchup_stream.add_block(sizeof(update_header), &update_header) != NONE && m_synchronous_catchup_stream.add_block(encoded_size, encoded_buffer) != NONE)
		{
			m_synchronous_catchup_stream_items++;
			success = true;
		}
	}

	return success;
}

void c_simulation_view::synchronous_catchup_buffer_deallocated(void *buffer)
{
	match_assert(THIS_FILE, 1937, buffer!=NULL);

	if (m_view_type == _simulation_view_type_synchronous_to_remote_client && synchronous_catchup_in_progress())
	{
		if (m_synchronous_catchup_buffer == buffer)
		{
			synchronous_catchup_terminate();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_critical, ("simulation:view: texture cache deallocated buffer at 0x%08X and called view at 0x%08X but the buffer does not match (ours is 0x%08X)", buffer, this, m_synchronous_catchup_buffer));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_critical, ("simulation:view: texture cache deallocated buffer at 0x%08X and called view at 0x%08X but we do not have any buffer", buffer, this));
	}
}

void c_simulation_view::synchronous_catchup_buffer_deallocated_callback(void *buffer, void *user_data)
{
	c_simulation_view *view = (c_simulation_view *)user_data;
	match_assert(THIS_FILE, 1969, view!=NULL);

	view->synchronous_catchup_buffer_deallocated(buffer);
}

bool c_simulation_view::distributed_join_initiate()
{
	match_assert(THIS_FILE, 1978, is_distributed());
	match_assert(THIS_FILE, 1979, m_distributed_view);

	NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s distributed-join initiated", get_view_description()));

	m_distributed_view->m_entity_view.start_replication();
	return true;
}

bool c_simulation_view::distributed_join_in_progress() const
{
	bool in_progress = false;

	match_assert(THIS_FILE, 1993, m_world!=NULL);
	match_assert(THIS_FILE, 1994, is_distributed());
	match_assert(THIS_FILE, 1995, m_distributed_view);

	if (m_distributed_view->m_entity_view.is_replicating())
	{
		c_simulation_entity_database *entity_database = m_world->get_entity_database();
		long entity_index = NONE;
		do
		{
			entity_index = m_distributed_view->m_entity_view.pending_creations_iterate(entity_index);
			if (entity_index != NONE && entity_database->entity_is_required_to_join(entity_index))
			{
				s_simulation_entity *entity = entity_database->entity_get(entity_index);

				NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s join in progress, entity 0x%8X [TYPE: %d %s] is required to join", get_view_description(), entity_index, entity->entity_type, entity_database->get_entity_type_name(entity->entity_type)));

				in_progress = true;
				break;
			}
		}
		while (entity_index != NONE);
	}

	NETWORK_EVENT(_network_event_level_verbose, ("simulation:view: view %s join in-progress %s", get_view_description(), in_progress ? "true" : "false"));

	return in_progress;
}

void c_simulation_view::distributed_join_complete()
{
}

void c_simulation_view::distributed_join_terminate()
{
	match_assert(THIS_FILE, 2041, is_distributed());
	match_assert(THIS_FILE, 2042, m_distributed_view);

	if (m_distributed_view->m_entity_view.is_replicating())
	{
		NETWORK_EVENT(_network_event_level_message, ("simulation:view: view %s distributed-join terminated", get_view_description()));

		m_distributed_view->m_entity_view.stop_replication();
	}
}

c_replication_control_view *c_simulation_view::get_control_view()
{
	match_assert(THIS_FILE, 2058, exists());
	match_assert(THIS_FILE, 2060, m_view_type==_simulation_view_type_distributed_to_remote_authority || m_view_type==_simulation_view_type_distributed_to_remote_client);
	match_assert(THIS_FILE, 2061, m_distributed_view);

	return &m_distributed_view->m_control_view;
}

void c_simulation_view::get_statistics(s_simulation_view_statistics *statistics)
{
	csmemset(statistics, 0, sizeof(*statistics));
	if (is_distributed())
	{
		match_assert(THIS_FILE, 2075, m_distributed_view);
		m_distributed_view->m_entity_view.get_statistics(&statistics->entity);
		m_distributed_view->m_event_view.get_statistics(&statistics->event);
	}
}

void c_game_results_replicator::initialize(c_simulation_view *view)
{
	NETWORK_EVENT(_network_event_level_message, ("simulation:view: game results replicator being initialized"));

	match_assert(THIS_FILE, 2090, view!=NULL);

	m_view = view;
	m_receiving_updates = false;
	m_sending_updates = false;
	m_fatal_error = false;
}

void c_game_results_replicator::destroy()
{
	NETWORK_EVENT(_network_event_level_message, ("simulation:view: game results replicator being destroyed"));

	match_assert(THIS_FILE, 2105, !m_sending_updates);
	match_assert(THIS_FILE, 2106, !m_receiving_updates);
}

void c_game_results_replicator::handle_view_establishment(bool simulation_established)
{
	match_assert(THIS_FILE, 2114, m_view);
	match_assert(THIS_FILE, 2115, m_view->is_distributed());

	if (simulation_established)
	{
		match_assert(THIS_FILE, 2120, !m_sending_updates);
		match_assert(THIS_FILE, 2121, !m_receiving_updates);

		if (m_view->is_client_view())
		{
			start_sending_updates();
		}
		else
		{
			start_receiving_updates();
		}
	}
	else
	{
		if (m_sending_updates)
		{
			stop_sending_updates();
		}

		if (m_receiving_updates)
		{
			stop_receiving_updates();
		}

		match_assert(THIS_FILE, 2146, !m_sending_updates);
		match_assert(THIS_FILE, 2147, !m_receiving_updates);
	}
}

void c_game_results_replicator::update()
{
	if (m_view->is_distributed() && m_view->established())
	{
		if (m_view->is_client_view())
		{
			match_assert(THIS_FILE, 2163, m_sending_updates);
			match_assert(THIS_FILE, 2164, !game_results_get_game_updating());
		}
		else
		{
			match_assert(THIS_FILE, 2169, m_receiving_updates);
			match_assert(THIS_FILE, 2170, !game_results_get_game_recording());
			match_assert(THIS_FILE, 2171, game_results_get_game_updating());
		}

		if (m_sending_updates && game_results_get_game_recording())
		{
			if (m_update_timestamp == NONE ||
				(!m_game_results_incremental.finalized && game_results_get_game_finalized()) ||
				network_time_since(m_update_timestamp) > g_network_configuration.simulation.view.game_results_update_interval_msec)
			{
				if (!m_view->observer_channel_backlogged())
				{
					send_game_results_update();
				}
				else
				{
					m_view->observer_channel_waiting_on_backlog(_network_message_distributed_game_results);
				}
			}
		}
	}
}

void c_game_results_replicator::start_sending_updates()
{
	NETWORK_EVENT(_network_event_level_status, ("simulation:view: starting to send game result updates"));

	match_assert(THIS_FILE, 2206, !m_sending_updates);

	csmemset(&m_game_results_incremental, 0, sizeof(m_game_results_incremental));
	m_update_timestamp = NONE;
	m_update_number = 0;
	m_sending_updates = true;
}

void c_game_results_replicator::stop_sending_updates()
{
	NETWORK_EVENT(_network_event_level_message, ("simulation:view: stopping the sending of game result updates"));

	match_assert(THIS_FILE, 2225, m_sending_updates);

	m_sending_updates = false;
}

void c_game_results_replicator::start_receiving_updates()
{
	NETWORK_EVENT(_network_event_level_message, ("simulation:view: starting to receive game result updates"));

	match_assert(THIS_FILE, 2236, !m_receiving_updates);

	csmemset(&m_game_results_incremental, 0, sizeof(m_game_results_incremental));
	m_update_number = 0;
	game_results_start_updating();
	m_receiving_updates = true;
}

void c_game_results_replicator::stop_receiving_updates()
{
	NETWORK_EVENT(_network_event_level_message, ("simulation:view: stoping the reception of game result updates"));

	game_results_stop_updating();
	match_assert(THIS_FILE, 2256, m_receiving_updates);

	m_receiving_updates = false;
}

bool c_game_results_replicator::handle_update(long update_number, s_game_results_incremental_update const *incremental_update)
{
	bool success = false;

	if (m_receiving_updates)
	{
		if (update_number == 0 || update_number == m_update_number)
		{
			NETWORK_EVENT(_network_event_level_message, ("simulation:view: handle_update: view %s handling game result incremental update %d", m_view->get_view_description(), update_number));

			game_results_apply_incremental_update(&m_game_results_incremental, incremental_update);
			game_results_set_incremental(&m_game_results_incremental);
			m_update_number = update_number + 1;
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:view: handle_update: view [%s] can not handle game result incremental update, expected update [%d] but received [%d]", m_view->get_view_description(), m_update_number, update_number));

			m_fatal_error = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:view:game-results:handle_update: view [%s] not receiving updates", m_view->get_view_description()));
	}

	return success;
}

void c_game_results_replicator::send_game_results_update()
{
	s_game_results_incremental current_incremental;

	match_assert(THIS_FILE, 2308, game_results_get_game_recording());
	match_assert(THIS_FILE, 2309, m_sending_updates);
	match_assert(THIS_FILE, 2310, m_view->is_distributed());
	match_assert(THIS_FILE, 2311, m_view->is_client_view());

	game_results_get_incremental(&current_incremental);
	if (csmemcmp(&current_incremental, &m_game_results_incremental, sizeof(m_game_results_incremental)) != 0)
	{
		if (m_game_results_incremental.finalized)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:view: send_game_results_update: view %s attempting to send game result update when results are finalized", m_view->get_view_description()));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("simulation:view: send_game_results_update: view %s sending game result incremental update %d", m_view->get_view_description(), m_update_number));

			s_network_message_distributed_game_results message;
			csmemset(&message, 0, sizeof(message));
			message.establishment_identifier = m_view->get_view_establishment_identifier();
			message.update_number = m_update_number;
			game_results_calculate_incremental_update(&m_game_results_incremental, &current_incremental, &message.incremental_update);
			m_view->send_message(_network_message_distributed_game_results, sizeof(message), &message);

			m_game_results_incremental = current_incremental;
			m_update_number++;
		}
	}

	m_update_timestamp = network_time_get();
}

char const *c_simulation_view::get_death_reason_string(long death_reason)
{
	char const *reason_string = "<unknown>";
	if (death_reason >= _simulation_view_reason_none && death_reason < k_simulation_view_reason_count)
	{
		reason_string = g_simulation_view_reason_strings[death_reason];
	}
	return reason_string;
}

char const *c_simulation_view::get_type_string(long view_type)
{
	char const *type_string = "<unknown>";
	switch (view_type)
	{
	case _simulation_view_type_none:
		type_string = "none";
		break;
	case _simulation_view_type_synchronous_to_remote_authority:
		type_string = "sync-to-server";
		break;
	case _simulation_view_type_synchronous_to_remote_client:
		type_string = "sync-to-client";
		break;
	case _simulation_view_type_distributed_to_remote_authority:
		type_string = "dist-to-server";
		break;
	case _simulation_view_type_distributed_to_remote_client:
		type_string = "dist-to-client";
		break;
	}
	return type_string;
}
